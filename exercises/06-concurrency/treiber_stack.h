// A lock-free stack as it is usually first written. It is NOT safe to use: pop() has the
// ABA problem and reads a node that another thread may already have deleted.
// It exists to be read on a slide, and to show what memory reclamation has to solve.
#pragma once

#include <atomic>

template<typename T>
class TreiberStack {
  struct Node {
    T value;
    Node* next;
  };
  std::atomic<Node*> head_ = nullptr;
public:
  void push(const T& value)
  {
    Node* const node = new Node{value, head_.load(std::memory_order_relaxed)};
    while (!head_.compare_exchange_weak(node->next, node, std::memory_order_release, std::memory_order_relaxed)) {}
  }

  bool pop(T& value)
  {
    Node* top = head_.load(std::memory_order_acquire);
    while (top && !head_.compare_exchange_weak(top, top->next, std::memory_order_acquire)) {}
    if (!top) return false;
    value = top->value;
    delete top;
    return true;
  }
};
