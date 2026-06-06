/* lcd.c — 16x2 LCD via PCF8574 I2C backpack (v3 — robust)
 *
 * This version uses the standard PCF8574 to HD44780 bit mapping that
 * works with the most common Chinese backpacks. It explicitly drives
 * the RW bit low (write mode).
 *
 * PCF8574 -> HD44780 mapping (standard):
 *   P0 -> RS
 *   P1 -> RW   (always 0 = write)
 *   P2 -> EN
 *   P3 -> Backlight
 *   P4 -> D4
 *   P5 -> D5
 *   P6 -> D6
 *   P7 -> D7
 */

#include "main.h"
#include "lcd.h"
#include "i2c.h"
#include <string.h>
#include <stdio.h>

#define LCD_TIMEOUT   100

/* PCF8574 bit assignments */
#define LCD_RS        0x01
#define LCD_RW        0x02   /* keep at 0 = write */
#define LCD_EN        0x04
#define LCD_BL        0x08   /* backlight */

static uint8_t lcd_present = 0;
static uint8_t lcd_backlight = LCD_BL;  /* always on */

static HAL_StatusTypeDef LCD_RawWrite(uint8_t data)
{
    return HAL_I2C_Master_Transmit(&hi2c1, LCD_ADDR, &data, 1, LCD_TIMEOUT);
}

/* Send a 4-bit nibble (in the high nibble of 'nibble') with mode bits */
static void LCD_WriteNibble(uint8_t nibble, uint8_t mode)
{
    uint8_t data = (nibble & 0xF0) | mode | lcd_backlight;
    LCD_RawWrite(data | LCD_EN);   /* EN high */
    HAL_Delay(1);
    LCD_RawWrite(data & ~LCD_EN);  /* EN low — latches data */
    HAL_Delay(1);
}

/* Send a full byte as two 4-bit nibbles, MSN first */
static void LCD_WriteByte(uint8_t byte, uint8_t mode)
{
    LCD_WriteNibble(byte & 0xF0, mode);
    LCD_WriteNibble((byte << 4) & 0xF0, mode);
}

static void LCD_Cmd(uint8_t cmd)  { LCD_WriteByte(cmd, 0x00);     HAL_Delay(2); }
static void LCD_Data(uint8_t d)   { LCD_WriteByte(d,   LCD_RS); }

uint8_t LCD_Init(void)
{
    HAL_Delay(50);

    /* Probe the bus for the LCD backpack */
    if (HAL_I2C_IsDeviceReady(&hi2c1, LCD_ADDR, 3, LCD_TIMEOUT) != HAL_OK)
    {
        lcd_present = 0;
        return 1;
    }
    lcd_present = 1;

    /* Initial state — backlight on, all other bits low */
    LCD_RawWrite(lcd_backlight);
    HAL_Delay(50);

    /* HD44780 4-bit init sequence per datasheet */
    LCD_WriteNibble(0x30, 0); HAL_Delay(5);
    LCD_WriteNibble(0x30, 0); HAL_Delay(1);
    LCD_WriteNibble(0x30, 0); HAL_Delay(1);
    LCD_WriteNibble(0x20, 0); HAL_Delay(1);   /* switch to 4-bit mode */

    LCD_Cmd(0x28);    /* 4-bit, 2 lines, 5x8 font */
    LCD_Cmd(0x0C);    /* display on, cursor off, blink off */
    LCD_Cmd(0x06);    /* entry mode: increment, no shift */
    LCD_Cmd(0x01);    /* clear display */
    HAL_Delay(3);
    return 0;
}

uint8_t LCD_IsPresent(void) { return lcd_present; }

void LCD_Clear(void)
{
    if (!lcd_present) return;
    LCD_Cmd(0x01); HAL_Delay(2);
}

void LCD_SetCursor(uint8_t row, uint8_t col)
{
    if (!lcd_present) return;
    LCD_Cmd((row == 0) ? (0x80 + col) : (0xC0 + col));
}

void LCD_Print(const char *str)
{
    if (!lcd_present) return;
    while (*str) LCD_Data((uint8_t)(*str++));
}

void LCD_ShowAcquiring(void)
{
    if (!lcd_present) return;
    LCD_Clear();
    LCD_SetCursor(0,0); LCD_Print("Acquiring GPS...");
    LCD_SetCursor(1,0); LCD_Print("Please wait...  ");
}

void LCD_ShowSecure(GPS_Data_t *gps, char *time_str)
{
    if (!lcd_present) return;
    char line1[17], line2[17];
    snprintf(line1, 17, gps->valid ? "%-16s" : "No GPS Fix      ", gps->lat_str);
    snprintf(line2, 17, "SECURE  %s", time_str);
    LCD_SetCursor(0,0); LCD_Print(line1);
    LCD_SetCursor(1,0); LCD_Print(line2);
}

void LCD_ShowAlert(GPS_Data_t *gps, char *time_str)
{
    if (!lcd_present) return;
    char line2[17];
    LCD_SetCursor(0,0); LCD_Print("!TAMPER DETECTED");
    if (gps->valid) snprintf(line2, 17, "%s %s", gps->lat_str, time_str);
    else            snprintf(line2, 17, "T:%s         ", time_str);
    LCD_SetCursor(1,0); LCD_Print(line2);
}
