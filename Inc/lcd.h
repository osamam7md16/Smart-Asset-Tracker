#ifndef __LCD_H
#define __LCD_H
#include "main.h"

uint8_t LCD_Init(void);             /* 0 = OK, 1 = LCD not detected */
uint8_t LCD_IsPresent(void);
void    LCD_Clear(void);
void    LCD_SetCursor(uint8_t row, uint8_t col);
void    LCD_Print(const char *str);
void    LCD_ShowAcquiring(void);
void    LCD_ShowSecure(GPS_Data_t *gps, char *time_str);
void    LCD_ShowAlert(GPS_Data_t *gps, char *time_str);

#endif
