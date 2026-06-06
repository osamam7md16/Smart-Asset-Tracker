/* button.c — Button press detection (v2 — short-press fixed)
 *
 * Previously the short-press could be missed if the user released
 * before the next BTN_Poll() call. This version sets is_short_press
 * tentatively on every press, and CANCELS it if the press turns into
 * a long press or double press.
 */

#include "main.h"
#include "button.h"

#define BTN_SHORT_PRESS_MAX_MS  1500    /* press <1.5s = short press */
#define BTN_DEBOUNCE_MS         30      /* ignore presses faster than this */

static uint32_t press_start_ms  = 0;
static uint32_t last_release_ms = 0;
static uint8_t  press_count     = 0;
static uint8_t  was_down        = 0;

static uint8_t  short_pending   = 0;
static uint8_t  is_short_press  = 0;
static uint8_t  is_long_press   = 0;
static uint8_t  is_double_press = 0;

void BTN_Init(void)
{
    press_start_ms = 0; last_release_ms = 0;
    press_count = 0; was_down = 0;
    short_pending = 0;
    is_short_press = 0; is_long_press = 0; is_double_press = 0;
}

void BTN_OnPress(void)
{
    uint32_t now = HAL_GetTick();
    if ((now - press_start_ms) < BTN_DEBOUNCE_MS && press_start_ms != 0)
        return;

    press_start_ms = now;
    was_down = 1;
    short_pending = 1;

    if (last_release_ms != 0 &&
        (now - last_release_ms) < BTN_DOUBLE_PRESS_MS &&
        press_count >= 1)
    {
        is_double_press = 1;
        short_pending = 0;
        press_count = 0;
    }
    else
    {
        press_count = 1;
    }
}

void BTN_Poll(void)
{
    uint8_t now_down = (HAL_GPIO_ReadPin(Button_GPIO_Port, Button_Pin) == GPIO_PIN_SET);
    uint32_t now = HAL_GetTick();

    if (was_down && now_down)
    {
        if ((now - press_start_ms) >= BTN_LONG_PRESS_MS)
        {
            is_long_press = 1;
            short_pending = 0;
            was_down = 0;
            press_count = 0;
            press_start_ms = now;
        }
    }
    else if (was_down && !now_down)
    {
        last_release_ms = now;
        was_down = 0;
        uint32_t held = now - press_start_ms;
        if (short_pending && held < BTN_SHORT_PRESS_MAX_MS && held > BTN_DEBOUNCE_MS)
        {
            is_short_press = 1;
        }
        short_pending = 0;
    }
}

uint8_t BTN_IsShortPress(void)
{
    if (is_short_press) { is_short_press = 0; return 1; }
    return 0;
}

uint8_t BTN_IsLongPress(void)
{
    if (is_long_press) { is_long_press = 0; return 1; }
    return 0;
}

uint8_t BTN_IsDoublePress(void)
{
    if (is_double_press) { is_double_press = 0; return 1; }
    return 0;
}
