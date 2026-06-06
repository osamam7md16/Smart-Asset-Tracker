#ifndef __GSM_H
#define __GSM_H
#include "main.h"
void GSM_Init(void);
void GSM_SendSMS(const char *number, const char *message);
void GSM_SendLocationSMS(const char *number, GPS_Data_t *gps, const char *event);
#endif
