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
#include <math.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* 170 MHz / ((0 + 1) * (1699 + 1)) = 100 kS/s */
#define TIM6_PSC_VALUE  0U
#define TIM6_ARR_VALUE  1699U
/* TEN1, TEN2 = 1 and TSEL1 = TSEL2 = 7 (TIM6 TRGO), with EN1 = EN2 = 0 */
#define DAC_CR_TRIGGER  0x001E001EUL

#define PHASE_STEP      0x04000000UL  /* 2^32 / 64 */
/* 0 table, 1 float, 2 float with 2048.0, 3 double, 4 CORDIC */
#define SAMPLE_METHOD   3
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
static volatile uint32_t phase;           /* 2^32 = one period */
static volatile uint32_t loops;           /* passes of the main loop */
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/* The busy pin PA10: high while the interrupt handler runs */
#define BUSY_HIGH()  (GPIOA->BSRR = GPIO_BSRR_BS10)
#define BUSY_LOW()   (GPIOA->BSRR = GPIO_BSRR_BR10)

static void busy_init(void)
{
  RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;            /* port A clock on */
  (void)RCC->AHB2ENR;                             /* wait until it is on */
  GPIOA->MODER = (GPIOA->MODER & ~GPIO_MODER_MODE10)
               | (1UL << GPIO_MODER_MODE10_Pos);  /* PA10: output */
}

/* One period of a sine in 64 DAC codes, 2048 +/- 2047 */
static uint16_t sine_table[64];

static void table_init(void)
{
  for (uint32_t i = 0; i < 64U; i++) {
    float angle = 6.2831853f * (float)i / 64.0f;
    sine_table[i] = (uint16_t)(2048.0f + 2047.0f * sinf(angle));
  }
}

#define TWO_PI_OVER_2_32   1.4629180792671596e-9  /* 2 pi / 2^32 */
#define TWO_PI_OVER_2_32F  1.4629181e-9f          /* the same, float */

static uint32_t sample_table(uint32_t p)              /* 0: the table */
{
  return sine_table[p >> 26];                         /* the top 6 bits */
}

static uint32_t sample_float(uint32_t p)              /* 1: float, on the FPU */
{
  float angle = (float)p * TWO_PI_OVER_2_32F;
  return (uint32_t)(2048.0f + 2047.0f * sinf(angle));
}

static uint32_t sample_float_one_double(uint32_t p)   /* 2: one f is missing */
{
  float angle = (float)p * TWO_PI_OVER_2_32F;
  return (uint32_t)(2048.0 + 2047.0f * sinf(angle));  /* 2048.0 is a double */
}

static uint32_t sample_double(uint32_t p)             /* 3: double, in software */
{
  double angle = (double)p * TWO_PI_OVER_2_32;
  return (uint32_t)(2048.0 + 2047.0 * sin(angle));
}

static uint32_t sample_cordic(uint32_t p)             /* 4: the CORDIC unit */
{
  CORDIC->WDATA = p;                                  /* angle / pi in q1.31: starts */
  int32_t sine = (int32_t)CORDIC->RDATA;              /* the bus waits for the result */
  return (uint32_t)(2048 + (sine >> 20));
}

static void cordic_init(void)
{
  RCC->AHB1ENR |= RCC_AHB1ENR_CORDICEN;               /* CORDIC clock on */
  (void)RCC->AHB1ENR;                                 /* wait until it is on */
  CORDIC->CSR = 0x00000061UL;                         /* PRECISION = 6, FUNC = 1 (sine) */
}

/* The method of SAMPLE_METHOD */
static uint32_t sample(uint32_t p)
{
  switch (SAMPLE_METHOD) {
  case 0: return sample_table(p);
  case 1: return sample_float(p);
  case 2: return sample_float_one_double(p);
  case 3: return sample_double(p);
  default: return sample_cordic(p);
  }
}

static void dac_init(void)               /* as in Task A1, with the trigger */
{
  /* (a) Clocks of port A and DAC1 */
  RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN | RCC_AHB2ENR_DAC1EN;
  (void)RCC->AHB2ENR;                             /* wait until they are on */

  /* (b) PA4 and PA5 = analog mode (MODE = 11); the other pins do not change */
  GPIOA->MODER |= GPIO_MODER_MODE4 | GPIO_MODER_MODE5;

  /* (c) MCR while both channels are off (Fact 1): HFSEL = 10 (AHB above
   *     160 MHz), MODE1 = MODE2 = 000: buffer on, output to the pin */
  DAC1->MCR = (2UL << DAC_MCR_HFSEL_Pos);

  /* (c2) The trigger, before EN: TEN = 1 and TSEL = 7 (TIM6 TRGO), both channels */
  DAC1->CR = DAC_CR_TRIGGER;

  /* (d) Both channels on, then wait until they are ready */
  DAC1->CR |= DAC_CR_EN1 | DAC_CR_EN2;
  while ((DAC1->SR & (DAC_SR_DAC1RDY | DAC_SR_DAC2RDY))
         != (DAC_SR_DAC1RDY | DAC_SR_DAC2RDY)) { }
}

static void tim6_init(void)              /* an update event at each sample */
{
  RCC->APB1ENR1 |= RCC_APB1ENR1_TIM6EN;           /* TIM6 clock on */
  (void)RCC->APB1ENR1;                            /* wait until it is on */
  TIM6->PSC = TIM6_PSC_VALUE;
  TIM6->ARR = TIM6_ARR_VALUE;
  TIM6->CR2 = (TIM6->CR2 & ~TIM_CR2_MMS)
            | (2UL << TIM_CR2_MMS_Pos);           /* 010: TRGO on update */
  TIM6->DIER |= TIM_DIER_UIE;                     /* interrupt on update */
  NVIC_EnableIRQ(TIM6_DAC_IRQn);
  TIM6->CR1 |= TIM_CR1_CEN;                       /* start counting */
}

void TIM6_DAC_IRQHandler(void)           /* one sample of channel 1 */
{
  BUSY_HIGH();
  TIM6->SR = ~TIM_SR_UIF;                         /* 0 clears UIF, 1 leaves the rest */
  phase += PHASE_STEP;                            /* wraps at 2^32: one period */
  DAC1->DHR12R1 = sample(phase);
  BUSY_LOW();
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
  /* USER CODE BEGIN 2 */
  busy_init();
  table_init();
  cordic_init();
  dac_init();
  tim6_init();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    loops++;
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
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pins : LPUART1_TX_Pin LPUART1_RX_Pin */
  GPIO_InitStruct.Pin = LPUART1_TX_Pin|LPUART1_RX_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF12_LPUART1;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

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
