#include "programs.h"
#include <fcntl.h>
#include <unistd.h>

// Every reading is appended to a journal. (The journal is /dev/null here, to keep the disk out of it.)
std::uint64_t journal(std::span<const record> records, int passes)
{
  const int fd = ::open("/dev/null", O_WRONLY);
  if (fd < 0) return 0;
  std::uint64_t written = 0;
  for (int pass = 0; pass < passes; ++pass) {
    for (const record& r : records) {
      const auto bytes = ::write(fd, &r, sizeof r);
      if (bytes > 0) written += static_cast<std::uint64_t>(bytes);
    }
  }
  ::close(fd);
  return written;
}
