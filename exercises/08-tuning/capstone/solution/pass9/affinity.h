#pragma once

#include <pthread.h>
#include <sched.h>

// Pins the calling thread to one core; a negative core leaves the thread where the OS puts it.
inline void pin_this_thread(int core)
{
  if (core < 0) return;
  cpu_set_t set;
  CPU_ZERO(&set);
  CPU_SET(core, &set);
  pthread_setaffinity_np(pthread_self(), sizeof(set), &set);
}
