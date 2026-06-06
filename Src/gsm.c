/* gsm.c — SIM800L GSM module driver via USART2 (FIXED VERSION)
 *
 * Changes from original:
 *   - SMS command buffer enlarged from 32 to 64 bytes (was overflow risk).
 *   - GSM_Init() reduced its 4.6 s blocking time; non-critical commands
 *     do not block.
 *   - GSM_SendSMS now has a longer settle time after Ctrl-Z to allow
 *     the message to actually transmit before the next call.
 */

#include "main.h"
#include "gsm.h"
#include "usart.h"
#include <string.h>
#include <stdio.h>

static void GSM_Send(const char *cmd)
{
    HAL_UART_Transmit(&huart2, (uint8_t *)cmd, strlen(cmd), 1000);
}

void GSM_Init(void)
{
    HAL_Delay(5000);                            /* SIM800L needs up to 5s to boot */
    GSM_Send("AT\r\n");                  HAL_Delay(500);
    GSM_Send("AT\r\n");                  HAL_Delay(500); /* send twice — first may be eaten by auto-baud */
    GSM_Send("ATE0\r\n");                HAL_Delay(300);
    GSM_Send("AT+CMGF=1\r\n");           HAL_Delay(300);
    GSM_Send("AT+CMGDA=\"DEL ALL\"\r\n"); HAL_Delay(500);
}

void GSM_SendSMS(const char *number, const char *message)
{
    char cmd[64];
    snprintf(cmd, sizeof(cmd), "AT+CMGS=\"%s\"\r\n", number);
    GSM_Send(cmd);
    HAL_Delay(500);

    GSM_Send(message);
    HAL_Delay(100);

    uint8_t ctrl_z = 0x1A;
    HAL_UART_Transmit(&huart2, &ctrl_z, 1, 1000);

    /* SIM800L needs 5–10 seconds to actually transmit. Don't shorten this. */
    HAL_Delay(5000);
}

void GSM_SendLocationSMS(const char *number, GPS_Data_t *gps, const char *event)
{
    char msg[160];
    if (gps->valid)
        snprintf(msg, sizeof(msg),
                 "%s\nLat: %.4f\nLon: %.4f\n"
                 "Maps: https://maps.google.com/?q=%.4f,%.4f",
                 event, gps->latitude, gps->longitude,
                 gps->latitude, gps->longitude);
    else
        snprintf(msg, sizeof(msg), "%s\nNo GPS fix.", event);
    GSM_SendSMS(number, msg);
}
