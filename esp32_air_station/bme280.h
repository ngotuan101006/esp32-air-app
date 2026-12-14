#ifndef BME280_H
#define BME280_H

#include <stdint.h>
#include <stdbool.h>
#include "i2c_hal.h"

#define BME280_I2C_ADDR_PRIMARY   0x76U
#define BME280_I2C_ADDR_SECONDARY 0x77U
#define BME280_CHIP_ID            0x60U

// Hệ số hiệu chuẩn lưu trong bộ nhớ NVM của từng chip BME280
typedef struct {
    uint16_t dig_T1;
    int16_t  dig_T2;
    int16_t  dig_T3;
    uint16_t dig_P1;
    int16_t  dig_P2;
    int16_t  dig_P3;
    int16_t  dig_P4;
    int16_t  dig_P5;
    int16_t  dig_P6;
    int16_t  dig_P7;
    int16_t  dig_P8;
    int16_t  dig_P9;
    uint8_t  dig_H1;
    int16_t  dig_H2;
    uint8_t  dig_H3;
    int16_t  dig_H4;
    int16_t  dig_H5;
    int8_t   dig_H6;
} Bme280Calib;

typedef struct {
    uint8_t addr;
    i2c_read_fn read_reg;
    i2c_write_fn write_reg;
    Bme280Calib calib;
    bool is_bme280;      // true: BME280 (có độ ẩm), false: BMP280 (chỉ nhiệt độ và áp suất)
    int32_t t_fine; // Biến trung gian nhiệt độ dùng chung để bù áp suất & độ ẩm
} Bme280Dev;

typedef struct {
    int32_t temp_x100;   // Nhiệt độ * 100 (ví dụ: 2534 = 25.34 °C)
    uint32_t press_pa;   // Áp suất đơn vị Pa (ví dụ: 101325 Pa = 1013.25 hPa)
    uint32_t hum_x1024;  // Độ ẩm * 1024 (chia 1024 ra %RH, ví dụ: 51200 = 50.0% RH)
} Bme280Data;

bool bme280_init(Bme280Dev *dev, uint8_t addr, i2c_read_fn r_fn, i2c_write_fn w_fn);
bool bme280_read_all(Bme280Dev *dev, Bme280Data *out);

#endif