#ifndef I2C_HAL_H
#define I2C_HAL_H

#include <stdint.h>
#include <stdbool.h>

// Con trỏ hàm giao tiếp I2C (chạy được trên PC test lẫn ESP32 Wire)
typedef bool (*i2c_read_fn)(uint8_t dev_addr, uint8_t reg_addr, uint8_t *data, uint16_t len);
typedef bool (*i2c_write_fn)(uint8_t dev_addr, uint8_t reg_addr, const uint8_t *data, uint16_t len);

#endif
