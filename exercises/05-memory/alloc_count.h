// Counts every call to operator new in the program. Include it in exactly one source file.
#pragma once

#include <cstddef>
#include <cstdlib>
#include <new>

inline std::size_t allocation_count = 0;

void* operator new(std::size_t bytes)
{
  ++allocation_count;
  if (void* p = std::malloc(bytes)) return p;
  throw std::bad_alloc{};
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
