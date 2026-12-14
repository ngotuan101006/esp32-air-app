#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <time.h>
#include <ctype.h>
#include <esp_task_wdt.h>
#include <esp_system.h>
#include <esp_timer.h>
#include "web_ui.h"
#include "secrets.h"

// ================= TÙY CHỌN MQTT / EMQX CLOUD TLS =================
// 0: tắt. 1: bật, cần cài thư viện "PubSubClient" (Nick O'Leary)
#define MQTT_ENABLE   1

#if MQTT_ENABLE
  #include <WiFiClientSecure.h>
  #include <PubSubClient.h>
  #ifndef MQTT_HOST
    #define MQTT_HOST "k281fd27.ala.asia-southeast1.emqxsl.com"
  #endif
  #ifndef MQTT_PORT
    #define MQTT_PORT 8883
  #endif
  #ifndef MQTT_USER
    #define MQTT_USER "esp32_air"
  #endif
  #ifndef MQTT_PASS
    #define MQTT_PASS "10102006"
  #endif
#endif

extern "C" {
  #include "pms.h"
  #include "bme280.h"
  #include "sht31.h"
  #include "oled.h"
  #include "filter.h"
  #include "pm_correct.h"
  #include "aqi.h"
  #include "nowcast.h"
  #include "insight.h"
  #include "api_json.h"
}

// ================= CẤU HÌNH CHÂN PHẦN CỨNG ESP32-S3 =================
#define PMS_RX_PIN    18  // Nối với chân TX của PMS5003
#define PMS_TX_PIN    17  // Nối với chân RX của PMS5003 (không bắt buộc)
#define I2C_SDA_PIN   8   // SDA chung của SHT31, BMP280 và OLED
#define I2C_SCL_PIN   10  // SCL chung của SHT31, BMP280 và OLED
#define BUZZER_PIN    4   // Cực dương (+) của còi chủ động
#define BOOT_BTN_PIN  0   // Nút BOOT: chuyển trang OLED

// 0: AQI và còi tính từ PM2.5 theo công thức EPA (mặc định, đã công bố).
// 1: tính từ mô hình hồi quy. Chỉ đặt 1 khi thí nghiệm E2 cho thấy mô hình tốt hơn EPA ở nơi đặt thiết bị.
#define AQI_USE_AI    0

static const unsigned long PMS_TIMEOUT_MS      = 5000UL;
static const unsigned long ENV_TIMEOUT_MS      = 10000UL;
static const unsigned long ENV_PERIOD_MS       = 2000UL;
static const unsigned long I2C_RETRY_MS        = 10000UL;
static const unsigned long WIFI_RETRY_MS       = 15000UL;
static const unsigned long BTN_DEBOUNCE_MS     = 50UL;
static const unsigned long OLED_PERIOD_MS      = 1000UL;
static const unsigned long PUBLISH_PERIOD_MS   = 1000UL;
static const unsigned long PMS_WARMUP_MS       = 30000UL;
static const unsigned long REF_SYNC_OK_MS      = 3600000UL; // Đồng bộ mỗi 1 giờ khi thành công
static const unsigned long REF_SYNC_RETRY_MS   = 300000UL;  // Thử lại sau 5 phút nếu thất bại
static const uint8_t       PMS_BYTES_PER_LOOP  = 128U;
static const uint16_t AQI_ALARM_ON             = 100U;
static const uint16_t AQI_ALARM_OFF            = 90U;
static const uint16_t AQI_NIGHT_ALARM_ON       = 200U;      // Ban đêm chỉ báo động khi ô nhiễm nặng/khói cháy (>200)
static const uint16_t AQI_NIGHT_ALARM_OFF      = 180U;
static const uint32_t WDT_TIMEOUT_S            = 10U;
static const int32_t  RH_FALLBACK              = 65;
static const int32_t  RH_LOW_CONF_THRESH       = 85;
static const long     GMT_OFFSET_SEC           = 7L * 3600L;

enum ConfCode : uint8_t { CONF_OK = 0, CONF_RH_HIGH = 1, CONF_RH_ASSUMED = 2 };
enum EnvSource : uint8_t { ENV_NONE = 0, ENV_SHT31 = 1, ENV_BME280 = 2 };

static WebServer server(80);

// ================= ĐỐI TƯỢNG MODULE (chỉ SensorTask dùng sau setup) =================
static PmsParser    pmsParser;
static PmsData      pmsData;
static Sht31Dev     shtDev;
static Sht31Data    shtData;
static Bme280Dev    bmpDev;
static Bme280Data   bmpData;
static OledDev      oledDev;
static MedianFilter pmFilter;
static NowcastAcc   nowAcc;
static TrendAcc     trendAcc;

// ================= DỮ LIỆU DÙNG CHUNG GIỮA 2 CORE =================
struct SystemState {
  int32_t  pm25_raw      = 0;
  int32_t  pm25_filtered = 0;
  uint16_t pm1_cf1       = 0;   // PM1.0 và PM10 của khung PMS gần nhất (cf_1), dùng để gợi ý nguồn bụi
  uint16_t pm10_cf1      = 0;
  uint16_t pm25_epa_x10  = 0;
  uint16_t pm25_ai_x10   = 0;
  uint16_t pm25_nc_x10   = 0;   // Nồng độ PM2.5 theo NowCast 12h (*10)
  uint16_t aqi           = 0;
  uint16_t aqi_nowcast   = 0;
  bool     nowcast_valid = false;
  bool     rising_fast   = false;  // Bụi đang tăng nhanh trong ~3 phút gần nhất
  int32_t  trend_delta_x10 = 0;
  uint8_t  src_hint      = 0;      // SourceHint (gợi ý nguồn bụi, chưa kiểm chứng)
  int32_t  temp_x100     = 0;
  int32_t  rh_pct        = 0;
  int32_t  sht_temp_x100 = 0;
  int32_t  sht_rh_pct    = 0;
  int32_t  bme_temp_x100 = 0;
  int32_t  bme_rh_pct    = 0;
  bool     bme_has_rh    = false;
  bool     env_valid     = false;
  uint8_t  env_src       = ENV_NONE;
  uint32_t press_pa      = 0;
  bool     alarm_active  = false;
  bool     night_mute    = false;
  uint8_t  conf          = CONF_OK;
  bool     warmup        = true;
  bool     has_pms       = false;
  bool     has_sht       = false;
  bool     sht_valid     = false;
  bool     has_bmp       = false;
  bool     bmp_valid     = false;
  bool     has_oled      = false;
  uint8_t  oled_page     = 0;
  uint32_t pms_frames    = 0;
  uint32_t pms_cks_err   = 0;
  uint32_t pms_len_err   = 0;
  uint32_t loop_us_max   = 0;
  uint32_t oled_us_max   = 0;
  uint32_t sensor_stack_free = 0;
};

struct RefStationData {
  bool     valid         = false;
  uint16_t pm25_x10      = 0;
  char     time_str[20]  = "--:--";
};

static SystemState sys;
static RefStationData refData;
static SemaphoreHandle_t stateMutex = NULL;

// ================= LỚP CẦU NỐI I2C (HAL) =================
static bool isSht31(uint8_t addr) {
  return (addr == SHT31_I2C_ADDR_PRIMARY) || (addr == SHT31_I2C_ADDR_SECONDARY);
}

static bool esp32_i2c_read(uint8_t dev_addr, uint8_t reg_addr, uint8_t *data, uint16_t len) {
  if (isSht31(dev_addr)) {
    vTaskDelay(pdMS_TO_TICKS(SHT31_MEAS_DELAY_MS));
  } else {
    Wire.beginTransmission(dev_addr);
    Wire.write(reg_addr);
    if (Wire.endTransmission(false) != 0) return false;
  }

  const size_t received = Wire.requestFrom(dev_addr, static_cast<size_t>(len));
  if (received != len) return false;

  for (uint16_t i = 0; i < len; i++) {
    data[i] = static_cast<uint8_t>(Wire.read());
  }
  return true;
}

static bool esp32_i2c_write(uint8_t dev_addr, uint8_t reg_addr, const uint8_t *data, uint16_t len) {
  Wire.beginTransmission(dev_addr);
  Wire.write(reg_addr);
  const bool queued = (Wire.write(data, len) == len);
  const bool sent = (Wire.endTransmission(true) == 0);
  return queued && sent;
}

static bool initSht() {
  const bool ok = sht31_init(&shtDev, SHT31_I2C_ADDR_PRIMARY, esp32_i2c_read, esp32_i2c_write) ||
                  sht31_init(&shtDev, SHT31_I2C_ADDR_SECONDARY, esp32_i2c_read, esp32_i2c_write);
  if (ok) vTaskDelay(pdMS_TO_TICKS(2));
  return ok;
}

static bool initBmp() {
  return bme280_init(&bmpDev, BME280_I2C_ADDR_PRIMARY, esp32_i2c_read, esp32_i2c_write) ||
         bme280_init(&bmpDev, BME280_I2C_ADDR_SECONDARY, esp32_i2c_read, esp32_i2c_write);
}

static bool initOled() {
  return oled_init(&oledDev, OLED_I2C_ADDR, esp32_i2c_write);
}

// ================= CHỌN NGUỒN NHIỆT ĐỘ, ĐỘ ẨM =================
static void selectEnv(SystemState &s) {
  if (s.sht_valid) {
    s.temp_x100 = s.sht_temp_x100;
    s.rh_pct    = s.sht_rh_pct;
    s.env_valid = true;
    s.env_src   = ENV_SHT31;
  } else if (s.bmp_valid && s.bme_has_rh) {
    s.temp_x100 = s.bme_temp_x100;
    s.rh_pct    = s.bme_rh_pct;
    s.env_valid = true;
    s.env_src   = ENV_BME280;
  } else {
    s.env_valid = false;
    s.env_src   = ENV_NONE;
  }
}

// ================= KIỂM TRA GIỜ NGỦ (CHỈ TIN CẬY KHI ĐÃ ĐỒNG BỘ NTP) =================
static bool checkNightMute() {
  time_t nowSec = 0;
  time(&nowSec);
  struct tm ti;
  if (localtime_r(&nowSec, &ti) == NULL) return false;
  if (ti.tm_year < 120) return false; // Chưa đồng bộ NTP (năm < 2020) -> không tắt còi
  return (ti.tm_hour >= 22) || (ti.tm_hour < 6);
}

// ================= THUẬT TOÁN (CORE 1) =================
static void runAlgorithms(SystemState &s, unsigned long now, unsigned long resumeMs) {
  s.warmup     = ((now - resumeMs) < PMS_WARMUP_MS);
  s.night_mute = checkNightMute();

  if (s.has_pms) {
    int32_t rh = RH_FALLBACK;
    if (s.env_valid) {
      rh     = s.rh_pct;
      s.conf = (s.rh_pct > RH_LOW_CONF_THRESH) ? CONF_RH_HIGH : CONF_OK;
    } else {
      s.conf = CONF_RH_ASSUMED;
    }
    s.pm25_epa_x10 = epa_correct_x10(s.pm25_filtered, rh);
    s.pm25_ai_x10  = ml_correct_x10(s.pm25_filtered, rh);
    s.aqi          = calc_us_aqi_from_x10(AQI_USE_AI ? s.pm25_ai_x10 : s.pm25_epa_x10);

    if (s.warmup) {
      s.alarm_active = false;
    } else {
      const uint16_t onTh  = s.night_mute ? AQI_NIGHT_ALARM_ON  : AQI_ALARM_ON;
      const uint16_t offTh = s.night_mute ? AQI_NIGHT_ALARM_OFF : AQI_ALARM_OFF;
      s.alarm_active = s.alarm_active ? (s.aqi > offTh) : (s.aqi > onTh);
    }
  } else {
    s.alarm_active = false;
    s.conf         = CONF_OK;
  }
  digitalWrite(BUZZER_PIN, s.alarm_active ? HIGH : LOW);
}

// ================= OLED (CORE 1) =================
static const char *aqiLevelText(uint16_t aqi) {
  if (aqi <= 50U)  return "TOT";
  if (aqi <= 100U) return "TRUNG BINH";
  if (aqi <= 150U) return "KEM (NHAY CAM)";
  if (aqi <= 200U) return "XAU";
  if (aqi <= 300U) return "RAT XAU";
  return "NGUY HAI";
}

static void fmtX10(char *out, size_t cap, int32_t v10) {
  const int32_t a = (v10 < 0) ? -v10 : v10;
  snprintf(out, cap, "%s%ld.%ld", (v10 < 0) ? "-" : "", static_cast<long>(a / 10), static_cast<long>(a % 10));
}

static void updateOledScreen(SystemState &s) {
  if (!s.has_oled) return;

  oled_clear(&oledDev);
  char line[24];
  char a[12];
  char b[12];

  if (!s.has_pms) {
    oled_draw_string(&oledDev, 0, 18, "CHUA CO DU LIEU PMS");
  } else if (s.oled_page == 0) {
    oled_draw_string(&oledDev, 0, 0, "TRAM QUAN TRAC KK");
    fmtX10(a, sizeof(a), AQI_USE_AI ? s.pm25_ai_x10 : s.pm25_epa_x10);
    snprintf(line, sizeof(line), "PM25 %s: %s", AQI_USE_AI ? "AI" : "EPA", a);
    oled_draw_string(&oledDev, 0, 18, line);
    snprintf(line, sizeof(line), "US AQI : %u", static_cast<unsigned>(s.aqi));
    oled_draw_string(&oledDev, 0, 34, line);
    if (s.warmup) {
      oled_draw_string(&oledDev, 0, 52, "KHOI DONG PMS...");
    } else if (s.alarm_active) {
      oled_draw_string(&oledDev, 0, 52, "CANH BAO: O NHIEM!");
    } else if (s.rising_fast) {
      oled_draw_string(&oledDev, 0, 52, "BUI DANG TANG NHANH");
    } else if (s.night_mute) {
      oled_draw_string(&oledDev, 0, 52, "DEM: COI >200 MOI KEU");
    } else if (s.conf == CONF_RH_HIGH) {
      oled_draw_string(&oledDev, 0, 52, "RH>85%: KEM TIN CAY");
    } else if (s.conf == CONF_RH_ASSUMED) {
      oled_draw_string(&oledDev, 0, 52, "RH GIA DINH 65%");
    } else {
      snprintf(line, sizeof(line), "MUC: %s", aqiLevelText(s.aqi));
      oled_draw_string(&oledDev, 0, 52, line);
    }
  } else {
    fmtX10(a, sizeof(a), s.pm25_ai_x10);
    fmtX10(b, sizeof(b), s.pm25_epa_x10);
    snprintf(line, sizeof(line), "AI:%s EPA:%s", a, b);
    oled_draw_string(&oledDev, 0, 0, line);
    snprintf(line, sizeof(line), "RAW:%ld LOC:%ld", static_cast<long>(s.pm25_raw), static_cast<long>(s.pm25_filtered));
    oled_draw_string(&oledDev, 0, 16, line);
    if (s.env_valid) {
      fmtX10(a, sizeof(a), (s.temp_x100 + ((s.temp_x100 >= 0) ? 5 : -5)) / 10);
      snprintf(line, sizeof(line), "T:%sC RH:%ld%%", a, static_cast<long>(s.rh_pct));
      oled_draw_string(&oledDev, 0, 34, line);
    } else {
      oled_draw_string(&oledDev, 0, 34, "RH GIA DINH 65%");
    }
    if (s.bmp_valid) {
      snprintf(line, sizeof(line), "P: %lu HPA", static_cast<unsigned long>((s.press_pa + 50UL) / 100UL));
      oled_draw_string(&oledDev, 0, 50, line);
    } else {
      oled_draw_string(&oledDev, 0, 50, "P: -- HPA");
    }
  }

  s.has_oled = oled_flush(&oledDev);
}

// ================= TASK CORE 1: CẢM BIẾN, CÒI, OLED =================
static void sensorTask(void *pvParameters) {
  (void)pvParameters;
  if (esp_task_wdt_add(NULL) != ESP_OK) {
    Serial.println("[ERR] Khong dang ky duoc watchdog cho SensorTask");
  }

  SystemState local;
  xSemaphoreTake(stateMutex, portMAX_DELAY);
  local = sys;
  xSemaphoreGive(stateMutex);

  unsigned long lastEnvReadMs = 0, lastRetryMs = 0, lastBtnMs = 0, lastOledMs = 0, lastPubMs = 0;
  unsigned long lastPmsMs = 0, lastShtOkMs = 0, lastBmpOkMs = 0, pmsResumeMs = 0;
  bool lastBtnDown = false;
  bool needPublish = false;

  for (;;) {
    const uint32_t loopStartUs = micros();
    esp_task_wdt_reset();
    bool needUpdate  = false;
    bool gotFrame    = false;
    bool pageChanged = false;

    // 1. Đọc UART PMS5003
    for (uint8_t n = 0; (n < PMS_BYTES_PER_LOOP) && (Serial2.available() > 0); n++) {
      const uint8_t byte_in = static_cast<uint8_t>(Serial2.read());
      if (pms_parse_byte(&pmsParser, byte_in, &pmsData)) {
        if (!local.has_pms) { pmsResumeMs = millis(); }
        local.has_pms       = true;
        lastPmsMs           = millis();
        local.pm25_raw      = pmsData.pm2_5_cf1;
        local.pm1_cf1       = pmsData.pm1_0_cf1;
        local.pm10_cf1      = pmsData.pm10_cf1;
        local.pm25_filtered = filter_push(&pmFilter, pmsData.pm2_5_cf1);
        needUpdate = true;
        gotFrame   = true;
      }
    }

    const unsigned long now = millis();

    // 2. Đọc SHT31 và BMP280 định kỳ
    if (now - lastEnvReadMs >= ENV_PERIOD_MS) {
      lastEnvReadMs = now;

      if (local.has_sht && sht31_read_all(&shtDev, &shtData)) {
        local.sht_temp_x100 = shtData.temp_x100;
        local.sht_rh_pct    = static_cast<int32_t>((shtData.hum_x100 + 50U) / 100U);
        local.sht_valid     = true;
        lastShtOkMs = now;
      }
      if (local.sht_valid && (now - lastShtOkMs > ENV_TIMEOUT_MS)) {
        local.sht_valid = false;
      }

      if (local.has_bmp && bme280_read_all(&bmpDev, &bmpData)) {
        local.press_pa   = bmpData.press_pa;
        local.bme_has_rh = bmpDev.is_bme280;
        if (bmpDev.is_bme280) {
          local.bme_temp_x100 = bmpData.temp_x100;
          local.bme_rh_pct    = static_cast<int32_t>((bmpData.hum_x1024 + 512U) / 1024U);
        }
        local.bmp_valid = true;
        lastBmpOkMs = now;
      }
      if (local.bmp_valid && (now - lastBmpOkMs > ENV_TIMEOUT_MS)) {
        local.bmp_valid = false;
      }
      selectEnv(local);
      needUpdate = true;
    }

    // 3. Thử kết nối lại thiết bị I2C bị mất
    if (now - lastRetryMs >= I2C_RETRY_MS) {
      lastRetryMs = now;
      if (!local.sht_valid) local.has_sht  = initSht();
      if (!local.bmp_valid) local.has_bmp  = initBmp();
      if (!local.has_oled)  local.has_oled = initOled();
    }

    // 4. Mất dữ liệu PMS: xóa bộ lọc và lịch sử xu hướng
    if (local.has_pms && (now - lastPmsMs > PMS_TIMEOUT_MS)) {
      local.has_pms     = false;
      local.rising_fast = false;
      local.src_hint    = 0;
      filter_init(&pmFilter);
      trend_init(&trendAcc);
      needUpdate = true;
    }

    // 5. Nút BOOT chuyển trang OLED
    const bool btnDown = (digitalRead(BOOT_BTN_PIN) == LOW);
    if (btnDown && !lastBtnDown && (now - lastBtnMs > BTN_DEBOUNCE_MS)) {
      lastBtnMs = now;
      local.oled_page = static_cast<uint8_t>((local.oled_page + 1U) % 2U);
      pageChanged = true;
    }
    lastBtnDown = btnDown;

    // 6. Chạy thuật toán
    if (needUpdate) {
      runAlgorithms(local, now, pmsResumeMs);
      if (gotFrame && local.has_pms && !local.warmup) {
        const uint32_t sec = static_cast<uint32_t>(esp_timer_get_time() / 1000000LL);
        const uint16_t pmCorr = AQI_USE_AI ? local.pm25_ai_x10 : local.pm25_epa_x10;

        nowcast_add(&nowAcc, pmCorr, sec);
        uint16_t nc = 0;
        local.nowcast_valid = nowcast_get_x10(&nowAcc, &nc);
        local.pm25_nc_x10   = local.nowcast_valid ? nc : 0U;
        local.aqi_nowcast   = local.nowcast_valid ? calc_us_aqi_from_x10(nc) : 0U;

        trend_add(&trendAcc, pmCorr, sec);
        const TrendInfo ti = trend_get(&trendAcc);
        local.rising_fast     = ti.ready && ti.rising;
        local.trend_delta_x10 = ti.ready ? ti.delta_x10 : 0;
        local.src_hint = source_hint(local.pm1_cf1,
                                     static_cast<uint16_t>((local.pm25_raw < 0) ? 0 : local.pm25_raw),
                                     local.pm10_cf1,
                                     local.env_valid ? local.rh_pct : RH_FALLBACK,
                                     local.rising_fast);
      }
      needPublish = true;
    }
    if (pageChanged || (now - lastOledMs >= OLED_PERIOD_MS)) {
      lastOledMs = now;
      const uint32_t t0 = micros();
      updateOledScreen(local);
      const uint32_t dt = micros() - t0;
      if (dt > local.oled_us_max) local.oled_us_max = dt;
      needPublish = true;
    }
    if (now - lastPubMs >= PUBLISH_PERIOD_MS) {
      lastPubMs = now;
      local.pms_frames  = pmsParser.valid_frames;
      local.pms_cks_err = pmsParser.checksum_errors;
      local.pms_len_err = pmsParser.length_errors;
      local.sensor_stack_free = static_cast<uint32_t>(uxTaskGetStackHighWaterMark(NULL)) * sizeof(StackType_t);
      needPublish = true;
    }

    const uint32_t loopUs = micros() - loopStartUs;
    if (loopUs > local.loop_us_max) local.loop_us_max = loopUs;

    if (needPublish && (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(10)) == pdTRUE)) {
      sys = local;
      xSemaphoreGive(stateMutex);
      needPublish = false;
    }

    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

// ================= ĐỒNG BỘ TRẠM CHUẨN (HTTP NHẸ, KHÔNG TLS) =================
static uint16_t vnAqiToPm25X10(float aqi) {
  if (aqi <= 0.0f)   return 0U;
  if (aqi <= 50.0f)  return static_cast<uint16_t>((aqi * 25.0f / 50.0f) * 10.0f + 0.5f);
  if (aqi <= 100.0f) return static_cast<uint16_t>((25.0f + (aqi - 50.0f) * 25.0f / 50.0f) * 10.0f + 0.5f);
  if (aqi <= 150.0f) return static_cast<uint16_t>((50.0f + (aqi - 100.0f) * 30.0f / 50.0f) * 10.0f + 0.5f);
  if (aqi <= 200.0f) return static_cast<uint16_t>((80.0f + (aqi - 150.0f) * 70.0f / 50.0f) * 10.0f + 0.5f);
  if (aqi <= 300.0f) return static_cast<uint16_t>((150.0f + (aqi - 200.0f) * 100.0f / 100.0f) * 10.0f + 0.5f);
  if (aqi <= 400.0f) return static_cast<uint16_t>((250.0f + (aqi - 300.0f) * 100.0f / 100.0f) * 10.0f + 0.5f);
  if (aqi <= 500.0f) return static_cast<uint16_t>((350.0f + (aqi - 400.0f) * 150.0f / 100.0f) * 10.0f + 0.5f);
  return 5000U;
}

static bool isHHMM(const char *t) {
  return isdigit(static_cast<unsigned char>(t[0])) && isdigit(static_cast<unsigned char>(t[1])) && (t[2] == ':') &&
         isdigit(static_cast<unsigned char>(t[3])) && isdigit(static_cast<unsigned char>(t[4])) && (t[5] == '\0');
}

static bool fetchRefStation() {
  if (WiFi.status() != WL_CONNECTED) return false;

  HTTPClient http;
  http.setConnectTimeout(1500);
  http.setTimeout(1500);

  const char *url = "http://tedp.vn:8000/api/aqi_hour/search/findByStationIdOrderByGetTimeDesc?stationId=32481806727101955692134278002&size=1";
  if (!http.begin(url)) return false;

  bool success = false;
  const int code = http.GET();
  if (code == 200) {
    const int sz = http.getSize();
    if (sz > 8192) {
      http.end();
      return false;
    }
    String payload = http.getString();
    const int pmIdx = payload.indexOf("\"PM205\"");
    if (pmIdx > 0) {
      const int colon = payload.indexOf(':', pmIdx);
      if (colon > 0) {
        const float vnAqi = payload.substring(colon + 1, colon + 14).toFloat();
        if (vnAqi > 0.0f && vnAqi <= 500.0f) {
          RefStationData nextRef;
          nextRef.valid    = true;
          nextRef.pm25_x10 = vnAqiToPm25X10(vnAqi);

          const int tIdx = payload.indexOf("\"getTime\"");
          if (tIdx > 0) {
            const int q1 = payload.indexOf('\"', tIdx + 9);
            const int q2 = payload.indexOf('\"', q1 + 1);
            if (q1 > 0 && q2 > q1 + 16) {
              String ts = payload.substring(q1 + 12, q1 + 17);
              if (isHHMM(ts.c_str())) {
                snprintf(nextRef.time_str, sizeof(nextRef.time_str), "%s", ts.c_str());
              }
            }
          }

          if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
            refData = nextRef;
            xSemaphoreGive(stateMutex);
            success = true;
            Serial.printf("[REF] Tram Giai Phong (%s): PM2.5 = %.1f ug/m3\n",
                          nextRef.time_str, nextRef.pm25_x10 / 10.0f);
          }
        }
      }
    }
  }
  http.end();
  return success;
}

// ================= WEB SERVER (CORE 0) =================
static const char *resetReasonText() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:  return "POWERON";
    case ESP_RST_SW:       return "SOFTWARE";
    case ESP_RST_PANIC:    return "PANIC";
    case ESP_RST_INT_WDT:  return "INT_WDT";
    case ESP_RST_TASK_WDT: return "TASK_WDT";
    case ESP_RST_WDT:      return "WDT";
    case ESP_RST_BROWNOUT: return "BROWNOUT";
    case ESP_RST_DEEPSLEEP:return "DEEPSLEEP";
    default:               return "OTHER";
  }
}

static bool copyState(SystemState &out) {
  if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(20)) != pdTRUE) return false;
  out = sys;
  xSemaphoreGive(stateMutex);
  return true;
}

// Dùng chung cho /api/data và MQTT
static size_t buildDataJson(const SystemState &snap, char *buf, size_t cap) {
  ApiSnapshot api = {};
  api.pms_ok      = snap.has_pms;
  api.env_ok      = snap.env_valid;
  api.env_src     = snap.env_src;
  api.press_ok    = snap.bmp_valid;
  api.warmup      = snap.warmup;
  api.alarm       = snap.alarm_active;
  api.conf        = snap.conf;
  api.aqi_from_ai = (AQI_USE_AI != 0);
  api.pm_raw      = snap.pm25_raw;
  api.pm_filt     = snap.pm25_filtered;
  api.pm_epa_x10  = snap.pm25_epa_x10;
  api.pm_ai_x10   = snap.pm25_ai_x10;
  api.aqi         = snap.aqi;
  api.pm_nc_x10   = snap.pm25_nc_x10;
  api.aqi_nc      = snap.aqi_nowcast;
  api.nc_ok       = snap.nowcast_valid;
  api.rising      = snap.rising_fast;
  api.rise_x10    = snap.trend_delta_x10;
  api.src         = snap.src_hint;
  api.temp_x100   = snap.temp_x100;
  api.rh_pct      = snap.rh_pct;
  api.press_pa    = snap.press_pa;
  api.uptime_s    = static_cast<uint32_t>(esp_timer_get_time() / 1000000LL);
  return api_build_data_json(buf, cap, &api);
}

static void handleRoot() {
  server.send_P(200, "text/html", INDEX_HTML);
}

static void handleApiData() {
  SystemState snap;
  if (!copyState(snap)) {
    server.send(503, "text/plain", "busy");
    return;
  }

  char json[512];
  const size_t n = buildDataJson(snap, json, sizeof(json));
  if (n < 2U) {
    server.send(500, "text/plain", "json");
    return;
  }
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

static void handleApiExt() {
  RefStationData rSnap;
  bool muteSnap = false;
  if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
    rSnap    = refData;
    muteSnap = sys.night_mute;
    xSemaphoreGive(stateMutex);
  }

  char timeBuf[16] = "";
  time_t nowSec = 0;
  time(&nowSec);
  struct tm ti;
  if (localtime_r(&nowSec, &ti) != NULL && ti.tm_year >= 120) {
    snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", ti.tm_hour, ti.tm_min);
  }

  char json[192];
  snprintf(json, sizeof(json),
           "{\"ref_ok\":%s,\"ref_pm\":%u.%u,\"ref_time\":\"%s\",\"night_mute\":%s,\"time_str\":\"%s\"}",
           rSnap.valid ? "true" : "false",
           static_cast<unsigned>(rSnap.pm25_x10 / 10U),
           static_cast<unsigned>(rSnap.pm25_x10 % 10U),
           rSnap.time_str,
           muteSnap ? "true" : "false",
           timeBuf);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

static void handleApiDiag() {
  SystemState snap;
  if (!copyState(snap)) {
    server.send(503, "text/plain", "busy");
    return;
  }

  ApiDiag d = {};
  d.uptime_s          = static_cast<uint32_t>(esp_timer_get_time() / 1000000LL);
  d.pms_frames        = snap.pms_frames;
  d.pms_cks_err       = snap.pms_cks_err;
  d.pms_len_err       = snap.pms_len_err;
  d.loop_us_max       = snap.loop_us_max;
  d.oled_us_max       = snap.oled_us_max;
  d.sensor_stack_free = snap.sensor_stack_free;
  d.net_stack_free    = static_cast<uint32_t>(uxTaskGetStackHighWaterMark(NULL)) * sizeof(StackType_t);
  d.heap_free         = ESP.getFreeHeap();
  d.heap_min          = ESP.getMinFreeHeap();
  d.rssi_dbm          = (WiFi.status() == WL_CONNECTED) ? WiFi.RSSI() : 0;
  d.reset_reason      = resetReasonText();

  char json[384];
  if (api_build_diag_json(json, sizeof(json), &d) == 0U) {
    server.send(500, "text/plain", "json");
    return;
  }
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

static void handleNotFound() {
  server.send(404, "text/plain", "not found");
}

// ================= MQTT + EMQX CLOUD TLS =================
#if MQTT_ENABLE
static const unsigned long MQTT_PUBLISH_MS = 5000UL;   // Đẩy dữ liệu lên Cloud mỗi 5 giây
static const unsigned long MQTT_RETRY_MS   = 15000UL;

static WiFiClientSecure mqttNet;
static PubSubClient     mqtt(mqttNet);
static char mqttId[24];
static char topicState[56];
static char topicStatus[56];

static void mqttSetupIds() {
  uint8_t mac[6] = {0};
  WiFi.macAddress(mac);
  snprintf(mqttId, sizeof(mqttId), "airstation_%02X%02X%02X", mac[3], mac[4], mac[5]);
  // Topic cố định để dễ cấu hình trên app điện thoại
  snprintf(topicState, sizeof(topicState), "esp32_air/state");
  snprintf(topicStatus, sizeof(topicStatus), "esp32_air/status");
}

static void mqttTick(unsigned long now) {
  static unsigned long lastTry = 0;
  static unsigned long lastPub = 0;
  static bool inited = false;

  if (WiFi.status() != WL_CONNECTED) return;

  if (!inited) {
    mqttSetupIds();
    mqttNet.setInsecure(); // Kết nối TLS cổng 8883 không cần nạp file chứng chỉ CA
    mqtt.setServer(MQTT_HOST, MQTT_PORT);
    mqtt.setBufferSize(1024);
    mqtt.setKeepAlive(60);
    mqtt.setSocketTimeout(4);
    lastTry = now - MQTT_RETRY_MS;
    inited = true;
  }

  if (!mqtt.connected()) {
    if (now - lastTry < MQTT_RETRY_MS) return;
    lastTry = now;
    const char *user = (MQTT_USER[0] != '\0') ? MQTT_USER : NULL;
    const char *pass = (MQTT_USER[0] != '\0') ? MQTT_PASS : NULL;
    esp_task_wdt_delete(NULL);
    const bool ok = mqtt.connect(mqttId, user, pass, topicStatus, 0, true, "offline");
    if (ok) {
      mqtt.publish(topicStatus, "online", true);
      Serial.println("[MQTT] Da ket noi EMQX Cloud TLS thanh cong!");
    } else {
      Serial.printf("[MQTT] Ket noi that bai, ma loi %d\n", mqtt.state());
    }
    esp_task_wdt_add(NULL);
    return;
  }

  mqtt.loop();

  if (now - lastPub >= MQTT_PUBLISH_MS) {
    lastPub = now;
    SystemState snap;
    if (copyState(snap) && snap.has_pms) {
      char json[512];
      if (buildDataJson(snap, json, sizeof(json)) > 1U) {
        mqtt.publish(topicState, json, true);
      }
    }
  }
}
#endif  // MQTT_ENABLE

static void networkTask(void *pvParameters) {
  (void)pvParameters;
  if (esp_task_wdt_add(NULL) != ESP_OK) {
    Serial.println("[ERR] Khong dang ky duoc watchdog cho NetworkTask");
  }
  bool wifiReported  = false;
  bool ntpStarted    = false;
  unsigned long lastReconnectMs = millis();
  unsigned long nextRefSyncMs   = 0;

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  server.on("/", handleRoot);
  server.on("/api/data", handleApiData);
  server.on("/api/ext", handleApiExt);
  server.on("/api/diag", handleApiDiag);
  server.onNotFound(handleNotFound);
  server.begin();

  for (;;) {
    esp_task_wdt_reset();
    server.handleClient();

    const unsigned long now = millis();

    if (WiFi.status() == WL_CONNECTED) {
      if (!wifiReported) {
        wifiReported = true;
        Serial.print("[OK] WebServer: http://");
        Serial.println(WiFi.localIP());
        if (!ntpStarted) {
          configTime(GMT_OFFSET_SEC, 0, "pool.ntp.org", "time.nist.gov");
          ntpStarted = true;
        }
        nextRefSyncMs = now + 8000UL;
      }

      if (static_cast<long>(now - nextRefSyncMs) >= 0) {
        esp_task_wdt_delete(NULL);
        const bool ok = fetchRefStation();
        esp_task_wdt_add(NULL);
        esp_task_wdt_reset();
        nextRefSyncMs = millis() + (ok ? REF_SYNC_OK_MS : REF_SYNC_RETRY_MS);
      }

#if MQTT_ENABLE
      mqttTick(now);
#endif
    } else {
      wifiReported = false;
      if (now - lastReconnectMs > WIFI_RETRY_MS) {
        lastReconnectMs = now;
        WiFi.disconnect();
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
      }
    }

    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

// ================= KHỞI TẠO =================
static void initWatchdog() {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
  esp_task_wdt_config_t cfg = {};
  cfg.timeout_ms = WDT_TIMEOUT_S * 1000U;
  cfg.idle_core_mask = 1U << 0;
  cfg.trigger_panic = true;
  esp_err_t err = esp_task_wdt_reconfigure(&cfg);
  if (err == ESP_ERR_INVALID_STATE) err = esp_task_wdt_init(&cfg);
#else
  const esp_err_t err = esp_task_wdt_init(WDT_TIMEOUT_S, true);
#endif
  if (err != ESP_OK) {
    Serial.printf("[ERR] Watchdog: %s\n", esp_err_to_name(err));
  }
}

void setup() {
  Serial.begin(115200);
  Serial.printf("[BOOT] Ly do khoi dong: %s\n", resetReasonText());
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  pinMode(BOOT_BTN_PIN, INPUT_PULLUP);

  initWatchdog();

  stateMutex = xSemaphoreCreateMutex();
  configASSERT(stateMutex != NULL);

  filter_init(&pmFilter);
  nowcast_init(&nowAcc);
  trend_init(&trendAcc);
  pms_init(&pmsParser);
  Serial2.setRxBufferSize(512);
  Serial2.begin(9600, SERIAL_8N1, PMS_RX_PIN, PMS_TX_PIN);

  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  Wire.setClock(400000);
  Wire.setTimeOut(50);

  sys.has_sht = initSht();
  Serial.println(sys.has_sht ? "[OK] SHT31" : "[WARN] Chua tim thay SHT31 (se dung do am cua BME280 neu co)");
  sys.has_bmp = initBmp();
  Serial.println(sys.has_bmp ? "[OK] BMP280/BME280 (ap suat)" : "[WARN] Chua tim thay cam bien ap suat");
  sys.has_oled = initOled();
  Serial.println(sys.has_oled ? "[OK] OLED" : "[WARN] Chua tim thay OLED");

  BaseType_t ok = xTaskCreatePinnedToCore(sensorTask, "SensorTask", 6144, NULL, 2, NULL, 1);
  configASSERT(ok == pdPASS);
  ok = xTaskCreatePinnedToCore(networkTask, "NetworkTask", 16384, NULL, 1, NULL, 0);
  configASSERT(ok == pdPASS);
}

void loop() {
  vTaskDelete(NULL);
}