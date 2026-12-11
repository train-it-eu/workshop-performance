#include "calibration.h"

float calibrate(float raw) { return raw * 0.00125f - 0.5f; }
