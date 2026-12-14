#include "pm_correct.h"

static int32_t clamp_i32(int32_t v, int32_t lo, int32_t hi) {
    int32_t r = v;
    if (r < lo) { r = lo; }
    if (r > hi) { r = hi; }
    return r;
}

// Bão hòa về dải uint16_t để không bị tràn vòng
static uint16_t scale_to_x10(int32_t val_x10000) {
    return (uint16_t)clamp_i32((val_x10000 + 500) / 1000, 0, 65535);
}

uint16_t epa_correct_x10(int32_t pm25_raw, int32_t rh_pct) {
    // PM2.5_EPA = 0.524 * PM2.5 - 0.0862 * RH + 5.75
    int32_t pm = clamp_i32(pm25_raw, 0, 65535);
    int32_t rh = clamp_i32(rh_pct, 0, 100);
    return scale_to_x10((5240 * pm) - (862 * rh) + 57500);
}

uint16_t ml_correct_x10(int32_t pm25_raw, int32_t rh_pct) {
    // Hồi quy tuyến tính có số hạng tương tác PM x RH (Người A bàn giao)
    int32_t pm = clamp_i32(pm25_raw, 0, 65535);
    int32_t rh = clamp_i32(rh_pct, 0, 100);
    return scale_to_x10((5153 * pm) - (526 * rh) - (17 * pm * rh) + 53313);
}
