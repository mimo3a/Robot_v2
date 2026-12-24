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
#include "stm32f4xx_hal.h"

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

void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim);

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define CS_I2C_SPI_Pin GPIO_PIN_3
#define CS_I2C_SPI_GPIO_Port GPIOE
#define PC14_OSC32_IN_Pin GPIO_PIN_14
#define PC14_OSC32_IN_GPIO_Port GPIOC
#define PC15_OSC32_OUT_Pin GPIO_PIN_15
#define PC15_OSC32_OUT_GPIO_Port GPIOC
#define PH0_OSC_IN_Pin GPIO_PIN_0
#define PH0_OSC_IN_GPIO_Port GPIOH
#define PH1_OSC_OUT_Pin GPIO_PIN_1
#define PH1_OSC_OUT_GPIO_Port GPIOH
#define OTG_FS_PowerSwitchOn_Pin GPIO_PIN_0
#define OTG_FS_PowerSwitchOn_GPIO_Port GPIOC
#define B1_Pin GPIO_PIN_0
#define B1_GPIO_Port GPIOA
#define TIM3_CH3_R_MOTOR_Pin GPIO_PIN_0
#define TIM3_CH3_R_MOTOR_GPIO_Port GPIOB
#define TIM3_CH4_R_MOTOR_Pin GPIO_PIN_1
#define TIM3_CH4_R_MOTOR_GPIO_Port GPIOB
#define BOOT1_Pin GPIO_PIN_2
#define BOOT1_GPIO_Port GPIOB
#define TIM1_CH1_L_MOTOR_Pin GPIO_PIN_9
#define TIM1_CH1_L_MOTOR_GPIO_Port GPIOE
#define TIM1_CH2_L_MOTOR_Pin GPIO_PIN_11
#define TIM1_CH2_L_MOTOR_GPIO_Port GPIOE
#define LD4_Pin GPIO_PIN_12
#define LD4_GPIO_Port GPIOD
#define LD3_Pin GPIO_PIN_13
#define LD3_GPIO_Port GPIOD
#define LD5_Pin GPIO_PIN_14
#define LD5_GPIO_Port GPIOD
#define LD6_Pin GPIO_PIN_15
#define LD6_GPIO_Port GPIOD
#define SWDIO_Pin GPIO_PIN_13
#define SWDIO_GPIO_Port GPIOA
#define SWCLK_Pin GPIO_PIN_14
#define SWCLK_GPIO_Port GPIOA
#define TIM2_CH1_L_ENCODER_Pin GPIO_PIN_15
#define TIM2_CH1_L_ENCODER_GPIO_Port GPIOA
#define R_EN_R_MOTOR_Pin GPIO_PIN_0
#define R_EN_R_MOTOR_GPIO_Port GPIOD
#define L_EN_R_MOTOR_Pin GPIO_PIN_1
#define L_EN_R_MOTOR_GPIO_Port GPIOD
#define R_EN_L_MOTOR_Pin GPIO_PIN_2
#define R_EN_L_MOTOR_GPIO_Port GPIOD
#define L_EN_L_MOTOR_Pin GPIO_PIN_3
#define L_EN_L_MOTOR_GPIO_Port GPIOD
#define OTG_FS_OverCurrent_Pin GPIO_PIN_5
#define OTG_FS_OverCurrent_GPIO_Port GPIOD
#define TIM2_CH2_L_ENCODER_Pin GPIO_PIN_3
#define TIM2_CH2_L_ENCODER_GPIO_Port GPIOB
#define TIM4_CH1_R_ENCODER_Pin GPIO_PIN_6
#define TIM4_CH1_R_ENCODER_GPIO_Port GPIOB
#define TIM4_CH2_R_ENCODER_Pin GPIO_PIN_7
#define TIM4_CH2_R_ENCODER_GPIO_Port GPIOB
#define MEMS_INT2_Pin GPIO_PIN_1
#define MEMS_INT2_GPIO_Port GPIOE

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
