#include "order_book.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static OrderEngine* global_engine = NULL;

#ifdef _WIN32
#define DLL_EXPORT __declspec(dllexport)
#else
#define DLL_EXPORT
#endif

DLL_EXPORT void engine_init(int ticks_per_unit) {
    if (global_engine) {
        return;
    }
    if (ticks_per_unit <= 0) ticks_per_unit = 100;
    global_engine = engine_create(ticks_per_unit);
}

DLL_EXPORT int engine_place_order_simple(
    const char* symbol,
    int side,
    int kind,
    int quantity,
    double price,
    double* out_trade_prices,
    int* out_trade_qty,
    int max_trades
) {
    if (!global_engine || !symbol || !symbol[0] || quantity <= 0 || max_trades <= 0) {
        return 0;
    }

    OrderSide c_side = side == 0 ? ORDER_SIDE_BUY : ORDER_SIDE_SELL;
    OrderKind c_kind = kind == 0 ? ORDER_KIND_LIMIT : ORDER_KIND_MARKET;

    int64_t price_ticks = 0;
    if (c_kind == ORDER_KIND_LIMIT) {
        price_ticks = (int64_t)llround(price * 100.0);
    }

    TradeArray trades = engine_place_order(global_engine, symbol, c_side, c_kind, quantity, price_ticks);

    int written = 0;
    for (size_t i = 0; i < trades.length && written < max_trades; i++) {
        double px = (double)trades.data[i].price_ticks / 100.0;
        out_trade_prices[written] = px;
        out_trade_qty[written] = trades.data[i].quantity;
        written++;
    }

    trades_free(&trades);
    return written;
}

DLL_EXPORT void engine_get_book_simple(
    const char* symbol,
    double* bid_prices,
    int* bid_qty,
    int* bid_count,
    double* ask_prices,
    int* ask_qty,
    int* ask_count,
    int max_levels
) {
    if (!global_engine || !symbol || !symbol[0] || max_levels <= 0) {
        if (bid_count) *bid_count = 0;
        if (ask_count) *ask_count = 0;
        return;
    }

    BookLevel* bid_levels = (BookLevel*)malloc(sizeof(BookLevel) * (size_t)max_levels);
    BookLevel* ask_levels = (BookLevel*)malloc(sizeof(BookLevel) * (size_t)max_levels);
    if (!bid_levels || !ask_levels) {
        if (bid_count) *bid_count = 0;
        if (ask_count) *ask_count = 0;
        free(bid_levels);
        free(ask_levels);
        return;
    }

    size_t nb = engine_get_bids(global_engine, symbol, bid_levels, (size_t)max_levels);
    size_t na = engine_get_asks(global_engine, symbol, ask_levels, (size_t)max_levels);

    int wb = 0;
    for (size_t i = 0; i < nb && wb < max_levels; i++) {
        bid_prices[wb] = (double)bid_levels[i].price_ticks / 100.0;
        bid_qty[wb] = bid_levels[i].quantity;
        wb++;
    }
    int wa = 0;
    for (size_t i = 0; i < na && wa < max_levels; i++) {
        ask_prices[wa] = (double)ask_levels[i].price_ticks / 100.0;
        ask_qty[wa] = ask_levels[i].quantity;
        wa++;
    }

    if (bid_count) *bid_count = wb;
    if (ask_count) *ask_count = wa;

    free(bid_levels);
    free(ask_levels);
}

