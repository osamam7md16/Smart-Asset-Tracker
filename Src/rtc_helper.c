
/* rtc_helper.c — RTC utility functions */
#include "main.h"
#include "rtc_helper.h"
#include "rtc.h"
#include <stdio.h>

void RTC_GetTimeString(char *buf)
{
    RTC_TimeTypeDef sTime = {0};
    RTC_DateTypeDef sDate = {0};
    HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
    HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN); // required to unlock shadow registers on STM32F1
    snprintf(buf, 12, "%02d:%02d:%02d",
             sTime.Hours, sTime.Minutes, sTime.Seconds);
}

uint32_t RTC_GetSeconds(void)
{
    RTC_TimeTypeDef sTime = {0};
    RTC_DateTypeDef sDate = {0};
    HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
    HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN); // required to unlock shadow registers on STM32F1
    return (uint32_t)(sTime.Hours * 3600U + sTime.Minutes * 60U + sTime.Seconds);
}
