#pragma once

#include <atomic>
#include <cstddef>
#include <functional>
#include <memory>
#include <thread>
#include <utility>
#include "order.hpp"

template <typename T>
class SpscQueue {
public:
  SpscQueue();
  void SendOrder(T item);
  bool TrySendOrder(T item);
  void ProcessOrders(const std::function<void(T)> &handler);
  std::size_t PendingOrders() const;

private:
  static constexpr std::size_t MAX_OUTSTANDING_ORDERS = 4096;

  T queue_[MAX_OUTSTANDING_ORDERS];
  alignas(64) std::atomic<std::size_t> in_;
  alignas(64) std::atomic<std::size_t> out_;
  std::size_t cachedIn_;
  std::size_t cachedOut_;
};

using OrderQueue = SpscQueue<ClientOrderPointer>;

template <typename T>
SpscQueue<T>::SpscQueue()
    : queue_{}, in_{0}, out_{0}, cachedIn_{0}, cachedOut_{0} {}

template <typename T>
void SpscQueue<T>::SendOrder(T item) {
  while (!TrySendOrder(std::move(item))) {
    std::this_thread::yield();
  }
}

template <typename T>
bool SpscQueue<T>::TrySendOrder(T item) {
  auto currentIn = cachedIn_;
  auto currentOut = cachedOut_;
  if (currentIn == currentOut + MAX_OUTSTANDING_ORDERS) {
    currentOut = out_.load(std::memory_order_acquire);
    if (currentIn == currentOut + MAX_OUTSTANDING_ORDERS)
      return false;
    cachedOut_ = currentOut;
  }

  queue_[currentIn % MAX_OUTSTANDING_ORDERS] = std::move(item);
  cachedIn_ = currentIn + 1;
  in_.store(cachedIn_, std::memory_order_release);
  return true;
}

template <typename T>
void SpscQueue<T>::ProcessOrders(
    const std::function<void(T)> &handler) {
  auto available = in_.load(std::memory_order_acquire);
  while (cachedOut_ < available) {
    T order = std::move(queue_[cachedOut_ % MAX_OUTSTANDING_ORDERS]);
    handler(std::move(order));
    ++cachedOut_;
    out_.store(cachedOut_, std::memory_order_release);
    if (cachedOut_ == available) {
      available = in_.load(std::memory_order_acquire);
    }
  }
}

template <typename T>
std::size_t SpscQueue<T>::PendingOrders() const {
  return in_.load(std::memory_order_acquire) -
         out_.load(std::memory_order_acquire);
}
