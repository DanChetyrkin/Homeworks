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
#include <stdarg.h>
#include <stdio.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define JOBS              5U    /* number of jobs                       */
#define QUANTUM_MS        2U    /* time slice, ms                       */
#define TICK_US           1000U /* time between two timer ticks, us     */

/* Stage 3 (rule for a tie): 0 = the new job goes in the queue before the
 * job that stopped (the rule of the dispatcher). 1 = the job that stopped
 * goes first (push(j) moved before the second release(clock)).        */
#define STOPPED_JOB_FIRST 0U
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
UART_HandleTypeDef hlpuart1;

TIM_HandleTypeDef htim2;

/* USER CODE BEGIN PV */
typedef struct
{
  const char *name;
  uint32_t    arrival;          /* ms, from the start of the run      */
  uint32_t    length;           /* ms of processor time               */
} job_t;

static const job_t job[JOBS] =
{
  { "JOB1", 0U, 4U },
  { "JOB2", 1U, 1U },
  { "JOB3", 2U, 7U },
  { "JOB4", 3U, 2U },
  { "JOB5", 5U, 3U },
};

static volatile uint32_t now_ms; /* ticks since the start of a run   */
static uint32_t left[JOBS];      /* ms that each job still needs      */
static uint32_t order[JOBS];     /* jobs, in the order they end       */
static uint32_t turn[JOBS];      /* arrival to end, of order[k]       */

static uint32_t queue[JOBS];     /* the ready queue (a ring)          */
static uint32_t q_head;          /* index of the first job            */
static uint32_t q_count;         /* jobs in the queue                 */
static uint32_t next_job;        /* next job that did not arrive      */
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_LPUART1_UART_Init(void);
static void MX_TIM2_Init(void);
/* USER CODE BEGIN PFP */
void report(const char *fmt, ...);
static void     push(uint32_t j);
static uint32_t pop(void);
static void     release(uint32_t clock);
static void     dispatch(void);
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
  MX_TIM2_Init();
  /* USER CODE BEGIN 2 */
  __HAL_TIM_SET_AUTORELOAD(&htim2, TICK_US - 1U);
  HAL_TIM_Base_Start_IT(&htim2);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    uint32_t sum = 0;

    now_ms = 0;
    dispatch();

    for (uint32_t k = 0; k < JOBS; k++)
    {
      const job_t *jb = &job[order[k]];
      report("%s arrived at %lu finished at %lu total time %lu\r\n",
             jb->name, (unsigned long)jb->arrival,
             (unsigned long)(jb->arrival + turn[k]),
             (unsigned long)turn[k]);
      sum += turn[k];
    }
    report("SUM RR quantum %lu ms sum %lu\r\n",
           (unsigned long)QUANTUM_MS, (unsigned long)sum);

    HAL_Delay(2000);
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
  htim2.Init.Prescaler = 169;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 4294967295;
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

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
/* ---- supplied: report() works like printf(). It sends the text
 * to the PC on LPUART1. Do not change it. ----------------------- */
void report(const char *fmt, ...)
{
  char text[96];
  va_list args;

  va_start(args, fmt);
  int len = vsnprintf(text, sizeof text, fmt, args);
  va_end(args);
  if (len > (int)sizeof text - 1)
  {
    len = (int)sizeof text - 1;
  }
  if (len > 0)
  {
    HAL_UART_Transmit(&hlpuart1, (uint8_t *)text, (uint16_t)len, 100);
  }
}

/* ---- supplied: one tick of 1 ms at each update event of TIM2 --- */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM2)
  {
    now_ms++;
  }
}

/* ---- your program ------------------------------------------- */

static void push(uint32_t j)
{
  /* TODO 1a: put job j at the end of the ring 'queue'. Use
   * q_head and q_count. Wrap the index with % JOBS.                */
  queue[(q_head + q_count) % JOBS] = j;
  q_count++;
}

static uint32_t pop(void)
{
  /* TODO 1b: take the first job out of the ring 'queue', and
   * return it. Use q_head and q_count. Wrap the index with
   * % JOBS.                                                        */
  uint32_t j = queue[q_head];
  q_head = (q_head + 1U) % JOBS;
  q_count--;
  return j;
}

static void release(uint32_t clock)
{
  /* TODO 2: put every job that arrived (arrival <= clock) in the
   * queue, if it is not there yet. Use next_job and push().        */
  while ((next_job < JOBS) && (job[next_job].arrival <= clock))
  {
    push(next_job);             /* jobs are in order of arrival, so  */
    next_job++;                 /* each job is released one time     */
  }
}

static void dispatch(void)
{
  uint32_t clock    = 0U;        /* time of the dispatcher, ms   */
  uint32_t finished = 0U;        /* jobs that ended so far       */
  uint32_t j;                    /* the job that runs            */
  uint32_t slice;                /* ms that the job runs now     */

  q_head   = 0U;                 /* the queue is empty           */
  q_count  = 0U;
  next_job = 0U;
  for (uint32_t i = 0; i < JOBS; i++)
  {
    left[i] = job[i].length;
  }

  while (finished < JOBS)
  {
    /* TODO 3: write one round of the dispatcher. Use release(),
     * pop(), push(), clock, now_ms, QUANTUM_MS, job[], left[],
     * order[], turn[], and finished.
     * - At the start of each round, call release(clock).
     * - No job is ready: let 1 ms pass, and start the next round.
     * - Else: take the first job, and run it for one slice (the
     *   smaller of QUANTUM_MS and left[j]). Wait until now_ms
     *   shows that the slice is over.
     * - Release the jobs that arrived, BEFORE you push job j
     *   back. If job j is not finished, push it. If it is
     *   finished, write its place in order[] and turn[].          */
    release(clock);

    if (q_count == 0U)                       /* idle: 1 ms passes   */
    {
      clock++;
      while (now_ms < clock) { }
      continue;
    }

    j = pop();
    slice = (left[j] < QUANTUM_MS) ? left[j] : QUANTUM_MS;
    clock += slice;
    while (now_ms < clock) { }               /* "run" the slice     */
    left[j] -= slice;

#if (STOPPED_JOB_FIRST == 0U)
    release(clock);                          /* new jobs first      */
    if (left[j] > 0U)
    {
      push(j);
    }
#else
    if (left[j] > 0U)                        /* stopped job first   */
    {
      push(j);
    }
    release(clock);
#endif

    if (left[j] == 0U)                       /* job j ended         */
    {
      order[finished] = j;
      turn[finished]  = clock - job[j].arrival;
      finished++;
    }
  }
}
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
