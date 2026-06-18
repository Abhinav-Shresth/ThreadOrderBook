#include "engine.hpp"
#include <cassert>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

int main() {
  TradingEngine engine;
  engine.Start();

  std::vector<OrderResponse> responses;
  std::mutex responseMutex;

  auto submitWorkflow = [&](ClientId clientId, Price limitPrice) {
    OrderResponse buyResponse = engine.SubmitNewOrder(clientId, OrderType::GoodTillCancel,
                                                     limitPrice, 10, Side::Buy);
    OrderResponse sellResponse = engine.SubmitNewOrder(clientId + 10u,
                                                      OrderType::GoodTillCancel,
                                                      limitPrice, 10, Side::Sell);

    std::lock_guard<std::mutex> lock(responseMutex);
    responses.push_back(buyResponse);
    responses.push_back(sellResponse);
  };

  std::thread clientA(submitWorkflow, 1u, Price{100});
  std::thread clientB(submitWorkflow, 2u, Price{100});

  clientA.join();
  clientB.join();

  assert(responses.size() == 4);
  for (const auto &response : responses) {
    assert(response.status_ != OrderStatus::Rejected);
  }

  auto snapshot = engine.GetSnapshot();
  assert(snapshot.totalOrderCount_ == 0);
  assert(engine.OrdersProcessed() >= 4);

  engine.Stop();

  std::cout << "Thread-safe engine integration test passed: "
            << engine.OrdersProcessed() << " orders processed, "
            << engine.TradesExecuted() << " trades executed.\n";
  return 0;
}
