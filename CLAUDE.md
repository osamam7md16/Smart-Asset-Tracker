# CLAUDE.md — Smart Asset Tracker

This file gives you (Claude Code) the full context of this project. Read it before
making any changes. It documents the hardware, pin map, code structure, known bugs,
and current status so you can help debug effectively.

---

## What this project is

A portable embedded **asset tracker** that detects theft/tampering and alerts the owner.

**Core behavior:**
- Detects tampering via GPS geofence breach OR accelerometer motion
- Sends an SMS alert (with GPS coordinates + Google Maps link) via GSM
- Transmits an alert packet over 2.4 GHz radio (NRF24) to a laptop dashboard
- Has a panic button (SOS) and an LCD + LED for local status

This is a university final project for an Embedded Systems course (Arab Academy for
Science, Technology & Maritime Transport, Egypt). It is graded against a rubric
covering functionality, code quality, hardware, testing, and presentation.

---

## Hardware

### MCU
- **Blue Pill STM32F103C8T6**, 72 MHz, programmed in C with STM32 HAL
- Generated from STM32CubeIDE (so there are CubeMX-generated files with USER CODE blocks)
- JTAG disabled, SWD kept for debugging

### Peripherals (tracker side)
| Peripheral | Interface | Notes |
|---|---|---|
| NEO-6M GPS | UART1 @ 9600, RX only | Parses $GPRMC NMEA sentences |
| SIM800L GSM | UART2 @ 115200 | Sends SMS. Needs its own battery + antenna |
| NRF24L01+ (PA+LNA) | SPI1 | 2.4 GHz, 32-byte fixed payload |
| MPU-6050 IMU | I2C1 @ 0x68 | Motion interrupt for tamper |
| 16x2 LCD + PCF8574 | I2C1 @ 0x27 | Shared I2C bus with IMU |
| Push button | EXTI1 (PB1) | 10k pull-down |
| Status LED | PB9 | 330 ohm |

### Receiver side (separate)
- Arduino Uno + a second NRF24L01+ module
- Runs `nrf24_receiver.ino`, prints CSV over USB serial at 9600 baud
- Laptop runs `pc_dashboard.py` (pyserial + folium) → plots events on a map

---

## Pin map (from main.h — confirmed correct)

| STM32 Pin | Function | Connects to |
|---|---|---|
| PA2 | USART2 TX | SIM800L RXD |
| PA3 | USART2 RX | SIM800L TXD |
| PA4 | GPIO out | NRF24 CSN |
| PA5 | SPI1 SCK | NRF24 SCK |
| PA6 | SPI1 MISO | NRF24 MISO |
| PA7 | SPI1 MOSI | NRF24 MOSI |
| PA10 | USART1 RX | GPS TX |
| PB0 | GPIO out | NRF24 CE |
| PB1 | EXTI1 | Button (pull-down) |
| PB6 | I2C1 SCL | LCD + IMU (shared) |
| PB7 | I2C1 SDA | LCD + IMU (shared) |
| PB8 | EXTI9_5 | IMU INT |
| PB9 | GPIO out | LED |

I2C addresses are stored shifted: `MPU6050_ADDR = (0x68 << 1)`, `LCD_ADDR = (0x27 << 1)`.

---

## Power architecture (IMPORTANT for debugging)

Two **separate, isolated** power sources:

1. **SIM800L** runs off its OWN battery (3.7V nominal, needs ~2A burst during TX).
   Powered directly, with buffer caps (470uF + 100nF).

2. **Everything else** runs off a breadboard power supply module that provides
   3.3V and 5V rails (fed from a second battery through a boost converter).
   - 5V rail: Blue Pill, LCD, MPU-6050
   - 3.3V rail: GPS, NRF24, button reference

### CRITICAL GROUND RULE
The SIM800L battery ground and the breadboard-supply ground MUST be tied together
with a physical wire. If they are not, UART between the STM32 and SIM800L silently
fails (garbage / no response) even though everything looks correctly wired.
**This is the #1 cause of "SMS doesn't send" in this project.**

---

## Code structure

```
Src/
├── main.c               — state machine, EXTI/UART callbacks, sleep mode
├── button.c             — short/long/double press detection (poll-based)
├── gps.c                — NMEA parser ($GPRMC), Haversine distance
├── gsm.c                — SIM800L AT commands, SMS sending (BLOCKING)
├── imu.c                — MPU-6050 driver, motion interrupt
├── lcd.c                — PCF8574 I2C LCD driver
├── nrf24.c              — NRF24L01+ SPI driver
├── rtc.c / rtc_helper.c — time tracking
├── stm32f1xx_it.c       — interrupt handlers (EXTI, UART, SysTick)
└── (CubeMX generated)   — gpio.c, i2c.c, spi.c, usart.c, system_*.c

Inc/  — matching headers, plus main.h with pin defines and AlertPacket_t

Receiver/dashboard (project root):
├── nrf24_receiver.ino   — Arduino sketch: receives NRF24 packets, prints CSV + heartbeat
└── pc_dashboard.py      — Python: reads serial CSV, logs to event_log.csv, renders Folium map
                           (COM5 @ 9600; falls back to demo mode if port unavailable)
```

### State machine
```
STATE_ACQUIRING --(GPS fix)--> STATE_SECURE --(tamper)--> STATE_ALERT
                                     ^                          |
                                     +----(long press clears)---+
```

### AlertPacket_t (must stay exactly 32 bytes, packed)
```c
typedef struct __attribute__((packed)) {
    uint8_t  event_type;   // 1 = TAMPER, 2 = SOS
    uint32_t timestamp;    // RTC seconds
    float    latitude;
    float    longitude;
    int16_t  accel_x, accel_y, accel_z;
    uint8_t  padding[13];  // pads to 32 bytes (1+4+4+4+2+2+2+13 = 32)
} AlertPacket_t;
```
The Arduino receiver struct MUST match this byte-for-byte.
**NOTE:** padding was originally [9] (giving 28 bytes) — fixed to [13] in both
`Inc/main.h` and `nrf24_receiver.ino`. NRF24 fixed-payload mode requires TX and RX
sizes to match; the mismatch silently dropped every packet.

---

## LED status reference

**Boot sequence** (each group separated by 500ms):
- 1 blink = GPIO/clocks OK
- 2 blinks = I2C OK
- 3 blinks = LCD found
- 4 blinks = IMU found
- 5 blinks = NRF24 init done
- 6 blinks = GSM init done
- 7 blinks = entering main loop

If the boot sequence stops at N blinks, init step N+1 is hanging.

**Runtime:**
- 2 blinks = GPS fix acquired (→ STATE_SECURE)
- 3 slow blinks = safe zone saved (long press with GPS fix)
- 1 long blink = long press but no GPS fix
- 5 fast blinks = tamper handled
- 10 fast blinks = SOS sent (short/double press)
- Solid ON = in STATE_ALERT (long-press to clear)
- Fast toggle forever = Error_Handler() (critical init failure)

---

## Button events

| Press | Timing | Action | Works in |
|---|---|---|---|
| Short | release < 1.5s | SOS (NRF24 packet + SMS) | any state |
| Double | 2 presses < 400ms | SOS (same as short) | any state |
| Long | hold >= 5s | ALERT→clears to SECURE; SECURE→saves safe zone | SECURE/ALERT |

`BTN_Poll()` must be called every main-loop iteration for long-press to work
(it checks elapsed hold time while the button is still down).

---

## NRF24 radio settings (transmitter AND receiver must match exactly)
- Address: `0xE7 E7 E7 E7 E7`
- Channel: 76
- Data rate: 250 kbps
- Auto-ack: DISABLED
- CRC: **must match on both sides** — receiver uses 1-byte CRC (RF24_CRC_8)
- Payload: 32 bytes fixed

### Known NRF24 gotcha in this project
The original `nrf24.c` set `CONFIG = 0x7A` which is 2-byte CRC. The Arduino receiver
uses 1-byte CRC. These MUST match or every packet is silently rejected.
Fix: `CONFIG = 0x72` (1-byte CRC, PWR_UP, TX mode, PRIM_RX=0).
Also: `NRF24_SendPacket()` originally always returned 1 (no real TX confirmation).
Reading the STATUS register's TX_DS bit (bit 5) after sending confirms the packet
actually left the FIFO.

---

## Known bugs / fixes already applied

1. I2C calls originally used HAL_MAX_DELAY → could hang forever if a device
   didn't respond. Fixed with 100ms timeouts + HAL_I2C_IsDeviceReady() probing.
2. Error_Handler() was a silent infinite loop → now blinks LED fast forever.
3. Long-press detection only checked state in the EXTI ISR → added BTN_Poll().
4. Stop Mode broke peripherals (killed HSE/PLL/I2C) → replaced with WFI Sleep Mode
   (HAL_PWR_EnterSLEEPMode) which keeps peripheral clocks alive.
5. GSM SMS command buffer was 32 bytes → enlarged to 64.
6. Short-press wasn't implemented → added (<1.5s triggers SOS, easy to demo).
7. Added LED diagnostic boot sequence (1–7 blinks).
8. LCD_Init() and IMU_Init() return error codes → graceful degradation.
9. AlertPacket_t padding[9] → padding[13]: struct was 28 bytes but NRF24 fixed
   payload is 32 bytes. Mismatch caused receiver to silently drop every packet.
   Fixed in both `Inc/main.h` and `nrf24_receiver.ino`.
10. RTC shadow-register freeze: HAL_RTC_GetTime() without a following
    HAL_RTC_GetDate() locks shadow registers → LCD time froze after minutes.
    Fixed in `Src/rtc_helper.c` — both RTC_GetTimeString() and RTC_GetSeconds()
    now call HAL_RTC_GetDate() immediately after HAL_RTC_GetTime().
11. nrf24_receiver.ino had no heartbeat → impossible to tell if receiver was
    running when no packets arrived. Added "# alive N" print every 2 seconds.
12. nrf24_receiver.ino used openReadingPipe(0, ...) → pipe 0 is shared with the
    TX ACK address; startListening() can overwrite it in some RF24 library versions,
    silently breaking reception. Changed to openReadingPipe(1, ...).
13. nrf24.c RF_SETUP was 0x0E → this is the NRF24L01+ power-on reset default and
    means 2 Mbps, NOT 250 kbps. Arduino receiver was set to 250 kbps (RF24_250KBPS).
    Data rate mismatch caused every packet to be silently ignored by the receiver.
    Fixed: RF_SETUP = 0x26 (bit5=RF_DR_LOW=1 → 250 kbps, bits2:1=11 → 0 dBm).

---

## IMPORTANT: blocking behavior to be aware of

`GSM_SendSMS()` in gsm.c contains `HAL_Delay(5000)` — a 5-second BLOCKING delay
to let the SIM800L transmit. During this time the main loop is frozen, so:
- The LCD will NOT update for ~5–6 seconds after any SOS/tamper event
- This is EXPECTED, not a bug — the LCD should recover after the SMS attempt
- If the LCD freezes PERMANENTLY (never recovers), that's a real hang to investigate

---

## Current status

| Component | Status |
|---|---|
| STM32 firmware boot | Working — completes all 7 blink groups |
| LCD | Working (after contrast pot adjustment) |
| GPS | Working — gets fix |
| MPU-6050 IMU | Detected at boot; standalone read needs verification |
| Button (short/long/double) | Working |
| Power (breadboard supply) | Working |
| SIM800L SMS | Standalone via Arduino: WORKS. In-project: NOT yet confirmed |
|             | (antenna now attached; debugging ground/power) |
| NRF24 receiver (Arduino) | Confirmed working (begin=TRUE, isChipConnected=YES) |
| NRF24 transmitter (STM32) | NOT yet confirmed transmitting over the air |
| Python dashboard | Not yet tested end-to-end |

---

## Active debugging threads (what we're stuck on)

### 1. SMS not sending in-project (standalone worked)
- Antenna is now attached to SIM800L
- LED blinks 10x on short press → Handle_Button() runs fully, SMS code executes
- But no SMS arrives, and LCD appears frozen
- PRIME SUSPECT: shared ground between SIM800L battery and breadboard supply
- SECONDARY: SIM800L brownout during 2A TX burst (check if its LED resets on send)
- Verify: is the SIM800L LED slow-blinking (registered) before STM32 boots?

### 2. NRF24 transmitter (STM32 side) not confirmed
- Receiver (Arduino) now prints "# alive N" every 2s — confirms it's running
- Firmware fixes applied: CRC=0x72 (1-byte), TX_DS bit checked, payload=32 bytes
- Remaining hardware suspects if packets still don't arrive after reflashing both:
  - CSN/CE swap (PA4=CSN, PB0=CE — double-check with continuity tester)
  - 3.3V rail sagging under TX load (probe with multimeter during button press)
  - NRF24 module itself faulty (swap with a known-good module to rule out)

### 3. IMU standalone verification pending
- Detected during boot (blink group 4 fires) but raw accel read not yet verified
- Can test with an I2C scanner (expect device at 0x68)

---

## How to help me

- This is real hardware — changes must be testable on the bench, not just compile
- When suggesting fixes, respect the CubeMX USER CODE block convention (don't put
  user code outside the BEGIN/END markers or it gets wiped on regeneration)
- Prefer non-blocking solutions where possible, but note that GSM is intentionally
  blocking for now (acceptable for this project's scope)
- The AlertPacket_t struct layout is load-bearing — if you change it, the Arduino
  receiver struct must change identically
- When debugging "X doesn't work", suggest isolation tests (test the peripheral
  standalone) before assuming the firmware is wrong
- Keep the grading rubric in mind: testability and documentation matter for points
