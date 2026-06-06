/* gps.c — NEO-6M GPS NMEA parser
 * Parses $GPRMC sentences received byte-by-byte via UART1 interrupt
 */

#include "main.h"
#include "gps.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <stdio.h>

/* ── Internal buffer ────────────────────────────────────────── */
static char     rx_buf[GPS_BUF_SIZE];
static uint16_t rx_idx   = 0;
static uint8_t  rx_ready = 0;   /* 1 when a full sentence is in buf */

static GPS_Data_t gps_data = {0};

/* ── Init ───────────────────────────────────────────────────── */
void GPS_Init(void)
{
    memset(&gps_data, 0, sizeof(gps_data));
    memset(rx_buf, 0, sizeof(rx_buf));
    rx_idx   = 0;
    rx_ready = 0;
}

/* ── Called from UART RX interrupt for each incoming byte ───── */
void GPS_ProcessByte(uint8_t byte)
{
    if (byte == '$')
    {
        /* Start of new sentence — reset buffer */
        rx_idx = 0;
        memset(rx_buf, 0, GPS_BUF_SIZE);
    }

    if (rx_idx < GPS_BUF_SIZE - 1)
    {
        rx_buf[rx_idx++] = (char)byte;
    }

    if (byte == '\n')
    {
        rx_buf[rx_idx] = '\0';
        rx_ready = 1;
        GPS_ParseSentence(rx_buf);
        rx_idx = 0;
    }
}

/* ── NMEA field extractor ───────────────────────────────────── */
static void GetField(const char *sentence, uint8_t field_num, char *out, uint8_t max_len)
{
    uint8_t field = 0;
    uint8_t i = 0;
    uint8_t j = 0;
    out[0] = '\0';

    while (sentence[i] != '\0' && sentence[i] != '*')
    {
        if (sentence[i] == ',')
        {
            field++;
            i++;
            continue;
        }
        if (field == field_num && j < max_len - 1)
        {
            out[j++] = sentence[i];
        }
        i++;
    }
    out[j] = '\0';
}

/* ── Convert NMEA ddmm.mmmm to decimal degrees ──────────────── */
static float NMEAToDecimal(const char *nmea, const char *dir)
{
    if (nmea[0] == '\0') return 0.0f;

    float raw = atof(nmea);
    int   deg = (int)(raw / 100);
    float min = raw - (deg * 100.0f);
    float dec = deg + (min / 60.0f);

    if (dir[0] == 'S' || dir[0] == 'W')
        dec = -dec;

    return dec;
}

/* ── Parse a complete $GPRMC sentence ───────────────────────── */
void GPS_ParseSentence(const char *sentence)
{
    /* Only handle $GPRMC */
    if (strncmp(sentence, "$GPRMC", 6) != 0) return;

    char status[4];
    char lat_raw[16], lat_dir[4];
    char lon_raw[16], lon_dir[4];

    GetField(sentence, 2, status,  sizeof(status));   /* A=valid V=void */
    GetField(sentence, 3, lat_raw, sizeof(lat_raw));
    GetField(sentence, 4, lat_dir, sizeof(lat_dir));
    GetField(sentence, 5, lon_raw, sizeof(lon_raw));
    GetField(sentence, 6, lon_dir, sizeof(lon_dir));

    if (status[0] == 'A')
    {
        gps_data.valid     = 1;
        gps_data.latitude  = NMEAToDecimal(lat_raw, lat_dir);
        gps_data.longitude = NMEAToDecimal(lon_raw, lon_dir);

        /* Build display strings */
        snprintf(gps_data.lat_str, sizeof(gps_data.lat_str),
                 "%.4f%c", fabsf(gps_data.latitude),
                 (gps_data.latitude >= 0) ? 'N' : 'S');
        snprintf(gps_data.lon_str, sizeof(gps_data.lon_str),
                 "%.4f%c", fabsf(gps_data.longitude),
                 (gps_data.longitude >= 0) ? 'E' : 'W');
    }
    else
    {
        gps_data.valid = 0;
    }
}

/* ── Public accessors ───────────────────────────────────────── */
uint8_t GPS_HasFix(void)
{
    return gps_data.valid;
}

void GPS_GetData(GPS_Data_t *out)
{
    memcpy(out, &gps_data, sizeof(GPS_Data_t));
}

/* ── Haversine distance in metres ───────────────────────────── */
float GPS_DistanceMetres(float lat1, float lon1, float lat2, float lon2)
{
    #define DEG2RAD(x) ((x) * 3.14159265f / 180.0f)
    #define EARTH_R     6371000.0f

    float dlat = DEG2RAD(lat2 - lat1);
    float dlon = DEG2RAD(lon2 - lon1);
    float a = sinf(dlat / 2) * sinf(dlat / 2)
            + cosf(DEG2RAD(lat1)) * cosf(DEG2RAD(lat2))
            * sinf(dlon / 2) * sinf(dlon / 2);
    float c = 2.0f * atan2f(sqrtf(a), sqrtf(1.0f - a));
    return EARTH_R * c;
}
