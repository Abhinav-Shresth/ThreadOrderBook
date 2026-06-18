# ThreadSafe-Cpp-Orderbook

A high-performance C++ order matching engine designed for low-latency trading systems. Implements a full order lifecycle (submit, modify, cancel) with execution matching, trade reporting, and thread-safe market data snapshots.

## Overview

This project demonstrates a production-grade order book architecture suitable for quantitative trading systems. It handles:

- **Order flow processing**: client requests routed through an engine-level request model
- **Order lifecycle**: New, Modify, and Cancel operations with client ownership tracking
- **Matching engine**: price/time priority matching with self-match prevention
- **Execution reports**: typed responses with trade details and fill information
- **Market snapshots**: top-of-book visibility with thread-safe state capture
- **Performance metrics**: order processing latency and throughput measurement

## Architecture

### Core Components

- **`TradingEngine`**: Client-facing API that wraps the orderbook. Submits orders, processes matches, and generates execution reports.
- **`OrderBook`**: Maintains buy/sell order queues, performs matching, and tracks client ownership to prevent unauthorized modifications.
- **`OrderQueue`**: Thread-safe queue abstraction for order flow that can be extended for async processing.
- **`OrderResponse`**: Typed execution report containing order status, filled/remaining quantities, and matched trades.

### Design Principles

- **Thread safety**: Single-writer pattern with producer-consumer isolation for concurrent processing- **Background worker**: `TradingEngine` uses a dedicated worker thread that consumes `OrderRequest` objects from an SPSC queue- **Data integrity**: Client ownership prevents unwanted order modifications or cancellations
- **Transparency**: Every order operation returns a detailed execution response
- **Performance**: Minimal locking overhead, designed for low-latency environments

## Directory structure

```
ThreadSafe-Cpp-Orderbook/
+-- Makefile
+-- README.md
+-- LICENSE
+-- include/
�   +-- constants.hpp
�   +-- engine.hpp
�   +-- helper.hpp
�   +-- order.hpp
�   +-- orderbook.hpp
�   +-- spsc.hpp
�   +-- trades.hpp
+-- src/
�   +-- engine.cpp
�   +-- helper.cpp
�   +-- main.cpp
�   +-- order.cpp
�   +-- orderbook.cpp
�   +-- spsc.cpp
+-- tests/
    +-- main.cpp
```

## Usage

The engine accepts order requests and returns typed execution reports with fill details.

```cpp
TradingEngine engine;

// Submit an order
OrderResponse response = engine.submitOrder(
    clientId, orderId, "AAPL", OrderSide::BUY, 100, 150.50
);

// Check execution status and fills
for (const auto& trade : response.trades) {
    std::cout << "Matched: " << trade.quantity << " @ " << trade.price << "\n";
}

// Get current market snapshot
auto snapshot = engine.getSnapshot("AAPL");
std::cout << "Best bid: " << snapshot.bestBid << "\n";
```

For a complete example, see [src/main.cpp](src/main.cpp).

## Build and run

**Requirements**: C++17 or later, Make

```bash
make              # Build the engine
./main            # Run the demo
make test         # Run unit tests
make clean        # Clean build artifacts
```

## What to look at

- [src/main.cpp](src/main.cpp): Demo showing order submission, modifications, cancellations, and execution reports
- [include/engine.hpp](include/engine.hpp): Public API exposed to clients
- [include/orderbook.hpp](include/orderbook.hpp): Core matching logic and state management
- [include/order_response.hpp](include/order_response.hpp): Execution report structure with trade details
- [tests/main.cpp](tests/main.cpp): Unit tests for core functionality

## Design Notes

### Concurrency Model

Orders are submitted to the engine from multiple client threads, then queued as `OrderRequest` objects. A dedicated background worker thread consumes the queue and processes the orderbook sequentially, preserving correctness while allowing concurrent client submissions.

### Matching Logic

- **Price/time priority**: orders at the same price are matched in submission order
- **Self-match prevention**: a client cannot match against their own orders
- **Partial fills**: orders can be partially filled and remain in the book

### Order Ownership

The orderbook tracks which client owns each order, enabling secure modification and cancellation. Only the owning client can modify or cancel an order.

## Performance

The engine measures average latency per order processed. On typical modern hardware, expect sub-microsecond processing times for order submissions and matches (latency depends on orderbook depth and matching complexity).

## Next steps

Possible extensions for production use:

- persistence layer (order journal, trade log replay)
- out-of-order message handling and sequence recovery  
- market data feed generation and quote streaming
- advanced order types (iceberg orders, pegged orders, time-based expiry)
- latency benchmarking and throughput testing
- risk checks and position limits

## What this project demonstrates

This is a working example of how production trading systems handle:

- **Correctness**: order ownership, self-match prevention, execution transparency
- **Performance**: low-latency order routing and matching
- **Scalability**: thread-safe architecture ready for extension
- **Integration**: a clean API for clients to build trading strategies on top of
