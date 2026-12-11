#pragma once

// Converts a raw ADC reading to volts. Defined in calibration.cpp.
float calibrate(float raw);

// The same conversion, visible to every caller.
inline float calibrate_inline(float raw) { return raw * 0.00125f - 0.5f; }
