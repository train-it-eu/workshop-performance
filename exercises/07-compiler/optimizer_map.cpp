// The examples of the "what an optimizing compiler does" map. Nothing to run: compile with
//   g++-15 -std=c++23 -O2 -S -masm=intel -o - optimizer_map.cpp
// and read the code generated for each function.

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

// --- inlining, then constant propagation and folding
constexpr int samples_per_frame = 48;

inline int frame_bytes(int channels, int bytes_per_sample)
{
  return samples_per_frame * channels * bytes_per_sample;
}

int stereo_frame_bytes() { return frame_bytes(2, 3); }

// --- dead code elimination
void trace(int value);

constexpr bool tracing = false;

int scale(int raw)
{
  const int scaled = raw * 3;
  if (tracing) trace(scaled);
  return scaled;
}

// --- common subexpression elimination
double distance_squared(double x1, double y1, double x2, double y2)
{
  return (x2 - x1) * (x2 - x1) + (y2 - y1) * (y2 - y1);
}

// --- loop-invariant code motion
void normalize(std::span<float> samples, float peak, float headroom)
{
  for (float& sample : samples) sample *= headroom / peak;
}

// --- strength reduction
unsigned average_of_ten(unsigned total) { return total / 10; }

std::int64_t row_offset(std::int64_t row) { return row * 9; }

// --- loop unrolling
int sum_of_axes(const int* xyz)
{
  int sum = 0;
  for (int axis = 0; axis < 3; ++axis) sum += xyz[axis];
  return sum;
}

// --- vectorization
void apply_gain(float* samples, std::size_t count, float gain)
{
  for (std::size_t i = 0; i < count; ++i) samples[i] *= gain;
}

// --- tail call
int store(int value);

int store_clamped(int value)
{
  if (value > 100) value = 100;
  return store(value);
}

// --- devirtualization
struct sensor {
  virtual ~sensor() = default;
  virtual int read() const = 0;
};

struct thermometer final : sensor {
  int raw = 0;
  int read() const override { return raw; }
};

int read_any(const sensor& s) { return s.read(); }

int read_thermometer(const thermometer& t) { return t.read(); }

// --- an opaque call: everything it could have changed is read again
void log_sample(float value);  // defined in another translation unit

float sum_logged(std::span<const float> samples, const bool& verbose)
{
  float sum = 0;
  for (const float sample : samples) {
    if (verbose) log_sample(sample);
    sum += sample;
  }
  return sum;
}

float sum_logged_by_value(std::span<const float> samples, bool verbose)
{
  float sum = 0;
  for (const float sample : samples) {
    if (verbose) log_sample(sample);
    sum += sample;
  }
  return sum;
}

// --- volatile: every read and every write is observable behavior
volatile int status;

int read_status_twice() { return status + status; }

int plain_register;

int read_plain_twice() { return plain_register + plain_register; }
