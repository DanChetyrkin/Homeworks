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
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "lab04_font.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* the names of the partners, at most 6 letters each */
#define NAME             "RON DAN"        /* the text after a reset */
#define MAX_POINTS       2000U
#define TEXT_MAX         20U          /* characters of a typed text */
#define ANGLE_STEP       0.01f        /* radians a new picture */
#define USE_DOUBLE       0            /* 1: the rotation in double */
#define DRAW_INTO_FRONT  0            /* 1: no swap, draw into the frame */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
CORDIC_HandleTypeDef hcordic;

DAC_HandleTypeDef hdac1;

UART_HandleTypeDef hlpuart1;

TIM_HandleTypeDef htim6;

/* USER CODE BEGIN PV */
static float point_x[MAX_POINTS], point_y[MAX_POINTS]; /* the text */
static uint32_t display_list[2][MAX_POINTS];     /* two buffers */
static volatile uint32_t front;                  /* the buffer being played */
static volatile uint32_t point_count;            /* points of the front */
static volatile uint32_t next_count;             /* points of the back */
static volatile uint32_t picture_ready;          /* 1: the back is ready */
static volatile uint32_t point_index;
static volatile uint32_t frames;                 /* frames played */
static uint32_t base_count;                      /* points of the text */
static uint8_t rx[TEXT_MAX];                     /* reception buffer */
static char typed[TEXT_MAX + 1U];                /* a complete text */
static volatile uint32_t typed_length;           /* 0: no new text */
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_LPUART1_UART_Init(void);
static void MX_DAC1_Init(void);
static void MX_TIM6_Init(void);
static void MX_CORDIC_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void print(const char *text)              /* to the Serial Monitor */
{
  HAL_UART_Transmit(&hlpuart1, (const uint8_t *)text, (uint16_t)strlen(text), 100);
}

#if !USE_DOUBLE
static uint32_t to_code(float position)          /* -1 to 1 to a code */
{
  float code = 2048.0f + 1900.0f * position;
  if (code < 0.0f) {
    code = 0.0f;
  }
  if (code > 4095.0f) {
    code = 4095.0f;
  }
  return (uint32_t)code;
}
#endif

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim == &htim6) {
    uint32_t i = point_index;
    uint32_t word = display_list[front][i];
    HAL_DACEx_DualSetValue(&hdac1, DAC_ALIGN_12B_R, word & 0xFFFU, word >> 16);

    i++;
    if (i >= point_count) {                      /* the end of a frame */
      i = 0U;
      frames++;
      if (picture_ready != 0U) {                 /* swap the two lists */
        front ^= 1U;
        point_count = next_count;
        picture_ready = 0U;                      /* the back is free again */
      }
    }
    point_index = i;
  }
}

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart,
                                uint16_t size)   /* line idle */
{
  if (huart == &hlpuart1) {
    /* typed is free, and the text does not start with a line ending */
    if ((typed_length == 0U) && (rx[0] >= (uint8_t)' ')) {
      memcpy(typed, rx, size);
      typed[size] = '\0';
      __DMB();                                   /* the text before its length */
      typed_length = size;                       /* the main loop owns typed */
    }
    HAL_UARTEx_ReceiveToIdle_IT(&hlpuart1, rx, TEXT_MAX);
  }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)   /* error */
{
  if (huart == &hlpuart1) {
    HAL_UARTEx_ReceiveToIdle_IT(&hlpuart1, rx, TEXT_MAX);
  }
}

#if USE_DOUBLE
static uint32_t to_code_double(double position)  /* in double */
{
  double code = 2048.0 + 1900.0 * position;
  if (code < 0.0) {
    code = 0.0;
  }
  if (code > 4095.0) {
    code = 4095.0;
  }
  return (uint32_t)code;
}
#endif

static void rotate(uint32_t *list, float angle)  /* text into list */
{
#if USE_DOUBLE
  double c = cos((double)angle);
  double s = sin((double)angle);
  for (uint32_t i = 0; i < base_count; i++) {
    double x = (double)point_x[i];
    double y = (double)point_y[i];
    list[i] = to_code_double(c * x - s * y)
            | (to_code_double(s * x + c * y) << 16);
  }
#else
  float c = cosf(angle);
  float s = sinf(angle);
  for (uint32_t i = 0; i < base_count; i++) {
    float x = point_x[i];
    float y = point_y[i];
    list[i] = to_code(c * x - s * y)
            | (to_code(s * x + c * y) << 16);
  }
#endif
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
  MX_LPUART1_UART_Init();
  MX_DAC1_Init();
  MX_TIM6_Init();
  MX_CORDIC_Init();
  /* USER CODE BEGIN 2 */
  char line[64];
  float angle = 0.0f;
  uint32_t pictures = 0U;                        /* new pictures in this second */

  base_count = font_render(NAME, point_x, point_y, MAX_POINTS);
  rotate(display_list[0], 0.0f);
  point_count = base_count;

  snprintf(line, sizeof line, "points: %lu\r\n", (unsigned long)base_count);
  print(line);

  /* Reception: the UART at priority 1 never delays TIM6, at 0 */
  HAL_NVIC_SetPriority(LPUART1_IRQn, 1, 0);
  HAL_UARTEx_ReceiveToIdle_IT(&hlpuart1, rx, TEXT_MAX);

  HAL_DAC_Start(&hdac1, DAC_CHANNEL_1);
  HAL_DAC_Start(&hdac1, DAC_CHANNEL_2);
  HAL_TIM_Base_Start_IT(&htim6);

  uint32_t last_tick = HAL_GetTick();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* A new text from the Serial Monitor */
    if (typed_length != 0U) {
      base_count = font_render(typed, point_x, point_y, MAX_POINTS);
      __DMB();                                   /* finish with typed, then free it */
      typed_length = 0U;
    }

    /* The next picture, when the back list is free */
    if (picture_ready == 0U) {
      angle += ANGLE_STEP;
      if (angle >= 6.2831853f) {
        angle -= 6.2831853f;
      }
#if DRAW_INTO_FRONT
      rotate(display_list[front], angle);        /* the list that is played: tears */
      point_count = base_count;
#else
      rotate(display_list[front ^ 1U], angle);
      next_count = base_count;
      __DMB();                                   /* the list before the flag */
      picture_ready = 1U;
#endif
      pictures++;
    }

    /* Once a second: the frames and the new pictures */
    if (HAL_GetTick() - last_tick >= 1000U) {
      last_tick += 1000U;

      __disable_irq();                           /* the critical section */
      uint32_t n = frames;
      frames = 0U;
      __enable_irq();

      snprintf(line, sizeof line, "frames/s: %lu  pictures/s: %lu\r\n",
               (unsigned long)n, (unsigned long)pictures);
      pictures = 0U;
      print(line);
    }
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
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
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1_BOOST);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV4;
  RCC_OscInitStruct.PLL.PLLN = 85;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief CORDIC Initialization Function
  * @param None
  * @retval None
  */
static void MX_CORDIC_Init(void)
{

  /* USER CODE BEGIN CORDIC_Init 0 */

  /* USER CODE END CORDIC_Init 0 */

  /* USER CODE BEGIN CORDIC_Init 1 */

  /* USER CODE END CORDIC_Init 1 */
  hcordic.Instance = CORDIC;
  if (HAL_CORDIC_Init(&hcordic) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN CORDIC_Init 2 */

  /* USER CODE END CORDIC_Init 2 */

}

/**
  * @brief DAC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_DAC1_Init(void)
{

  /* USER CODE BEGIN DAC1_Init 0 */

  /* USER CODE END DAC1_Init 0 */

  DAC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN DAC1_Init 1 */

  /* USER CODE END DAC1_Init 1 */

  /** DAC Initialization
  */
  hdac1.Instance = DAC1;
  if (HAL_DAC_Init(&hdac1) != HAL_OK)
  {
    Error_Handler();
  }

  /** DAC channel OUT1 config
  */
  sConfig.DAC_HighFrequency = DAC_HIGH_FREQUENCY_INTERFACE_MODE_AUTOMATIC;
  sConfig.DAC_DMADoubleDataMode = DISABLE;
  sConfig.DAC_SignedFormat = DISABLE;
  sConfig.DAC_SampleAndHold = DAC_SAMPLEANDHOLD_DISABLE;
  sConfig.DAC_Trigger = DAC_TRIGGER_T6_TRGO;
  sConfig.DAC_Trigger2 = DAC_TRIGGER_NONE;
  sConfig.DAC_OutputBuffer = DAC_OUTPUTBUFFER_ENABLE;
  sConfig.DAC_ConnectOnChipPeripheral = DAC_CHIPCONNECT_EXTERNAL;
  sConfig.DAC_UserTrimming = DAC_TRIMMING_FACTORY;
  if (HAL_DAC_ConfigChannel(&hdac1, &sConfig, DAC_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }

  /** DAC channel OUT2 config
  */
  if (HAL_DAC_ConfigChannel(&hdac1, &sConfig, DAC_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN DAC1_Init 2 */

  /* USER CODE END DAC1_Init 2 */

}

/**
  * @brief LPUART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_LPUART1_UART_Init(void)
{

  /* USER CODE BEGIN LPUART1_Init 0 */

  /* USER CODE END LPUART1_Init 0 */

  /* USER CODE BEGIN LPUART1_Init 1 */

  /* USER CODE END LPUART1_Init 1 */
  hlpuart1.Instance = LPUART1;
  hlpuart1.Init.BaudRate = 115200;
  hlpuart1.Init.WordLength = UART_WORDLENGTH_8B;
  hlpuart1.Init.StopBits = UART_STOPBITS_1;
  hlpuart1.Init.Parity = UART_PARITY_NONE;
  hlpuart1.Init.Mode = UART_MODE_TX_RX;
  hlpuart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  hlpuart1.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  hlpuart1.Init.ClockPrescaler = UART_PRESCALER_DIV1;
  hlpuart1.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&hlpuart1) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetTxFifoThreshold(&hlpuart1, UART_TXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetRxFifoThreshold(&hlpuart1, UART_RXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_DisableFifoMode(&hlpuart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN LPUART1_Init 2 */

  /* USER CODE END LPUART1_Init 2 */

}

/**
  * @brief TIM6 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM6_Init(void)
{

  /* USER CODE BEGIN TIM6_Init 0 */

  /* USER CODE END TIM6_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM6_Init 1 */

  /* USER CODE END TIM6_Init 1 */
  htim6.Instance = TIM6;
  htim6.Init.Prescaler = 0;
  htim6.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim6.Init.Period = 1699;
  htim6.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim6) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_UPDATE;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim6, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM6_Init 2 */

  /* USER CODE END TIM6_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /* USER CODE BEGIN MX_GPIO_Init_2 */
  GPIO_InitTypeDef pin = {0};
  __HAL_RCC_GPIOA_CLK_ENABLE();
  pin.Pin = GPIO_PIN_10;                          /* the busy pin */
  pin.Mode = GPIO_MODE_OUTPUT_PP;
  pin.Pull = GPIO_NOPULL;
  pin.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &pin);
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
