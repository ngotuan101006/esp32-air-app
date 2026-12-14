#include "filter.h"

void filter_init(MedianFilter *f) {
    f->count = 0;
    f->idx = 0;
    for (uint32_t i = 0U; i < MEDIAN_WIN_SIZE; i++) {
        f->buf[i] = 0;
    }
}

int32_t filter_push(MedianFilter *f, int32_t new_val) {
    f->buf[f->idx] = new_val;
    f->idx = (uint8_t)(((uint32_t)f->idx + 1U) % MEDIAN_WIN_SIZE);
    if (f->count < MEDIAN_WIN_SIZE) {
        f->count++;
    }

    // Sao chép sang mảng tạm để sắp xếp chèn (Insertion Sort)
    int32_t temp[MEDIAN_WIN_SIZE];
    for (uint32_t i = 0U; i < f->count; i++) {
        temp[i] = f->buf[i];
    }

    for (uint32_t i = 1U; i < f->count; i++) {
        int32_t key = temp[i];
        uint32_t j = i;
        while ((j > 0U) && (temp[j - 1U] > key)) {
            temp[j] = temp[j - 1U];
            j--;
        }
        temp[j] = key;
    }

    // Trả về phần tử chính giữa
    return temp[f->count / 2U];
}