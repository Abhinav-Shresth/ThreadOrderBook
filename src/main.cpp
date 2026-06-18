#include "engine.hpp"
#include <iomanip>
#include <iostream>
#include <mutex>
#include <thread>

static void PrintSnapshot(const OrderBookSnapshot &snapshot) {
  std::cout << "Order book snapshot (total orders=" << snapshot.totalOrderCount_
            << ")\n";
  std::cout << std::setw(20) << "Buy price" << std::setw(20) << "Qty"
            << std::setw(20) << "Sell price" << std::setw(20) << "Qty"
            << "\n";
  std::size_t levels = std::max(snapshot.bids_.size(), snapshot.asks_.size());
  for (std::size_t i = 0; i < levels; ++i) {
    if (i < snapshot.bids_.size()) {
      std::cout << std::setw(20) << snapshot.bids_[i].price_
                << std::setw(20) << snapshot.bids_[i].quantity_;
    } else {
      std::cout << std::setw(20) << "-" << std::setw(20) << "-";
    }
    if (i < snapshot.asks_.size()) {
      std::cout << std::setw(20) << snapshot.asks_[i].price_
                << std::setw(20) << snapshot.asks_[i].quantity_;
    } else {
      std::cout << std::setw(20) << "-" << std::setw(20) << "-";
    }
    std::cout << "\n";
  }
}

int main() {
  TradingEngine engine;
  engine.Start();

  std::mutex printMutex;

  auto submitMarketActivity = [&](ClientId clientId, Price basePrice) {
    OrderResponse r1 = engine.SubmitNewOrder(clientId, OrderType::GoodTillCancel,
                                             basePrice, 15, Side::Buy);
    OrderResponse r2 = engine.SubmitNewOrder(clientId, OrderType::FillAndKill,
                                             basePrice + 5, 10, Side::Sell);
    OrderResponse r3 = engine.SubmitNewOrder(clientId, OrderType::MarketOrder,
                                             Constants::InvalidPrice, 12,
                                             Side::Sell);
    std::lock_guard<std::mutex> lock(printMutex);
    r1.Print();
    r2.Print();
    r3.Print();
  };

  std::thread client1(submitMarketActivity, 1u, Price{10});
  std::thread client2(submitMarketActivity, 2u, Price{11});

  std::thread client3([&]() {
    OrderResponse persistentResponse = engine.SubmitNewOrder(
        3u, OrderType::GoodTillCancel, Price{1}, 20, Side::Buy);
    OrderResponse modifyResponse = engine.SubmitModifyOrder(
        persistentResponse.clientId_, persistentResponse.orderId_, Price{5}, 20,
        Side::Buy);
    OrderResponse cancelResponse = engine.SubmitCancelOrder(
        persistentResponse.clientId_, persistentResponse.orderId_);
    std::lock_guard<std::mutex> lock(printMutex);
    std::cout << "Persistent order response:\n";
    persistentResponse.Print();
    std::cout << "Modify response:\n";
    modifyResponse.Print();
    std::cout << "Cancel response:\n";
    cancelResponse.Print();
  });

  client1.join();
  client2.join();
  client3.join();

  engine.Stop();

  auto snapshot = engine.GetSnapshot();
  PrintSnapshot(snapshot);
  std::cout << "Orders processed: " << engine.OrdersProcessed() << "\n";
  std::cout << "Trades executed: " << engine.TradesExecuted() << "\n";
  std::cout << "Average order latency (ms): " << std::fixed << std::setprecision(3)
            << engine.AverageLatencyMs() << "\n";

  return 0;
}
