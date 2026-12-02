# PRACTICA 4: Interrupciones con el pulsador, SysTick y TIM2

Codigo sencillo y didactico para enseñar el uso de interrupciones con el modulo F401RE de ST.

### Componentes utilizados
- El módulo led TM1638.
- El pulsador azul (B1) y el LED verde (LD2) de la propia placa.

### Desarrollo
Hasta ahora en las practicas anteriores el bucle principal estaba todo el rato **preguntando**: ¿ha cambiado el pulsador?, ¿han pasado ya 100 ms? En esta practica se le da la vuelta: es el propio hardware el que **avisa** a la cpu cuando pasa algo, y la cpu deja lo que está haciendo para atenderlo en una funcion de atencion a la interrupcion (callback).

**Importante: volatile**
Toda variable que se modifique dentro de una interrupcion y se lea en el bucle principal (o al reves) tiene que declararse `volatile`. Si no, el compilador puede guardarla en un registro y no volver a leerla nunca de memoria, por lo que el bucle no se entera de que ha cambiado. Compila sin avisar de nada y el programa se queda colgado.

```c
  volatile uint32_t milisegundos = 0;
  volatile uint32_t segundos = 0;
```

**1) El pulsador que avisa (EXTI)**
En CubeMX se pone el pin **PC13** (el boton azul) en modo `GPIO_EXTI13` y se activa su interrupcion en la pestaña **NVIC** (*EXTI line[15:10] interrupts*). A partir de ahi, cada vez que se pulsa el boton el hardware llama a esta funcion:

```c
  void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin){
	if (GPIO_Pin == GPIO_PIN_13) {
		HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);
	}
  }
```

Hay que comprobar el `GPIO_Pin` porque el callback es comun a todas las lineas EXTI.

Si se pulsa varias veces seguidas, a veces el LED no cambia o cambia dos veces: son los **rebotes** del pulsador, que generan varios flancos en una sola pulsacion y por tanto varias interrupciones.

**2) SysTick**
SysTick es el temporizador del propio nucleo Cortex-M4. No se configura en el .ioc: `HAL_Init()` ya lo deja funcionando a 1 ms.

Lo primero que se intenta es configurarlo directamente a un segundo:

```c
  uint32_t resultado = HAL_SYSTICK_Config(HAL_RCC_GetHCLKFreq());
```

Esto **no funciona**: el registro de recarga de SysTick es de **24 bits**, asi que como mucho puede contar hasta 2^24 - 1 = 16.777.215 ciclos. Con el reloj a 84 MHz, un segundo son 84.000.000 ciclos, que no caben, y la funcion devuelve 1 (error). El periodo maximo con este reloj es de unos 0,2 s.

La solucion es configurarlo a 1 ms (que si cabe) y **componer el segundo** contando interrupciones:

```c
  HAL_SYSTICK_Config(HAL_RCC_GetHCLKFreq() / 1000);
```

```c
  #define SYSTICK_POR_SEGUNDO 1000
  ...
  void HAL_SYSTICK_Callback(void){
    milisegundos++;
    if (milisegundos >= SYSTICK_POR_SEGUNDO) {
        milisegundos = 0;
        segundos++;
        HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);
    }
  }
```

OJO: definir `HAL_SYSTICK_Callback` no es suficiente. Alguien tiene que llamarlo, y eso se hace añadiendo `HAL_SYSTICK_IRQHandler()` en `SysTick_Handler`, dentro de *stm32f4xx_it.c*. Si falta esa linea, la funcion existe pero no la llama nadie, y el compilador no avisa.

```c
  void SysTick_Handler(void){
    HAL_IncTick();
    /* USER CODE BEGIN SysTick_IRQn 1 */
    HAL_SYSTICK_IRQHandler();
    /* USER CODE END SysTick_IRQn 1 */
  }
```

**3) TIM2**
TIM2 es un temporizador de periferico. A diferencia de SysTick, tiene **prescalador**, asi que puede generar periodos muy largos sin problema.

En CubeMX (*Timers > TIM2*) solo hay que tocar tres cosas:
- **Clock Source**: Internal Clock.
- **Parameter Settings**: Prescaler (PSC) y Counter Period (ARR). Los dos se escriben *menos uno*, porque el contador empieza en 0.
- **NVIC Settings**: marcar *TIM2 global interrupt*.

TIM2 cuelga del bus APB1, y a los temporizadores de ese bus les llega un reloj de **84 MHz**. Para conseguir una interrupcion por segundo:

```
84.000.000 Hz / 8400 (PSC) = 10.000 Hz
10.000 Hz / 10000 (ARR)    = 1 Hz  -> una interrupcion por segundo
```

```c
  htim2.Init.Prescaler = 8400-1;
  htim2.Init.Period = 10000-1;
```

El temporizador se arranca en el main, antes del while. Tiene que ser con `_IT`: sin eso el temporizador cuenta pero no interrumpe.

```c
  HAL_TIM_Base_Start_IT(&htim2);
  ...
  void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim){
	if (htim->Instance == TIM2) {
		HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);
	}
  }
```

El callback es comun a todos los temporizadores, por eso se comprueba que sea TIM2.

**4) El cronometro (la aplicacion final)**
Junta todo lo anterior con el TM1638:
- TIM2 marca la base de tiempo (1 s) y actualiza el contador **dentro de la interrupcion**.
- El bucle principal solo hace dos cosas: leer las teclas y pintar el display.

| Tecla | Accion |
|---|---|
| S1 | Poner el contador a cero |
| S2 | Parar |
| S3 | Arrancar |
| S4 | Contar hacia adelante |
| S5 | Contar hacia atras |

El funcionamiento se ha hecho como una maquina de estados (el `enum ESTADO` está en *main.h*):

- `PARADO_ADELANTE` / `PARADO_ATRAS`: parado, con la direccion elegida.
- `CONTANDO_ADELANTE` / `CONTANDO_ATRAS`: contando.
- `FIN`: la cuenta atras ha llegado a cero y se ha parado sola.

```c
  volatile uint32_t contador=0;
  volatile enum ESTADO estadoActual=PARADO_ADELANTE;
```

La interrupcion de TIM2 suma o resta segun el estado. En cuenta atras, al llegar a 0 pasa a `FIN`:

```c
  void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim){
	if(htim->Instance==TIM2){
		switch(estadoActual){
			case CONTANDO_ADELANTE:
				contador++;
				break;
			case CONTANDO_ATRAS:
				contador--;
				if(contador==0){
					estadoActual=FIN;
				}
				break;
		}
	}
  }
```

En el bucle se leen las teclas para cambiar de estado y se pinta el tiempo en formato `mm.ss`. Solo se repinta cuando el contador ha cambiado, para no estar mandando datos al TM1638 continuamente:

```c
  uint32_t cont=contador;
  if(cont!=ultValorCont){
	  ultValorCont=cont;
	  snprintf(buffer, sizeof(buffer), "%02lu.%02lu", (unsigned long)((cont/60)%100), (unsigned long)(cont%60));
	  tm1638_DisplayTxt(&TM, buffer);
  }
```

Se copia `contador` a una variable local (`cont`) para trabajar siempre con el mismo valor aunque la interrupcion lo cambie a mitad del calculo.

**5) Quien llama a mi codigo**
Si se pone un breakpoint dentro de cualquiera de los callbacks y se mira la **pila de llamadas**, se ve que ninguno viene del `main`: todos cuelgan de la entrada de interrupcion (`EXTI15_10_IRQHandler`, `SysTick_Handler`, `TIM2_IRQHandler`). Es decir, ese codigo no lo llama nadie de los nuestros: lo llama el hardware.