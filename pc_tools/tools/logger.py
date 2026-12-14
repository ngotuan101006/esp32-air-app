#!/usr/bin/env python3
"""Ghi dữ liệu từ trạm ESP32 ra CSV để chạy thí nghiệm E2.

Cách dùng:
    python3 logger.py http://192.168.1.50 --out log.csv --period 2

Chạy liên tục 24-48 giờ trên một máy luôn bật (Ctrl+C để dừng). Mất mạng thì tự thử lại.
Chỉ dùng thư viện chuẩn, không cần cài thêm.
"""
import argparse, csv, json, os, sys, time, urllib.request
from datetime import datetime, timezone

FIELDS = ["time", "pm_raw", "pm_filt", "pm_epa", "pm_ai", "aqi", "aqi_nc",
          "temp", "rh", "press", "env_src", "conf", "warmup"]

def fetch(url, timeout):
    with urllib.request.urlopen(url + "/api/data", timeout=timeout) as r:
        return json.loads(r.read().decode("utf-8"))

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("url", help="địa chỉ trạm, ví dụ http://192.168.1.50")
    ap.add_argument("--out", default="log.csv")
    ap.add_argument("--period", type=float, default=2.0, help="giây giữa hai lần đọc")
    args = ap.parse_args()

    new_file = not os.path.exists(args.out)
    with open(args.out, "a", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        if new_file:
            w.writerow(FIELDS)
        rows = errors = 0
        try:
            while True:
                t0 = time.time()
                try:
                    d = fetch(args.url.rstrip("/"), 4)
                    if d.get("pms_ok") and not d.get("warmup"):
                        ts = datetime.now(timezone.utc).isoformat(timespec="seconds")
                        w.writerow([ts] + [d.get(k, "") for k in FIELDS[1:]])
                        f.flush()
                        rows += 1
                except Exception as e:  # mất mạng, ESP32 bận, JSON lỗi
                    errors += 1
                    print(f"[loi {errors}] {e}", file=sys.stderr)
                if rows and rows % 300 == 0:
                    print(f"{rows} dong, {errors} loi")
                time.sleep(max(0.0, args.period - (time.time() - t0)))
        except KeyboardInterrupt:
            print(f"\nDung. Da ghi {rows} dong vao {args.out}")

if __name__ == "__main__":
    main()
