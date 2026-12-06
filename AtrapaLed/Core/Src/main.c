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
	LISTO,
	JUGANDO,
	FALLO,
	FIN
};
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define ANTIRREBOTE_MS 30u
#define TOTAL_VIDAS 3
#define TIEMPO_MIN 60u//ms
#define ALTERNANCIA 1000u

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
TM1638 TM;
enum ESTADO estadoActual=LISTO;
char buffer[9];

volatile uint32_t tPulsacion;
volatile uint8_t hayPulsacion=0;

uint8_t vidasRestantes;
uint32_t tiempoMovimiento;
uint32_t puntos=0;
uint8_t hayRecord=0;
uint32_t record=0;

uint8_t ledEncendido;
uint8_t ledAnterior;
uint8_t sentido; //0==derecha 1==izquierda
uint32_t tEncendidoLed;
uint32_t tFallo;

void HAL_GPIO_EXTI_Callback(uint16_t pin){
	if(pin==GPIO_PIN_13){
		uint32_t ahora=HAL_GetTick();
		if(ahora-tPulsacion>=ANTIRREBOTE_MS){
			tPulsacion=ahora;
			hayPulsacion=1;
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
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  TM.clk_port=CLK_GPIO_Port;
  TM.clk_pin=CLK_Pin;
  TM.dio_port=DIO_GPIO_Port;
  TM.dio_pin=DIO_Pin;
  TM.stb_port=STB_GPIO_Port;
  TM.stb_pin=STB_Pin;

  tm1638_TurnOn(&TM, 7);
  tm1638_DisplayClear(&TM);
  tm1638_DisplayTxt(&TM,"----");
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
	  switch(estadoActual){
	  case LISTO:
		  int fase=hayRecord==1?((HAL_GetTick()/ALTERNANCIA)%2):0;
		  if(fase==1){
			  snprintf(buffer,sizeof(buffer),"rEC%lu",record);
			  tm1638_DisplayTxt(&TM,buffer);
		  }else if(fase==0){
			  tm1638_DisplayTxt(&TM,"----");
		  }
		  if(hayPulsacion==1){
			  hayPulsacion=0;
			  ledEncendido=1;
			  tiempoMovimiento=300;
			  vidasRestantes=TOTAL_VIDAS;
			  puntos=0;
			  sentido=0; //Hacia la derecha
			  tEncendidoLed=HAL_GetTick();
			  estadoActual=JUGANDO;
		  }
		  break;
	  case JUGANDO:
		  //Cada t segundos tengo que activar un nuevo led
		  if(HAL_GetTick()-tEncendidoLed>=tiempoMovimiento){
			  tEncendidoLed+=tiempoMovimiento;
			  ledAnterior=ledEncendido;
			  if(sentido==0 && ledEncendido==8){
				  sentido=1;
			  }else if(sentido==1 && ledEncendido==1){
				  sentido=0;
			  }
			  tm1638_Led(&TM,ledEncendido,0);
			  if(sentido==0){
				  ledEncendido++;
			  }else{
				  ledEncendido--;
			  }
			  tm1638_Led(&TM,ledEncendido,1);
		  }
		  //Juego
		  if(hayPulsacion==1){
			  hayPulsacion=0;
			  uint8_t ledPulsado=((int)(tPulsacion-tEncendidoLed)>=0)?ledEncendido:ledAnterior;
			  if(ledPulsado==4 || ledPulsado==5){
				  //Se incrementa la puntuacion y se disminuye el tiempo de oscilacion del led
				  puntos++;
				  tiempoMovimiento=tiempoMovimiento*0.1;
				  if(tiempoMovimiento<=60){
					  tiempoMovimiento=60;
				  }
				  snprintf(buffer,sizeof(buffer),"%lu",puntos);
				  tm1638_DisplayTxt(&TM,buffer);
			  }else{
				  //Se disminuye la vida y se muestra fallo por un segundo
				  vidasRestantes--;
				  tFallo=HAL_GetTick();
				  tm1638_DisplayTxt(&TM,"FALLO");
				  estadoActual=FALLO;
			  }
		  }
		  break;
	  case FALLO:
		  hayPulsacion=0;
		  if(HAL_GetTick()-tFallo>=1000){
			  if(vidasRestantes>0){
				  snprintf(buffer,sizeof(buffer),"%lu",puntos);
				  tm1638_DisplayTxt(&TM,buffer);
				  tEncendidoLed=HAL_GetTick();
				  estadoActual=JUGANDO;
			  }else{
				  if(puntos>=record){
					  record=puntos;
					  hayRecord=1;
				  }
				  tm1638_Led(&TM,ledEncendido,0);
				  snprintf(buffer,sizeof(buffer),"P %lu",puntos);
				  tm1638_DisplayTxt(&TM,buffer);
				  estadoActual=FIN;
			  }
		  }
		  break;
	  case FIN:
		  if(hayPulsacion==1){
			  hayPulsacion=0;
			  estadoActual=LISTO;
		  }
		  break;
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

  /*Configure GPIO pin : PC13 */
  GPIO_InitStruct.Pin = GPIO_PIN_13;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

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
