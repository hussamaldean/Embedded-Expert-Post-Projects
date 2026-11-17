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
#include "dma.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "stdio.h"
#include "sensor_client.h"
#include <stdbool.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
#define BufferSize 50
uint8_t RxBuffer[BufferSize];

extern DMA_HandleTypeDef hdma_usart1_rx;

/* Demo profiles applied alternately every PROFILE_PERIOD_MS */
#define PROFILE_PERIOD_MS 10000u
typedef struct { uint8_t rate_hz; uint8_t threshold_c; } demo_profile_t;
static const demo_profile_t profiles[] = {
	{ 5, 25 },     /* 5 samples/s, alarm at >= 25 C */
	{ 2, 30 },     /* 2 samples/s, alarm at >= 30 C */
};

/* No DATA for this long while streaming is expected -> re-initialise DUT
 * (covers a DUT that booted late, was reset, or was re-flashed) */
#define DATA_TIMEOUT_MS   2000u
#define RETRY_PERIOD_MS   500u

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
static void uart1_start_rx(void);
static bool sensor_apply_profile(const demo_profile_t *p);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void uart1_start_rx(void)
{
	HAL_UARTEx_ReceiveToIdle_DMA(&huart1, RxBuffer, BufferSize);
	/* Half-transfer events would report the same bytes twice, disable them */
	__HAL_DMA_DISABLE_IT(&hdma_usart1_rx, DMA_IT_HT);
}

/* Bytes from the emulated sensor: hand them to the client, re-arm DMA */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
	if(huart->Instance == USART1)
	{
		sensor_client_rx_isr(RxBuffer, Size);
		uart1_start_rx();
	}
}

/* Write the profile, verify it by reading back, and make sure the sensor is
 * streaming. Returns true when the DUT confirmed everything. */
static bool sensor_apply_profile(const demo_profile_t *p)
{
	sensor_remote_cfg_t cfg;

	if (sensor_client_write(p->rate_hz, p->threshold_c) != CFG_OK) return false;
	if (sensor_client_read(&cfg) != CFG_OK)                         return false;

	if ((cfg.sample_rate != p->rate_hz) || (cfg.threshold != p->threshold_c))
	{
		sensor_client_log("      read-back mismatch!\r\n");
		return false;
	}

	if (!cfg.streaming)
	{
		if (sensor_client_start() != CFG_OK) return false;
	}
	return true;
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
	if(huart->Instance == USART1)
	{
		uart1_start_rx();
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
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  sensor_client_init(&huart1, &huart2);
  uart1_start_rx();

  HAL_Delay(100);   /* give the DUT time to boot */
  sensor_client_log("\r\n=== Serial sensor emulation demo ===\r\n");

  /* Negative test: 0 Hz is out of range, the DUT must NACK it */
  sensor_client_write(0, 25);

  /* Configure, verify by reading back, then start streaming.
   * Keep retrying until the DUT answers (it may boot after the master). */
  uint8_t profile = 0;
  while (!sensor_apply_profile(&profiles[profile]))
  {
	  sensor_client_log("DUT not ready, retrying...\r\n");
	  HAL_Delay(RETRY_PERIOD_MS);
  }

  uint32_t last_switch = HAL_GetTick();
  uint32_t last_retry  = HAL_GetTick();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
	  /* Print every sample the emulated sensor streams */
	  sensor_client_process();

	  /* Re-configure the running sensor periodically */
	  if ((HAL_GetTick() - last_switch) >= PROFILE_PERIOD_MS)
	  {
		  last_switch = HAL_GetTick();
		  profile = (uint8_t)((profile + 1u) % (sizeof(profiles) / sizeof(profiles[0])));

		  sensor_client_log("\r\n--- switching to profile %u ---\r\n", profile);
		  sensor_apply_profile(&profiles[profile]);
		  last_retry = HAL_GetTick();
	  }

	  /* Watchdog: sensor went silent (reset / re-flashed DUT) -> bring it back */
	  uint32_t now = HAL_GetTick();
	  if (((now - sensor_client_last_data_tick()) >= DATA_TIMEOUT_MS) &&
	      ((now - last_retry) >= DATA_TIMEOUT_MS))
	  {
		  last_retry = now;
		  sensor_client_log("\r\n--- no data from sensor, re-initialising ---\r\n");
		  sensor_apply_profile(&profiles[profile]);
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
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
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
