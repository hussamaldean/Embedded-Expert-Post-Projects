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
#include "config_protocol.h"
#include "sensor_config.h"
#include "sensor_emulator.h"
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

/* ISR -> main loop byte queue (single producer / single consumer) */
#define RX_RING_SIZE 128u               /* must be a power of two */
static volatile uint8_t  rx_ring[RX_RING_SIZE];
static volatile uint16_t rx_head;       /* written by ISR       */
static volatile uint16_t rx_tail;       /* written by main loop */

static cfg_stream_t cfg_rx;             /* frame parser state   */
static cfg_frame_t  cfg_frame;          /* last parsed frame    */
static uint8_t      TxFrame[CFG_MAX_FRAME];
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
static void uart1_start_rx(void);
static void process_rx(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void uart1_start_rx(void)
{
	HAL_UARTEx_ReceiveToIdle_DMA(&huart1, RxBuffer, BufferSize);
	/* Half-transfer events would report the same bytes twice, disable them */
	__HAL_DMA_DISABLE_IT(&hdma_usart1_rx, DMA_IT_HT);
}

/* Idle line (or buffer full): copy bytes to the ring and re-arm DMA.
 * No parsing / transmitting inside the interrupt. */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
	if(huart->Instance == USART1)
	{
		for (uint16_t i = 0; i < Size; i++)
		{
			uint16_t next = (uint16_t)((rx_head + 1u) & (RX_RING_SIZE - 1u));
			if (next == rx_tail) break;           /* ring full: drop */
			rx_ring[rx_head] = RxBuffer[i];
			rx_head = next;
		}
		uart1_start_rx();
	}
}

/* Overrun/noise/framing error aborts the reception: restart it */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
	if(huart->Instance == USART1)
	{
		uart1_start_rx();
	}
}

/* Drain received bytes, parse frames, answer each command */
static void process_rx(void)
{
	while (rx_tail != rx_head)
	{
		uint8_t byte = rx_ring[rx_tail];
		rx_tail = (uint16_t)((rx_tail + 1u) & (RX_RING_SIZE - 1u));

		cfg_status_t st = cfg_stream_feed(&cfg_rx, byte, &cfg_frame);
		uint16_t len = 0;

		if (st == CFG_OK)
		{
			len = sensor_config_handle_frame(&cfg_frame, TxFrame, sizeof(TxFrame));
		}
		else if (st != CFG_IN_PROGRESS)
		{
			/* Bad CRC / too long: tell the master which command failed */
			len = sensor_config_build_nack(cfg_stream_last_cmd(&cfg_rx), st,
			                               TxFrame, sizeof(TxFrame));
		}

		if (len > 0)
		{
			HAL_UART_Transmit(&huart1, TxFrame, len, 100);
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
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  sensor_config_init();
  sensor_emu_init();
  cfg_stream_init(&cfg_rx);
  uart1_start_rx();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
	  /* 1) Handle configuration commands from the master */
	  process_rx();

	  /* 2) Emit a DATA frame when a sample is due (only while streaming) */
	  uint16_t len = sensor_emu_poll(HAL_GetTick(), TxFrame, sizeof(TxFrame));
	  if (len > 0)
	  {
		  HAL_UART_Transmit(&huart1, TxFrame, len, 100);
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
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE3);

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
