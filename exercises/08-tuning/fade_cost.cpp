// What the aliasing in the capstone's ActivityMap::fade() costs, in isolation.
//
// The same loop over 512 KiB of one-byte levels, written three ways. Prints the best of 50
// calls of each, in microseconds.

#include <chrono>
#include <cstdint>
#include <print>
#include <span>
#include <vector>

namespace {

class Levels {
public:
  // The member in the loop: every store through a byte may have changed levels_ itself.
  [[gnu::noinline]] void fade_member()
  {
    for (std::size_t i = 0; i < levels_.size(); ++i) levels_[i] -= levels_[i] >> 2;
  }

  // A local view of the data: the stores cannot change it.
  [[gnu::noinline]] void fade_span()
  {
    const std::span<std::uint8_t> levels{levels_};
    for (std::uint8_t& level : levels) level -= level >> 2;
  }

  // The same with a pointer and a size kept in locals.
  [[gnu::noinline]] void fade_locals()
  {
    std::uint8_t* const data = levels_.data();
    const std::size_t size = levels_.size();
    for (std::size_t i = 0; i < size; ++i) data[i] -= data[i] >> 2;
  }

  std::uint8_t first() const { return levels_.front(); }

private:
  std::vector<std::uint8_t> levels_ = std::vector<std::uint8_t>(8192 * 64, 200);
};

template<typename F>
double best_of_50(F call)
{
  double best = 1e9;
  for (int i = 0; i < 50; ++i) {
    const auto start = std::chrono::steady_clock::now();
    call();
    const std::chrono::duration<double, std::micro> elapsed = std::chrono::steady_clock::now() - start;
    if (elapsed.count() < best) best = elapsed.count();
  }
  return best;
}

}  // namespace

int main()
{
  Levels levels;
  const double member = best_of_50([&] { levels.fade_member(); });
  const double span = best_of_50([&] { levels.fade_span(); });
  const double locals = best_of_50([&] { levels.fade_locals(); });
  std::println("member {:.1f} us, span {:.1f} us, locals {:.1f} us (checksum {})", member, span, locals,
               levels.first());
}
