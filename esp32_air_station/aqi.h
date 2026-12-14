#ifndef AQI_H
#define AQI_H

#include <stdint.h>

// Đầu vào: nồng độ PM2.5 đã nhân 10 (ví dụ 35.4 ug/m3 -> truyền vào 354)
uint16_t calc_us_aqi_from_x10(uint16_t pm25_x10);

#endif