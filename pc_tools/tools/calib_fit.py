#!/usr/bin/env python3
"""Hiệu chỉnh PM2.5 từ log của trạm và số liệu trạm tham chiếu.

    python3 calib_fit.py --log log.csv --ref ref.csv

log.csv : do logger.py tạo ra (cột time, pm_filt, rh, temp, ...).
ref.csv : cột `time` (ISO 8601, có múi giờ hoặc UTC) và `pm_ref` (ug/m3).
          Dữ liệu trạm chuẩn thường theo giờ, nên mọi thứ được lấy trung bình theo --bin phút.

Chia tập huấn luyện / kiểm tra THEO THỨ TỰ THỜI GIAN (không xáo trộn) để tránh rò rỉ dữ liệu.
Kết quả in ra gồm RMSE/MAE/R2 trên tập kiểm tra cho: EPA, mô hình hiện tại, mô hình mới,
và bộ hệ số số nguyên để dán vào ml_correct_x10() trong pm_correct.c.
Chỉ cần numpy.
"""
import argparse, csv, sys
from datetime import datetime, timezone
import numpy as np

def parse_time(s):
    t = datetime.fromisoformat(s.strip().replace("Z", "+00:00"))
    if t.tzinfo is None:
        t = t.replace(tzinfo=timezone.utc)
    return t.timestamp()

def load(path, cols):
    rows = []
    with open(path, newline="", encoding="utf-8") as f:
        for r in csv.DictReader(f):
            try:
                rows.append([parse_time(r["time"])] + [float(r[c]) for c in cols])
            except (ValueError, KeyError):
                continue
    return np.array(rows, dtype=float)

def bin_mean(a, bin_s):
    keys = np.floor(a[:, 0] / bin_s).astype(np.int64)
    out = {}
    for k, row in zip(keys, a):
        out.setdefault(k, []).append(row[1:])
    ks = sorted(out)
    return {k: np.mean(out[k], axis=0) for k in ks}, {k: len(out[k]) for k in ks}

# Mô hình hiện có trong pm_correct.c (dạng số thực của cùng công thức số nguyên)
def epa(pm, rh):
    return np.clip(0.524 * pm - 0.0862 * rh + 5.75, 0, None)

def ml_current(pm, rh):
    return np.clip(0.5153 * pm - 0.0526 * rh - 0.0017 * pm * rh + 5.3313, 0, None)

def metrics(y, p):
    e = p - y
    ss_res, ss_tot = float(np.sum(e ** 2)), float(np.sum((y - y.mean()) ** 2))
    return dict(rmse=float(np.sqrt(np.mean(e ** 2))), mae=float(np.mean(np.abs(e))),
                r2=1 - ss_res / ss_tot if ss_tot > 0 else float("nan"), bias=float(np.mean(e)))

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--log", required=True)
    ap.add_argument("--ref", required=True)
    ap.add_argument("--bin", type=int, default=60, help="phút mỗi nhóm trung bình (mặc định 60)")
    ap.add_argument("--min-samples", type=int, default=20, help="số mẫu tối thiểu mỗi nhóm của log")
    ap.add_argument("--train-frac", type=float, default=0.7)
    ap.add_argument("--ridge", type=float, default=0.0, help="hệ số Ridge (0 = OLS thường)")
    args = ap.parse_args()
    bin_s = args.bin * 60

    log = load(args.log, ["pm_filt", "rh", "temp"])
    ref = load(args.ref, ["pm_ref"])
    if len(log) == 0 or len(ref) == 0:
        sys.exit("Khong doc duoc du lieu: kiem tra ten cot va dinh dang thoi gian.")

    lb, lcount = bin_mean(log, bin_s)
    rb, _ = bin_mean(ref, bin_s)
    keys = [k for k in lb if k in rb and lcount[k] >= args.min_samples]
    if len(keys) < 12:
        sys.exit(f"Chi co {len(keys)} nhom trung khop. Can it nhat vai chuc nhom (>= 24-48 gio).")

    X = np.array([lb[k] for k in keys])          # pm_filt, rh, temp
    y = np.array([rb[k][0] for k in keys])
    pm, rh, temp = X[:, 0], X[:, 1], X[:, 2]

    n_train = int(len(keys) * args.train_frac)
    tr, te = slice(0, n_train), slice(n_train, None)
    if len(keys) - n_train < 5:
        sys.exit("Tap kiem tra qua nho (< 5 nhom). Thu them du lieu.")

    def design(pm, rh):
        return np.column_stack([pm, rh, pm * rh, np.ones_like(pm)])

    A = design(pm[tr], rh[tr])
    reg = args.ridge * np.eye(A.shape[1]); reg[-1, -1] = 0.0   # không phạt hệ số chặn
    coef = np.linalg.solve(A.T @ A + reg, A.T @ y[tr])
    new = lambda p, r: np.clip(design(p, r) @ coef, 0, None)

    print(f"{len(keys)} nhom {args.bin} phut trung khop ({n_train} huan luyen, {len(keys)-n_train} kiem tra)")
    print(f"PM2.5 tham chieu: {y.min():.1f} - {y.max():.1f}, RH: {rh.min():.0f} - {rh.max():.0f}%")
    print("\nKet qua tren TAP KIEM TRA (ug/m3):")
    print(f"{'mo hinh':<22}{'RMSE':>8}{'MAE':>8}{'R2':>8}{'bias':>8}")
    for name, pred in [("tho (cf_1)", pm[te]), ("EPA", epa(pm[te], rh[te])),
                       ("hien tai (ml)", ml_current(pm[te], rh[te])), ("moi (fit)", new(pm[te], rh[te]))]:
        m = metrics(y[te], pred)
        print(f"{name:<22}{m['rmse']:>8.2f}{m['mae']:>8.2f}{m['r2']:>8.3f}{m['bias']:>8.2f}")

    ci = np.round(coef * 10000).astype(int)
    print("\nHe so (don vi ug/m3): PM=%.4f RH=%.4f PM*RH=%.5f const=%.4f" % tuple(coef))
    print("\nDan vao pm_correct.c (nhan 10000, giu nguyen scale_to_x10):")
    print("    return scale_to_x10((%d * pm) + (%d * rh) + (%d * pm * rh) + %d);" % tuple(ci))
    if coef[0] + coef[2] * 100 <= 0:
        print("\nCANH BAO: he so PM am khi RH gan 100%. Mo hinh khong hop ly vat ly o do am cao, hay thu --ridge hoac them du lieu RH cao.")
    if rh.max() - rh.min() < 25:
        print("\nCANH BAO: dai RH trong du lieu hep (<25%), so hang RH va PM*RH se khong xac dinh tot.")
    print("Luu y: neu mo hinh moi khong tot hon EPA tren tap kiem tra thi giu AQI_USE_AI 0.")

if __name__ == "__main__":
    main()
