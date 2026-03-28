#ifndef ORDER_BOOK_H
#define ORDER_BOOK_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    ORDER_SIDE_BUY = 0,
    ORDER_SIDE_SELL = 1
} OrderSide;

typedef enum {
    ORDER_KIND_LIMIT = 0,
    ORDER_KIND_MARKET = 1
} OrderKind;

typedef struct {
    uint64_t id;
    OrderSide side;
    int64_t price_ticks;
    int32_t quantity;
    uint64_t time_stamp;
} Order;

typedef struct {
    uint64_t buy_order_id;
    uint64_t sell_order_id;
    int64_t price_ticks;
    int32_t quantity;
    char symbol[32];
} Trade;

typedef struct {
    Trade* data;
    size_t length;
    size_t capacity;
} TradeArray;

typedef struct {
    int64_t price_ticks;
    int32_t quantity;
} BookLevel;

typedef struct OrderEngine OrderEngine;

OrderEngine* engine_create(int64_t ticks_per_unit);
void engine_free(OrderEngine* engine);

TradeArray engine_place_order(OrderEngine* engine,
                              const char* symbol,
                              OrderSide side,
                              OrderKind kind,
                              int32_t quantity,
                              int64_t limit_price_ticks);

void trades_free(TradeArray* list);

size_t engine_get_bids(OrderEngine* engine, const char* symbol, BookLevel* out_levels, size_t max_levels);
size_t engine_get_asks(OrderEngine* engine, const char* symbol, BookLevel* out_levels, size_t max_levels);

const char* side_to_string(OrderSide side);
const char* kind_to_string(OrderKind kind);

#ifdef __cplusplus
}
#endif

#endif

