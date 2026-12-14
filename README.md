# ESP32-S3 Air Quality Monitoring Station & PWA

## Dự án này làm gì?

Hệ thống trạm quan trắc chất lượng không khí xây dựng trên vi điều khiển **ESP32-S3**, thu thập dữ liệu bụi mịn và vi khí hậu theo thời gian thực, xử lý và hiệu chỉnh sai số ngay tại thiết bị (edge), hiển thị trực tiếp lên màn hình OLED và đồng bộ dữ liệu lên đám mây qua **MQTT (EMQX)** để theo dõi trên giao diện **Web / PWA** trên điện thoại.

### Các chức năng chính
* **Đo bụi mịn & xử lý thuật toán không khí:** Đọc dữ liệu bụi (`PM1.0`, `PM2.5`, `PM10`) từ cảm biến **PMS5003** qua UART, kiểm tra tính toàn vẹn khung dữ liệu, lọc nhiễu trung vị (`filter`), hiệu chỉnh PM2.5 (`pm_correct`), tính chỉ số **AQI** và **NowCast** (`aqi`, `nowcast`), đồng thời phân tích xu hướng/gợi ý nguồn bụi (`insight`).
* **Đo thông số môi trường & đánh giá độ tin cậy:** Đọc nhiệt độ, độ ẩm từ **SHT31** và nhiệt độ, độ ẩm, áp suất từ **BME280/BMP280** qua bus I2C; tự động chuyển nguồn dự phòng khi mất cảm biến và gắn cờ độ tin cậy khi độ ẩm cao (`RH > 85%`).
* **Hiển thị tại chỗ:** Hiển thị thông số trực tiếp lên màn hình **OLED** (chuyển trang bằng nút `BOOT`).
* **Kết nối Wi-Fi, MQTT Cloud & Web/PWA:** Đồng bộ thời gian, lấy dữ liệu trạm tham chiếu, đóng gói JSON đẩy lên **MQTT Cloud (EMQX)**; cung cấp giao diện web nội bộ và ứng dụng **PWA** trên điện thoại (hiển thị chỉ số, biểu đồ lịch sử, cảnh báo và triển khai qua GitHub Pages).
* **Công cụ hiệu chuẩn & kiểm thử trên PC (`pc_tools`):** Ghi log thực nghiệm (`logger.py`, `log.csv`), đối chiếu chuẩn (`ref.csv`), khớp tham số hiệu chuẩn (`calib_fit.py`) và chạy kiểm thử (`test_all.c`, `run_tests.sh`).

---

## Phân công công việc nhóm (4 thành viên)

### 1. Tuấn — Phần cứng, Cảm biến & Thuật toán xử lý tại chỗ
* **Mạch & ngoại vi phần cứng:** Đấu nối ESP32-S3, cảm biến bụi **PMS5003** (UART RX18/TX17), bus I2C (`SDA8/SCL10`) cho **SHT31**, **BME280/BMP280** và **OLED**, nút nhấn `BOOT` (GPIO 0) chuyển trang màn hình (hệ thống không sử dụng còi báo).
* **Driver & thuật toán:** Đọc dữ liệu cảm biến, lọc trung vị (`filter`), hiệu chỉnh PM2.5 (`pm_correct`), tính AQI (`aqi`), NowCast (`nowcast`), gợi ý nguồn bụi (`insight`), kiểm tra độ tin cậy / cờ độ ẩm cao (`RH > 85%`) và hiển thị OLED (`oled`).
* **Nhánh Git:** `tuan-hw-algo`
* **File phụ trách:**
  * `esp32_air_station/pms.c`, `esp32_air_station/pms.h`
  * `esp32_air_station/sht31.c`, `esp32_air_station/sht31.h`
  * `esp32_air_station/bme280.c`, `esp32_air_station/bme280.h`
  * `esp32_air_station/i2c_hal.h`
  * `esp32_air_station/filter.c`, `esp32_air_station/filter.h`
  * `esp32_air_station/pm_correct.c`, `esp32_air_station/pm_correct.h`
  * `esp32_air_station/aqi.c`, `esp32_air_station/aqi.h`
  * `esp32_air_station/nowcast.c`, `esp32_air_station/nowcast.h`
  * `esp32_air_station/insight.c`, `esp32_air_station/insight.h`
  * `esp32_air_station/oled.c`, `esp32_air_station/oled.h`

### 2. Công — Hiển thị thông số môi trường & Cảnh báo trên Web/PWA
* **Nhiệm vụ:** Phối hợp với nhóm Web/PWA để hiển thị, định dạng và kiểm thử nhóm số liệu nhiệt độ, độ ẩm, áp suất, trạng thái cảm biến và cờ cảnh báo độ ẩm cao (`RH > 85%` / độ tin cậy PM2.5) trên giao diện web và ứng dụng điện thoại.
* **Nhánh Git:** `cong-web-env`
* **File phối hợp chính:** `esp32_air_station/web_ui.h`, `esp32_air_station/air-app/index.html`

### 3. Dũng — Giao diện Web/PWA, Biểu đồ & GitHub Pages
* **Nhiệm vụ:** Xây dựng bố cục giao diện web/PWA trên điện thoại và trình duyệt, thang đo AQI, biểu đồ lịch sử, cấu hình PWA (`manifest.json`, `service-worker.js`, `icons/*`) và triển khai/cập nhật lên GitHub Pages.
* **Nhánh Git:** `dung-web-pwa`
* **File phụ trách:**
  * `esp32_air_station/web_ui.h`
  * `esp32_air_station/air-app/index.html`
  * `esp32_air_station/air-app/manifest.json`
  * `esp32_air_station/air-app/service-worker.js`
  * `esp32_air_station/air-app/icons/icon-192.png`, `esp32_air_station/air-app/icons/icon-512.png`

### 4. Khánh — Wi-Fi, MQTT Cloud, JSON API, Tích hợp & PC Tools
* **Nhiệm vụ:** Quản lý kết nối Wi-Fi, đồng bộ thời gian/trạm tham chiếu, đẩy dữ liệu lên MQTT Cloud (EMQX), đóng gói JSON (`api_json`), bảo vệ `secrets.h` (dùng `secrets.example.h`), tích hợp các module vào `esp32_air_station.ino` và duy trì `pc_tools` cùng tài liệu.
* **Nhánh Git:** `khanh-net-integration`
* **File phụ trách:**
  * `esp32_air_station/esp32_air_station.ino`
  * `esp32_air_station/api_json.c`, `esp32_air_station/api_json.h`
  * `esp32_air_station/secrets.example.h`, `.gitignore`
  * `pc_tools/run_tests.sh`, `pc_tools/tests/test_all.c`
  * `pc_tools/tools/calib_fit.py`, `pc_tools/tools/logger.py`, `pc_tools/tools/log.csv`, `pc_tools/tools/ref.csv`
  * `README.md`, `README.txt`

---

## Quy trình làm việc Git & GitHub

1. **Nhánh `main`:** Chứa mã nguồn hoàn chỉnh đã được tích hợp của cả 4 thành viên.
2. **Làm việc theo nhánh riêng:** Mỗi thành viên phát triển trên nhánh của mình (`tuan-hw-algo`, `cong-web-env`, `dung-web-pwa`, `khanh-net-integration`), commit rõ ràng theo tính năng trước khi merge vào `main`.
3. **Bảo mật:** Tuyệt đối không đẩy file `secrets.h` chứa mật khẩu thật lên repository.