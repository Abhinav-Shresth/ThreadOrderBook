#include "engine.hpp"
#include "order.hpp"
#include <chrono>

using Clock = std::chrono::high_resolution_clock;

TradingEngine::TradingEngine()
    : nextOrderId_(1), running_(false), ordersProcessed_(0), tradesExecuted_(0),
      totalLatencyNanoseconds_(0) {}

TradingEngine::~TradingEngine() {
  Stop();
}

void TradingEngine::Start() {
  running_.store(true);
}

void TradingEngine::Stop() {
  running_.store(false);
}

OrderResponse TradingEngine::SubmitNewOrder(ClientId clientId,
                                            OrderType type,
                                            Price price,
                                            Quantity quantity,
                                            Side side) {
  ClientOrder order(nextOrderId_.fetch_add(1), clientId,
                    OrderCategory::NewOrder, type, price, quantity, side,
                    static_cast<Timestamp>(Clock::now().time_since_epoch().count()));
  const auto start = Clock::now();
  OrderResponse response = orderbook_.ProcessClientOrder(std::make_shared<ClientOrder>(order));
  const auto end = Clock::now();
  const auto latency =
      std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
  totalLatencyNanoseconds_.fetch_add(static_cast<std::uint64_t>(latency));
  ordersProcessed_.fetch_add(1);
  tradesExecuted_.fetch_add(response.trades_.size());
  return response;
}

OrderResponse TradingEngine::SubmitModifyOrder(ClientId clientId,
                                               OrderId orderId,
                                               Price price,
                                               Quantity quantity,
                                               Side side) {
  ClientOrder order(orderId, clientId, OrderCategory::ModifyOrder,
                    OrderType::GoodTillCancel, price, quantity, side,
                    static_cast<Timestamp>(Clock::now().time_since_epoch().count()));
  const auto start = Clock::now();
  OrderResponse response = orderbook_.ProcessClientOrder(std::make_shared<ClientOrder>(order));
  const auto end = Clock::now();
  const auto latency =
      std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
  totalLatencyNanoseconds_.fetch_add(static_cast<std::uint64_t>(latency));
  ordersProcessed_.fetch_add(1);
  tradesExecuted_.fetch_add(response.trades_.size());
  return response;
}

OrderResponse TradingEngine::SubmitCancelOrder(ClientId clientId,
                                               OrderId orderId) {
  ClientOrder order(orderId, clientId, OrderCategory::CancelOrder,
                    OrderType::GoodTillCancel, Constants::InvalidPrice, 0,
                    Side::Buy,
                    static_cast<Timestamp>(Clock::now().time_since_epoch().count()));
  const auto start = Clock::now();
  OrderResponse response = orderbook_.ProcessClientOrder(std::make_shared<ClientOrder>(order));
  const auto end = Clock::now();
  const auto latency =
      std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
  totalLatencyNanoseconds_.fetch_add(static_cast<std::uint64_t>(latency));
  ordersProcessed_.fetch_add(1);
  tradesExecuted_.fetch_add(response.trades_.size());
  return response;
}

OrderBookSnapshot TradingEngine::GetSnapshot() const {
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
