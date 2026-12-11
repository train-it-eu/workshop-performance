// A minimal open-addressing hash map: one array of slots, linear probing, no erase.
// Enough to measure the layout; use absl::flat_hash_map or boost::unordered_flat_map in a product.
#pragma once

#include "common.h"
#include <bit>
#include <cstddef>
#include <cstdint>
#include <vector>

class flat_hash_map {
  struct slot {
    std::uint64_t key;
    std::uint64_t value;
  };
  static constexpr std::uint64_t empty = ~std::uint64_t{0};
  std::vector<slot> slots_;
  std::size_t mask_;
  std::size_t size_ = 0;

  void grow()
  {
    std::vector<slot> old = std::move(slots_);
    slots_.assign(old.size() * 2, slot{empty, 0});
    mask_ = slots_.size() - 1;
    size_ = 0;
    for (const slot& s : old)
      if (s.key != empty) insert(s.key, s.value);
  }
public:
  explicit flat_hash_map(std::size_t expected = 8)
      : slots_(std::bit_ceil(expected * 2), slot{empty, 0}), mask_(slots_.size() - 1)
  {
  }

  void insert(std::uint64_t key, std::uint64_t value)
  {
    if (2 * (size_ + 1) > slots_.size()) grow();   // at most half full
    std::size_t i = mix(key) & mask_;
    while (slots_[i].key != empty && slots_[i].key != key) i = (i + 1) & mask_;   // the next slot
    if (slots_[i].key == empty) ++size_;
    slots_[i] = {key, value};
  }

  [[nodiscard]] const std::uint64_t* find(std::uint64_t key) const
  {
    std::size_t i = mix(key) & mask_;
    while (slots_[i].key != empty) {
      if (slots_[i].key == key) return &slots_[i].value;
      i = (i + 1) & mask_;
    }
    return nullptr;
  }

  [[nodiscard]] std::size_t size() const { return size_; }
};
