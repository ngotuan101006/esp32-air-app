#include "bme280.h"
#include <stddef.h>

#define BMP280_CHIP_ID 0x58U

static uint16_t u16_le(const uint8_t *b) { return (uint16_t)((uint16_t)b[0] | (uint16_t)((uint16_t)b[1] << 8U)); }
static int16_t  s16_le(const uint8_t *b) { return (int16_t)u16_le(b); }

bool bme280_init(Bme280Dev *dev, uint8_t addr, i2c_read_fn r_fn, i2c_write_fn w_fn) {
    if ((dev == NULL) || (r_fn == NULL) || (w_fn == NULL)) {
        return false;
    }

    dev->addr = addr;
    dev->read_reg = r_fn;
    dev->write_reg = w_fn;
    dev->t_fine = 0;

    // 1. Kiểm tra Chip ID tại thanh ghi 0xD0 (Chấp nhận cả BME280: 0x60 và BMP280: 0x58)
    uint8_t chip_id = 0U;
    if (!dev->read_reg(dev->addr, 0xD0U, &chip_id, 1U)) {
        return false;
    }
    if ((chip_id != BME280_CHIP_ID) && (chip_id != BMP280_CHIP_ID)) {
        return false;
    }
    const bool is_bme280 = (chip_id == BME280_CHIP_ID);
    dev->is_bme280 = is_bme280;

    // 2. Đọc 26 byte hệ số hiệu chuẩn Nhiệt độ & Áp suất (0x88 -> 0xA1)
    uint8_t c1[26];
    if (!dev->read_reg(dev->addr, 0x88U, c1, 26U)) return false;

    dev->calib.dig_T1 = u16_le(&c1[0]);
    dev->calib.dig_T2 = s16_le(&c1[2]);
    dev->calib.dig_T3 = s16_le(&c1[4]);
    dev->calib.dig_P1 = u16_le(&c1[6]);
    dev->calib.dig_P2 = s16_le(&c1[8]);
    dev->calib.dig_P3 = s16_le(&c1[10]);
    dev->calib.dig_P4 = s16_le(&c1[12]);
    dev->calib.dig_P5 = s16_le(&c1[14]);
    dev->calib.dig_P6 = s16_le(&c1[16]);
    dev->calib.dig_P7 = s16_le(&c1[18]);
    dev->calib.dig_P8 = s16_le(&c1[20]);
    dev->calib.dig_P9 = s16_le(&c1[22]);

    // 3. Nếu là BME280 mới đọc tiếp hệ số hiệu chuẩn độ ẩm
    if (is_bme280) {
        dev->calib.dig_H1 = c1[25];
        uint8_t c2[7];
        if (!dev->read_reg(dev->addr, 0xE1U, c2, 7U)) return false;

        dev->calib.dig_H2 = s16_le(&c2[0]);
        dev->calib.dig_H3 = c2[2];
        dev->calib.dig_H4 = (int16_t)(((int32_t)(int8_t)c2[3] * 16) + (int32_t)((uint32_t)c2[4] & 0x0FU));
        dev->calib.dig_H5 = (int16_t)(((int32_t)(int8_t)c2[5] * 16) + (int32_t)((uint32_t)c2[4] >> 4U));
        dev->calib.dig_H6 = (int8_t)c2[6];
    } else {
        dev->calib.dig_H1 = 0U;
        dev->calib.dig_H2 = 0;
        dev->calib.dig_H3 = 0U;
        dev->calib.dig_H4 = 0;
        dev->calib.dig_H5 = 0;
        dev->calib.dig_H6 = 0;
    }

    // 4. Cấu hình chế độ đo Normal: Oversampling x1
    const uint8_t sleep_mode = 0x00U;
    const uint8_t ctrl_hum   = 0x01U; // osrs_h = x1 (chỉ dùng cho BME280)
    const uint8_t config     = 0xA0U; // t_sb = 1000ms, filter off
    const uint8_t ctrl_meas  = 0x27U; // osrs_t = x1, osrs_p = x1, Normal

    bool ok = dev->write_reg(dev->addr, 0xF4U, &sleep_mode, 1U);
    if (is_bme280) {
        ok = ok && dev->write_reg(dev->addr, 0xF2U, &ctrl_hum, 1U);
    }
    ok = ok && dev->write_reg(dev->addr, 0xF5U, &config, 1U);
    ok = ok && dev->write_reg(dev->addr, 0xF4U, &ctrl_meas, 1U);
    return ok;
}

/* MISRA deviation (Rule 10.1): các phép >> trên số có dấu trong 3 hàm bù
- giữ theo công thức datasheet Bosch; GCC/Xtensa dịch phải số học. */
static int32_t compensate_temp(Bme280Dev *dev, int32_t adc_T) {
    int32_t var1 = ((((adc_T >> 3) - ((int32_t)dev->calib.dig_T1 * 2))) * ((int32_t)dev->calib.dig_T2)) >> 11;
    int32_t var2 = (((((adc_T >> 4) - ((int32_t)dev->calib.dig_T1)) * ((adc_T >> 4) - ((int32_t)dev->calib.dig_T1))) >> 12) * ((int32_t)dev->calib.dig_T3)) >> 14;
    dev->t_fine = var1 + var2;
    return (dev->t_fine * 5 + 128) >> 8;
}

static uint32_t compensate_press(Bme280Dev *dev, int32_t adc_P) {
    int64_t var1 = ((int64_t)dev->t_fine) - 128000;
    int64_t var2 = var1 * var1 * (int64_t)dev->calib.dig_P6;
    var2 = var2 + ((var1 * (int64_t)dev->calib.dig_P5) * 131072);
    var2 = var2 + (((int64_t)dev->calib.dig_P4) * 34359738368LL);
    var1 = ((var1 * var1 * (int64_t)dev->calib.dig_P3) >> 8) + ((var1 * (int64_t)dev->calib.dig_P2) * 4096);
    var1 = (((((int64_t)1) << 47) + var1)) * ((int64_t)dev->calib.dig_P1) >> 33;
    if (var1 == 0) return 0;

    int64_t p = (int64_t)1048576 - (int64_t)adc_P;
    p = (((p * 2147483648LL) - var2) * 3125) / var1;
    var1 = (((int64_t)dev->calib.dig_P9) * (p >> 13) * (p >> 13)) >> 25;
    var2 = (((int64_t)dev->calib.dig_P8) * p) >> 19;
    p = ((p + var1 + var2) >> 8) + (((int64_t)dev->calib.dig_P7) * 16);
    return (uint32_t)(p >> 8);
}

static uint32_t compensate_hum(Bme280Dev *dev, int32_t adc_H) {
    int32_t v_x1 = (dev->t_fine - ((int32_t)76800));
    v_x1 = (((((adc_H * 16384) - (((int32_t)dev->calib.dig_H4) * 1048576) - (((int32_t)dev->calib.dig_H5) * v_x1)) + ((int32_t)16384)) >> 15) *
            (((((((v_x1 * ((int32_t)dev->calib.dig_H6)) >> 10) * (((v_x1 * ((int32_t)dev->calib.dig_H3)) >> 11) + ((int32_t)32768))) >> 10) + ((int32_t)2097152)) *
              ((int32_t)dev->calib.dig_H2) + 8192) >> 14));
    v_x1 = (v_x1 - (((((v_x1 >> 15) * (v_x1 >> 15)) >> 7) * ((int32_t)dev->calib.dig_H1)) >> 4));
    v_x1 = (v_x1 < 0) ? 0 : v_x1;
    v_x1 = (v_x1 > 419430400) ? 419430400 : v_x1;
    return (uint32_t)(v_x1 >> 12);
}

bool bme280_read_all(Bme280Dev *dev, Bme280Data *out) {
    // Đọc liền 8 byte từ 0xF7 -> 0xFE (BMP280 chỉ dùng 6 byte đầu: áp suất + nhiệt độ)
    uint8_t raw[8];
    if ((dev == NULL) || (out == NULL)) {
        return false;
    }
    if (!dev->read_reg(dev->addr, 0xF7U, raw, 8U)) return false;

    uint32_t u_P = ((uint32_t)raw[0] << 12U) | ((uint32_t)raw[1] << 4U) | ((uint32_t)raw[2] >> 4U);
    uint32_t u_T = ((uint32_t)raw[3] << 12U) | ((uint32_t)raw[4] << 4U) | ((uint32_t)raw[5] >> 4U);

    // 0x80000 là giá trị "phép đo bị bỏ qua" của chip, không được đưa vào công thức bù
    if ((u_P == 0x80000UL) || (u_T == 0x80000UL)) {
        return false;
    }
    int32_t adc_P = (int32_t)u_P;
    int32_t adc_T = (int32_t)u_T;

    out->temp_x100 = compensate_temp(dev, adc_T);
    out->press_pa  = compensate_press(dev, adc_P);

    // BMP280 không có cảm biến độ ẩm nên gán 0, tránh tính toán rác
    if (dev->is_bme280) {
        uint32_t u_H = ((uint32_t)raw[6] << 8U) | (uint32_t)raw[7];
        int32_t adc_H = (int32_t)u_H;
        out->hum_x1024 = compensate_hum(dev, adc_H);
    } else {
        out->hum_x1024 = 0U;
    }

    return true;
}