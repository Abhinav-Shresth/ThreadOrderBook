#pragma once
#include <cstdint>
#include <limits>

// Supported order lifecycle and trading primitives.
enum class OrderType { GoodTillCancel, FillAndKill, MarketOrder };
enum class OrderCategory { NewOrder, ModifyOrder, CancelOrder };
enum class Side { Buy, Sell };

using Quantity = std::uint32_t;
using Price = std::int32_t;
using OrderId = std::uint64_t;
using ClientId = std::uint32_t;
using Timestamp = std::uint64_t;

struct Constants {
  static constexpr Price InvalidPrice = std::numeric_limits<Price>::min();
};
