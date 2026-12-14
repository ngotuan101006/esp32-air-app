#ifndef FILTER_H
#define FILTER_H

#include <stdint.h>

#define MEDIAN_WIN_SIZE 5U

typedef struct {
    int32_t buf[MEDIAN_WIN_SIZE];
    uint8_t count;
    uint8_t idx;
} MedianFilter;

void filter_init(MedianFilter *f);
int32_t filter_push(MedianFilter *f, int32_t new_val);

#endif