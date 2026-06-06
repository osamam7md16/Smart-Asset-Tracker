#ifndef __GPS_H
#define __GPS_H
#include "main.h"
void    GPS_Init(void);
void    GPS_ProcessByte(uint8_t byte);
void    GPS_ParseSentence(const char *sentence);
uint8_t GPS_HasFix(void);
void    GPS_GetData(GPS_Data_t *out);
float   GPS_DistanceMetres(float lat1, float lon1, float lat2, float lon2);
#endif
