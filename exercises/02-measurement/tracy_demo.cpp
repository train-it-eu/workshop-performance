// The Tracy demo of chapter 2: one zone that is usually fast and sometimes waits for a lock.
//
// A worker processes 20 000 small batches; a publisher takes the same mutex every 10 ms
// and holds it for 2 ms. The mean hides it; Tracy's lock lane and Find Zone show it.
//
// Build (Tracy v0.15.0 sources in ./tracy):
//   g++ -std=c++23 -O2 -DTRACY_ENABLE -DTRACY_NO_EXIT -Itracy/public tracy_demo.cpp
//       tracy/public/TracyClient.cpp -lpthread -ldl -o tracy_demo
// Record without a GUI, then print every call of `process`:
//   tracy-capture -o run.tracy -f & ./tracy_demo
//   tracy-csvexport -u -f process run.tracy

#include <tracy/Tracy.hpp>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <vector>

using namespace std::chrono_literals;

TracyLockable(std::mutex, stats_mutex);
long total = 0;

void process(const std::vector<int>& batch)
{
  ZoneScopedN("process");
  ZoneValue(batch.size());
  std::lock_guard lock(stats_mutex);
  for (const int v : batch) total += v;
}

int main()
{
  std::atomic<bool> done{false};
  std::jthread publisher([&] {
    tracy::SetThreadName("publisher");
    while (!done) {
      {
        ZoneScopedN("publish");
        std::lock_guard lock(stats_mutex);
        std::this_thread::sleep_for(2ms);  // a send, under the lock
      }
      std::this_thread::sleep_for(10ms);
    }
  });

  std::jthread worker([&] {
    tracy::SetThreadName("worker");
    const std::vector<int> batch(1000, 1);
    for (int i = 0; i < 20'000; ++i) {
      process(batch);
      FrameMarkNamed("batch");
      std::this_thread::sleep_for(20us);
    }
    done = true;
  });
}
