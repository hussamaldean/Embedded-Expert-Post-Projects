/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    spi.c
  * @brief   This file provides code for the configuration
  *          of the SPI instances.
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

#include "gpio.h"

/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "spi.h"

/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/* SPI1 init function */
void MX_SPI1_Init(void)
{

  /* USER CODE BEGIN SPI1_Init 0 */

  /* USER CODE END SPI1_Init 0 */

  LL_SPI_InitTypeDef SPI_InitStruct = {0};

  LL_GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* Peripheral clock enable */
  LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_SPI1);

  LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOA);
  /**SPI1 GPIO Configuration
  PA5   ------> SPI1_SCK
  PA6   ------> SPI1_MISO
  PA7   ------> SPI1_MOSI
  */
  GPIO_InitStruct.Pin = LL_GPIO_PIN_5|LL_GPIO_PIN_6|LL_GPIO_PIN_7;
  GPIO_InitStruct.Mode = LL_GPIO_MODE_ALTERNATE;
  GPIO_InitStruct.Speed = LL_GPIO_SPEED_FREQ_VERY_HIGH;
  GPIO_InitStruct.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
  GPIO_InitStruct.Pull = LL_GPIO_PULL_NO;
  GPIO_InitStruct.Alternate = LL_GPIO_AF_5;
  LL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* SPI1 DMA Init */

  /* SPI1_TX Init */
  LL_DMA_SetChannelSelection(DMA2, LL_DMA_STREAM_3, LL_DMA_CHANNEL_3);

  LL_DMA_SetDataTransferDirection(DMA2, LL_DMA_STREAM_3, LL_DMA_DIRECTION_MEMORY_TO_PERIPH);

  LL_DMA_SetStreamPriorityLevel(DMA2, LL_DMA_STREAM_3, LL_DMA_PRIORITY_LOW);

  LL_DMA_SetMode(DMA2, LL_DMA_STREAM_3, LL_DMA_MODE_NORMAL);

  LL_DMA_SetPeriphIncMode(DMA2, LL_DMA_STREAM_3, LL_DMA_PERIPH_NOINCREMENT);

  LL_DMA_SetMemoryIncMode(DMA2, LL_DMA_STREAM_3, LL_DMA_MEMORY_INCREMENT);

  LL_DMA_SetPeriphSize(DMA2, LL_DMA_STREAM_3, LL_DMA_PDATAALIGN_BYTE);

  LL_DMA_SetMemorySize(DMA2, LL_DMA_STREAM_3, LL_DMA_MDATAALIGN_BYTE);

  LL_DMA_DisableFifoMode(DMA2, LL_DMA_STREAM_3);

  /* SPI1 interrupt Init */
  NVIC_SetPriority(SPI1_IRQn, NVIC_EncodePriority(NVIC_GetPriorityGrouping(),0, 0));
  NVIC_EnableIRQ(SPI1_IRQn);

  /* USER CODE BEGIN SPI1_Init 1 */

  /* USER CODE END SPI1_Init 1 */
  SPI_InitStruct.TransferDirection = LL_SPI_FULL_DUPLEX;
  SPI_InitStruct.Mode = LL_SPI_MODE_MASTER;
  SPI_InitStruct.DataWidth = LL_SPI_DATAWIDTH_8BIT;
  SPI_InitStruct.ClockPolarity = LL_SPI_POLARITY_LOW;
  SPI_InitStruct.ClockPhase = LL_SPI_PHASE_1EDGE;
  SPI_InitStruct.NSS = LL_SPI_NSS_SOFT;
  SPI_InitStruct.BaudRate = LL_SPI_BAUDRATEPRESCALER_DIV2;
  SPI_InitStruct.BitOrder = LL_SPI_MSB_FIRST;
  SPI_InitStruct.CRCCalculation = LL_SPI_CRCCALCULATION_DISABLE;
  SPI_InitStruct.CRCPoly = 10;
  LL_SPI_Init(SPI1, &SPI_InitStruct);
  LL_SPI_SetStandard(SPI1, LL_SPI_PROTOCOL_MOTOROLA);
  /* USER CODE BEGIN SPI1_Init 2 */
  SPI_InitStruct.ClockPolarity = LL_SPI_POLARITY_HIGH;
  SPI_InitStruct.ClockPhase = LL_SPI_PHASE_2EDGE;
  LL_SPI_Init(SPI1, &SPI_InitStruct);
  /* USER CODE END SPI1_Init 2 */

}

/* USER CODE BEGIN 1 */
void SPI_TransmitBytes(SPI_TypeDef *SPIx, const uint8_t *pData, uint16_t Size)
{

	LL_SPI_Enable(SPIx);

	for (uint16_t i = 0U; i < Size; i++)
	{
	/* Wait until TX buffer is empty */
		while (!LL_SPI_IsActiveFlag_TXE(SPIx))
		{
			;
		}

		LL_SPI_TransmitData8(SPIx, pData[i]);
	}

	/* Wait until the last byte is fully shifted out of the shift register */
	while (LL_SPI_IsActiveFlag_BSY(SPIx)) {}

}

void SPI_ReceiveBytes(SPI_TypeDef *SPIx,  uint8_t *pData, uint16_t Size)
{

	uint8_t SPI_DUMMY_BYTE=0xFF;

	LL_SPI_Enable(SPIx);

	/* Full-duplex leftover cleanup: every byte transmitted by a previous
	       call was also received but never read, so RXNE (and possibly OVR)
	       may still be set. Reading DR discards it; the extra SR read completes
	       the OVR clear sequence required by RM0090. */
	(void)LL_SPI_ReceiveData8(SPIx);
	(void)SPIx->SR;

	for (uint16_t i = 0U; i < Size; i++)
	    {

	        LL_SPI_TransmitData8(SPIx, SPI_DUMMY_BYTE);

	        /* Wait for the byte coming back from the slave */
	        while (!LL_SPI_IsActiveFlag_RXNE(SPIx));


	        pData[i] = LL_SPI_ReceiveData8(SPIx);
	    }

	    /* Let the last byte finish before releasing CS */
	    while (LL_SPI_IsActiveFlag_BSY(SPIx)) {}

}


__weak void spi_tx_completed(void) { }


void SPI_TransmitBytes_DMA(SPI_TypeDef *SPIx, const uint8_t *pData, uint16_t Size)
{
    if (Size == 0U)
    {
        spi_tx_completed();
        return;
    }

    /* Stop and wait for the stream to actually go idle (EN bit clear). */
    LL_DMA_DisableStream(DMA2, LL_DMA_STREAM_3);
    while (LL_DMA_IsEnabledStream(DMA2, LL_DMA_STREAM_3)) { }

    /* Clear all Stream 3 flags (F4 LL names are per-stream). */
    LL_DMA_ClearFlag_TC3 (DMA2);
    LL_DMA_ClearFlag_HT3 (DMA2);
    LL_DMA_ClearFlag_TE3 (DMA2);
    LL_DMA_ClearFlag_DME3(DMA2);
    LL_DMA_ClearFlag_FE3 (DMA2);

    /* Program source / destination / length (all generic, take Stream arg). */
    LL_DMA_SetMemoryAddress(DMA2, LL_DMA_STREAM_3, (uint32_t)pData);
    LL_DMA_SetPeriphAddress(DMA2, LL_DMA_STREAM_3, (uint32_t)&SPIx->DR);
    LL_DMA_SetDataLength   (DMA2, LL_DMA_STREAM_3, Size);

    /* DMA TC will arm SPI TXEIE inside the DMA ISR. */
    LL_DMA_EnableIT_TC(DMA2, LL_DMA_STREAM_3);
    LL_DMA_EnableIT_TE(DMA2, LL_DMA_STREAM_3);

    /* Guard against a stale TXEIE firing before DMA starts. */
    LL_SPI_DisableIT_TXE(SPIx);

    /* Arm SPI + DMA. */
    LL_SPI_EnableDMAReq_TX(SPIx);
    LL_SPI_Enable(SPIx);
    LL_DMA_EnableStream(DMA2, LL_DMA_STREAM_3);
}

void DMA2_Stream3_IRQHandler(void)
{
    if (LL_DMA_IsActiveFlag_TC3(DMA2))
    {
        LL_DMA_ClearFlag_TC3(DMA2);
        LL_DMA_DisableIT_TC(DMA2, LL_DMA_STREAM_3);

        /* Last byte is in SPI DR but still shifting out.
           Arm TXEIE so we get one more TXE when the shift reg empties. */
        LL_SPI_EnableIT_TXE(SPI1);
    }

    if (LL_DMA_IsActiveFlag_TE3(DMA2))
    {
        LL_DMA_ClearFlag_TE3(DMA2);
        LL_DMA_DisableIT_TE(DMA2, LL_DMA_STREAM_3);
        /* optional: error handling */
    }
}

void SPI1_IRQHandler(void)
{
    if (LL_SPI_IsActiveFlag_TXE(SPI1))
    {
        LL_SPI_DisableIT_TXE(SPI1);
        LL_SPI_DisableDMAReq_TX(SPI1);
        spi_tx_completed();
    }
}

/* USER CODE END 1 */

