#include "pms.h"
#include <stddef.h>

void pms_init(PmsParser *p) {
    p->state = PMS_STATE_WAIT_HEAD1;
    p->idx = 0;
    p->valid_frames = 0;
    p->checksum_errors = 0;
    p->length_errors = 0;
}

static inline uint16_t read_u16_be(const uint8_t *buf, uint8_t offset) {
    return (uint16_t)(((uint32_t)buf[offset] << 8U) | (uint32_t)buf[(uint32_t)offset + 1U]);
}

bool pms_parse_byte(PmsParser *p, uint8_t byte, PmsData *out_data) {
    if (p == NULL) {
        return false;
    }

    switch (p->state) {
        case PMS_STATE_WAIT_HEAD1:
            if (byte == 0x42U) {
                p->buf[0] = byte;
                p->idx = 1;
                p->state = PMS_STATE_WAIT_HEAD2;
            }
            break;

        case PMS_STATE_WAIT_HEAD2:
            if (byte == 0x4DU) {
                p->buf[1] = byte;
                p->idx = 2;
                p->state = PMS_STATE_READ_PAYLOAD;
            } else if (byte == 0x42U) {
                // Xử lý trường hợp gặp chuỗi 0x42U 0x42U 0x4DU (nhiễu lặp byte đầu)
                p->buf[0] = 0x42U;
                p->idx = 1;
            } else {
                p->state = PMS_STATE_WAIT_HEAD1;
            }
            break;

        case PMS_STATE_READ_PAYLOAD:
            p->buf[p->idx] = byte;
            p->idx++;

            // Kiểm tra ngay trường Frame Length tại byte 2 và 3 (phải bằng 28 = 0x001C)
            if (p->idx == 4U) {
                uint16_t frame_len = read_u16_be(p->buf, 2);
                if (frame_len != 28U) {
                    p->length_errors++;
                    p->state = PMS_STATE_WAIT_HEAD1;
                    // Nếu byte hiện tại vô tình là 0x42U, bắt lại từ đầu ngay
                    if (byte == 0x42U) {
                        p->buf[0] = 0x42U;
                        p->idx = 1;
                        p->state = PMS_STATE_WAIT_HEAD2;
                    }
                    break;
                }
            }

            // Khi đã nhận đủ 32 byte
            if (p->idx >= PMS_FRAME_LEN) {
                p->state = PMS_STATE_WAIT_HEAD1;

                // Tính tổng checksum 30 byte đầu tiên (từ byte 0 đến byte 29)
                uint16_t calc_sum = 0;
                for (uint8_t i = 0U; i < 30U; i++) {
                    calc_sum += p->buf[i];
                }
                uint16_t recv_sum = read_u16_be(p->buf, 30);

                if (calc_sum != recv_sum) {
                    p->checksum_errors++;
                    return false;
                }

                // Giải mã dữ liệu Big-Endian theo Datasheet Plantower PMS5003
                if (out_data != NULL) {
                    out_data->pm1_0_cf1    = read_u16_be(p->buf, 4);
                    out_data->pm2_5_cf1    = read_u16_be(p->buf, 6);
                    out_data->pm10_cf1     = read_u16_be(p->buf, 8);
                    out_data->pm1_0_atm    = read_u16_be(p->buf, 10);
                    out_data->pm2_5_atm    = read_u16_be(p->buf, 12);
                    out_data->pm10_atm     = read_u16_be(p->buf, 14);
                    out_data->particles_03 = read_u16_be(p->buf, 16);
                    out_data->particles_05 = read_u16_be(p->buf, 18);
                    out_data->particles_10 = read_u16_be(p->buf, 20);
                    out_data->particles_25 = read_u16_be(p->buf, 22);
                }

                p->valid_frames++;
                return true;
            }
            break;

        default:
            p->state = PMS_STATE_WAIT_HEAD1;
            break;
    }
    return false;
}