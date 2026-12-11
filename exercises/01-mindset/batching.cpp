// Latency against throughput: the same records sent one by one, and in batches.
//
// Every record is 32 bytes. send() hands the bytes to the kernel: here to /dev/null,
// which stands in for a socket or a file.

#include <benchmark/benchmark.h>
#include <fcntl.h>
#include <unistd.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

struct record {
  std::uint64_t timestamp;
  std::uint64_t id;
  double value;
  std::uint64_t flags;
};

void send_in_batches(benchmark::State& state)
{
  const auto batch = static_cast<std::size_t>(state.range(0));
  const int out = open("/dev/null", O_WRONLY);
  std::vector<std::byte> buffer(batch * sizeof(record));
  std::size_t used = 0;
  std::uint64_t id = 0;

  for (auto _ : state) {
    const record r{.timestamp = id * 10, .id = id, .value = 0.5, .flags = 0};
    ++id;
    std::memcpy(buffer.data() + used, &r, sizeof(r));
    used += sizeof(r);
    if (used == buffer.size()) {  // the batch is full: one system call for all of it
      if (write(out, buffer.data(), used) < 0) state.SkipWithError("write failed");
      used = 0;
    }
  }
  close(out);
  state.SetItemsProcessed(state.iterations());
}
BENCHMARK(send_in_batches)->RangeMultiplier(4)->Range(1, 1024);
