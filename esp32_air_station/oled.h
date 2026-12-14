#ifndef OLED_H
#define OLED_H

#include <stdint.h>
#include <stdbool.h>
#include "i2c_hal.h"

#define OLED_I2C_ADDR 0x3CU
#define OLED_WIDTH    128U
#define OLED_HEIGHT   64U
#define OLED_BUF_SIZE (OLED_WIDTH * OLED_HEIGHT / 8U) // 1024 byte

typedef struct {
    uint8_t addr;
    i2c_write_fn write_reg;
    uint8_t buffer[OLED_BUF_SIZE];
} OledDev;

bool oled_init(OledDev *oled, uint8_t addr, i2c_write_fn w_fn);
void oled_clear(OledDev *oled);
void oled_draw_pixel(OledDev *oled, uint8_t x, uint8_t y, bool on);
void oled_draw_char(OledDev *oled, uint8_t x, uint8_t y, char c);
void oled_draw_string(OledDev *oled, uint8_t x, uint8_t y, const char *str);
bool oled_flush(OledDev *oled);

#endif