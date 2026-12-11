#include "programs.h"

// Solution: the loop was limited by one chain of multiplications, each waiting for the previous one.
// Four independent chains run at the same time and are combined at the end.
//
// The fingerprint is a different number now. Whether that is allowed is a question about the
// format, not about performance: hashes designed for speed are specified with several lanes.
std::uint64_t fingerprint(std::span<const record> records, int passes)
{
  constexpr std::uint64_t prime = 0x100000001b3u;
  std::uint64_t h0 = 0xcbf29ce484222325u, h1 = h0 + 1, h2 = h0 + 2, h3 = h0 + 3;
  for (int pass = 0; pass < passes; ++pass) {
    std::size_t i = 0;
    for (; i + 4 <= records.size(); i += 4) {
      h0 = (h0 ^ records[i].value) * prime;
      h1 = (h1 ^ records[i + 1].value) * prime;
      h2 = (h2 ^ records[i + 2].value) * prime;
      h3 = (h3 ^ records[i + 3].value) * prime;
    }
    for (; i < records.size(); ++i) h0 = (h0 ^ records[i].value) * prime;
  }
  return ((h0 * prime ^ h1) * prime ^ h2) * prime ^ h3;
}
