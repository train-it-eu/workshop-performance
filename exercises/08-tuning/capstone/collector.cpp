#include "collector.h"
#include <chrono>
#include <thread>

void Collector::send(std::string_view snapshot)
{
  std::this_thread::sleep_for(std::chrono::milliseconds(2));   // the network round trip
  bytes_ += snapshot.size();
  ++received_;
}
