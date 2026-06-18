#pragma once

#include "orderbook.hpp"
#include "order_response.hpp"
#include "spsc.hpp"
#include <atomic>
#include <condition_variable>
#include <future>
#include <mutex>
#include <thread>
#include <vector>

struct OrderRequest {
  ClientOrderPointer order;
  std::promise<OrderResponse> responsePromise;
};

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
  void WorkerLoop();
  OrderResponse SubmitOrderRequest(OrderRequest request);

  std::atomic<OrderId> nextOrderId_;
  std::atomic<bool> running_;
  SpscQueue<OrderRequest> orderQueue_;
  OrderBook orderbook_;
  std::atomic<std::size_t> ordersProcessed_;
  std::atomic<std::size_t> tradesExecuted_;
  std::atomic<std::uint64_t> totalLatencyNanoseconds_;
  std::thread workerThread_;
  std::mutex wakeMutex_;
  std::condition_variable wakeCv_;
  mutable std::mutex orderbookMutex_;
};
