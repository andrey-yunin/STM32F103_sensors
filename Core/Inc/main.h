/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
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

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f1xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define Opt_sens_1_Pin GPIO_PIN_0
#define Opt_sens_1_GPIO_Port GPIOA
#define Opt_sens_2_Pin GPIO_PIN_1
#define Opt_sens_2_GPIO_Port GPIOA
#define Opt_sens_3_Pin GPIO_PIN_2
#define Opt_sens_3_GPIO_Port GPIOA
#define Opt_sens_4_Pin GPIO_PIN_3
#define Opt_sens_4_GPIO_Port GPIOA
#define Opt_sens_5_Pin GPIO_PIN_4
#define Opt_sens_5_GPIO_Port GPIOA
#define Opt_sens_5_EXTI_IRQn EXTI4_IRQn
#define Opt_sens_6_Pin GPIO_PIN_5
#define Opt_sens_6_GPIO_Port GPIOA
#define Opt_sens_6_EXTI_IRQn EXTI9_5_IRQn
#define Opt_sens_7_Pin GPIO_PIN_6
#define Opt_sens_7_GPIO_Port GPIOA
#define Opt_sens_8_Pin GPIO_PIN_7
#define Opt_sens_8_GPIO_Port GPIOA
#define Opt_sens_13_Pin GPIO_PIN_0
#define Opt_sens_13_GPIO_Port GPIOB
#define Opt_sens_14_Pin GPIO_PIN_1
#define Opt_sens_14_GPIO_Port GPIOB
#define Opt_sens_15_Pin GPIO_PIN_2
#define Opt_sens_15_GPIO_Port GPIOB
#define LED_work_Pin GPIO_PIN_13
#define LED_work_GPIO_Port GPIOB
#define LED_CAN_Pin GPIO_PIN_15
#define LED_CAN_GPIO_Port GPIOB
#define Opt_sens_9_Pin GPIO_PIN_8
#define Opt_sens_9_GPIO_Port GPIOA
#define Opt_sens_10_Pin GPIO_PIN_9
#define Opt_sens_10_GPIO_Port GPIOA
#define Opt_sens_11_Pin GPIO_PIN_10
#define Opt_sens_11_GPIO_Port GPIOA
#define Opt_sens_12_Pin GPIO_PIN_15
#define Opt_sens_12_GPIO_Port GPIOA
#define Opt_sens_16_Pin GPIO_PIN_3
#define Opt_sens_16_GPIO_Port GPIOB
#define Opt_sens_17_Pin GPIO_PIN_4
#define Opt_sens_17_GPIO_Port GPIOB
#define Opt_sens_18_Pin GPIO_PIN_5
#define Opt_sens_18_GPIO_Port GPIOB
#define Sens_water_Pin GPIO_PIN_6
#define Sens_water_GPIO_Port GPIOB
#define Sens_drain_Pin GPIO_PIN_7
#define Sens_drain_GPIO_Port GPIOB
#define STB_Pin GPIO_PIN_8
#define STB_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
