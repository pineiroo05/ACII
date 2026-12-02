# PRACTICA 5: Utilización de conversiones AD con potenciómetro

Codigo sencillo y didactico para enseñar conversiones AD con el modulo F401RE de ST.

### Componentes utilizados
- El módulo led TM1638.
- Un potenciometro.

### Desarrollo
Antes de nada, el potenciometro genera una señal continua en tiempo y amplitud, el problema de esta señal es que procesarla es imposible. La forma de poder llevarlo a cabo es mediante un convertidor AD, que coge la señal y la muestrea cada X tiempo (esto es, al pasar el periodo de muestreo), consiguiendo así una señal digital mucho más manejable.

En nuestra placa el convertidor está integrado en el micro, por lo que es relativamente fácil utilizarlo.

El convertidor AD se puede utilizar de varias formas:

**1) Por consulta (Polling)**
Es la forma más sencilla, pero también la menos recomendable. En este caso el micro esta preguntando todo el rato al convertidor si ha terminado o no de tomar una muestra de la señal. Esto es muy ineficiente, ya que el micro gasta mucho tiempo en hacer algo "inútil".

```c
  uint32_t valor;
  ...
  HAL_ADC_Start(&hadc1);
  HAL_ADC_PollForConversion(&hadc1, HAL_MAX_DELAY);
  valor=HAL_ADC_GetValue(&hadc1);
```

**2) Mediante interrupciones**
Para evitar el problema mencionado antes (cpu ocupada en nada) se pueden utilizar las interrupciones, es decir, que en el momento que el AD ha terminado la conversión se avisa a la cpu, por lo tanto el micro puede hacer otras cosas de mientras (menos carga de trabajo).

Codigo del main:

```c
  volatile uint32_t valor;
  volatile uint8_t listo=0;
  char buffer[8];
  ...
  //Ejemplo de como quedaría pintando los resultados en el display
  while (1){
	HAL_ADC_Start_IT(&hadc1);
    if(listo==1){
	    listo=0;
		snprintf(buffer, sizeof(buffer), "%lu", valor);
		tm1638_DisplayTxt(&TM, buffer);
	}
  }
```
Dentro del while basicamente estamos diciendole al micro que cuando haya acabado la conversion puede pintar el valor en el display.

Pero, como actualizamos la variable *valor* y damos orden de continuar? Pues haciendo uso del fichero *stm32fxx_it.c* donde está todo el código relacionado con las interrupciones configuradas. En nuestro caso hacemos uso de una nueva funcion:

```c
  //Importantes estas variables
  extern volatile uint32_t valor;
  extern volatile uint8_t listo;
  ...
  void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc){
	valor=HAL_ADC_GetValue(hadc);
	listo=1;
  }
```
En cuanto *valor* tenga un valor asignado, el flag *listo* se pone a 1 y puede mostrar el valor.

**3) Por DMA (la elegida)** 
DMA (Direct Memory Access) es un periferico que copia datos de un sitio a otro sin pasar por la cpu. Simplemente le tenemos que decir donde dejar los resultados (un array) y a partir de ahi el AD convierte y DMA guarda sin que la cpu tenga que intervenir en nada. El objetivo del ejercicio es mostrar en el display el valor de temperatura medido por el sensor (al pulsar S1) o la posicion en la que se encuentra el potenciometro (al pulsar S2).

En nuestro ejercicio con DMA leemos 3 canales a la vez:
- VREFINT: referencia interna de tension del chip (1.21V).
- El sensor de temperatura interno.
- El potenciometro, conectado a PA1 (ver el .ioc).

Para que funcione en CubeMX hay que poner en *Enable* Scan Conversion Mode (recorre los canales), Continuous conversion mode (nunca para), DMA continuous requests y DMA en modo circular (al llegar al final del array vuelve al inicio).

```c
  volatile uint16_t crudo[N_CANALES]; //0->vrefinf 1->temperatura 2->potenciometro
  ...
  HAL_ADC_Start_DMA(&hadc1, (uint32_t *)crudo, 3); //Solo se lanza una vez
```
El array debe ser volatile ya que el DMA esta escribiendolo por detrás de nuestro código. 
OJO: el orden del array viene dado por la configuración que le haya dado a los ranks en CubeMX.

Con los valores anteriores calculamos las magnitudes:
```c
  float medirPosicion(void){
	return crudo[CANAL_POT]/MAX_AD*PORCENTAJE_MAX;
  }

  float medirTemperatura(void){
	float vRef=MAX_AD*VREFINT/crudo[CANAL_VREF];
	float vSensor=crudo[CANAL_TEMP]*vRef/MAX_AD;
	return (vSensor-V25)*1000.0/AVG_SLOPE+TEMP_REF;
  }
```
VREFINT es necesario medirlo, ya que la alimentacion de la placa no es exactamente 3.3V. Con VREFINT podemos conocer cuál es su valor verdadero y ajustar bien el valor de temperatura.

Volviendo al código, el while ahora se limitaría en exclusiva a leer el array y mostrar los valores en el display:

```c
  while (1){
	  uint8_t teclaPulsada=tm1638_ScanButtons(&TM);
	  if(teclaPulsada==TECLA_POT){
		  estadoActual=MODO_POTENCIOMETRO;
	  }
	  if(teclaPulsada==TECLA_TEMP){
		  estadoActual=MODO_TEMPERATURA;
	  }

	  switch(estadoActual){
	  	  case MODO_POTENCIOMETRO:
	  		  snprintf(buffer, sizeof(buffer), "P%d", (int)medirPosicion());
	  		  break;
	  	  case MODO_TEMPERATURA:
	  		  snprintf(buffer, sizeof(buffer), "t%d", (int)medirTemperatura());
	  		  break;
	  }
	  tm1638_DisplayTxt(&TM, buffer);
  }
```