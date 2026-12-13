#include <stdio.h>
#include <string.h>
#include "aqi.h"
#include "pm_correct.h"
#include "pms.h"
#include "sht31.h"
#include "api_json.h"
#include "filter.h"
#include "nowcast.h"

static int g_run = 0;
static int g_fail = 0;

#define CHECK(c) do { g_run++; if (!(c)) { g_fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define CHECK_EQ(a, b) do { g_run++; long long _a = (long long)(a); long long _b = (long long)(b); \
    if (_a != _b) { g_fail++; printf("FAIL %s:%d: %s = %lld, expected %lld\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

/* ---------- AQI ---------- */
static void test_aqi(void) {
    CHECK_EQ(calc_us_aqi_from_x10(0U), 0);
    CHECK_EQ(calc_us_aqi_from_x10(90U), 50);     /* 9.0 */
    CHECK_EQ(calc_us_aqi_from_x10(91U), 51);     /* 9.1 */
    CHECK_EQ(calc_us_aqi_from_x10(354U), 100);   /* 35.4 */
    CHECK_EQ(calc_us_aqi_from_x10(355U), 101);   /* 35.5 */
    CHECK_EQ(calc_us_aqi_from_x10(554U), 150);
    CHECK_EQ(calc_us_aqi_from_x10(555U), 151);
    CHECK_EQ(calc_us_aqi_from_x10(1254U), 200);
    CHECK_EQ(calc_us_aqi_from_x10(2254U), 300);
    CHECK_EQ(calc_us_aqi_from_x10(3254U), 500);
    CHECK_EQ(calc_us_aqi_from_x10(65535U), 500); /* vượt bảng thì bão hòa 500 */
    CHECK_EQ(calc_us_aqi_from_x10(512U), 140);   /* 51.2 ug/m3 */
}

/* ---------- Hiệu chỉnh PM ---------- */
static void test_pm_correct(void) {
    CHECK_EQ(epa_correct_x10(131, 80), 675);     /* 67.5 */
    CHECK_EQ(ml_correct_x10(131, 80), 508);      /* 50.8 */
    CHECK_EQ(epa_correct_x10(0, 100), 0);        /* kết quả âm bị chặn về 0 */
    CHECK_EQ(epa_correct_x10(-50, 50), epa_correct_x10(0, 50));  /* đầu vào âm bị chặn */
    CHECK_EQ(epa_correct_x10(10, 500), epa_correct_x10(10, 100)); /* RH bị chặn 100 */
    CHECK(epa_correct_x10(65535, 0) <= 65535U);
}

/* ---------- PMS5003 ---------- */
static void make_frame(uint8_t f[32], uint16_t pm25) {
    memset(f, 0, 32U);
    f[0] = 0x42U; f[1] = 0x4DU; f[2] = 0U; f[3] = 28U;
    f[6] = (uint8_t)(pm25 >> 8U);
    f[7] = (uint8_t)(pm25 & 0xFFU);
    uint16_t s = 0U;
    for (uint32_t i = 0U; i < 30U; i++) { s = (uint16_t)(s + f[i]); }
    f[30] = (uint8_t)(s >> 8U);
    f[31] = (uint8_t)(s & 0xFFU);
}

static bool feed(PmsParser *p, const uint8_t *b, uint32_t n, PmsData *d) {
    bool got = false;
    for (uint32_t i = 0U; i < n; i++) {
        if (pms_parse_byte(p, b[i], d)) { got = true; }
    }
    return got;
}

static void test_pms(void) {
    PmsParser p; PmsData d; uint8_t f[32];
    memset(&d, 0, sizeof(d));
    pms_init(&p);

    make_frame(f, 131U);
    CHECK(feed(&p, f, 32U, &d));
    CHECK_EQ(d.pm2_5_cf1, 131);
    CHECK_EQ(p.valid_frames, 1);

    /* nhiễu đầu khung: 0x13 0x42 0x42 rồi khung đúng */
    const uint8_t noise[3] = {0x13U, 0x42U, 0x42U};
    CHECK(!feed(&p, noise, 3U, &d));
    make_frame(f, 77U);
    CHECK(feed(&p, f, 32U, &d));
    CHECK_EQ(d.pm2_5_cf1, 77);
    CHECK_EQ(p.valid_frames, 2);

    /* sai checksum */
    make_frame(f, 50U);
    f[31] ^= 1U;
    CHECK(!feed(&p, f, 32U, &d));
    CHECK_EQ(p.checksum_errors, 1);

    /* sai độ dài khung */
    make_frame(f, 50U);
    f[3] = 29U;
    CHECK(!feed(&p, f, 32U, &d));
    CHECK_EQ(p.length_errors, 1);

    /* phục hồi sau lỗi */
    make_frame(f, 9U);
    CHECK(feed(&p, f, 32U, &d));
    CHECK_EQ(d.pm2_5_cf1, 9);
}

/* ---------- SHT31 (HAL giả) ---------- */
static uint8_t g_raw[6];
static bool fake_read(uint8_t a, uint8_t r, uint8_t *d, uint16_t l) { (void)a; (void)r; memcpy(d, g_raw, l); return true; }
static bool fake_write(uint8_t a, uint8_t r, const uint8_t *d, uint16_t l) { (void)a; (void)r; (void)d; (void)l; return true; }

static void test_sht31(void) {
    Sht31Dev dev; Sht31Data out;
    CHECK(sht31_init(&dev, SHT31_I2C_ADDR_PRIMARY, fake_read, fake_write));

    /* vector CRC của datasheet Sensirion: 0xBEEF -> 0x92 */
    const uint8_t good[6] = {0xBEU, 0xEFU, 0x92U, 0xBEU, 0xEFU, 0x92U};
    memcpy(g_raw, good, 6U);
    CHECK(sht31_read_all(&dev, &out));
    CHECK_EQ(out.temp_x100, -4500 + (48879 * 17500) / 65535);
    CHECK_EQ(out.hum_x100, (48879U * 10000U) / 65535U);

    memcpy(g_raw, good, 6U); g_raw[2] ^= 1U;   /* sai CRC kênh nhiệt độ */
    CHECK(!sht31_read_all(&dev, &out));
    memcpy(g_raw, good, 6U); g_raw[5] ^= 1U;   /* sai CRC kênh độ ẩm */
    CHECK(!sht31_read_all(&dev, &out));
}

/* ---------- JSON ---------- */
static void test_json(void) {
    ApiSnapshot s; memset(&s, 0, sizeof(s));
    char buf[512];
    s.pms_ok = true; s.env_ok = true; s.env_src = 1U; s.press_ok = true;
    s.pm_raw = 131; s.pm_filt = 130; s.pm_epa_x10 = 675U; s.pm_ai_x10 = 508U;
    s.aqi = 160U; s.aqi_nc = 143U; s.nc_ok = true;
    s.temp_x100 = -525; s.rh_pct = 80; s.press_pa = 101325U; s.uptime_s = 42U;

    size_t n = api_build_data_json(buf, sizeof(buf), &s);
    CHECK(n > 0U);
    CHECK_EQ(n, strlen(buf));
    CHECK(strstr(buf, "\"temp\":-5.25") != NULL);
    CHECK(strstr(buf, "\"pm_epa\":67.5") != NULL);
    CHECK(strstr(buf, "\"pm_ai\":50.8") != NULL);
    CHECK(strstr(buf, "\"press\":1013.2") != NULL);
    CHECK(strstr(buf, "\"aqi_nc\":143") != NULL);
    CHECK(strstr(buf, "\"nc_ok\":true") != NULL);
    CHECK(strstr(buf, "\"aqi_src\":\"epa\"") != NULL);
    CHECK(buf[0] == '{' && buf[n - 1U] == '}');

    s.temp_x100 = -5;   /* -0.05 phải in là -0.05 */
    api_build_data_json(buf, sizeof(buf), &s);
    CHECK(strstr(buf, "\"temp\":-0.05") != NULL);

    CHECK_EQ(api_build_data_json(buf, 16U, &s), 0);   /* buffer nhỏ: trả 0 */
    CHECK_EQ(api_build_data_json(NULL, 16U, &s), 0);

    ApiDiag g; memset(&g, 0, sizeof(g));
    g.reset_reason = "POWERON"; g.rssi_dbm = -61;
    n = api_build_diag_json(buf, sizeof(buf), &g);
    CHECK(n > 0U);
    CHECK(strstr(buf, "\"rssi\":-61") != NULL);
    CHECK(strstr(buf, "\"reset\":\"POWERON\"") != NULL);
}

/* ---------- Bộ lọc trung vị ---------- */
static void test_filter(void) {
    MedianFilter f; filter_init(&f);
    CHECK_EQ(filter_push(&f, 10), 10);
    CHECK_EQ(filter_push(&f, 20), 20);   /* [10,20] -> phần tử giữa theo count/2 */
    CHECK_EQ(filter_push(&f, 30), 20);
    filter_init(&f);
    for (int i = 0; i < 4; i++) { (void)filter_push(&f, 100); }
    CHECK_EQ(filter_push(&f, 5000), 100);   /* xung nhiễu bị loại */
}

/* ---------- NowCast ---------- */
static void feed_hour(NowcastAcc *a, uint16_t pm, uint32_t start_s, uint32_t secs) {
    for (uint32_t s = 0U; s < secs; s++) { nowcast_add(a, pm, start_s + s); }
}

static void test_nowcast(void) {
    NowcastAcc a; uint16_t v = 0U;
    const uint32_t H = NOWCAST_HOUR_S;

    nowcast_init(&a);
    feed_hour(&a, 100U, 0U, H);
    nowcast_add(&a, 100U, H);            /* đóng giờ 0 */
    CHECK(!nowcast_get_x10(&a, &v));     /* mới 1 giờ: chưa đủ */

    /* hằng số 10.0 trong 3 giờ -> 10.0 */
    nowcast_init(&a);
    feed_hour(&a, 100U, 0U, H);
    feed_hour(&a, 100U, H, H);
    feed_hour(&a, 100U, 2U * H, H);
    nowcast_add(&a, 100U, 3U * H);
    CHECK(nowcast_get_x10(&a, &v));
    CHECK_EQ(v, 100);

    /* tăng đột ngột: 10, 10, 40 -> w = 0.25 bị nâng lên 0.5 -> 27.1 */
    nowcast_init(&a);
    feed_hour(&a, 100U, 0U, H);
    feed_hour(&a, 100U, H, H);
    feed_hour(&a, 400U, 2U * H, H);
    nowcast_add(&a, 400U, 3U * H);
    CHECK(nowcast_get_x10(&a, &v));
    CHECK_EQ(v, 271);

    /* giờ có độ phủ thấp (1000 giây) bị coi là không hợp lệ */
    nowcast_init(&a);
    feed_hour(&a, 100U, 0U, H);
    feed_hour(&a, 100U, H, 1000U);
    feed_hour(&a, 100U, 2U * H, 1000U);
    nowcast_add(&a, 100U, 3U * H);
    CHECK(!nowcast_get_x10(&a, &v));

    /* mất dữ liệu nhiều giờ: 3 giờ gần nhất đều trống */
    nowcast_init(&a);
    feed_hour(&a, 100U, 0U, H);
    nowcast_add(&a, 100U, 5U * H);
    CHECK(!nowcast_get_x10(&a, &v));
}

int main(void) {
    test_aqi();
    test_pm_correct();
    test_pms();
    test_sht31();
    test_json();
    test_filter();
    test_nowcast();
    printf("%d kiem tra, %d loi\n", g_run, g_fail);
    return (g_fail == 0) ? 0 : 1;
}
