/* imu.c — MPU-6050 driver via I2C1 (FIXED VERSION)
 *
 * Changes:
 *   - 100 ms I2C timeout instead of HAL_MAX_DELAY (won't lock up).
 *   - IMU_Init() returns 0 on success, 1 if MPU-6050 didn't respond.
 *   - IMU_IsPresent() exposed.
 */

#include "main.h"
#include "imu.h"
#include "i2c.h"

#define IMU_TIMEOUT 100  /* milliseconds */

static uint8_t imu_present = 0;

static HAL_StatusTypeDef IMU_Write(uint8_t reg, uint8_t value)
{
    uint8_t buf[2] = {reg, value};
    return HAL_I2C_Master_Transmit(&hi2c1, MPU6050_ADDR, buf, 2, IMU_TIMEOUT);
}

uint8_t IMU_Init(void)
{
    HAL_Delay(100);

    /* Probe the bus */
    if (HAL_I2C_IsDeviceReady(&hi2c1, MPU6050_ADDR, 3, IMU_TIMEOUT) != HAL_OK)
    {
        imu_present = 0;
        return 1;
    }
    imu_present = 1;

    IMU_Write(MPU_PWR_MGMT_1,  0x00);  HAL_Delay(10);
    IMU_Write(MPU_ACCEL_CFG,   0x00);
    IMU_Write(MPU_INT_PIN_CFG, 0x20);
    return 0;
}

uint8_t IMU_IsPresent(void) { return imu_present; }

void IMU_EnableMotionInterrupt(uint8_t threshold, uint8_t duration)
{
    if (!imu_present) return;
    IMU_Write(MPU_MOT_THR,    threshold);
    IMU_Write(MPU_MOT_DUR,    duration);
    IMU_Write(MPU_INT_ENABLE, 0x40);
}

void IMU_ReadAccel(int16_t *ax, int16_t *ay, int16_t *az)
{
    if (!imu_present) { *ax = *ay = *az = 0; return; }

    uint8_t reg = MPU_ACCEL_XOUT_H;
    uint8_t data[6];
    if (HAL_I2C_Master_Transmit(&hi2c1, MPU6050_ADDR, &reg, 1, IMU_TIMEOUT) != HAL_OK)
    { *ax = *ay = *az = 0; return; }
    if (HAL_I2C_Master_Receive (&hi2c1, MPU6050_ADDR, data, 6, IMU_TIMEOUT) != HAL_OK)
    { *ax = *ay = *az = 0; return; }
    *ax = (int16_t)(data[0] << 8 | data[1]);
    *ay = (int16_t)(data[2] << 8 | data[3]);
    *az = (int16_t)(data[4] << 8 | data[5]);
}
