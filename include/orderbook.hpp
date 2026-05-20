#pragma once
#include "constants.hpp"
#include "order.hpp"
#include "trades.hpp"
#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <vector>

struct LevelInfo {
  Price price_;
  Quantity quantity_;
  std::size_t orderCount_;
};

using LevelInfos = std::vector<LevelInfo>;

class OrderbookLevelInfos {
public:
  OrderbookLevelInfos(const LevelInfos &bids, const LevelInfos &asks);
  std::size_t GetSize() const;
  const LevelInfos &GetBids() const;
  const LevelInfos &GetAsks() const;

private:
  LevelInfos bids_;
  LevelInfos asks_;
};

struct OrderBookSnapshot {
  std::size_t totalOrderCount_ = 0;
  LevelInfos bids_;
  LevelInfos asks_;
};

class OrderBook {
private:
  struct OrderEntry {
    OrderPointer order_{nullptr};
    OrderPointers::iterator location_;
  };

  std::map<Price, OrderPointers, std::greater<Price>> bids_;
  std::map<Price, OrderPointers, std::less<Price>> asks_;
  std::map<OrderId, OrderEntry> orders_;

  bool CanMatch(Side side, Price price) const;
  Trades MatchOrder();
  static OrderPointers::iterator FindCounterparty(OrderPointers &list,
                                                 ClientId excludedClient);
  OrderResponse BuildResponse(const OrderPointer &order, const Trades &trades,
                              OrderStatus status,
                              std::string message = "") const;

public:
  Trades AddOrder(OrderPointer order);
  void CancelOrder(OrderId orderId);
  Trades ModifyOrder(OrderModify order, ClientId clientId,
                    Timestamp timestamp);
  std::size_t Size() const;
  OrderResponse ProcessClientOrder(ClientOrderPointer order);
  OrderbookLevelInfos GetOrderInfos() const;
  OrderBookSnapshot Snapshot() const;
};
