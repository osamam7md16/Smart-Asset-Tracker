#ifndef __BUTTON_H
#define __BUTTON_H
#include "main.h"

void    BTN_Init(void);
void    BTN_OnPress(void);          /* call from EXTI ISR on rising edge */
void    BTN_Poll(void);             /* call every main loop iteration */

uint8_t BTN_IsShortPress(void);     /* released within 1 s — new */
uint8_t BTN_IsLongPress(void);      /* held >= BTN_LONG_PRESS_MS */
uint8_t BTN_IsDoublePress(void);    /* two presses within BTN_DOUBLE_PRESS_MS */

#endif
