#include "orderbook.hpp"
#include "constants.hpp"
#include "order.hpp"
#include <algorithm>
#include <cstddef>
#include <stdexcept>

OrderbookLevelInfos::OrderbookLevelInfos(const LevelInfos &bids,
                                         const LevelInfos &asks)
    : bids_(bids), asks_(asks) {}

const LevelInfos &OrderbookLevelInfos::GetBids() const { return bids_; }
const LevelInfos &OrderbookLevelInfos::GetAsks() const { return asks_; }

std::size_t OrderbookLevelInfos::GetSize() const {
  return std::max(bids_.size(), asks_.size());
}

bool OrderBook::CanMatch(Side side, Price price) const {
  if (side == Side::Sell) {
    if (bids_.empty())
      return false;
    return price <= bids_.begin()->first;
  }
  if (asks_.empty())
    return false;
  return price >= asks_.begin()->first;
}

OrderPointers::iterator OrderBook::FindCounterparty(OrderPointers &list,
                                                    ClientId excludedClient) {
  return std::find_if(list.begin(), list.end(), [&](const OrderPointer &order) {
    return order->GetClientId() != excludedClient;
  });
}

Trades OrderBook::MatchOrder() {
  Trades trades;
  trades.reserve(orders_.size());

  while (!bids_.empty() && !asks_.empty()) {
    auto bidLevelIt = bids_.begin();
    auto askLevelIt = asks_.begin();

    if (bidLevelIt->first < askLevelIt->first)
      break;

    OrderPointers &bidList = bidLevelIt->second;
    OrderPointers &askList = askLevelIt->second;

    if (bidList.empty() || askList.empty())
      break;

    OrderPointers::iterator bidIt = FindCounterparty(bidList, askList.front()->GetClientId());
    OrderPointers::iterator askIt = FindCounterparty(askList, bidList.front()->GetClientId());

    if (bidIt == bidList.end() || askIt == askList.end())
      break;

    OrderPointer currentBid = *bidIt;
    OrderPointer currentAsk = *askIt;

    if (currentBid->GetPrice() < currentAsk->GetPrice())
      break;

    Quantity matchQuantity = std::min(currentBid->GetRemainingQuantity(),
                                      currentAsk->GetRemainingQuantity());

    currentBid->Fill(matchQuantity);
    currentAsk->Fill(matchQuantity);

    trades.emplace_back(TradeInfo{currentBid->GetOrderId(), currentBid->GetPrice(), matchQuantity},
                        TradeInfo{currentAsk->GetOrderId(), currentAsk->GetPrice(), matchQuantity});

    if (currentAsk->IsFilled()) {
      orders_.erase(currentAsk->GetOrderId());
      askIt = askList.erase(askIt);
    }
    if (currentBid->IsFilled()) {
      orders_.erase(currentBid->GetOrderId());
      bidIt = bidList.erase(bidIt);
    }

    if (askList.empty())
      asks_.erase(askLevelIt);
    if (bidList.empty())
      bids_.erase(bidLevelIt);
  }

  return trades;
}

Trades OrderBook::AddOrder(OrderPointer order) {
  if (orders_.count(order->GetOrderId()))
    return {};

  if (order->GetOrderType() == OrderType::MarketOrder) {
    if (order->GetSide() == Side::Buy && !asks_.empty()) {
      order->ToGoodTillCancel(asks_.rbegin()->first);
    } else if (order->GetSide() == Side::Sell && !bids_.empty()) {
      order->ToGoodTillCancel(bids_.rbegin()->first);
    } else {
      return {};
    }
  }

  if (order->GetOrderType() == OrderType::FillAndKill &&
      !CanMatch(order->GetSide(), order->GetPrice()))
    return {};

  OrderPointers *priceLevels = nullptr;
  if (order->GetSide() == Side::Sell) {
    priceLevels = &asks_[order->GetPrice()];
  } else {
    priceLevels = &bids_[order->GetPrice()];
  }
  priceLevels->push_back(order);
  OrderPointers::iterator iterator = std::prev(priceLevels->end());

  OrderEntry entry;
  entry.order_ = order;
  entry.location_ = iterator;
  orders_.insert(std::make_pair(order->GetOrderId(), entry));

  Trades trades = MatchOrder();
  if (order->GetOrderType() == OrderType::FillAndKill && !order->IsFilled()) {
    CancelOrder(order->GetOrderId());
  }
  return trades;
}

void OrderBook::CancelOrder(OrderId orderId) {
  if (!orders_.count(orderId))
    return;

  const OrderEntry &entry = orders_.at(orderId);
  OrderPointer order = entry.order_;
  OrderPointers::iterator orderIterator = entry.location_;
  Price price = order->GetPrice();

  if (order->GetSide() == Side::Sell) {
    OrderPointers &list = asks_.at(price);
    list.erase(orderIterator);
    if (list.empty())
      asks_.erase(price);
  } else {
    OrderPointers &list = bids_.at(price);
    list.erase(orderIterator);
    if (list.empty())
      bids_.erase(price);
  }
  orders_.erase(orderId);
}

Trades OrderBook::ModifyOrder(OrderModify order, ClientId clientId,
                              Timestamp timestamp) {
  if (!orders_.count(order.GetOrderId()))
    return {};

  OrderPointer existingOrder = orders_.at(order.GetOrderId()).order_;
  if (existingOrder->GetClientId() != clientId)
    return {};

  OrderPointer replacementOrder = order.ToOrderPointer(existingOrder->GetOrderType(), clientId, timestamp);
  CancelOrder(order.GetOrderId());
  return AddOrder(replacementOrder);
}

std::size_t OrderBook::Size() const { return orders_.size(); }

OrderResponse OrderBook::BuildResponse(const OrderPointer &order,
                                       const Trades &trades,
                                       OrderStatus status,
                                       std::string message) const {
  OrderResponse response;
  response.orderId_ = order->GetOrderId();
  response.clientId_ = order->GetClientId();
  response.status_ = status;
  response.filledQuantity_ = 0;
  response.remainingQuantity_ = order->GetRemainingQuantity();
  response.trades_ = trades;
  response.message_ = std::move(message);

  for (std::size_t i = 0; i < trades.size(); ++i) {
    response.filledQuantity_ += trades[i].GetBidTrade().quantity_;
  }

  return response;
}

OrderResponse OrderBook::ProcessClientOrder(ClientOrderPointer order) {
  OrderPointer responseOrder = std::make_shared<Order>(order->GetOrderId(),
                                                       order->GetClientId(),
                                                       order->GetPrice(),
                                                       order->GetQuantity(),
                                                       order->GetSide(),
                                                       order->GetOrderType(),
                                                       order->GetTimestamp());

  switch (order->GetOrderCategory()) {
  case OrderCategory::NewOrder: {
    OrderPointer ptr = order->ClientToNewOrder();
    Trades trades = AddOrder(ptr);
    OrderStatus status = OrderStatus::Accepted;
    if (ptr->IsFilled())
      status = OrderStatus::Filled;
    else if (!trades.empty())
      status = OrderStatus::PartiallyFilled;
    OrderResponse response = BuildResponse(ptr, trades, status);
    return response;
  }
  case OrderCategory::ModifyOrder: {
    if (!orders_.count(order->GetOrderId())) {
      OrderResponse response = BuildResponse(responseOrder, {},
                                             OrderStatus::Rejected,
                                             "Order not found");
      return response;
    }
    OrderPointer existingOrder = orders_.at(order->GetOrderId()).order_;
    if (existingOrder->GetClientId() != order->GetClientId()) {
      OrderResponse response = BuildResponse(responseOrder, {},
                                             OrderStatus::Rejected,
                                             "Unauthorized modification");
      return response;
    }
    OrderModify modReq(order->GetOrderId(), order->GetSide(), order->GetPrice(),
                       order->GetQuantity());
    OrderPointer modifiedOrderPtr = modReq.ToOrderPointer(
        existingOrder->GetOrderType(), order->GetClientId(), order->GetTimestamp());
    Trades trades = ModifyOrder(modReq, order->GetClientId(), order->GetTimestamp());
    OrderStatus status = trades.empty() ? OrderStatus::Accepted
                                        : OrderStatus::PartiallyFilled;
    OrderResponse response = BuildResponse(modifiedOrderPtr, trades, status);
    return response;
  }
  case OrderCategory::CancelOrder: {
    if (!orders_.count(order->GetOrderId())) {
      OrderResponse response = BuildResponse(responseOrder, {},
                                             OrderStatus::Rejected,
                                             "Order not found");
      return response;
    }
    OrderPointer existingOrder = orders_.at(order->GetOrderId()).order_;
    if (existingOrder->GetClientId() != order->GetClientId()) {
      OrderResponse response = BuildResponse(responseOrder, {},
                                             OrderStatus::Rejected,
                                             "Unauthorized cancel");
      return response;
    }
    CancelOrder(order->GetOrderId());
    OrderResponse response = BuildResponse(existingOrder, {},
                                           OrderStatus::Cancelled,
                                           "Order cancelled");
    return response;
  }
  default: {
    OrderResponse response = BuildResponse(responseOrder, {},
                                           OrderStatus::Rejected,
                                           "Invalid order category");
    return response;
  }
  }
}

OrderbookLevelInfos OrderBook::GetOrderInfos() const {
  LevelInfos asksSnapshot;
  LevelInfos bidsSnapshot;
  asksSnapshot.reserve(this->Size());
  bidsSnapshot.reserve(this->Size());

  auto createLevelInfo = [](Price price, const OrderPointers &orders) {
    Quantity levelQuantity = 0;
    for (OrderPointers::const_iterator it = orders.begin(); it != orders.end(); ++it) {
      levelQuantity += (*it)->GetRemainingQuantity();
    }
    return LevelInfo{price, levelQuantity, orders.size()};
  };

  for (std::map<Price, OrderPointers, std::less<Price> >::const_iterator it = asks_.begin();
       it != asks_.end(); ++it) {
    asksSnapshot.emplace_back(createLevelInfo(it->first, it->second));
  }
  for (std::map<Price, OrderPointers, std::greater<Price> >::const_iterator it = bids_.begin();
       it != bids_.end(); ++it) {
    bidsSnapshot.emplace_back(createLevelInfo(it->first, it->second));
  }
  return OrderbookLevelInfos(bidsSnapshot, asksSnapshot);
}

OrderBookSnapshot OrderBook::Snapshot() const {
  OrderBookSnapshot snapshot;
  snapshot.totalOrderCount_ = Size();
  snapshot.bids_.reserve(bids_.size());
  snapshot.asks_.reserve(asks_.size());

  for (std::map<Price, OrderPointers, std::greater<Price> >::const_iterator it = bids_.begin();
       it != bids_.end(); ++it) {
    Quantity quantity = 0;
    for (OrderPointers::const_iterator orderIt = it->second.begin(); orderIt != it->second.end(); ++orderIt) {
      quantity += (*orderIt)->GetRemainingQuantity();
    }
    snapshot.bids_.push_back(LevelInfo{it->first, quantity, it->second.size()});
  }
  for (std::map<Price, OrderPointers, std::less<Price> >::const_iterator it = asks_.begin();
       it != asks_.end(); ++it) {
    Quantity quantity = 0;
    for (OrderPointers::const_iterator orderIt = it->second.begin(); orderIt != it->second.end(); ++orderIt) {
      quantity += (*orderIt)->GetRemainingQuantity();
    }
    snapshot.asks_.push_back(LevelInfo{it->first, quantity, it->second.size()});
  }

  return snapshot;
}
