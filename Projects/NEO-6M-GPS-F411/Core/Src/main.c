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
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "u8g2.h"
#include "neo6m_gps.h"
#include "stdio.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
u8g2_t myDisplay;

extern DMA_HandleTypeDef hdma_usart1_rx;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
uint8_t u8x8_gpio_and_delay(u8x8_t *u8x8, uint8_t msg, uint8_t arg_int, void *arg_ptr)
{
	  switch(msg)
	  {
	  case U8X8_MSG_DELAY_MILLI:
		  HAL_Delay(arg_int);
		  break;
	  }
	  return 1;
}
uint8_t u8x8_i2c(u8x8_t *u8x8, uint8_t msg, uint8_t arg_int, void *arg_ptr)
{
  static uint8_t buffer[32];		/* u8g2/u8x8 will never send more than 32 bytes between START_TRANSFER and END_TRANSFER */
  static uint8_t buf_idx;
  uint8_t *data;

  switch(msg)
  {
    case U8X8_MSG_BYTE_SEND:
      data = (uint8_t *)arg_ptr;
      while( arg_int > 0 )
      {
	buffer[buf_idx++] = *data;
	data++;
	arg_int--;
      }
      break;
    case U8X8_MSG_BYTE_START_TRANSFER:
      buf_idx = 0;
      break;
    case U8X8_MSG_BYTE_END_TRANSFER:
		#define OLED_Addr (0x3C<<1)
    	HAL_I2C_Master_Transmit(&hi2c1, OLED_Addr, buffer, buf_idx, 100);
      break;
    default:
      return 0;
  }
  return 1;
}

void Display_Update(u8g2_t *u8g2, const NEO6M_Data_t *gps, uint8_t page) {

    u8g2_ClearBuffer(u8g2);
    u8g2_SetFont(u8g2, u8g2_font_6x10_tf); // Small, clean font for data

    char buf[32]; // Buffer for string formatting

    if (!gps->is_valid_location) {
        // --- NO FIX SCREEN ---
        u8g2_SetFont(u8g2, u8g2_font_7x14B_tf); // Bold font for status
        u8g2_DrawStr(u8g2, 10, 25, "Acquiring");
        u8g2_DrawStr(u8g2, 15, 45, "Satellites...");

        u8g2_SetFont(u8g2, u8g2_font_6x10_tf);
        sprintf(buf, "Sats: %d", gps->satellites);
        u8g2_DrawStr(u8g2, 40, 60, buf);

    } else {
        // --- VALID FIX SCREENS ---

        // Draw Top Bar (Status)
        u8g2_DrawBox(u8g2, 0, 0, 128, 12); // Black box
        u8g2_SetDrawColor(u8g2, 0);        // White text inside black box
        sprintf(buf, "FIX  Sats: %d", gps->satellites);
        u8g2_DrawStr(u8g2, 2, 10, buf);
        u8g2_SetDrawColor(u8g2, 1);        // Back to normal (White)

        // Draw Separator Line
        u8g2_DrawHLine(u8g2, 0, 14, 128);

        if (page == 0) {
            // --- PAGE 0: LOCATION ---
            sprintf(buf, "Lat: %.6f", gps->latitude);
            //sprintf(buf, "Lat: ****");
            u8g2_DrawStr(u8g2, 0, 26, buf);

            sprintf(buf, "Lon: %.6f", gps->longitude);
            //sprintf(buf, "Lon: ****");
            u8g2_DrawStr(u8g2, 0, 38, buf);

            sprintf(buf, "Alt: %.1f m", gps->altitude);
            u8g2_DrawStr(u8g2, 0, 50, buf);

            // Dynamic Arrow based on Latitude direction
            if (gps->latitude > 0) u8g2_DrawStr(u8g2, 110, 26, "N");
            else u8g2_DrawStr(u8g2, 110, 26, "S");

            if (gps->longitude > 0) u8g2_DrawStr(u8g2, 110, 38, "E");
            else u8g2_DrawStr(u8g2, 110, 38, "W");

        }
        else if (page == 1) {
            // --- PAGE 1: MOVEMENT ---
            sprintf(buf, "Speed: %.1f km/h", gps->speed_kmh);
            u8g2_DrawStr(u8g2, 0, 26, buf);

            sprintf(buf, "Course: %.1f deg", gps->course_deg);
            u8g2_DrawStr(u8g2, 0, 38, buf);

            sprintf(buf, "HDOP: %.2f", gps->hdop);
            u8g2_DrawStr(u8g2, 0, 50, buf);

        }
        else if (page == 2) {
            // --- PAGE 2: TIME & DATE ---
            if (gps->is_valid_time) {
                // Draw large time
                u8g2_SetFont(u8g2, u8g2_font_9x15B_tf);
                sprintf(buf, "%02d:%02d:%02d", gps->hours, gps->minutes, gps->seconds);
                u8g2_DrawStr(u8g2, 16, 32, buf);

                // Draw Date
                u8g2_SetFont(u8g2, u8g2_font_6x10_tf);
                sprintf(buf, "Date: %02d/%02d/%4d", gps->day, gps->month, gps->year);
                u8g2_DrawStr(u8g2, 18, 50, buf);

                u8g2_DrawStr(u8g2, 40, 60, "UTC Time");
            } else {
                u8g2_DrawStr(u8g2, 20, 35, "Waiting for");
                u8g2_DrawStr(u8g2, 15, 50, "time data...");
            }
        }
    }

    u8g2_SendBuffer(u8g2);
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
  MX_I2C1_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  u8g2_Setup_ssd1306_i2c_128x64_noname_f(&myDisplay, U8G2_R0, u8x8_i2c, u8x8_gpio_and_delay);
    u8g2_InitDisplay(&myDisplay); // send init sequence to the display, display is in sleep mode after this,
    u8g2_SetPowerSave(&myDisplay, 0); // wake up display
    u8g2_ClearDisplay(&myDisplay);


    GPS_Init(&huart1);

    uint32_t last_display_update = 0;
        uint8_t current_page = 0;



  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */

	  GPS_Process();
	        const NEO6M_Data_t *gps = GPS_GetData();

	        // 2. Update Display every 250ms (prevents flickering)
	        if (HAL_GetTick() - last_display_update > 250) {
	            last_display_update = HAL_GetTick();

	            // Draw the screen
	            Display_Update(&myDisplay, gps, current_page);


	        }

	        // 3. Change page every 3 seconds
	        static uint32_t last_page_switch = 0;
	        if (HAL_GetTick() - last_page_switch > 3000) {
	            last_page_switch = HAL_GetTick();
	            current_page++;
	            if (current_page > 2) current_page = 0; // Loop back to Page 0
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
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 100;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3) != HAL_OK)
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
