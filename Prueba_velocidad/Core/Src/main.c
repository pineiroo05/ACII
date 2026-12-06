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
	PREPARADO,
	YA,
	CONTANDO,
	RESULTADO
};
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define MAX_SEGUNDOS 5000u
#define MIN_ESPERA 1000u
#define MAX_ESPERA 3000u
#define T_LEDS 625u
#define ALTERNANCIA_LISTO 1000u
#define VENTANA_ANTIRREBOTE 30u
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
volatile enum ESTADO estadoActual=LISTO;
int ledsAnterior=-1;
int mostrandoRecord=-1;

uint8_t hayRecord=0;
volatile uint8_t numPulsaciones=0;
volatile float pulsacionesSeg=0.0f;
volatile float recordPulsaciones=0.0f;
volatile uint32_t tInicio;
uint32_t tAlternancia;
char buffer[8];

volatile uint32_t tPulsacion;
volatile uint8_t hayPulsacion=0;

uint32_t semilla=0;
uint32_t tiempoSesion=0;

static uint32_t obtenerSemilla(){
	return semilla*1664525u+1013904223u;
}

void HAL_GPIO_EXTI_Callback(uint16_t pin){
	if(pin==GPIO_PIN_13){
		uint32_t ahora=HAL_GetTick();
		if(ahora-tPulsacion>=VENTANA_ANTIRREBOTE){
			tPulsacion=ahora;
			hayPulsacion=1;
			if(estadoActual==CONTANDO){
				numPulsaciones++;
			}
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
  TM.stb_port=STB_GPIO_Port;
  TM.stb_pin=STB_Pin;
  TM.clk_port=CLK_GPIO_Port;
  TM.clk_pin=CLK_Pin;
  TM.dio_port=DIO_GPIO_Port;
  TM.dio_pin=DIO_Pin;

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
		  int fase=hayRecord?(HAL_GetTick()/ALTERNANCIA_LISTO)%2:0;
		  if(fase!=mostrandoRecord){
			  mostrandoRecord=fase;
			  if(fase==1){
				  int decimas=(int)(recordPulsaciones*10);
				  snprintf(buffer,sizeof(buffer),"rEC%d.%d",decimas/10,decimas%10);
				  tm1638_DisplayTxt(&TM,buffer);
			  }else{
				  tm1638_DisplayTxt(&TM,"----");
			  }
		  }
		  if(hayPulsacion==1){
			  hayPulsacion=0;
			  for(int i=1; i<=8; i++){
				  tm1638_Led(&TM,i,1);
			  }
			  //tiempo aleatorio
			  semilla=tPulsacion;
			  tiempoSesion=MIN_ESPERA+obtenerSemilla()%(MAX_ESPERA-MIN_ESPERA);
			  tInicio=HAL_GetTick(); //Guardo tiempo actual
			  estadoActual=PREPARADO;
		  }
		  break;
	  case PREPARADO:
		  if(hayPulsacion==1){
			  hayPulsacion=0;
			  tm1638_DisplayTxt(&TM,"SALIdA");
			  estadoActual=RESULTADO;
		  }else if(HAL_GetTick()-tInicio>=tiempoSesion){
			  tm1638_DisplayTxt(&TM,"ya");
			  tInicio=HAL_GetTick();
			  estadoActual=YA;
		  }
		  break;
	  case YA:
		  if(HAL_GetTick()-tInicio>=300){
			  numPulsaciones=0;
			  hayPulsacion=0;
			  tInicio=HAL_GetTick();
		      estadoActual=CONTANDO;
		  }
		  break;
	  case CONTANDO:
		  snprintf(buffer, sizeof(buffer), "%d", numPulsaciones);
		  tm1638_DisplayTxt(&TM,buffer);
		  //Leds
		  uint32_t transcurrido=HAL_GetTick()-tInicio;
		  int ledsEncendidos=8-(int)(transcurrido/T_LEDS);
		  if(ledsEncendidos<0){
			  ledsEncendidos=0;
		  }
		  if(ledsEncendidos!=ledsAnterior){
			  ledsAnterior=ledsEncendidos;
			  for(int i=1; i<=8; i++){
				  tm1638_Led(&TM,i,i<=ledsEncendidos?1:0);
			  }
		  }

		  if(HAL_GetTick()-tInicio>=MAX_SEGUNDOS){
			  pulsacionesSeg=numPulsaciones/5.0f;
			  if(recordPulsaciones<pulsacionesSeg){
				  recordPulsaciones=pulsacionesSeg;
				  hayRecord=1;
			  }
			  int decimas=(int)(pulsacionesSeg*10);
			  snprintf(buffer,sizeof(buffer),"r%d.%d",decimas/10,decimas%10);
			  tm1638_DisplayTxt(&TM,buffer);
			  hayPulsacion=0;
			  estadoActual=RESULTADO;
		  }
		  break;
	  case RESULTADO:
		  if(hayPulsacion){
			  for(int i=1; i<=8; i++){
				  tm1638_Led(&TM,i,0);
			  }
			  hayPulsacion=0;
			  mostrandoRecord=-1;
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
