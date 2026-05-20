#pragma once

#include <cstddef>
#include <atomic>
#include <functional>
#include <memory>
#include "order.hpp"

class OrderBook;

class OrderQueue {
public:
  OrderQueue();
  void Send_Order(ClientOrderPointer order);
  bool TrySendOrder(ClientOrderPointer order);
  void ProcessOrders(const std::function<void(ClientOrderPointer)> &handler);
  std::size_t PendingOrders() const;

private:
  static constexpr std::size_t MAX_OUTSTANDING_ORDERS = 4096;

  std::shared_ptr<ClientOrder> queue_[MAX_OUTSTANDING_ORDERS];
  alignas(64) std::atomic<std::size_t> in_;
  alignas(64) std::atomic<std::size_t> out_;
  std::size_t cachedIn_;
  std::size_t cachedOut_;
};
