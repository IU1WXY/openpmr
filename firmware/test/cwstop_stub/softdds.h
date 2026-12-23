#pragma once
#include <stdint.h>
void softdds_configRunIQ(float *f, uint32_t r, uint8_t s);
void softdds_runIQ(float *i, float *q, uint16_t n);
