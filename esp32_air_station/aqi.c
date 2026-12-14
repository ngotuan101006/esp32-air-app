#include "aqi.h"

typedef struct {
    uint16_t c_low_x10;
    uint16_t c_high_x10;
    uint16_t i_low;
    uint16_t i_high;
} AqiBreakpoint;

// Ngưỡng US EPA 2024 (hiệu lực 06/05/2024), nồng độ x10
static const AqiBreakpoint AQI_TABLE[] = {
    {0U,    90U,   0U,   50U},   // Tốt (0.0 - 9.0)
    {91U,   354U,  51U,  100U},  // Trung bình (9.1 - 35.4)
    {355U,  554U,  101U, 150U},  // Kém (35.5 - 55.4)
    {555U,  1254U, 151U, 200U},  // Xấu (55.5 - 125.4)
    {1255U, 2254U, 201U, 300U},  // Rất xấu (125.5 - 225.4)
    {2255U, 3254U, 301U, 500U}   // Nguy hại (từ 225.5)
};

#define AQI_LEVELS (sizeof(AQI_TABLE) / sizeof(AQI_TABLE[0]))
#define AQI_MAX    500U

uint16_t calc_us_aqi_from_x10(uint16_t pm25_x10) {
    uint16_t aqi = AQI_MAX;

    for (uint32_t i = 0U; i < AQI_LEVELS; i++) {
        const AqiBreakpoint *bp = &AQI_TABLE[i];
        if (pm25_x10 <= bp->c_high_x10) {
            uint32_t span = (uint32_t)bp->c_high_x10 - (uint32_t)bp->c_low_x10;
            uint32_t num = (((uint32_t)bp->i_high - (uint32_t)bp->i_low)
                            * ((uint32_t)pm25_x10 - (uint32_t)bp->c_low_x10)) + (span / 2U);
            aqi = (uint16_t)((num / span) + (uint32_t)bp->i_low);
            break;
        }
    }
    return aqi;
}
