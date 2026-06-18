#include "orderbook.hpp"


void print_Trades(Trades trades);
void add_order(OrderBook &ob, ClientId clientId, Price price, Quantity quantity, Side side);

void print_orderbook(OrderBook &ob);


inline Side buy = Side::Buy;
inline Side sell = Side::Sell;
