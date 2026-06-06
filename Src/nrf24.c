/* nrf24.c — NRF24L01+ driver via SPI1 */
#include "main.h"
#include "nrf24.h"
#include "spi.h"
#include <string.h>

#define CSN_LOW()   HAL_GPIO_WritePin(NRF24_CSN_GPIO_Port, NRF24_CSN_Pin, GPIO_PIN_RESET)
#define CSN_HIGH()  HAL_GPIO_WritePin(NRF24_CSN_GPIO_Port, NRF24_CSN_Pin, GPIO_PIN_SET)
#define CE_LOW()    HAL_GPIO_WritePin(NRF24_CE_GPIO_Port,  NRF24_CE_Pin,  GPIO_PIN_RESET)
#define CE_HIGH()   HAL_GPIO_WritePin(NRF24_CE_GPIO_Port,  NRF24_CE_Pin,  GPIO_PIN_SET)

#define NRF_CMD_W_REGISTER    0x20
#define NRF_CMD_W_TX_PAYLOAD  0xA0
#define NRF_CMD_FLUSH_TX      0xE1
#define NRF_REG_CONFIG        0x00
#define NRF_REG_EN_AA         0x01
#define NRF_REG_EN_RXADDR     0x02
#define NRF_REG_SETUP_AW      0x03
#define NRF_REG_SETUP_RETR    0x04
#define NRF_REG_RF_CH         0x05
#define NRF_REG_RF_SETUP      0x06
#define NRF_REG_TX_ADDR       0x10
#define NRF_REG_RX_ADDR_P0    0x0A
#define NRF_REG_RX_PW_P0      0x11

static const uint8_t NRF_TX_ADDR[5] = {0xE7, 0xE7, 0xE7, 0xE7, 0xE7};

static void NRF_WriteReg(uint8_t reg, uint8_t value)
{
    uint8_t buf[2] = {NRF_CMD_W_REGISTER | reg, value};
    CSN_LOW();
    HAL_SPI_Transmit(&hspi1, buf, 2, HAL_MAX_DELAY);
    CSN_HIGH();
}

static void NRF_WriteRegMulti(uint8_t reg, const uint8_t *data, uint8_t len)
{
    uint8_t cmd = NRF_CMD_W_REGISTER | reg;
    CSN_LOW();
    HAL_SPI_Transmit(&hspi1, &cmd, 1, HAL_MAX_DELAY);
    HAL_SPI_Transmit(&hspi1, (uint8_t *)data, len, HAL_MAX_DELAY);
    CSN_HIGH();
}

void NRF24_Init(void)
{
    CE_LOW(); CSN_HIGH(); HAL_Delay(5);
    NRF_WriteReg(NRF_REG_EN_AA,      0x00);
    NRF_WriteReg(NRF_REG_EN_RXADDR,  0x01);
    NRF_WriteReg(NRF_REG_SETUP_AW,   0x03);
    NRF_WriteReg(NRF_REG_SETUP_RETR, 0x00);
    NRF_WriteReg(NRF_REG_RF_CH,      76);
    NRF_WriteReg(NRF_REG_RF_SETUP,   0x26); // 250 kbps, 0 dBm (0x0E was 2 Mbps — wrong)
    NRF_WriteRegMulti(NRF_REG_TX_ADDR,    NRF_TX_ADDR, 5);
    NRF_WriteRegMulti(NRF_REG_RX_ADDR_P0, NRF_TX_ADDR, 5);
    NRF_WriteReg(NRF_REG_RX_PW_P0,   32);
    NRF_WriteReg(NRF_REG_CONFIG,      0x72);
    HAL_Delay(2);
}

uint8_t NRF24_SendPacket(uint8_t *data, uint8_t len)
{
    uint8_t payload[32]; memset(payload, 0, 32);
    if (len > 32) len = 32;
    memcpy(payload, data, len);

    // Flush TX FIFO first
    uint8_t cmd = NRF_CMD_FLUSH_TX;
    CSN_LOW(); HAL_SPI_Transmit(&hspi1, &cmd, 1, HAL_MAX_DELAY); CSN_HIGH();

    // Write payload
    cmd = NRF_CMD_W_TX_PAYLOAD;
    CSN_LOW();
    HAL_SPI_Transmit(&hspi1, &cmd, 1, HAL_MAX_DELAY);
    HAL_SPI_Transmit(&hspi1, payload, 32, HAL_MAX_DELAY);
    CSN_HIGH();

    // Pulse CE to transmit
    CE_HIGH(); HAL_Delay(1); CE_LOW();

    // Wait and read STATUS register
    HAL_Delay(10);
    uint8_t status_cmd = 0xFF; // NOP command reads STATUS
    uint8_t status = 0;
    CSN_LOW();
    HAL_SPI_TransmitReceive(&hspi1, &status_cmd, &status, 1, HAL_MAX_DELAY);
    CSN_HIGH();

    // Clear TX_DS and MAX_RT flags by writing 1 to them
    uint8_t clear[2] = {NRF_CMD_W_REGISTER | 0x07, 0x70};
    CSN_LOW();
    HAL_SPI_Transmit(&hspi1, clear, 2, HAL_MAX_DELAY);
    CSN_HIGH();

    HAL_Delay(5);
    return (status & 0x20) ? 1 : 0; // bit 5 = TX_DS (data sent)
}
