// Which atomics are really lock-free with this compiler and these flags?
#include <atomic>
#include <complex>
#include <cstdint>
#include <memory>
#include <print>

struct Pair {
  std::uint64_t first, second;
};
struct Coefficients {
  double b0, b1, b2, a1, a2;
};

template<typename T>
void report(const char* name)
{
  std::println("{:38} {:>5} bytes   is_always_lock_free: {:5}   is_lock_free(): {}", name, sizeof(T),
               std::atomic<T>::is_always_lock_free, std::atomic<T>{}.is_lock_free());
}

int main()
{
  report<bool>("std::atomic<bool>");
  report<std::uint64_t>("std::atomic<std::uint64_t>");
  report<double>("std::atomic<double>");
  report<void*>("std::atomic<void*>");
  report<Pair>("std::atomic<Pair>");
  report<std::complex<double>>("std::atomic<std::complex<double>>");
  report<Coefficients>("std::atomic<Coefficients>");
  report<std::shared_ptr<int>>("std::atomic<std::shared_ptr<int>>");
}
