#ifndef NOWCAST_H
#define NOWCAST_H

#include <stdint.h>
#include <stdbool.h>

/* NowCast PM2.5 theo EPA (12 giờ gần nhất), toàn bộ số nguyên.
   Đầu vào là PM2.5 đã hiệu chỉnh, nhân 10. Kết quả nhân 10, cắt bớt về 0.1 ug/m3. */

#define NOWCAST_HOURS        12U
#define NOWCAST_HOUR_S       3600U   /* độ dài một giờ (đổi nhỏ khi test) */
#define NOWCAST_MIN_COVER_S  2700U   /* một giờ hợp lệ khi có mẫu trong >= 2700 giây khác nhau (75%) */

typedef struct {
    uint16_t avg_x10;
    bool     valid;
} NowcastHour;

typedef struct {
    NowcastHour hours[NOWCAST_HOURS];   /* hours[0] là giờ vừa hoàn tất gần nhất */
    uint8_t     count;                  /* số giờ đã hoàn tất, tối đa NOWCAST_HOURS */
    uint64_t    sum_x10;                /* tổng mẫu của giờ đang chạy */
    uint32_t    samples;
    uint32_t    covered_s;              /* số giây khác nhau có mẫu trong giờ đang chạy */
    uint32_t    last_sec;
    bool        has_last;
    uint32_t    hour_start_s;
    bool        started;
} NowcastAcc;

void nowcast_init(NowcastAcc *a);

/* Gọi mỗi khi có một mẫu PM2.5 mới. now_s là thời gian chạy tính bằng giây, tăng dần. */
void nowcast_add(NowcastAcc *a, uint16_t pm_x10, uint32_t now_s);

/* Trả false nếu chưa đủ dữ liệu (cần ít nhất 2 trong 3 giờ gần nhất hợp lệ). */
bool nowcast_get_x10(const NowcastAcc *a, uint16_t *out_x10);

#endif
