#include "spsc.hpp"

OrderQueue::OrderQueue() : queue_{}, in_{0}, out_{0}, cachedIn_{0}, cachedOut_{0} {}

void OrderQueue::Send_Order(ClientOrderPointer order) {
  while (!TrySendOrder(order)) {}
}

bool OrderQueue::TrySendOrder(ClientOrderPointer order) {
  auto currentIn = cachedIn_;
  auto currentOut = cachedOut_;
  if (currentIn == currentOut + MAX_OUTSTANDING_ORDERS) {
    currentOut = out_.load(std::memory_order_acquire);
    if (currentIn == currentOut + MAX_OUTSTANDING_ORDERS)
      return false;
    cachedOut_ = currentOut;
  }

  queue_[currentIn % MAX_OUTSTANDING_ORDERS] = std::move(order);
  cachedIn_ = currentIn + 1;
  in_.store(cachedIn_, std::memory_order_release);
  return true;
}

void OrderQueue::ProcessOrders(
    const std::function<void(ClientOrderPointer)> &handler) {
  auto available = in_.load(std::memory_order_acquire);
  while (cachedOut_ < available) {
    auto order = queue_[cachedOut_ % MAX_OUTSTANDING_ORDERS];
    handler(order);
    ++cachedOut_;
    out_.store(cachedOut_, std::memory_order_release);
    if (cachedOut_ == available) {
      available = in_.load(std::memory_order_acquire);
    }
  }
}

std::size_t OrderQueue::PendingOrders() const {
  return in_.load(std::memory_order_acquire) -
         out_.load(std::memory_order_acquire);
}
