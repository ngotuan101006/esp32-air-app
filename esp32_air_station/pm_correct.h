#ifndef PM_CORRECT_H
#define PM_CORRECT_H

#include <stdint.h>

// Công thức chuẩn EPA Hoa Kỳ (kết quả nhân 10)
uint16_t epa_correct_x10(int32_t pm25_raw, int32_t rh_pct);

// Mô hình hồi quy tuyến tính có số hạng tương tác PM x RH, do Người A huấn luyện (kết quả nhân 10).
// Ghi RMSE kèm bộ dữ liệu, cách chia tập kiểm tra và đơn vị trong báo cáo, không ghi cứng ở đây.
uint16_t ml_correct_x10(int32_t pm25_raw, int32_t rh_pct);

#endif