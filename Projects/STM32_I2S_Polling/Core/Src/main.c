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
#include "i2c.h"
#include "i2s.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "math.h"
#include "CS43L22.h"
#include "hello_audio.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* The DMA streams hello_audio[] straight from flash (16 kHz, stereo interleaved,
 * 1 s of silence at the end) in circular double-buffer mode.
 * One DMA transfer is limited to 65535 items, so the array is split into
 * HELLO_AUDIO_CHUNKS equal chunks. The DMA alternates between its two memory
 * pointers (M0/M1); while it plays one, the other is pointed at the next chunk. */
static volatile uint32_t next_chunk = 2;   // chunks 0 and 1 are loaded at start

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

//uint16_t dataI2S[dataSize];
//float mySinVal;
//float sample_dt;
//uint16_t sample_N;
//uint16_t i_t;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

static inline uint32_t Chunk_Addr(uint32_t chunk)
{
	return (uint32_t)&hello_audio[chunk * HELLO_AUDIO_CHUNK_LEN];
}

/* The buffer that just finished is idle now: point it at the next chunk. */
static void Audio_Reload(DMA_HandleTypeDef *hdma, HAL_DMA_MemoryTypeDef idle_mem)
{
	HAL_DMAEx_ChangeMemory(hdma, Chunk_Addr(next_chunk), idle_mem);

	if (++next_chunk >= HELLO_AUDIO_CHUNKS)
	{
		next_chunk = 0;
	}
	if (next_chunk == 0)
	{
		/*For debugging using oscilloscope: toggles once per message*/
		HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_0);
	}
}

/* M0 finished, DMA is now reading M1 */
static void Audio_M0Cplt(DMA_HandleTypeDef *hdma)
{
	Audio_Reload(hdma, MEMORY0);
}

/* M1 finished, DMA is now reading M0 */
static void Audio_M1Cplt(DMA_HandleTypeDef *hdma)
{
	Audio_Reload(hdma, MEMORY1);
}

static void Audio_DmaError(DMA_HandleTypeDef *hdma)
{
	Error_Handler();
}

/* Start endless playback: circular double-buffer DMA from flash into SPI3->DR */
static void Audio_Start(void)
{
	DMA_HandleTypeDef *hdma = hi2s3.hdmatx;   // hdma_spi3_tx, linked in HAL_I2S_MspInit

	hdma->XferCpltCallback       = Audio_M0Cplt;
	hdma->XferM1CpltCallback     = Audio_M1Cplt;
	hdma->XferErrorCallback      = Audio_DmaError;
	hdma->XferHalfCpltCallback   = NULL;   // no half-transfer interrupts needed
	hdma->XferM1HalfCpltCallback = NULL;

	if (HAL_DMAEx_MultiBufferStart_IT(hdma,
			Chunk_Addr(0),                       // M0
			(uint32_t)&hi2s3.Instance->DR,       // I2S data register
			Chunk_Addr(1),                       // M1
			HELLO_AUDIO_CHUNK_LEN) != HAL_OK)
	{
		Error_Handler();
	}

	/* Let I2S request data from the DMA, then start the I2S clocks */
	SET_BIT(hi2s3.Instance->CR2, SPI_CR2_TXDMAEN);
	__HAL_I2S_ENABLE(&hi2s3);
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
  MX_I2S3_Init();
  MX_I2C1_Init();
  /* USER CODE BEGIN 2 */
	CS43_Init(CS43L22_MODE_I2S);
	CS43_SetVolume(100);
	CS43_Enable_RightLeft(CS43_RIGHT_LEFT);
	CS43_Start();



	/* Endless playback from flash; the DMA callbacks swap in the next chunk */
	Audio_Start();


  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
	  //tempData[0]=0xFFFF;
	  //tempData[1]=0xBEEF;
	  //tempData[2]=0xDEAD;
	  //HAL_I2S_Transmit(&hi2s3, tempData, 3,10);
	  HAL_Delay(10);
//	  for (int i=0;i<65535;i++)
//	  {
//
//		  HAL_I2S_Transmit(&hi2s3, tempData, 2,10);
//		  HAL_Delay(1);
//	  }

	  //HAL_I2S_Transmit(&hi2s3, dataI2S, sample_N, 1000);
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
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 168;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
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
