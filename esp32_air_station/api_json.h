#ifndef API_JSON_H
#define API_JSON_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* Ảnh chụp dữ liệu gửi lên web. Toàn bộ là số nguyên, không dùng float. */
typedef struct {
    bool     pms_ok;
    bool     env_ok;        /* SHT31 (nhiệt độ, độ ẩm) hợp lệ */
    bool     press_ok;      /* cảm biến áp suất hợp lệ */
    bool     warmup;        /* PMS5003 đang khởi động */
    bool     alarm;
    uint8_t  conf;          /* 0 tốt, 1 độ ẩm cao, 2 độ ẩm giả định */
    uint8_t  env_src;       /* nguồn nhiệt độ, độ ẩm: 0 không có, 1 SHT31, 2 BME280 */
    bool     aqi_from_ai;   /* nguồn tính AQI và còi */
    int32_t  pm_raw;        /* PM2.5 cf_1, chưa lọc (ug/m3) */
    int32_t  pm_filt;       /* PM2.5 cf_1 sau lọc trung vị (ug/m3) */
    uint16_t pm_epa_x10;
    uint16_t pm_ai_x10;
    uint16_t aqi;
    uint16_t pm_nc_x10;     /* PM2.5 theo NowCast, x10 */
    bool     rising;        /* bụi đang tăng nhanh */
    int32_t  rise_x10;      /* mức tăng trong ~3 phút, x10 */
    uint8_t  src;           /* gợi ý nguồn bụi: xem SourceHint */
    uint16_t aqi_nc;        /* AQI theo NowCast 12 giờ */
    bool     nc_ok;         /* NowCast đã đủ dữ liệu */
    int32_t  temp_x100;
    int32_t  rh_pct;
    uint32_t press_pa;
    uint32_t uptime_s;
} ApiSnapshot;

typedef struct {
    uint32_t uptime_s;
    uint32_t pms_frames;
    uint32_t pms_cks_err;
    uint32_t pms_len_err;
    uint32_t loop_us_max;
    uint32_t oled_us_max;
    uint32_t sensor_stack_free;
    uint32_t net_stack_free;
    uint32_t heap_free;
    uint32_t heap_min;
    int32_t  rssi_dbm;
    const char *reset_reason;   /* chuỗi cố định ký tự A-Z và _, không cần thoát ký tự */
} ApiDiag;

/* Trả về độ dài chuỗi JSON, hoặc 0 nếu bộ đệm không đủ chỗ. Luôn kết thúc bằng '\0' khi cap > 0. */
size_t api_build_data_json(char *buf, size_t cap, const ApiSnapshot *s);
size_t api_build_diag_json(char *buf, size_t cap, const ApiDiag *d);

#endif
