// Undefined behavior as an optimization licence. Nothing to run: compile with
//   g++-16 -std=c++23 -O2 -S -masm=intel -o - ub_examples.cpp
// and read the code generated for each function.

#include <cmath>
#include <utility>

// --- signed overflow cannot happen, unsigned wrap-around must be honoured
bool next_is_greater(int x) { return x + 1 > x; }

bool next_is_greater(unsigned x) { return x + 1 > x; }

// --- a pointer that was dereferenced cannot be null
int first_sample(const int* samples)
{
  const int first = *samples;
  if (samples == nullptr) return -1;
  return first;
}

// --- objects of unrelated types do not share memory
int set_both(int* count, float* level)
{
  *count = 1;
  *level = 0.0f;
  return *count;
}

int set_both(int* count, int* limit)
{
  *count = 1;
  *limit = 0;
  return *count;
}

// --- [[assume]]: a fact the compiler cannot find out
int bucket(int offset) { return offset / 32; }

int bucket_assume(int offset)
{
  [[assume(offset >= 0)]];
  return offset / 32;
}

float magnitude(float power) { return std::sqrt(power); }

float magnitude_assume(float power)
{
  [[assume(power >= 0)]];
  return std::sqrt(power);
}

// ... and two it has no use for
int percent(int part, int total) { return part * 100 / total; }

int percent_assume(int part, int total)
{
  [[assume(part >= 0 && total > 0)]];
  return part * 100 / total;
}

// --- std::unreachable(): a path that is never taken
enum class state { idle, running, done };

int priority(state s)
{
  switch (s) {
    case state::idle: return 10;
    case state::running: return 20;
    case state::done: return 30;
  }
  return 0;
}

int priority_unreachable(state s)
{
  switch (s) {
    case state::idle: return 10;
    case state::running: return 20;
    case state::done: return 30;
  }
  std::unreachable();
}

// --- [[likely]] and [[unlikely]] decide the layout, not the prediction
void report_overload(int value);

int accumulate(int total, int value)
{
  if (value > 1000) {
    report_overload(value);
    return total;
  }
  return total + value;
}

int accumulate_likely(int total, int value)
{
  if (value > 1000) [[likely]] {
    report_overload(value);
    return total;
  }
  return total + value;
}
