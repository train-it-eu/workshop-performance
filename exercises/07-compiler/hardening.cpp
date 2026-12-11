// What the safety nets cost: one decoder, built once per set of hardening flags
// (see CMakeLists.txt). Run every hardening_* binary and compare.

#include <benchmark/benchmark.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

// A telemetry packet: a 16-byte header, then little-endian 16-bit samples.
constexpr std::size_t header_size = 16;

[[gnu::noinline]] std::uint32_t decode(const std::vector<std::uint8_t>& packet,
                                       std::vector<std::uint16_t>& samples)
{
  std::array<std::uint8_t, header_size> header;
  std::memcpy(header.data(), packet.data(), header.size());

  std::uint32_t checksum = 0;
  for (std::size_t i = 0; i < header.size(); ++i) checksum += header[i];

  for (std::size_t i = 0; i < samples.size(); ++i) {
    const std::size_t at = header_size + 2 * i;
    samples[i] = static_cast<std::uint16_t>(packet[at] | packet[at + 1] << 8);
    checksum += samples[i];
  }
  return checksum;
}

void decode_packet(benchmark::State& state)
{
  std::vector<std::uint8_t> packet(header_size + 2 * 1024, 3);
  std::vector<std::uint16_t> samples(1024);
  for (auto _ : state) {
    benchmark::DoNotOptimize(packet.data());
    benchmark::DoNotOptimize(decode(packet, samples));
    benchmark::DoNotOptimize(samples.data());
  }
}
BENCHMARK(decode_packet);
