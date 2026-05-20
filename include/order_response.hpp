#pragma once

#include "constants.hpp"
#include "trades.hpp"
#include <string>
#include <iostream>

enum class OrderStatus {
  Accepted,
  PartiallyFilled,
  Filled,
  Cancelled,
  Rejected,
  NoAction
};

struct OrderResponse {
  OrderId orderId_ = 0;
  ClientId clientId_ = 0;
  OrderStatus status_ = OrderStatus::NoAction;
  Quantity filledQuantity_ = 0;
  Quantity remainingQuantity_ = 0;
  Trades trades_;
  std::string message_;

  void Print() const {
    std::cout << "Execution report for order " << orderId_ << " (client "
              << clientId_ << "): ";
    switch (status_) {
    case OrderStatus::Accepted:
      std::cout << "Accepted";
      break;
    case OrderStatus::PartiallyFilled:
      std::cout << "Partially filled";
      break;
    case OrderStatus::Filled:
      std::cout << "Filled";
      break;
    case OrderStatus::Cancelled:
      std::cout << "Cancelled";
      break;
    case OrderStatus::Rejected:
      std::cout << "Rejected";
      break;
    default:
      std::cout << "No action";
      break;
    }
    std::cout << " | filled=" << filledQuantity_
              << " remaining=" << remainingQuantity_;
    if (!message_.empty()) {
      std::cout << " | " << message_;
    }
    std::cout << "\n";
    for (std::size_t i = 0; i < trades_.size(); ++i) {
      trades_[i].PrintTrade();
    }
  }
};
