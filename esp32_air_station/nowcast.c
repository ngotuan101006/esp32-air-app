#include "nowcast.h"
#include <stddef.h>

#define W_ONE_Q16   65536ULL
#define W_MIN_Q16   32768ULL   /* trọng số tối thiểu 0.5 theo EPA */

void nowcast_init(NowcastAcc *a) {
    if (a == NULL) {
        return;
    }
    for (uint32_t i = 0U; i < NOWCAST_HOURS; i++) {
        a->hours[i].avg_x10 = 0U;
        a->hours[i].valid   = false;
    }
    a->count        = 0U;
    a->sum_x10      = 0U;
    a->samples      = 0U;
    a->covered_s    = 0U;
    a->last_sec     = 0U;
    a->has_last     = false;
    a->hour_start_s = 0U;
    a->started      = false;
}

static void push_hour(NowcastAcc *a, uint16_t avg, bool valid) {
    for (uint32_t i = NOWCAST_HOURS - 1U; i > 0U; i--) {
        a->hours[i] = a->hours[i - 1U];
    }
    a->hours[0].avg_x10 = avg;
    a->hours[0].valid   = valid;
    if (a->count < NOWCAST_HOURS) {
        a->count++;
    }
}

static void close_current(NowcastAcc *a) {
    const bool valid = (a->samples > 0U) && (a->covered_s >= NOWCAST_MIN_COVER_S);
    uint16_t avg = 0U;
    if (valid) {
        avg = (uint16_t)((a->sum_x10 + (uint64_t)(a->samples / 2U)) / (uint64_t)a->samples);
    }
    push_hour(a, avg, valid);
    a->sum_x10   = 0U;
    a->samples   = 0U;
    a->covered_s = 0U;
    a->has_last  = false;
}

void nowcast_add(NowcastAcc *a, uint16_t pm_x10, uint32_t now_s) {
    if (a == NULL) {
        return;
    }
    if (!a->started) {
        a->started      = true;
        a->hour_start_s = now_s;
    } else if ((now_s - a->hour_start_s) >= NOWCAST_HOUR_S) {
        const uint32_t n = (now_s - a->hour_start_s) / NOWCAST_HOUR_S;
        close_current(a);
        /* Các giờ bị bỏ trống (mất cảm biến, khởi động lại) được ghi là không hợp lệ */
        for (uint32_t k = 1U; (k < n) && (k < NOWCAST_HOURS); k++) {
            push_hour(a, 0U, false);
        }
        a->hour_start_s += n * NOWCAST_HOUR_S;
    }

    if ((!a->has_last) || (a->last_sec != now_s)) {
        a->covered_s++;
        a->last_sec = now_s;
        a->has_last = true;
    }
    a->sum_x10 += pm_x10;
    a->samples++;
}

bool nowcast_get_x10(const NowcastAcc *a, uint16_t *out_x10) {
    if ((a == NULL) || (out_x10 == NULL)) {
        return false;
    }

    uint32_t valid3 = 0U;
    for (uint32_t i = 0U; (i < 3U) && (i < a->count); i++) {
        if (a->hours[i].valid) {
            valid3++;
        }
    }
    if (valid3 < 2U) {
        return false;
    }

    uint32_t c_min = 0xFFFFFFFFU;
    uint32_t c_max = 0U;
    for (uint32_t i = 0U; i < a->count; i++) {
        if (a->hours[i].valid) {
            const uint32_t c = a->hours[i].avg_x10;
            if (c < c_min) { c_min = c; }
            if (c > c_max) { c_max = c; }
        }
    }

    uint64_t w = W_ONE_Q16;
    if (c_max > 0U) {
        w = ((uint64_t)c_min * W_ONE_Q16) / (uint64_t)c_max;
    }
    if (w < W_MIN_Q16) {
        w = W_MIN_Q16;
    }

    uint64_t num = 0U;
    uint64_t den = 0U;
    uint64_t wp  = W_ONE_Q16;       /* w^i, số mũ tính theo chỉ số giờ kể cả giờ trống */
    for (uint32_t i = 0U; i < a->count; i++) {
        if (a->hours[i].valid) {
            num += wp * (uint64_t)a->hours[i].avg_x10;
            den += wp;
        }
        wp = (wp * w) / W_ONE_Q16;
    }
    if (den == 0U) {
        return false;
    }

    const uint64_t r = num / den;   /* cắt bớt theo quy định EPA */
    *out_x10 = (uint16_t)((r > 65535U) ? 65535U : r);
    return true;
}
