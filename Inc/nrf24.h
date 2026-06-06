#ifndef __NRF24_H
#define __NRF24_H
#include "main.h"
void    NRF24_Init(void);
uint8_t NRF24_SendPacket(uint8_t *data, uint8_t len);
#endif
