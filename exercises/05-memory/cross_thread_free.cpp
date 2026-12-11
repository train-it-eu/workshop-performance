// Chapter 5: blocks allocated by one thread and freed by another.
//
// A producer allocates a batch of messages; either it frees them itself, or it hands the batch
// to a consumer thread that frees them. The time per message is printed for both.
//
//   taskset -c 5 ./cross_thread_free       (both threads share one core: no contention at all)
//   LD_PRELOAD=/usr/lib/x86_64-linux-gnu/libjemalloc.so.2 taskset -c 5 ./cross_thread_free

#include <chrono>
#include <cstdlib>
#include <print>
#include <semaphore>
#include <thread>
#include <vector>

namespace {

constexpr std::size_t batch = 10'000;
constexpr std::size_t rounds = 2'000;
constexpr std::size_t message_bytes = 256;

void allocate(std::vector<void*>& messages)
{
  for (auto& m : messages) {
    m = std::malloc(message_bytes);
    *static_cast<char*>(m) = 1;
  }
}

void release(std::vector<void*>& messages)
{
  for (void* m : messages) std::free(m);
}

double same_thread()
{
  std::vector<void*> messages(batch);
  const auto start = std::chrono::steady_clock::now();
  for (std::size_t r = 0; r < rounds; ++r) {
    allocate(messages);
    release(messages);
  }
  const auto elapsed = std::chrono::steady_clock::now() - start;
  return std::chrono::duration<double, std::nano>(elapsed).count() / (batch * rounds);
}

double other_thread()
{
  std::vector<void*> messages(batch);
  std::binary_semaphore ready{0}, done{0};
  bool stop = false;
  std::jthread consumer([&] {
    for (;;) {
      ready.acquire();
      if (stop) return;
      release(messages);
      done.release();
    }
  });
  const auto start = std::chrono::steady_clock::now();
  for (std::size_t r = 0; r < rounds; ++r) {
    allocate(messages);
    ready.release();
    done.acquire();
  }
  const auto elapsed = std::chrono::steady_clock::now() - start;
  stop = true;
  ready.release();
  return std::chrono::duration<double, std::nano>(elapsed).count() / (batch * rounds);
}

}  // namespace

int main()
{
  std::println("freed by the allocating thread: {:6.1f} ns per message", same_thread());
  std::println("freed by another thread:        {:6.1f} ns per message", other_thread());
}
