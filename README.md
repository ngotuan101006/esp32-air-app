# ESP32-S3 Air Quality Monitoring Station & PWA

## Dự án này làm gì?

Hệ thống trạm quan trắc chất lượng không khí thông minh xây dựng trên vi điều khiển **ESP32-S3**, thu thập dữ liệu môi trường theo thời gian thực, xử lý và hiệu chỉnh sai số cảm biến ngay tại biên (edge), cảnh báo trực tiếp tại chỗ và đồng bộ dữ liệu lên nền tảng đám mây để theo dõi trên trình duyệt/điện thoại (PWA).

### Các chức năng chính của hệ thống
* **Đo bụi mịn & xử lý thuật toán không khí:** Đọc dữ liệu bụi (`PM1.0`, `PM2.5`, `PM10`) từ cảm biến **PMS5003** qua UART, kiểm tra tính toàn vẹn khung dữ liệu, lọc nhiễu trung vị (`filter`), hiệu chỉnh PM2.5 theo độ ẩm/mô hình (`pm_correct`), tính chỉ số **AQI** và **NowCast** (`aqi`, `nowcast`), đồng thời phân tích xu hướng/gợi ý nguồn bụi (`insight`).
* **Đo thông số khí hậu & kiểm soát độ tin cậy:** Đọc nhiệt độ, độ ẩm từ **SHT31** và nhiệt độ, độ ẩm, áp suất từ **BME280/BMP280** qua bus I2C; kiểm tra tính hợp lệ của cảm biến, xử lý dự phòng khi mất cảm biến và phát hiện ngưỡng độ ẩm cao (`RH > 85%`) để gắn cờ cảnh báo độ tin cậy cho số liệu PM2.5.
* **Hiển thị & cảnh báo tại chỗ trên thiết bị:** Hiển thị thông số trực tiếp lên màn hình **OLED** (chuyển trang bằng nút `BOOT`) và điều khiển còi cảnh báo theo mức AQI cùng chế độ ngày/đêm.
* **Kết nối Wi-Fi, MQTT Cloud & Web/PWA:** Kết nối Wi-Fi, đồng bộ thời gian/dữ liệu tham chiếu, đóng gói JSON và đẩy dữ liệu lên **MQTT Cloud (EMQX)**; cung cấp giao diện web nội bộ và ứng dụng **PWA** trên điện thoại (hiển thị chỉ số, biểu đồ lịch sử, cảnh báo và hỗ trợ triển khai qua GitHub Pages).
* **Công cụ thu thập, hiệu chuẩn & kiểm thử trên PC (`pc_tools`):** Ghi log dữ liệu thực nghiệm (`logger.py`, `log.csv`), đối chiếu chuẩn (`ref.csv`), khớp tham số hiệu chuẩn (`calib_fit.py`) và chạy kiểm thử (`test_all.c`, `run_tests.sh`).

---

## Phân công công việc nhóm (4 thành viên)

### 1. Tuấn — Phần cứng chính, PMS5003, Thuật toán bụi/AQI & OLED/Còi/Nút bấm
* **Phần cứng & ngoại vi tại chỗ:** Đấu nối mạch trên ESP32-S3, cảm biến bụi PMS5003 (UART RX18 / TX17), màn hình OLED I2C, nút `BOOT` (GPIO 0) và còi cảnh báo (GPIO 4).
* **Xử lý bụi & thuật toán:** Đọc dữ liệu PMS5003 qua UART, kiểm tra lỗi khung/checksum/bất thường, lọc trung vị (`filter`), hiệu chỉnh PM2.5 (`pm_correct`), tính AQI (`aqi`), NowCast (`nowcast`) và phân tích/gợi ý nguồn bụi (`insight`).
* **Hiển thị & cảnh báo:** Hiển thị thông số lên màn hình OLED, chuyển trang bằng nút `BOOT` và điều khiển còi theo ngưỡng/chế độ ngày–đêm.
* **File phụ trách chính:**
  * `esp32_air_station/pms.c`, `esp32_air_station/pms.h`
  * `esp32_air_station/filter.c`, `esp32_air_station/filter.h`
  * `esp32_air_station/pm_correct.c`, `esp32_air_station/pm_correct.h`
  * `esp32_air_station/aqi.c`, `esp32_air_station/aqi.h`
  * `esp32_air_station/nowcast.c`, `esp32_air_station/nowcast.h`
  * `esp32_air_station/insight.c`, `esp32_air_station/insight.h`
  * `esp32_air_station/oled.c`, `esp32_air_station/oled.h`

### 2. Công — Cảm biến môi trường I2C & Phối hợp Web/PWA
* **Driver & bus I2C:** Đọc nhiệt độ, độ ẩm từ **SHT31** và nhiệt độ, độ ẩm, áp suất từ **BME280/BMP280** qua bus I2C (`SDA8 / SCL10`).
* **Kiểm tra độ tin cậy:** Xử lý khi mất cảm biến/dự phòng dữ liệu, phát hiện độ ẩm cao (`RH > 85%`) và gắn cờ ảnh hưởng độ tin cậy của PM2.5.
* **Phối hợp Web/PWA (cùng Dũng & Khánh):** Làm việc chung ở phần hiển thị và kiểm thử thông số môi trường (nhiệt độ, độ ẩm, áp suất), cờ độ ẩm cao và trạng thái cảnh báo trên giao diện web/PWA.
* **File phụ trách chính:**
  * `esp32_air_station/sht31.c`, `esp32_air_station/sht31.h`
  * `esp32_air_station/bme280.c`, `esp32_air_station/bme280.h`
  * `esp32_air_station/i2c_hal.h`
  * Phối hợp chỉnh sửa/test trên `esp32_air_station/web_ui.h` và `esp32_air_station/air-app/index.html`

### 3. Dũng — Giao diện Web/PWA & GitHub Pages
* **Giao diện & trải nghiệm người dùng:** Xây dựng bố cục giao diện trên điện thoại và trình duyệt, thang đo AQI, biểu đồ lịch sử, chế độ hiển thị và trạng thái cảnh báo.
* **Đóng gói PWA & triển khai:** Cấu hình `manifest.json`, `service-worker.js`, bộ icon ứng dụng và triển khai/cập nhật bản PWA lên GitHub Pages.
* **File phụ trách chính:**
  * `esp32_air_station/web_ui.h`
  * `esp32_air_station/air-app/index.html`
  * `esp32_air_station/air-app/manifest.json`
  * `esp32_air_station/air-app/service-worker.js`
  * `esp32_air_station/air-app/icons/icon-192.png`, `esp32_air_station/air-app/icons/icon-512.png`

### 4. Khánh — Wi-Fi, MQTT Cloud, JSON API, Tích hợp hệ thống & PC Tools
* **Mạng & MQTT Cloud:** Quản lý kết nối Wi-Fi, tự động kết nối lại khi mất mạng/broker, đồng bộ thời gian/dữ liệu tham chiếu và đẩy dữ liệu JSON lên MQTT Cloud.
* **JSON API & cấu hình bảo mật:** Đóng gói dữ liệu JSON (`api_json`), duy trì file mẫu `secrets.example.h` và bảo vệ `secrets.h` (không đẩy thông tin nhạy cảm thật lên Git).
* **Tích hợp & công cụ hỗ trợ:** Ghép các module vào `esp32_air_station.ino`, kiểm thử toàn hệ thống, duy trì `pc_tools` và tài liệu dự án.
* **File phụ trách chính:**
  * `esp32_air_station/esp32_air_station.ino`
  * `esp32_air_station/api_json.c`, `esp32_air_station/api_json.h`
  * `esp32_air_station/secrets.example.h`, `.gitignore`
  * `pc_tools/run_tests.sh`, `pc_tools/tests/test_all.c`
  * `pc_tools/tools/calib_fit.py`, `pc_tools/tools/logger.py`, `pc_tools/tools/log.csv`, `pc_tools/tools/ref.csv`
  * `README.txt` / `README.md`

---

## Quy trình làm việc Git & GitHub

* **Nhánh chính (`main`):** Lưu mã nguồn đã ghép và ổn định của toàn hệ thống.
* **Các nhánh làm việc của thành viên:**
  * `tuan-pms-algo-oled`
  * `cong-env-i2c`
  * `dung-web-pwa`
  * `khanh-network-integration`
* **Nguyên tắc phối hợp:**
  1. Mỗi thành viên làm việc trên nhánh riêng của mình, commit rõ ràng theo chức năng.
  2. Không đẩy `secrets.h` chứa mật khẩu/token thật lên repository (sử dụng `secrets.example.h` làm mẫu).
  3. Khi hoàn thành từng phần, tạo Pull Request hoặc merge về `main` và kiểm tra biên dịch/chạy thực tế trước khi chốt bản.