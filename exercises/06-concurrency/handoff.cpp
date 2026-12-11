// Exercise: A hand-off between two threads
//
// An acquisition thread pushes frames, a processing thread pops them: exactly one of each.
// The Channel between them is correct and it is the bottleneck of the pipeline.
//
// Replace its implementation, keeping the interface, so that neither thread can ever make
// the other one wait. Measure the throughput and the latency of a frame before and after.
//
//   taskset -c 6-7 ./handoff
#include "handoff_measure.h"

#include <deque>
#include <mutex>

class Channel {
  std::mutex mutex_;
  std::deque<Frame> frames_;
  std::size_t capacity_;
public:
  explicit Channel(std::size_t capacity) : capacity_(capacity) {}

  bool try_push(const Frame& frame)  // producer thread only
  {
    const std::lock_guard lock(mutex_);
    if (frames_.size() == capacity_) return false;
    frames_.push_back(frame);
    return true;
  }

  bool try_pop(Frame& frame)  // consumer thread only
  {
    const std::lock_guard lock(mutex_);
    if (frames_.empty()) return false;
    frame = frames_.front();
    frames_.pop_front();
    return true;
  }
};

int main() { return measure_handoff<Channel>(); }
