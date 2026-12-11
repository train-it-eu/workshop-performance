#include "programs.h"
#include <fcntl.h>
#include <unistd.h>
#include <algorithm>

// Solution: the loop was limited by the kernel: one system call per 8-byte record.
// The records are contiguous in memory already, so they are written 64 KiB at a time.
std::uint64_t journal(std::span<const record> records, int passes)
{
  constexpr std::size_t batch = 64 * 1024 / sizeof(record);
  const int fd = ::open("/dev/null", O_WRONLY);
  if (fd < 0) return 0;
  std::uint64_t written = 0;
  for (int pass = 0; pass < passes; ++pass) {
    for (std::size_t i = 0; i < records.size(); i += batch) {
      const auto chunk = records.subspan(i, std::min(batch, records.size() - i));
      const auto bytes = ::write(fd, chunk.data(), chunk.size_bytes());
      if (bytes > 0) written += static_cast<std::uint64_t>(bytes);
    }
  }
  ::close(fd);
  return written;
}
