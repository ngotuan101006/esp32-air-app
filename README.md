# ESP32-S3 Air Quality Monitoring Station & PWA

## Tổng quan dự án

Trạm quan trắc chất lượng không khí sử dụng vi điều khiển **ESP32-S3**, thu thập dữ liệu bụi mịn và vi khí hậu theo thời gian thực, xử lý và hiệu chỉnh sai số ngay tại thiết bị (edge), hiển thị trực tiếp lên màn hình **OLED** và đồng bộ dữ liệu lên đám mây qua **MQTT (EMQX)** để theo dõi trên giao diện **Web / PWA** trên điện thoại.

### Các chức năng chính
* **Đo bụi mịn & xử lý thuật toán tại chỗ:** Đọc dữ liệu bụi (`PM1.0`, `PM2.5`, `PM10`) từ cảm biến **PMS5003** qua UART, kiểm tra tính toàn vẹn khung dữ liệu, lọc nhiễu trung vị (`filter`), hiệu chỉnh PM2.5 (`pm_correct`), tính chỉ số **AQI** và **NowCast** (`aqi`, `nowcast`), đồng thời phân tích xu hướng/gợi ý nguồn bụi (`insight`).
* **Đo thông số môi trường & đánh giá độ tin cậy:** Đọc nhiệt độ, độ ẩm từ **SHT31** và nhiệt độ, độ ẩm, áp suất từ **BME280/BMP280** qua bus I2C; tự động chuyển nguồn dự phòng khi mất cảm biến và gắn cờ độ tin cậy khi độ ẩm cao (`RH > 85%`).
* **Hiển thị tại chỗ:** Hiển thị thông số trực tiếp lên màn hình **OLED** (chuyển trang bằng nút nhấn `BOOT`, hệ thống không sử dụng còi báo).
* **Kết nối Wi-Fi, MQTT Cloud & Web/PWA:** Đồng bộ thời gian NTP, lấy dữ liệu trạm tham chiếu, đóng gói JSON đẩy lên **MQTT Cloud (EMQX)**; cung cấp giao diện web nội bộ và ứng dụng **PWA** trên điện thoại (hiển thị chỉ số, biểu đồ lịch sử, cảnh báo và triển khai qua GitHub Pages).
* **Công cụ hiệu chuẩn & kiểm thử trên PC (`pc_tools`):** Ghi log thực nghiệm (`logger.py`, `log.csv`), đối chiếu trạm chuẩn (`ref.csv`), khớp tham số hiệu chuẩn (`calib_fit.py`) và chạy kiểm thử (`test_all.c`, `run_tests.sh`).

---

## Phân công công việc nhóm (4 thành viên)

| Thành viên | Nhánh Git | Nhiệm vụ chính | File phụ trách |
| :--- | :--- | :--- | :--- |
| **Tuấn** | `tuan-hw-algo` | Thiết kế mạch & đấu nối phần cứng ESP32-S3; đọc cảm biến **PMS5003** (UART), **SHT31**, **BME280/BMP280**, **OLED** (I2C) và nút `BOOT` chuyển trang; lọc nhiễu, hiệu chỉnh PM2.5, tính AQI, NowCast, gợi ý nguồn bụi & cờ độ tin cậy (`RH > 85%`) | `esp32_air_station/pms.c/h`, `sht31.c/h`, `bme280.c/h`, `i2c_hal.h`, `filter.c/h`, `pm_correct.c/h`, `aqi.c/h`, `nowcast.c/h`, `insight.c/h`, `oled.c/h` |
| **Công** | `cong-web-env` | Phối hợp với nhóm Web/PWA để hiển thị, định dạng và kiểm thử nhóm số liệu môi trường (nhiệt độ, độ ẩm, áp suất), trạng thái cảm biến và cờ cảnh báo độ ẩm cao (`RH > 85%` / độ tin cậy PM2.5) | `esp32_air_station/web_ui.h`, `esp32_air_station/air-app/index.html` |
| **Dũng** | `dung-web-pwa` | Xây dựng bố cục giao diện Web/PWA trên điện thoại và trình duyệt, thang đo AQI, biểu đồ lịch sử, cấu hình PWA và triển khai GitHub Pages | `esp32_air_station/web_ui.h`, `esp32_air_station/air-app/index.html`, `manifest.json`, `service-worker.js`, `icons/*` |
| **Khánh** | `khanh-net-integration` | Quản lý kết nối Wi-Fi, đồng bộ thời gian NTP & trạm tham chiếu, đẩy dữ liệu MQTT Cloud (EMQX), đóng gói JSON API, bảo mật `secrets.h`, tích hợp các module vào `.ino`, duy trì `pc_tools` và tài liệu | `esp32_air_station/esp32_air_station.ino`, `api_json.c/h`, `secrets.example.h`, `pc_tools/*`, `README.md`, `README.txt` |

---

## Quy trình làm việc Git & GitHub

1. **Nhánh `main`:** Chứa mã nguồn hoàn chỉnh đã được tích hợp của cả 4 thành viên.
2. **Làm việc theo nhánh riêng:** Mỗi thành viên cập nhật code trên nhánh được phân công (`tuan-hw-algo`, `cong-web-env`, `dung-web-pwa`, `khanh-net-integration`) trước khi tạo Pull Request hoặc merge vào `main`.
3. **Bảo mật:** Không đẩy file `secrets.h` chứa thông tin Wi-Fi / MQTT thật lên repository (chỉ dùng `secrets.example.h` làm mẫu).