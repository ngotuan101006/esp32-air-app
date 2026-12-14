esp32_air_station/  -> mo bang Arduino IDE (File > Open > esp32_air_station.ino). Sua secrets.h truoc khi nap.
pc_tools/           -> chi chay tren may tinh, KHONG dua vao thu muc sketch.
  sh run_tests.sh                                   (unit test, can gcc)
  python3 tools/logger.py http://IP_ESP32 --out log.csv      (ghi du lieu 24-48 gio)
  python3 tools/calib_fit.py --log log.csv --ref ref.csv     (hieu chinh, can numpy)
ref.csv gom 2 cot: time (ISO 8601), pm_ref (ug/m3).
