#include "order_book.h"

#include <stdio.h>
#include <string.h>

static void print_levels(const char* title, const BookLevel* levels, size_t count, int64_t ticks_per_unit) {
    printf("%s\n", title);
    for (size_t i = 0; i < count; i++) {
        double price = (double)levels[i].price_ticks / (double)ticks_per_unit;
        printf("  %8.2f  x  %d\n", price, levels[i].quantity);
    }
}

static void print_trades(const TradeArray* trades, int64_t ticks_per_unit) {
    for (size_t i = 0; i < trades->length; i++) {
        const Trade* t = &trades->data[i];
        double price = (double)t->price_ticks / (double)ticks_per_unit;
        printf("TRADE %s  px=%.2f qty=%d  buy=%llu sell=%llu\n",
               t->symbol,
               price,
               t->quantity,
               (unsigned long long)t->buy_order_id,
               (unsigned long long)t->sell_order_id);
    }
}

int main(void) {
    OrderEngine* engine = engine_create(100);
    const char* symbol = "NIFTY24MAR22000CE";

    printf("Symbol: %s\n", symbol);

    TradeArray t1 = engine_place_order(engine, symbol, ORDER_SIDE_SELL, ORDER_KIND_LIMIT, 10, 10000);
    TradeArray t2 = engine_place_order(engine, symbol, ORDER_SIDE_SELL, ORDER_KIND_LIMIT, 5, 10100);
    trades_free(&t1);
    trades_free(&t2);

    TradeArray t3 = engine_place_order(engine, symbol, ORDER_SIDE_BUY, ORDER_KIND_LIMIT, 7, 10500);
    print_trades(&t3, 100);
    trades_free(&t3);

    BookLevel bids[10], asks[10];
    size_t bid_count = engine_get_bids(engine, symbol, bids, 10);
    size_t ask_count = engine_get_asks(engine, symbol, asks, 10);
    print_levels("BIDS:", bids, bid_count, 100);
    print_levels("ASKS:", asks, ask_count, 100);

    engine_free(engine);
    return 0;
}

