#ifndef __IMU_H
#define __IMU_H
#include "main.h"

uint8_t IMU_Init(void);                 /* 0 = OK, 1 = IMU not detected */
uint8_t IMU_IsPresent(void);
void    IMU_ReadAccel(int16_t *ax, int16_t *ay, int16_t *az);
void    IMU_EnableMotionInterrupt(uint8_t threshold, uint8_t duration);

#endif
