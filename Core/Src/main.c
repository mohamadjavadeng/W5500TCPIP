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
#include "wizchip_port.h"
#include "lfs.h"
#include "W25Qxx.h"
#include <string.h>
#include "wizchip_conf.h"
#include "ftpd.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* 0: format only an empty chip. Data that can not be mounted is never erased.
 * 1: format every time the mount fails. ALL FILES ARE LOST. Use it once, then set it back to 0. */
#define FORMAT_IF_MOUNT_FAILS 0
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
SPI_HandleTypeDef hspi1;
SPI_HandleTypeDef hspi2;

UART_HandleTypeDef huart3;
DMA_HandleTypeDef hdma_usart3_rx;

/* USER CODE BEGIN PV */
lfs_t lfs;
lfs_file_t file1;
lfs_file_t file2;

lfs_dir_t dir;
struct lfs_info info;

int flag = 0;
uint32_t lenBuf = 0;
uint8_t resBuffer[256];

uint8_t rx_data[5];
const uint8_t expected_cmd[5] = {0xAA, 0x55, 0x03, 0x55, 0xAA};
volatile uint8_t cmd_received = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_SPI1_Init(void);
static void MX_USART3_UART_Init(void);
static void MX_SPI2_Init(void);
/* USER CODE BEGIN PFP */
uint8_t buffer[_MAX_SS];   // used by the FTP server


void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART3)
    {
        if (memcmp(rx_data, expected_cmd, 5) == 0)
        {
            cmd_received = 1;
        }

        HAL_UART_Receive_DMA(&huart3, rx_data, 5);
    }
}
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/*----------------------
|     LFS Config Codes  |
-----------------------*/
int lfs_read(const struct lfs_config *c,
              lfs_block_t block,
              lfs_off_t off,
              void *buffer,
              lfs_size_t size)
{
    uint32_t addr = block * c->block_size + off;
    uint32_t page = addr / 256;
	uint32_t offset = addr % 256;
    W25Q_Read(page, offset, size, buffer);
    return 0;
}

int lfs_prog(const struct lfs_config *c,
              lfs_block_t block,
              lfs_off_t off,
              const void *buffer,
              lfs_size_t size)
{
	uint32_t addr = block * c->block_size + off;
	    const uint8_t *data = buffer;

	    while(size)
	    {
	        uint32_t page = addr / 256;
	        uint32_t offset = addr % 256;

	        uint32_t chunk = 256 - offset;
	        if(chunk > size) chunk = size;

	        W25Q_Program(page, offset, chunk, (uint8_t*)data);

	        addr += chunk;
	        data += chunk;
	        size -= chunk;
	    }
    return 0;
}

int lfs_erase(const struct lfs_config *c,
               lfs_block_t block)
{
    uint32_t addr = block * c->block_size;
    uint16_t numsector = addr / 4096;
    W25Q_Erase_Sector(numsector);
    return 0;
}

int lfs_sync(const struct lfs_config *c)
{
    return 0;
}


struct lfs_config cfg =
  {
  .read  = lfs_read,
  .prog  = lfs_prog,
  .erase = lfs_erase,
  .sync  = lfs_sync,

  .read_size = 256,
  .prog_size = 256,
  .block_size = 4096,
  .block_count = 1024,
  .cache_size = 256,
  .lookahead_size = 16,
  .block_cycles = 500
  };

/* littleFS keeps its main data in blocks 0 and 1. If both are 0xFF, the chip is empty. */
static int flash_is_empty(void)
{
  uint8_t page[256];

  for (uint32_t p = 0; p < 2 * cfg.block_size / 256; p++)
  {
    W25Q_Read(p, 0, sizeof(page), page);
    for (uint32_t n = 0; n < sizeof(page); n++)
    {
      if (page[n] != 0xFF) return 0;
    }
  }
  return 1;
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
  MX_SPI1_Init();
  MX_USART3_UART_Init();
  MX_SPI2_Init();
  /* USER CODE BEGIN 2 */

  /*--------------------------------
  | Initializing W25Q and LittleFS |
  --------------------------------*/
  W25Q_Reset();
  W25Q_WaitBusy();   // the chip can still be erasing if the board was reset
  uint32_t ID = W25Q_ReadID();
  if(ID == 0 || ID == 0xFFFFFF){
    printf("Flash chip not found! Check the power and the SPI2 wires.\r\n");
    Error_Handler();
  }

  int err = lfs_mount(&lfs, &cfg);
  for(uint8_t i = 0; i < 3 && err < 0; i++){
    printf("lfs fail to mount! Error: %d\r\n", err);
    HAL_Delay(100);
    err = lfs_mount(&lfs, &cfg);
  }
  if(err < 0){
    if(FORMAT_IF_MOUNT_FAILS || flash_is_empty()){
      printf("Formatting the flash..\r\n");
      err = lfs_format(&lfs, &cfg);
      if(err == 0) err = lfs_mount(&lfs, &cfg);
    }
    else{
      printf("The data was kept. To erase it, see FORMAT_IF_MOUNT_FAILS in main.c\r\n");
    }
  }
  if(err < 0){
    printf("The flash can not be used! Error: %d\r\n", err);
    Error_Handler();
  }
  printf("lfs mount successful!\r\n");

  lfs_file_open(&lfs, &file1, "test1.txt", LFS_O_WRONLY | LFS_O_CREAT);
  char msg[] = "this is a test for LittleFS and it is working.\n";

  lfs_file_write(&lfs, &file1, msg, sizeof(msg));
  lfs_file_close(&lfs, &file1);

  /*----------------------
  |   End of Flash config |
  ------------------------*/


  printf("\r\n--- W5500 ping test ---\r\n");

  /* Keep trying, so the cable can be connected at any time */
  while (W5500_Init() != 0)
  {
    printf("W5500 setup FAILED, trying again..\r\n");
    HAL_Delay(1000);
  }

  /* From here the W5500 answers ping by itself, no code needed in the loop */

  /* Print the files that are in the flash */
  lfs_dir_t dir;
  struct lfs_info info;

  lfs_dir_open(&lfs, &dir, "/");

  while (lfs_dir_read(&lfs, &dir, &info) > 0)
  {
    char buf_info[264];
    sprintf(buf_info,"File: %s\n", info.name);
    HAL_UART_Transmit(&huart3, (uint8_t *)buf_info, strlen(buf_info), 100);
  }

  lfs_dir_close(&lfs, &dir);

  /*----------------------
  |   Start FTP server    |
  ------------------------*/
  wiz_NetInfo net;
  ctlnetwork(CN_GET_NETINFO, &net);
  ftpd_init(net.ip);
  printf("FTP server started\r\n");


  /*----------------------
  |   Start USART RX DMA  |
  -----------------------*/
  HAL_UART_Receive_DMA(&huart3, rx_data, 5);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    ftpd_run(buffer);
    if(cmd_received){
      lfs_dir_t dir;
      struct lfs_info info;

      lfs_dir_open(&lfs, &dir, "/");

      while (lfs_dir_read(&lfs, &dir, &info) > 0)
      {
        char buf_info[264];
        sprintf(buf_info,"File: %s\n", info.name);
        HAL_UART_Transmit(&huart3, (uint8_t *)buf_info, strlen(buf_info), 100);
      }

      lfs_dir_close(&lfs, &dir);
      cmd_received = 0;
      }
  /* USER CODE END 3 */
}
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
  RCC_OscInitStruct.PLL.PLLM = 25;
  RCC_OscInitStruct.PLL.PLLN = 336;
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

/**
  * @brief SPI1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI1_Init(void)
{

  /* USER CODE BEGIN SPI1_Init 0 */

  /* USER CODE END SPI1_Init 0 */

  /* USER CODE BEGIN SPI1_Init 1 */

  /* USER CODE END SPI1_Init 1 */
  /* SPI1 parameter configuration*/
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_4;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI1_Init 2 */

  /* USER CODE END SPI1_Init 2 */

}

/**
  * @brief SPI2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI2_Init(void)
{

  /* USER CODE BEGIN SPI2_Init 0 */

  /* USER CODE END SPI2_Init 0 */

  /* USER CODE BEGIN SPI2_Init 1 */

  /* USER CODE END SPI2_Init 1 */
  /* SPI2 parameter configuration*/
  hspi2.Instance = SPI2;
  hspi2.Init.Mode = SPI_MODE_MASTER;
  hspi2.Init.Direction = SPI_DIRECTION_2LINES;
  hspi2.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi2.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi2.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi2.Init.NSS = SPI_NSS_SOFT;
  hspi2.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_2;
  hspi2.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi2.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi2.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi2.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI2_Init 2 */

  /* USER CODE END SPI2_Init 2 */

}

/**
  * @brief USART3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART3_UART_Init(void)
{

  /* USER CODE BEGIN USART3_Init 0 */

  /* USER CODE END USART3_Init 0 */

  /* USER CODE BEGIN USART3_Init 1 */

  /* USER CODE END USART3_Init 1 */
  huart3.Instance = USART3;
  huart3.Init.BaudRate = 115200;
  huart3.Init.WordLength = UART_WORDLENGTH_8B;
  huart3.Init.StopBits = UART_STOPBITS_1;
  huart3.Init.Parity = UART_PARITY_NONE;
  huart3.Init.Mode = UART_MODE_TX_RX;
  huart3.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart3.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart3) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART3_Init 2 */

  /* USER CODE END USART3_Init 2 */

}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA1_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA1_Stream1_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream1_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream1_IRQn);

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
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, RST_Pin|CS_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_4, GPIO_PIN_SET);

  /*Configure GPIO pins : RST_Pin CS_Pin */
  GPIO_InitStruct.Pin = RST_Pin|CS_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pin : PC4 */
  GPIO_InitStruct.Pin = GPIO_PIN_4;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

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
  printf("Error: the board is stopped. Fix the problem, then reset it.\r\n");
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
