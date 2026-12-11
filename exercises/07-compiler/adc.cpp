#include "adc.h"

float to_volts(float raw) { return raw * 0.00125f - 0.5f; }
