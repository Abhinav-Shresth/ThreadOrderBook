#pragma once

#include "orderbook.hpp"
#include <atomic>
#include <vector>

class TradingEngine {
public:
  TradingEngine();
  ~TradingEngine();

  void Start();
  void Stop();

  OrderResponse SubmitNewOrder(ClientId clientId,
                               OrderType type,
                               Price price,
                               Quantity quantity,
                               Side side);

  OrderResponse SubmitModifyOrder(ClientId clientId,
                                  OrderId orderId,
                                  Price price,
                                  Quantity quantity,
                                  Side side);

  OrderResponse SubmitCancelOrder(ClientId clientId,
                                  OrderId orderId);

  OrderBookSnapshot GetSnapshot() const;
  std::size_t OrdersProcessed() const;
  std::size_t TradesExecuted() const;
  double AverageLatencyMs() const;

private:
  std::atomic<OrderId> nextOrderId_;
  std::atomic<bool> running_;
  OrderBook orderbook_;
  std::atomic<std::size_t> ordersProcessed_;
  std::atomic<std::size_t> tradesExecuted_;
  std::atomic<std::uint64_t> totalLatencyNanoseconds_;
};
