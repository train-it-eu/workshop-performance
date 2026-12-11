// A fixed-size pool: all the memory is taken up front, a free block stores the pointer to the
// next free block inside itself (an intrusive free list), allocation and release are a few
// instructions and never call the allocator or the kernel.
#pragma once

#include <cstddef>
#include <memory>
#include <new>
#include <utility>

template<typename T>
class pool {
  union block {
    block* next;                                   // while the block is free
    alignas(T) std::byte storage[sizeof(T)];       // while it holds a T
  };
  std::unique_ptr<block[]> blocks_;
  block* free_ = nullptr;
public:
  explicit pool(std::size_t capacity) : blocks_(std::make_unique_for_overwrite<block[]>(capacity))
  {
    for (std::size_t i = capacity; i-- > 0;) {     // thread every block onto the free list
      blocks_[i].next = free_;
      free_ = &blocks_[i];
    }
  }

  template<typename... Args>
  [[nodiscard]] T* create(Args&&... args)
  {
    if (free_ == nullptr) return nullptr;          // exhausted: the caller decides what that means
    block* const next = free_->next;               // read it before T overwrites it
    T* object = ::new (static_cast<void*>(free_)) T(std::forward<Args>(args)...);
    free_ = next;                                  // only now: a throwing constructor loses nothing
    return object;
  }

  void destroy(T* object) noexcept
  {
    object->~T();
    free_ = ::new (static_cast<void*>(object)) block{.next = free_};   // the block is a link again
  }
};
