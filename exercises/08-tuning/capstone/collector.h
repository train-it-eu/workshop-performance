#pragma once

#include <atomic>
#include <cstdint>
#include <string_view>

// The remote collector the snapshots are sent to. A stand-in for the real one: it does nothing
// with a snapshot, and takes as long to acknowledge it as the real one does.
class Collector {
public:
  void send(std::string_view snapshot);
  std::uint64_t received() const { return received_.load(); }

private:
  std::atomic<std::uint64_t> received_ = 0;
  std::atomic<std::uint64_t> bytes_ = 0;
};
