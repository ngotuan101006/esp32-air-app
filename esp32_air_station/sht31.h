#ifndef SHT31_H
#define SHT31_H

#include <stdint.h>
#include <stdbool.h>
#include "i2c_hal.h"

#define SHT31_I2C_ADDR_PRIMARY    0x44U  /* ADDR nối GND (mặc định) */
#define SHT31_I2C_ADDR_SECONDARY  0x45U  /* ADDR nối VCC */
#define SHT31_MEAS_DELAY_MS       16U    /* đo độ lặp lại cao tối đa 15 ms */

typedef struct {
    uint8_t      i2c_addr;
    i2c_read_fn  read_reg;
    i2c_write_fn write_reg;
} Sht31Dev;

typedef struct {
    int32_t  temp_x100;  /* nhiệt độ * 100, ví dụ 2534 = 25.34 °C */
    uint32_t hum_x100;   /* độ ẩm * 100, ví dụ 5000 = 50.00 %RH */
} Sht31Data;

/* Gửi soft reset để kiểm tra cảm biến có phản hồi ACK. */
bool sht31_init(Sht31Dev *dev, uint8_t addr, i2c_read_fn r_fn, i2c_write_fn w_fn);

/* Đo một lần, kiểm tra CRC-8 cả hai kênh. Lớp HAL phải chờ SHT31_MEAS_DELAY_MS
   giữa lệnh đo và lần đọc 6 byte. Trả false nếu lỗi bus hoặc sai CRC. */
bool sht31_read_all(Sht31Dev *dev, Sht31Data *out);

#endif
