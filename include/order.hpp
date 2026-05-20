#pragma once
#include "constants.hpp"
#include <stdexcept>
#include <memory>
#include <list>
#include "order_response.hpp"

class Order {
public:
  Order(OrderId orderId, ClientId clientId, Price price, Quantity quantity,
        Side side, OrderType orderType, Timestamp timestamp = 0)
      : orderId_(orderId), clientId_(clientId), price_(price),
        initialQuantity_(quantity), remainingQuantity_(quantity), side_(side),
        orderType_(orderType), timestamp_(timestamp) {}

  Order(OrderId orderId, ClientId clientId, Quantity quantity, Side side,
        Timestamp timestamp = 0)
      : orderId_(orderId), clientId_(clientId), price_(Constants::InvalidPrice),
        initialQuantity_(quantity), remainingQuantity_(quantity), side_(side),
        orderType_(OrderType::MarketOrder), timestamp_(timestamp) {}

  OrderId GetOrderId() const { return orderId_; }
  ClientId GetClientId() const { return clientId_; }
  Price GetPrice() const { return price_; }
  Side GetSide() const { return side_; }
  Quantity GetInitialQuantity() const { return initialQuantity_; }
  Quantity GetRemainingQuantity() const { return remainingQuantity_; }
  OrderType GetOrderType() const { return orderType_; }
  Timestamp GetTimestamp() const { return timestamp_; }

  bool IsFilled() const { return remainingQuantity_ == 0; }

  void Fill(const Quantity quantity) {
    if (quantity > remainingQuantity_) {
      throw std::logic_error("fill quantity > remaining quantity");
    }
    remainingQuantity_ -= quantity;
  }

  void ToGoodTillCancel(Price setPrice) {
    if (orderType_ != OrderType::MarketOrder) {
      throw std::logic_error("Conversion supported only from MarketOrder");
    }
    price_ = setPrice;
    orderType_ = OrderType::GoodTillCancel;
  }

private:
  OrderId orderId_;
  ClientId clientId_;
  Price price_;
  Quantity initialQuantity_;
  Quantity remainingQuantity_;
  Side side_;
  OrderType orderType_;
  Timestamp timestamp_;
};

using OrderPointer = std::shared_ptr<Order>;
using OrderPointers = std::list<OrderPointer>;

class OrderModify {
public:
  OrderModify(OrderId orderId, Side side, Price price, Quantity quantity)
      : orderId_(orderId), price_(price), side_(side), quantity_(quantity) {}

  OrderId GetOrderId() const { return orderId_; }
  Price GetPrice() const { return price_; }
  Side GetSide() const { return side_; }
  Quantity GetQuantity() const { return quantity_; }

  OrderPointer ToOrderPointer(OrderType type, ClientId clientId,
                               Timestamp timestamp) const {
    if (type == OrderType::MarketOrder) {
      return std::make_shared<Order>(orderId_, clientId, quantity_, side_,
                                     timestamp);
    }
    return std::make_shared<Order>(orderId_, clientId, price_, quantity_, side_,
                                   type, timestamp);
  }

private:
  OrderId orderId_;
  Price price_;
  Side side_;
  Quantity quantity_;
};

class ClientOrder {
public:
  ClientOrder() = default;

  ClientOrder(OrderId orderId, ClientId clientId, OrderCategory category,
              OrderType type, Price price, Quantity quantity, Side side,
              Timestamp timestamp = 0)
      : orderId_(orderId), clientId_(clientId), category_(category), type_(type),
        price_(price), quantity_(quantity), side_(side),
        timestamp_(timestamp) {}

  OrderId GetOrderId() const { return orderId_; }
  ClientId GetClientId() const { return clientId_; }
  OrderCategory GetOrderCategory() const { return category_; }
  OrderType GetOrderType() const { return type_; }
  Price GetPrice() const { return price_; }
  Quantity GetQuantity() const { return quantity_; }
  Side GetSide() const { return side_; }
  Timestamp GetTimestamp() const { return timestamp_; }

  OrderPointer ClientToNewOrder() const {
    if (category_ != OrderCategory::NewOrder)
      throw std::logic_error("Cannot convert to new order");
    if (type_ == OrderType::MarketOrder) {
      return std::make_shared<Order>(orderId_, clientId_, quantity_, side_,
                                     timestamp_);
    }
    return std::make_shared<Order>(orderId_, clientId_, price_, quantity_, side_,
                                   type_, timestamp_);
  }

private:
  OrderId orderId_ = 0;
  ClientId clientId_ = 0;
  OrderCategory category_ = OrderCategory::NewOrder;
  OrderType type_ = OrderType::GoodTillCancel;
  Price price_ = Constants::InvalidPrice;
  Quantity quantity_ = 0;
  Side side_ = Side::Buy;
  Timestamp timestamp_ = 0;
};

using ClientOrderPointer = std::shared_ptr<ClientOrder>;
