/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "TM1638.h"
#include <stdio.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
enum ESTADO{
	TEMP_SALA,
	CONSIGNA,
	ESTADO_CALDERA,
	ENERGIA,
	TIEMPO_ENCENDIDO,
	TEMP_MICRO
};
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define N_CANALES 3
#define CANAL_POT 0
#define CANAL_TEMP 1
#define CANAL_VREF 2

#define MIN_POT 15.0f //15.0 ºC
#define MAX_POT 30.0f //30.0 ºC
#define TEMP_EXTERIOR 10.0f
#define TEMP_INTERIOR 10.0f
#define CALENTAMIENTO 0.5f
#define PERDIDA 0.02f
#define HISTERESIS 0.5f
#define POTENCIA_CALDERA 2.0f //kW

#define PERIODO_INT 0.1
#define ANTIRREBOTE_MS 200u
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;
DMA_HandleTypeDef hdma_adc1;

TIM_HandleTypeDef htim2;

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_ADC1_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_TIM2_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
TM1638 TM;
enum ESTADO estadoActual=TEMP_SALA;
volatile uint16_t crudo[N_CANALES];
char buffer[8];
int ledsEncendidos=0;
int ledsAnterior=-1;

volatile float tempSala=TEMP_INTERIOR;
volatile float consignaPotenciometro=0.0f;
volatile uint8_t estadoCaldera=0;
volatile float energiaConsumida=0.0f;
volatile float tiempoEncendido=0.0f;
volatile float temperaturaMicro=0.0f;

volatile uint32_t tPulsacion;
volatile uint8_t sistEncendido=0;

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim){
	//Consigna
	consignaPotenciometro=MIN_POT+crudo[CANAL_POT]/4095.0*(MAX_POT-MIN_POT);
	//Temperatura
	tempSala-=PERDIDA*(tempSala-TEMP_EXTERIOR)*PERIODO_INT;
	if(estadoCaldera==1){
		tempSala+=CALENTAMIENTO*PERIODO_INT;
	}
	//Control histeresis
	if(sistEncendido==0){
		estadoCaldera=0;
	}else if(estadoCaldera==0 && tempSala<=consignaPotenciometro-HISTERESIS){
		estadoCaldera=1;
	}else if(estadoCaldera==1 && tempSala>=consignaPotenciometro+HISTERESIS){
		estadoCaldera=0;
	}

	if(estadoCaldera==1){
		//Tiempo encendido
		tiempoEncendido+=PERIODO_INT; //En segundos
		//Energia consumida
		energiaConsumida=POTENCIA_CALDERA*tiempoEncendido/3600.0f;
	}
	//Temperatura micro
	float vRef=4095.0*1.21/crudo[CANAL_VREF];
	float vSensor=crudo[CANAL_TEMP]*vRef/4095.0;
	temperaturaMicro=(vSensor-0.76)*1000.0/2.5+25.0;
}

void HAL_GPIO_EXTI_Callback(uint16_t pin){
	if(pin==GPIO_PIN_13){
		uint32_t ahora=HAL_GetTick();
		if(ahora-tPulsacion>=ANTIRREBOTE_MS){
			tPulsacion=ahora;
			sistEncendido=!sistEncendido;
		}
	}
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_USART2_UART_Init();
  MX_TIM2_Init();
  /* USER CODE BEGIN 2 */
  TM.clk_port=CLK_GPIO_Port;
  TM.clk_pin=CLK_Pin;
  TM.stb_port=STB_GPIO_Port;
  TM.stb_pin=STB_Pin;
  TM.dio_port=DIO_GPIO_Port;
  TM.dio_pin=DIO_Pin;

  tm1638_TurnOn(&TM,7);
  tm1638_DisplayClear(&TM);

  HAL_ADC_Start_DMA(&hadc1,(uint32_t *)crudo,N_CANALES);
  HAL_TIM_Base_Start_IT(&htim2);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
	  uint8_t teclas=tm1638_ScanButtons(&TM);
	  	  if(teclas!=0){
	  		  if(teclas==0b00000001){ //S1
	  			  estadoActual=TEMP_SALA;
	  		  }
	  		  if(teclas==0b00000010){ //S2
	  			  estadoActual=CONSIGNA;
	  		  }
	  		  if(teclas==0b00000100){ //S3
	  			  estadoActual=ESTADO_CALDERA;
	  		  }
	  		  if(teclas==0b00001000){ //S4
	  			  estadoActual=ENERGIA;
	  		  }
	  		  if(teclas==0b00010000){ //S5
	  			  estadoActual=TIEMPO_ENCENDIDO;
	  		  }
	  		  if(teclas==0b00100000){ //S6
	  			  estadoActual=TEMP_MICRO;
	  		  }
	  	  }

	  	  int decimas=0;
	  	  switch(estadoActual){
	  	  case TEMP_SALA:
	  		  decimas=(int)(tempSala*10);
	  		  snprintf(buffer,sizeof(buffer),"t%d.%d",decimas/10,decimas%10);
	  		  break;
	  	  case CONSIGNA:
	  		  decimas=(int)(consignaPotenciometro*10);
	  		  snprintf(buffer,sizeof(buffer),"C%d.%d",decimas/10,decimas%10);
	  		  break;
	  	  case ESTADO_CALDERA:
	  		  snprintf(buffer,sizeof(buffer),estadoCaldera==1?"on":"OFF");
	  		  break;
	  	  case ENERGIA:
	  		  decimas=(int)(energiaConsumida*100);
	  		  snprintf(buffer,sizeof(buffer),"E%d.%02d",decimas/100,decimas%100);
	  		  break;
	  	  case TIEMPO_ENCENDIDO:
	  		  int segs=(int)(tiempoEncendido);
	  		  snprintf(buffer,sizeof(buffer),"h%02d.%02d",segs/60,segs%60);
	  		  break;
	  	  case TEMP_MICRO:
	  		  snprintf(buffer,sizeof(buffer),"c%d",(int)temperaturaMicro);
	  		  break;
	  	  }
	  	  //Parpadeo si el sistema esta apagado
	  	  if(sistEncendido==0){
	  		  if((HAL_GetTick()/500)%2==0){
	  			  snprintf(buffer,sizeof(buffer),"-OFF-");
	  		  }else{
	  			  snprintf(buffer,sizeof(buffer),"-----");
	  		  }
	  	  }
	  	  tm1638_DisplayTxt(&TM,buffer);

	  	  //Control leds
	  	  ledsEncendidos=(int)((tempSala-MIN_POT)/(MAX_POT-MIN_POT)*8);
	  	  if(ledsEncendidos<0){
	  		  ledsEncendidos=0;
	  	  }
	  	  if(ledsEncendidos>8){
	  		  ledsEncendidos=8;
	  	  }
	  	  if(ledsEncendidos!=ledsAnterior){
	  		  ledsAnterior=ledsEncendidos;
	  		  for(int i=1; i<=8; i++){
	  			  tm1638_Led(&TM,i,i<=ledsEncendidos?1:0);
	  		  }
	  	  }
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 16;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
  RCC_OscInitStruct.PLL.PLLQ = 7;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Configure the global features of the ADC (Clock, Resolution, Data Alignment and number of conversion)
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.ScanConvMode = ENABLE;
  hadc1.Init.ContinuousConvMode = ENABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 3;
  hadc1.Init.DMAContinuousRequests = ENABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_1;
  sConfig.Rank = 1;
  sConfig.SamplingTime = ADC_SAMPLETIME_480CYCLES;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_TEMPSENSOR;
  sConfig.Rank = 2;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_VREFINT;
  sConfig.Rank = 3;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 8400-1;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 1000-1;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA2_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA2_Stream0_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA2_Stream0_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA2_Stream0_IRQn);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, LD2_Pin|STB_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, CLK_Pin|DIO_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : B1_Pin */
  GPIO_InitStruct.Pin = B1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : LD2_Pin STB_Pin */
  GPIO_InitStruct.Pin = LD2_Pin|STB_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : CLK_Pin DIO_Pin */
  GPIO_InitStruct.Pin = CLK_Pin|DIO_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI15_10_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
