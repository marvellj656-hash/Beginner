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
#include "adc.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "dma.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define ADC_HIT_THRESHOLD     300U  /* Approximately 0.05 V at 3.3 V VDDA */
#define HIT_COOLDOWN_MS       200U
#define LED_BLINK_OFF_MS      100U
#define ADC_DMA_BUFFER_LEN    64U
#define UART_REPORT_MS        100U

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
uint16_t adc_dma_buffer[2][ADC_DMA_BUFFER_LEN];
static volatile uint8_t adc_dma_active_index = 0U;
static volatile uint8_t adc_dma_ready[2] = {0U, 0U};
volatile uint16_t adc_max = 0U;
volatile uint32_t adc_hit_count = 0U;
volatile uint32_t adc_dma_complete_count = 0U;
volatile uint32_t adc_dma_error_count = 0U;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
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

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */
  MX_DMA_Init();

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_ADC1_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */

  if (HAL_ADCEx_Calibration_Start(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  if (HAL_ADC_Start_DMA(&hadc1,
                        (uint32_t *)adc_dma_buffer[adc_dma_active_index],
                        ADC_DMA_BUFFER_LEN) != HAL_OK)
  {
    Error_Handler();
  }
  __HAL_DMA_DISABLE_IT(&hdma_adc1, DMA_IT_HT);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    static uint32_t last_hit_tick = (uint32_t)(0U - HIT_COOLDOWN_MS);
    static uint32_t last_uart_report_tick = 0U;

    for (uint8_t buffer_index = 0U; buffer_index < 2U; buffer_index++)
    {
      if (adc_dma_ready[buffer_index] != 0U)
      {
        uint16_t block_max = 0U;

        adc_dma_ready[buffer_index] = 0U;
        for (uint32_t i = 0U; i < ADC_DMA_BUFFER_LEN; i++)
        {
          if (adc_dma_buffer[buffer_index][i] > block_max)
          {
            block_max = adc_dma_buffer[buffer_index][i];
          }
        }

        if (block_max > adc_max)
        {
          adc_max = block_max;
        }

        if ((block_max >= ADC_HIT_THRESHOLD) &&
            ((uint32_t)(HAL_GetTick() - last_hit_tick) >= HIT_COOLDOWN_MS))
        {
          last_hit_tick = HAL_GetTick();
          adc_hit_count++;

          HAL_GPIO_WritePin(LED_CTRL_GPIO_Port, LED_CTRL_Pin, GPIO_PIN_SET);
          HAL_Delay(LED_BLINK_OFF_MS);
          HAL_GPIO_WritePin(LED_CTRL_GPIO_Port, LED_CTRL_Pin, GPIO_PIN_RESET);
        }
      }
    }

    if ((uint32_t)(HAL_GetTick() - last_uart_report_tick) >= UART_REPORT_MS)
    {
      char tx_message[] = "max=0000\r\n";
      uint16_t max_snapshot = adc_max;

      last_uart_report_tick = HAL_GetTick();
      adc_max = 0U;

      tx_message[4] = (char)('0' + ((max_snapshot / 1000U) % 10U));
      tx_message[5] = (char)('0' + ((max_snapshot / 100U) % 10U));
      tx_message[6] = (char)('0' + ((max_snapshot / 10U) % 10U));
      tx_message[7] = (char)('0' + (max_snapshot % 10U));

      (void)HAL_UART_Transmit(&huart1,
                              (uint8_t *)tx_message,
                              (uint16_t)(sizeof(tx_message) - 1U),
                              20U);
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
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSIDiv = RCC_HSI_DIV1;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV1;
  RCC_OscInitStruct.PLL.PLLN = 8;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV16;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
  if (hadc->Instance == ADC1)
  {
    uint8_t completed_index = adc_dma_active_index;

    if (HAL_ADC_Stop_DMA(hadc) != HAL_OK)
    {
      adc_dma_error_count++;
      return;
    }

    adc_dma_ready[completed_index] = 1U;
    adc_dma_complete_count++;
    adc_dma_active_index ^= 1U;

    if (HAL_ADC_Start_DMA(hadc,
                          (uint32_t *)adc_dma_buffer[adc_dma_active_index],
                          ADC_DMA_BUFFER_LEN) != HAL_OK)
    {
      adc_dma_error_count++;
      return;
    }
    __HAL_DMA_DISABLE_IT(&hdma_adc1, DMA_IT_HT);
  }
}

void HAL_ADC_ErrorCallback(ADC_HandleTypeDef *hadc)
{
  if (hadc->Instance == ADC1)
  {
    adc_dma_error_count++;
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
