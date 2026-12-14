#ifndef PMS_H
#define PMS_H

#include <stdint.h>
#include <stdbool.h>

#define PMS_FRAME_LEN 32U

// Cấu trúc dữ liệu bóc tách từ gói tin 32 byte của PMS5003
typedef struct {
    uint16_t pm1_0_cf1;     // Nồng độ PM1.0 (CF=1, nhà máy) - dùng cho thuật toán
    uint16_t pm2_5_cf1;     // Nồng độ PM2.5 (CF=1, nhà máy) - đầu vào cho AI & EPA
    uint16_t pm10_cf1;      // Nồng độ PM10  (CF=1, nhà máy)
    uint16_t pm1_0_atm;     // Nồng độ PM1.0 (môi trường)
    uint16_t pm2_5_atm;     // Nồng độ PM2.5 (môi trường)
    uint16_t pm10_atm;      // Nồng độ PM10  (môi trường)
    uint16_t particles_03;  // Số hạt > 0.3 um trong 0.1L không khí (cho AI Full)
    uint16_t particles_05;  // Số hạt > 0.5 um
    uint16_t particles_10;  // Số hạt > 1.0 um
    uint16_t particles_25;  // Số hạt > 2.5 um
} PmsData;

// Các trạng thái của FSM bắt khung truyền UART
typedef enum {
    PMS_STATE_WAIT_HEAD1 = 0, // Chờ byte 0x42 ('B')
    PMS_STATE_WAIT_HEAD2,     // Chờ byte 0x4D ('M')
    PMS_STATE_READ_PAYLOAD    // Đọc 30 byte còn lại (2 byte len + 26 byte data + 2 byte checksum)
} PmsState;

typedef struct {
    PmsState state;
    uint8_t buf[PMS_FRAME_LEN];
    uint8_t idx;
    uint32_t valid_frames;    // Đếm số gói tin hợp lệ
    uint32_t checksum_errors; // Đếm số gói tin sai checksum
    uint32_t length_errors;   // Đếm số gói tin sai độ dài khung
} PmsParser;

void pms_init(PmsParser *p);

// Đưa từng byte nhận được từ UART vào FSM. Trả về true nếu vừa giải mã xong 1 gói hợp lệ.
bool pms_parse_byte(PmsParser *p, uint8_t byte, PmsData *out_data);

#endif