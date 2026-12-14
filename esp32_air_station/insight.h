#ifndef INSIGHT_H
#define INSIGHT_H

#include <stdint.h>
#include <stdbool.h>

/* ---- Cảnh báo bụi tăng nhanh ----
   Mẫu PM2.5 đã hiệu chỉnh (x10) được gộp thành các ô 10 giây. Cửa sổ 18 ô = 3 phút.
   So trung bình 3 ô mới nhất với 3 ô cũ nhất. Chỉ là phát hiện xu hướng, không dự báo. */
#define TREND_SLOT_S         10U
#define TREND_SLOTS          18U
#define TREND_EDGE           3U
#define TREND_RISE_ABS_X10   100    /* tăng ít nhất 10.0 ug/m3 */
#define TREND_RISE_REL_PCT   150    /* và mức mới >= 150% mức cũ */

typedef struct {
    uint16_t slots[TREND_SLOTS];    /* slots[count-1] là ô mới nhất */
    uint8_t  count;
    uint32_t sum;
    uint32_t n;
    uint32_t slot_start_s;
    bool     started;
} TrendAcc;

typedef struct {
    bool    ready;       /* đủ 3 phút dữ liệu liên tục */
    bool    rising;
    int32_t delta_x10;   /* trung bình mới trừ trung bình cũ */
} TrendInfo;

void      trend_init(TrendAcc *t);
void      trend_add(TrendAcc *t, uint16_t pm_x10, uint32_t now_s);
TrendInfo trend_get(const TrendAcc *t);

/* ---- Gợi ý nguồn bụi (heuristic, CHƯA kiểm chứng bằng dữ liệu có nhãn) ----
   Chỉ để hiển thị gợi ý, không được dùng để tắt hay hạ cảnh báo an toàn. */
typedef enum {
    SRC_NONE = 0,       /* nồng độ quá thấp để phân loại */
    SRC_HUMID,          /* độ ẩm cao: có thể là hơi nước/sương */
    SRC_COMBUSTION,     /* hạt mịn chiếm tỷ trọng cao và đang tăng nhanh */
    SRC_COARSE,         /* nhiều hạt thô */
    SRC_GENERAL
} SourceHint;

/* pm1, pm25, pm10: nồng độ cf_1 (ug/m3) của cùng một khung PMS5003. */
uint8_t     source_hint(uint16_t pm1, uint16_t pm25, uint16_t pm10, int32_t rh_pct, bool rising);
const char *source_name(uint8_t s);   /* "none", "humid", "smoke", "coarse", "general" */

#endif
