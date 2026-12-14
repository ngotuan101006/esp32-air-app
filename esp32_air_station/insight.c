#include "insight.h"
#include <stddef.h>

#define SRC_MIN_PM25        12U    /* dưới mức này không phân loại */
#define SRC_HUMID_RH        85
#define SRC_FINE_RATIO_PCT  85U    /* PM1.0 / PM2.5 */
#define SRC_COARSE_RATIO    2U     /* PM10 >= 2 * PM2.5 */

void trend_init(TrendAcc *t) {
    if (t == NULL) {
        return;
    }
    for (uint32_t i = 0U; i < TREND_SLOTS; i++) {
        t->slots[i] = 0U;
    }
    t->count = 0U;
    t->sum = 0U;
    t->n = 0U;
    t->slot_start_s = 0U;
    t->started = false;
}

static void push_slot(TrendAcc *t, uint16_t avg) {
    if (t->count >= TREND_SLOTS) {
        for (uint32_t i = 1U; i < TREND_SLOTS; i++) {
            t->slots[i - 1U] = t->slots[i];
        }
        t->slots[TREND_SLOTS - 1U] = avg;
    } else {
        t->slots[t->count] = avg;
        t->count++;
    }
}

void trend_add(TrendAcc *t, uint16_t pm_x10, uint32_t now_s) {
    if (t == NULL) {
        return;
    }
    if (!t->started) {
        t->started = true;
        t->slot_start_s = now_s;
    } else {
        const uint32_t elapsed = now_s - t->slot_start_s;
        if (elapsed >= TREND_SLOT_S) {
            if (elapsed >= (2U * TREND_SLOT_S)) {
                t->count = 0U;                      /* mất dữ liệu: bỏ lịch sử cũ */
            } else if (t->n > 0U) {
                push_slot(t, (uint16_t)((t->sum + (t->n / 2U)) / t->n));
            }
            t->sum = 0U;
            t->n = 0U;
            t->slot_start_s = now_s;
        }
    }
    t->sum += pm_x10;
    t->n++;
}

static uint32_t mean_range(const TrendAcc *t, uint32_t from, uint32_t cnt) {
    uint32_t s = 0U;
    for (uint32_t i = 0U; i < cnt; i++) {
        s += t->slots[from + i];
    }
    return (s + (cnt / 2U)) / cnt;
}

TrendInfo trend_get(const TrendAcc *t) {
    TrendInfo r = {false, false, 0};
    if ((t == NULL) || (t->count < TREND_SLOTS)) {
        return r;
    }
    const uint32_t old_m = mean_range(t, 0U, TREND_EDGE);
    const uint32_t new_m = mean_range(t, TREND_SLOTS - TREND_EDGE, TREND_EDGE);
    r.ready = true;
    r.delta_x10 = (int32_t)new_m - (int32_t)old_m;
    r.rising = (r.delta_x10 >= TREND_RISE_ABS_X10) &&
               ((new_m * 100U) >= (old_m * TREND_RISE_REL_PCT));
    return r;
}

uint8_t source_hint(uint16_t pm1, uint16_t pm25, uint16_t pm10, int32_t rh_pct, bool rising) {
    if (pm25 < SRC_MIN_PM25) {
        return (uint8_t)SRC_NONE;
    }
    if (rh_pct >= SRC_HUMID_RH) {
        return (uint8_t)SRC_HUMID;
    }
    if (rising && (((uint32_t)pm1 * 100U) >= ((uint32_t)pm25 * SRC_FINE_RATIO_PCT))) {
        return (uint8_t)SRC_COMBUSTION;
    }
    if ((uint32_t)pm10 >= ((uint32_t)pm25 * SRC_COARSE_RATIO)) {
        return (uint8_t)SRC_COARSE;
    }
    return (uint8_t)SRC_GENERAL;
}

const char *source_name(uint8_t s) {
    switch (s) {
        case SRC_HUMID:      return "humid";
        case SRC_COMBUSTION: return "smoke";
        case SRC_COARSE:     return "coarse";
        case SRC_GENERAL:    return "general";
        default:             return "none";
    }
}
