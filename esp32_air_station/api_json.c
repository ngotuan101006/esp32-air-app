#include "api_json.h"
#include "insight.h"

typedef struct {
    char  *buf;
    size_t cap;
    size_t len;
    bool   ok;
} JsonOut;

static void jo_putc(JsonOut *o, char c) {
    if ((o->len + 1U) < o->cap) {
        o->buf[o->len] = c;
        o->len++;
    } else {
        o->ok = false;
    }
}

static void jo_puts(JsonOut *o, const char *s) {
    size_t i = 0U;
    while (s[i] != '\0') {
        jo_putc(o, s[i]);
        i++;
    }
}

static void jo_bool(JsonOut *o, bool v) {
    jo_puts(o, v ? "true" : "false");
}

static void jo_u32(JsonOut *o, uint32_t v) {
    char tmp[10];
    uint32_t n = 0U;
    uint32_t x = v;
    do {
        tmp[n] = (char)('0' + (char)(x % 10U));
        n++;
        x /= 10U;
    } while ((x > 0U) && (n < sizeof(tmp)));
    while (n > 0U) {
        n--;
        jo_putc(o, tmp[n]);
    }
}

/* Ghi số nguyên có dấu v / 10^dec, ví dụ v = -525, dec = 2 cho "-5.25". dec tối đa 3. */
static void jo_fixed(JsonOut *o, int32_t v, uint8_t dec) {
    static const uint32_t POW10[4] = {1U, 10U, 100U, 1000U};
    const uint8_t d = (dec > 3U) ? 3U : dec;
    const uint32_t mag = (v < 0) ? ((uint32_t)(-(v + 1)) + 1U) : (uint32_t)v;
    const uint32_t div = POW10[d];

    if (v < 0) {
        jo_putc(o, '-');
    }
    jo_u32(o, mag / div);
    if (d > 0U) {
        const uint32_t frac = mag % div;
        jo_putc(o, '.');
        for (uint32_t p = div / 10U; p > 0U; p /= 10U) {
            jo_putc(o, (char)('0' + (char)((frac / p) % 10U)));
        }
    }
}

static void jo_key(JsonOut *o, const char *key, bool first) {
    if (!first) {
        jo_putc(o, ',');
    }
    jo_putc(o, '"');
    jo_puts(o, key);
    jo_puts(o, "\":");
}

static size_t jo_finish(JsonOut *o) {
    if (o->cap == 0U) {
        return 0U;
    }
    o->buf[(o->len < o->cap) ? o->len : (o->cap - 1U)] = '\0';
    return o->ok ? o->len : 0U;
}

size_t api_build_data_json(char *buf, size_t cap, const ApiSnapshot *s) {
    JsonOut o;
    if ((buf == NULL) || (s == NULL)) {
        return 0U;
    }
    o.buf = buf; o.cap = cap; o.len = 0U; o.ok = true;

    jo_putc(&o, '{');
    jo_key(&o, "pms_ok", true);      jo_bool(&o, s->pms_ok);
    jo_key(&o, "env_ok", false);     jo_bool(&o, s->env_ok);
    jo_key(&o, "env_src", false);    jo_u32(&o, s->env_src);
    jo_key(&o, "press_ok", false);   jo_bool(&o, s->press_ok);
    jo_key(&o, "warmup", false);     jo_bool(&o, s->warmup);
    jo_key(&o, "alarm", false);      jo_bool(&o, s->alarm);
    jo_key(&o, "conf", false);       jo_u32(&o, s->conf);
    jo_key(&o, "low_conf", false);   jo_bool(&o, s->conf != 0U);
    jo_key(&o, "aqi_src", false);    jo_puts(&o, s->aqi_from_ai ? "\"ai\"" : "\"epa\"");
    jo_key(&o, "pm_raw", false);     jo_fixed(&o, s->pm_raw, 0U);
    jo_key(&o, "pm_filt", false);    jo_fixed(&o, s->pm_filt, 0U);
    jo_key(&o, "pm_epa", false);     jo_fixed(&o, (int32_t)s->pm_epa_x10, 1U);
    jo_key(&o, "pm_ai", false);      jo_fixed(&o, (int32_t)s->pm_ai_x10, 1U);
    jo_key(&o, "aqi", false);        jo_u32(&o, s->aqi);
    jo_key(&o, "aqi_nc", false);     jo_u32(&o, s->aqi_nc);
    jo_key(&o, "nc_ok", false);      jo_bool(&o, s->nc_ok);
    jo_key(&o, "pm_nc", false);      jo_fixed(&o, (int32_t)s->pm_nc_x10, 1U);
    jo_key(&o, "rise", false);       jo_bool(&o, s->rising);
    jo_key(&o, "rise_d", false);     jo_fixed(&o, s->rise_x10, 1U);
    jo_key(&o, "src", false);        jo_putc(&o, '"'); jo_puts(&o, source_name(s->src)); jo_putc(&o, '"');
    jo_key(&o, "temp", false);       jo_fixed(&o, s->temp_x100, 2U);
    jo_key(&o, "rh", false);         jo_fixed(&o, s->rh_pct, 0U);
    jo_key(&o, "press", false);      jo_fixed(&o, (int32_t)((s->press_pa + 5U) / 10U), 1U); /* hPa, làm tròn, 1 chữ số thập phân */
    jo_key(&o, "uptime", false);     jo_u32(&o, s->uptime_s);
    jo_putc(&o, '}');
    return jo_finish(&o);
}

size_t api_build_diag_json(char *buf, size_t cap, const ApiDiag *d) {
    JsonOut o;
    if ((buf == NULL) || (d == NULL)) {
        return 0U;
    }
    o.buf = buf; o.cap = cap; o.len = 0U; o.ok = true;

    jo_putc(&o, '{');
    jo_key(&o, "uptime", true);            jo_u32(&o, d->uptime_s);
    jo_key(&o, "pms_frames", false);       jo_u32(&o, d->pms_frames);
    jo_key(&o, "pms_cks_err", false);      jo_u32(&o, d->pms_cks_err);
    jo_key(&o, "pms_len_err", false);      jo_u32(&o, d->pms_len_err);
    jo_key(&o, "loop_us_max", false);      jo_u32(&o, d->loop_us_max);
    jo_key(&o, "oled_us_max", false);      jo_u32(&o, d->oled_us_max);
    jo_key(&o, "sensor_stack_free", false); jo_u32(&o, d->sensor_stack_free);
    jo_key(&o, "net_stack_free", false);   jo_u32(&o, d->net_stack_free);
    jo_key(&o, "heap_free", false);        jo_u32(&o, d->heap_free);
    jo_key(&o, "heap_min", false);         jo_u32(&o, d->heap_min);
    jo_key(&o, "rssi", false);             jo_fixed(&o, d->rssi_dbm, 0U);
    jo_key(&o, "reset", false);
    jo_putc(&o, '"');
    jo_puts(&o, (d->reset_reason != NULL) ? d->reset_reason : "UNKNOWN");
    jo_putc(&o, '"');
    jo_putc(&o, '}');
    return jo_finish(&o);
}
