#pragma once

// Converts a raw ADC reading to volts. Defined here, so that every caller's
// optimizer sees the body.
inline float to_volts(float raw) { return raw * 0.00125f - 0.5f; }
