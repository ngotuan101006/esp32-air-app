#include "sht31.h"
#include <stddef.h>

/* Lệnh đo Single-Shot độ lặp lại cao, không giữ xung clock (0x2400) */
#define SHT31_CMD_MEAS_HIGH_MSB  0x24U
#define SHT31_CMD_MEAS_HIGH_LSB  0x00U

/* Lệnh Soft Reset (0x30A2) */
#define SHT31_CMD_RESET_MSB      0x30U
#define SHT31_CMD_RESET_LSB      0xA2U

static uint8_t sht31_crc8(const uint8_t *data, uint8_t len) {
    uint8_t crc = 0xFFU;
    uint8_t i;
    uint8_t bit;

    for (i = 0U; i < len; i++) {
        crc ^= data[i];
        for (bit = 0U; bit < 8U; bit++) {
            if ((crc & 0x80U) != 0U) {
                crc = (uint8_t)(((uint32_t)crc << 1U) ^ 0x31U);
            } else {
                crc = (uint8_t)((uint32_t)crc << 1U);
            }
        }
    }
    return crc;
}

bool sht31_init(Sht31Dev *dev, uint8_t addr, i2c_read_fn r_fn, i2c_write_fn w_fn) {
    uint8_t cmd_lsb = SHT31_CMD_RESET_LSB;

    if ((dev == NULL) || (r_fn == NULL) || (w_fn == NULL)) {
        return false;
    }

    dev->i2c_addr  = addr;
    dev->read_reg  = r_fn;
    dev->write_reg = w_fn;

    /* Gửi lệnh Soft Reset để kiểm tra cảm biến có phản hồi ACK trên bus I2C không */
    return dev->write_reg(dev->i2c_addr, SHT31_CMD_RESET_MSB, &cmd_lsb, 1U);
}

bool sht31_read_all(Sht31Dev *dev, Sht31Data *out) {
    uint8_t cmd_lsb = SHT31_CMD_MEAS_HIGH_LSB;
    uint8_t raw[6]  = {0U};
    uint16_t raw_t;
    uint16_t raw_rh;

    if ((dev == NULL) || (out == NULL) || (dev->read_reg == NULL) || (dev->write_reg == NULL)) {
        return false;
    }

    /* Bước 1: Kích hoạt phép đo và đọc 6 byte (2B Temp + 1B CRC + 2B RH + 1B CRC) */
    if (!dev->write_reg(dev->i2c_addr, SHT31_CMD_MEAS_HIGH_MSB, &cmd_lsb, 1U)) {
        return false;
    }

    /* Đọc 6 byte kết quả. Lớp HAL phải chờ SHT31_MEAS_DELAY_MS rồi đọc trực tiếp
       (không gửi địa chỉ thanh ghi), vì SHT31 không có thanh ghi theo kiểu BME280. */
    if (!dev->read_reg(dev->i2c_addr, SHT31_CMD_MEAS_HIGH_MSB, raw, 6U)) {
        return false;
    }

    /* Bước 2: Kiểm tra toàn vẹn CRC-8 của cả 2 kênh */
    if (sht31_crc8(&raw[0], 2U) != raw[2]) {
        return false;
    }
    if (sht31_crc8(&raw[3], 2U) != raw[5]) {
        return false;
    }

    /* Bước 3: Quy đổi số nguyên chuẩn Datasheet Sensirion */
    raw_t  = (uint16_t)(((uint16_t)raw[0] << 8U) | (uint16_t)raw[1]);
    raw_rh = (uint16_t)(((uint16_t)raw[3] << 8U) | (uint16_t)raw[4]);

    out->temp_x100 = -4500 + (int32_t)(((uint32_t)raw_t * 17500U) / 65535U);
    out->hum_x100  = ((uint32_t)raw_rh * 10000U) / 65535U;

    if (out->hum_x100 > 10000U) {
        out->hum_x100 = 10000U;
    }

    return true;
}