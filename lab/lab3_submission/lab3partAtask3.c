// רון לדין 213465974 | דן צטירקין 323126854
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

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* Task A3: PWM on PA5 (TIM2 CH1, PWM mode 1). Button B1 (PC13) selects
 * the duty cycle. D = CCR / (ARR + 1), ARR = 999.
 *   Stage 1/2: counter clock 1 MHz (PSC = 169) -> PWM frequency 1 kHz.
 *   Stage 3:   PWM 5 Hz: PSC + 1 = 170e6 / (5 * 1000) = 34000 -> PSC = 33999.
 * CCR for 10/25/50/75/100 % = 100/250/500/750/1000 (1000 > ARR: always high).
 */
#define A3_SLOW_PWM  0U        /* 0: stage 1/2 (1 kHz), 1: stage 3 (5 Hz) */

#if (A3_SLOW_PWM == 0U)
#define A3_PSC       169U      /* 1 MHz counter clock -> 1 kHz PWM */
#else
#define A3_PSC       33999U    /* 5 kHz counter clock -> 5 Hz PWM  */
#endif
#define A3_ARR       999U
#define A3_CCR2      600U      /* from Task A2 (channel 2 is disabled) */
#define DUTY_STEPS   5U
#define DEBOUNCE_LOOPS 500000U /* about 20 ms of busy wait at 170 MHz */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* CCR1 values for 10 %, 25 %, 50 %, 75 %, 100 % */
static const uint32_t duty_ccr[DUTY_STEPS] = { 100U, 250U, 500U, 750U, 1000U };
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
  uint32_t duty_index = 1U;      /* start at 25 % (index 1 of the list) */
  uint32_t prev_button = 0U;     /* previous value of PC13, start value 0 */
  uint32_t button;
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
  /* Clocks of TIM2, port A and port C */
  RCC->APB1ENR1 |= RCC_APB1ENR1_TIM2EN;
  RCC->AHB2ENR  |= (RCC_AHB2ENR_GPIOAEN | RCC_AHB2ENR_GPIOCEN);
  (void)RCC->APB1ENR1;

  /* The counter */
  TIM2->PSC = A3_PSC;
  TIM2->ARR = A3_ARR;

  /* PA5 and PA1 = alternate function AF1 (TIM2), as in Task A2 */
  GPIOA->MODER &= ~((3U << (5U * 2U)) | (3U << (1U * 2U)));
  GPIOA->MODER |=  ((2U << (5U * 2U)) | (2U << (1U * 2U)));
  GPIOA->AFR[0] &= ~((0xFU << (5U * 4U)) | (0xFU << (1U * 4U)));
  GPIOA->AFR[0] |=  ((1U   << (5U * 4U)) | (1U   << (1U * 4U)));

  /* PC13 (button B1) = input: MODER bits 27:26 = 00 */
  GPIOC->MODER &= ~(3U << (13U * 2U));

  /* Channels: CH1 = PWM mode 1 (OC1M = 110) with preload (OC1PE = 1),
   * CH2 = toggle as in Task A2 (its output is disabled below). */
  TIM2->CCMR1 &= ~(TIM_CCMR1_CC1S | TIM_CCMR1_OC1M | TIM_CCMR1_OC1PE |
                   TIM_CCMR1_CC2S | TIM_CCMR1_OC2M | TIM_CCMR1_OC2PE);
  TIM2->CCMR1 |=  ((6U << TIM_CCMR1_OC1M_Pos) |      /* OC1M = 110: PWM mode 1 */
                   TIM_CCMR1_OC1PE |                 /* buffer of CCR1 */
                   (3U << TIM_CCMR1_OC2M_Pos));      /* OC2M = 011: toggle */

  /* Stage 1: 25 % duty cycle */
  TIM2->CCR1 = duty_ccr[duty_index];
  TIM2->CCR2 = A3_CCR2;

  /* Update event, enable CH1 only (CC2E cleared: PA1 not driven), start */
  TIM2->EGR = TIM_EGR_UG;
  TIM2->CCER |=  TIM_CCER_CC1E;
  TIM2->CCER &= ~TIM_CCER_CC2E;
  TIM2->CR1 |= TIM_CR1_CEN;
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    /* Stage 2: read PC13. Act only at a rising edge (0 then 1). */
    button = (GPIOC->IDR >> 13U) & 1U;
    if (button != prev_button)
    {
      if (button == 1U)                               /* rising edge: a press */
      {
        duty_index = (duty_index + 1U) % DUTY_STEPS;  /* after 100 % -> 10 % */
        TIM2->CCR1 = duty_ccr[duty_index];            /* used at next update */
      }
      prev_button = button;

      /* Debounce: the contacts bounce for a few ms at the press and at the
       * release. Wait until they settle, so one press gives one step. */
      for (volatile uint32_t w = 0U; w < DEBOUNCE_LOOPS; w++) { }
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
