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
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* ── System state machine ───────────────────────────────────── */
typedef enum {
    STATE_ACQUIRING = 0,
    STATE_SECURE,
    STATE_ALERT
} SystemState_t;

/* ── GPS data structure ─────────────────────────────────────── */
typedef struct {
    float    latitude;
    float    longitude;
    uint8_t  valid;
    char     lat_str[12];
    char     lon_str[12];
} GPS_Data_t;

/* ── NRF24 alert packet — 32 bytes exactly ──────────────────── */
typedef struct __attribute__((packed)) {
    uint8_t  event_type;
    uint32_t timestamp;
    float    latitude;
    float    longitude;
    int16_t  accel_x;
    int16_t  accel_y;
    int16_t  accel_z;
    uint8_t  padding[13];
} AlertPacket_t;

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
#define NRF24_CSN_Pin           GPIO_PIN_4
#define NRF24_CSN_GPIO_Port     GPIOA
#define NRF24_CE_Pin            GPIO_PIN_0
#define NRF24_CE_GPIO_Port      GPIOB
#define Button_Pin              GPIO_PIN_1
#define Button_GPIO_Port        GPIOB
#define Button_EXTI_IRQn        EXTI1_IRQn
#define IMU_INT_Pin             GPIO_PIN_8
#define IMU_INT_GPIO_Port       GPIOB
#define IMU_INT_EXTI_IRQn       EXTI9_5_IRQn
#define LED_Pin                 GPIO_PIN_9
#define LED_GPIO_Port           GPIOB

/* USER CODE BEGIN Private defines */

/* ── I2C device addresses ───────────────────────────────────── */
#define MPU6050_ADDR            (0x68 << 1)
#define LCD_ADDR                (0x27 << 1)

/* ── MPU-6050 registers ─────────────────────────────────────── */
#define MPU_PWR_MGMT_1          0x6B
#define MPU_ACCEL_XOUT_H        0x3B
#define MPU_INT_ENABLE          0x38
#define MPU_INT_STATUS          0x3A
#define MPU_MOT_THR             0x1F
#define MPU_MOT_DUR             0x20
#define MPU_ACCEL_CFG           0x1C
#define MPU_INT_PIN_CFG         0x37

/* ── Button timing ──────────────────────────────────────────── */
#define BTN_LONG_PRESS_MS       5000
#define BTN_DOUBLE_PRESS_MS     400

/* ── Safe zone ──────────────────────────────────────────────── */
#define SAFE_ZONE_RADIUS_M      50.0f

/* ── GPS buffer ─────────────────────────────────────────────── */
#define GPS_BUF_SIZE            256

/* ── SMS number — REPLACE WITH YOUR REAL NUMBER ────────────── */
#define SMS_NUMBER              "+201009627248"

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
