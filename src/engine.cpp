#include "engine.hpp"
#include "order.hpp"
#include <chrono>

using Clock = std::chrono::high_resolution_clock;

TradingEngine::TradingEngine()
    : nextOrderId_(1), running_(false), orderQueue_(), orderbook_(),
      ordersProcessed_(0), tradesExecuted_(0), totalLatencyNanoseconds_(0),
      workerThread_() {}

TradingEngine::~TradingEngine() {
  Stop();
}

void TradingEngine::Start() {
  bool expected = false;
  if (!running_.compare_exchange_strong(expected, true))
    return;

  workerThread_ = std::thread(&TradingEngine::WorkerLoop, this);
}

void TradingEngine::Stop() {
  bool expected = true;
  if (!running_.compare_exchange_strong(expected, false))
    return;

  wakeCv_.notify_all();
  if (workerThread_.joinable())
    workerThread_.join();
}

OrderResponse TradingEngine::SubmitOrderRequest(OrderRequest request) {
  if (!running_.load()) {
    Start();
  }

  auto future = request.responsePromise.get_future();
  orderQueue_.SendOrder(std::move(request));
  wakeCv_.notify_one();
  return future.get();
}

OrderResponse TradingEngine::SubmitNewOrder(ClientId clientId,
                                            OrderType type,
                                            Price price,
                                            Quantity quantity,
                                            Side side) {
  OrderRequest request;
  request.order = std::make_shared<ClientOrder>(
      nextOrderId_.fetch_add(1), clientId, OrderCategory::NewOrder, type,
      price, quantity, side,
      static_cast<Timestamp>(Clock::now().time_since_epoch().count()));
  return SubmitOrderRequest(std::move(request));
}

OrderResponse TradingEngine::SubmitModifyOrder(ClientId clientId,
                                               OrderId orderId,
                                               Price price,
                                               Quantity quantity,
                                               Side side) {
  OrderRequest request;
  request.order = std::make_shared<ClientOrder>(
      orderId, clientId, OrderCategory::ModifyOrder, OrderType::GoodTillCancel,
      price, quantity, side,
      static_cast<Timestamp>(Clock::now().time_since_epoch().count()));
  return SubmitOrderRequest(std::move(request));
}

OrderResponse TradingEngine::SubmitCancelOrder(ClientId clientId,
                                               OrderId orderId) {
  OrderRequest request;
  request.order = std::make_shared<ClientOrder>(
      orderId, clientId, OrderCategory::CancelOrder, OrderType::GoodTillCancel,
      Constants::InvalidPrice, 0, Side::Buy,
      static_cast<Timestamp>(Clock::now().time_since_epoch().count()));
  return SubmitOrderRequest(std::move(request));
}

void TradingEngine::WorkerLoop() {
  while (running_.load() || orderQueue_.PendingOrders() > 0) {
    orderQueue_.ProcessOrders([this](OrderRequest request) {
      const auto start = Clock::now();
      OrderResponse response;
      {
        std::lock_guard<std::mutex> lock(orderbookMutex_);
        response = orderbook_.ProcessClientOrder(request.order);
      }
      const auto end = Clock::now();
      const auto latency =
          std::chrono::duration_cast<std::chrono::nanoseconds>(end - start)
              .count();
      totalLatencyNanoseconds_.fetch_add(static_cast<std::uint64_t>(latency));
      ordersProcessed_.fetch_add(1);
      tradesExecuted_.fetch_add(response.trades_.size());
      request.responsePromise.set_value(std::move(response));
    });

    std::unique_lock<std::mutex> lock(wakeMutex_);
    wakeCv_.wait_for(lock, std::chrono::milliseconds(1), [this] {
      return !running_.load() || orderQueue_.PendingOrders() > 0;
    });
  }
}

OrderBookSnapshot TradingEngine::GetSnapshot() const {
  std::lock_guard<std::mutex> lock(orderbookMutex_);
  return orderbook_.Snapshot();
}

std::size_t TradingEngine::OrdersProcessed() const {
  return ordersProcessed_.load();
}

std::size_t TradingEngine::TradesExecuted() const {
  return tradesExecuted_.load();
}

double TradingEngine::AverageLatencyMs() const {
  const auto count = ordersProcessed_.load();
  if (count == 0)
    return 0.0;
  return static_cast<double>(totalLatencyNanoseconds_.load()) /
         static_cast<double>(count) / 1000000.0;
}
