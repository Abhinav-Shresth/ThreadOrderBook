#include "engine.hpp"
#include <cassert>
#include <iostream>

int main() {
  TradingEngine engine;
  engine.Start();

  auto buyResponse = engine.SubmitNewOrder(1u, OrderType::GoodTillCancel, 100, 10, Side::Buy);
  auto sellResponse = engine.SubmitNewOrder(2u, OrderType::GoodTillCancel, 100, 10, Side::Sell);

  assert(buyResponse.status_ != OrderStatus::Rejected);
  assert(sellResponse.status_ != OrderStatus::Rejected);

  auto snapshot = engine.GetSnapshot();
  assert(snapshot.totalOrderCount_ == 0);

  engine.Stop();

  std::cout << "Engine integration test passed: " << engine.OrdersProcessed()
            << " orders processed, " << engine.TradesExecuted()
            << " trades executed.\n";
  return 0;
}
