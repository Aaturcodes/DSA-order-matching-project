#include "order_book.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void* malloc_or_exit(size_t n) {
    void* p = malloc(n);
    if (!p) {
        fprintf(stderr, "Out of memory\n");
        exit(1);
    }
    return p;
}

static void* realloc_or_exit(void* p, size_t n) {
    void* q = realloc(p, n);
    if (!q) {
        fprintf(stderr, "Out of memory\n");
        exit(1);
    }
    return q;
}

const char* side_to_string(OrderSide side) { return side == ORDER_SIDE_BUY ? "BUY" : "SELL"; }
const char* kind_to_string(OrderKind kind) { return kind == ORDER_KIND_MARKET ? "MARKET" : "LIMIT"; }

static void trades_push(TradeArray* list, const Trade* trade) {
    if (list->length == list->capacity) {
        list->capacity = list->capacity ? list->capacity * 2 : 8;
        list->data = (Trade*)realloc_or_exit(list->data, list->capacity * sizeof(Trade));
    }
    list->data[list->length++] = *trade;
}

void trades_free(TradeArray* list) {
    if (!list) return;
    free(list->data);
    list->data = NULL;
    list->length = 0;
    list->capacity = 0;
}

typedef struct {
    Order** a;
    size_t len;
    size_t cap;
    int is_buy_heap;
} OrderHeap;

static int heap_better(const OrderHeap* h, const Order* x, const Order* y) {
    if (h->is_buy_heap) {
        if (x->price_ticks != y->price_ticks) return x->price_ticks > y->price_ticks;
        return x->time_stamp < y->time_stamp;
    } else {
        if (x->price_ticks != y->price_ticks) return x->price_ticks < y->price_ticks;
        return x->time_stamp < y->time_stamp;
    }
}

static void heap_init(OrderHeap* h, int is_buy) {
    h->a = NULL;
    h->len = 0;
    h->cap = 0;
    h->is_buy_heap = is_buy;
}

static void heap_free(OrderHeap* h) {
    free(h->a);
    h->a = NULL;
    h->len = 0;
    h->cap = 0;
}

static void heap_swap(Order** x, Order** y) {
    Order* t = *x;
    *x = *y;
    *y = t;
}

static void heap_sift_up(OrderHeap* h, size_t i) {
    while (i > 0) {
        size_t p = (i - 1) / 2;
        if (heap_better(h, h->a[p], h->a[i])) break;
        heap_swap(&h->a[p], &h->a[i]);
        i = p;
    }
}

static void heap_sift_down(OrderHeap* h, size_t i) {
    for (;;) {
        size_t l = 2 * i + 1;
        size_t r = 2 * i + 2;
        size_t best = i;
        if (l < h->len && heap_better(h, h->a[l], h->a[best])) best = l;
        if (r < h->len && heap_better(h, h->a[r], h->a[best])) best = r;
        if (best == i) break;
        heap_swap(&h->a[i], &h->a[best]);
        i = best;
    }
}

static void heap_push(OrderHeap* h, Order* o) {
    if (h->len == h->cap) {
        h->cap = h->cap ? h->cap * 2 : 16;
        h->a = (Order**)realloc_or_exit(h->a, h->cap * sizeof(Order*));
    }
    h->a[h->len] = o;
    heap_sift_up(h, h->len);
    h->len++;
}

static Order* heap_peek(OrderHeap* h) {
    return h->len ? h->a[0] : NULL;
}

static Order* heap_pop(OrderHeap* h) {
    if (!h->len) return NULL;
    Order* top = h->a[0];
    h->len--;
    if (h->len) {
        h->a[0] = h->a[h->len];
        heap_sift_down(h, 0);
    }
    return top;
}

typedef struct {
    char symbol[32];
    OrderHeap bids;
    OrderHeap asks;
    uint64_t time_counter;
} SingleBook;

static void book_init(SingleBook* b, const char* symbol) {
    memset(b, 0, sizeof(*b));
    strncpy(b->symbol, symbol, sizeof(b->symbol) - 1);
    heap_init(&b->bids, 1);
    heap_init(&b->asks, 0);
    b->time_counter = 0;
}

static void book_free(SingleBook* b) {
    for (size_t i = 0; i < b->bids.len; i++) free(b->bids.a[i]);
    for (size_t i = 0; i < b->asks.len; i++) free(b->asks.a[i]);
    heap_free(&b->bids);
    heap_free(&b->asks);
}

typedef struct {
    char key[32];
    SingleBook* value;
    int used;
} MapEntry;

typedef struct {
    MapEntry* e;
    size_t cap;
    size_t len;
} BookMap;

static uint64_t fnv1a64(const char* s) {
    uint64_t h = 1469598103934665603ULL;
    while (*s) {
        h ^= (unsigned char)(*s++);
        h *= 1099511628211ULL;
    }
    return h;
}

static void map_init(BookMap* m) {
    m->cap = 64;
    m->len = 0;
    m->e = (MapEntry*)calloc(m->cap, sizeof(MapEntry));
    if (!m->e) {
        fprintf(stderr, "Out of memory\n");
        exit(1);
    }
}

static void map_free(BookMap* m) {
    if (!m->e) return;
    for (size_t i = 0; i < m->cap; i++) {
        if (m->e[i].used) {
            book_free(m->e[i].value);
            free(m->e[i].value);
        }
    }
    free(m->e);
    m->e = NULL;
    m->cap = 0;
    m->len = 0;
}

static void map_rehash(BookMap* m) {
    size_t oldcap = m->cap;
    MapEntry* old = m->e;

    m->cap *= 2;
    m->e = (MapEntry*)calloc(m->cap, sizeof(MapEntry));
    if (!m->e) {
        fprintf(stderr, "Out of memory\n");
        exit(1);
    }
    m->len = 0;

    for (size_t i = 0; i < oldcap; i++) {
        if (!old[i].used) continue;
        uint64_t h = fnv1a64(old[i].key);
        size_t idx = (size_t)(h & (m->cap - 1));
        while (m->e[idx].used) idx = (idx + 1) & (m->cap - 1);
        m->e[idx] = old[i];
        m->len++;
    }
    free(old);
}

static SingleBook* map_get_or_create(BookMap* m, const char* symbol) {
    if ((m->len + 1) * 10 >= m->cap * 7) {
        map_rehash(m);
    }
    uint64_t h = fnv1a64(symbol);
    size_t idx = (size_t)(h & (m->cap - 1));
    while (m->e[idx].used) {
        if (strncmp(m->e[idx].key, symbol, sizeof(m->e[idx].key)) == 0) {
            return m->e[idx].value;
        }
        idx = (idx + 1) & (m->cap - 1);
    }
    SingleBook* b = (SingleBook*)malloc_or_exit(sizeof(SingleBook));
    book_init(b, symbol);
    m->e[idx].used = 1;
    strncpy(m->e[idx].key, symbol, sizeof(m->e[idx].key) - 1);
    m->e[idx].value = b;
    m->len++;
    return b;
}

struct OrderEngine {
    int64_t ticks_per_unit;
    uint64_t id_counter;
    BookMap books;
};

OrderEngine* engine_create(int64_t ticks_per_unit) {
    OrderEngine* engine = (OrderEngine*)malloc_or_exit(sizeof(OrderEngine));
    engine->ticks_per_unit = ticks_per_unit <= 0 ? 100 : ticks_per_unit;
    engine->id_counter = 1;
    map_init(&engine->books);
    return engine;
}

void engine_free(OrderEngine* engine) {
    if (!engine) return;
    map_free(&engine->books);
    free(engine);
}

static uint64_t next_order_id(OrderEngine* engine) { return engine->id_counter++; }
static uint64_t next_time_stamp(SingleBook* book) { return book->time_counter++; }

static Trade make_trade(const char* symbol, uint64_t buy_id, uint64_t sell_id, int64_t px, int32_t qty) {
    Trade t;
    memset(&t, 0, sizeof(t));
    t.buy_order_id = buy_id;
    t.sell_order_id = sell_id;
    t.price_ticks = px;
    t.quantity = qty;
    strncpy(t.symbol, symbol, sizeof(t.symbol) - 1);
    return t;
}

TradeArray engine_place_order(OrderEngine* engine,
                              const char* symbol,
                              OrderSide side,
                              OrderKind kind,
                              int32_t quantity,
                              int64_t limit_price_ticks) {
    TradeArray trades = {0};
    if (!engine || !symbol || !symbol[0] || quantity <= 0) return trades;

    SingleBook* book = map_get_or_create(&engine->books, symbol);
    uint64_t order_id = next_order_id(engine);
    int32_t remaining = quantity;

    if (kind == ORDER_KIND_MARKET) {
        if (side == ORDER_SIDE_BUY) {
            while (remaining > 0) {
                Order* best = heap_peek(&book->asks);
                if (!best) break;
                int32_t trade_qty = remaining < best->quantity ? remaining : best->quantity;
                remaining -= trade_qty;
                best->quantity -= trade_qty;
                Trade t = make_trade(symbol, order_id, best->id, best->price_ticks, trade_qty);
                trades_push(&trades, &t);
                if (best->quantity == 0) {
                    (void)heap_pop(&book->asks);
                    free(best);
                } else {
                    break;
                }
            }
        } else {
            while (remaining > 0) {
                Order* best = heap_peek(&book->bids);
                if (!best) break;
                int32_t trade_qty = remaining < best->quantity ? remaining : best->quantity;
                remaining -= trade_qty;
                best->quantity -= trade_qty;
                Trade t = make_trade(symbol, best->id, order_id, best->price_ticks, trade_qty);
                trades_push(&trades, &t);
                if (best->quantity == 0) {
                    (void)heap_pop(&book->bids);
                    free(best);
                } else {
                    break;
                }
            }
        }
        return trades;
    }

    if (side == ORDER_SIDE_BUY) {
        while (remaining > 0) {
            Order* best_ask = heap_peek(&book->asks);
            if (!best_ask) break;
            if (best_ask->price_ticks > limit_price_ticks) break;
            int32_t trade_qty = remaining < best_ask->quantity ? remaining : best_ask->quantity;
            remaining -= trade_qty;
            best_ask->quantity -= trade_qty;
            Trade t = make_trade(symbol, order_id, best_ask->id, best_ask->price_ticks, trade_qty);
            trades_push(&trades, &t);
            if (best_ask->quantity == 0) {
                (void)heap_pop(&book->asks);
                free(best_ask);
            } else {
                break;
            }
        }
        if (remaining > 0) {
            Order* order = (Order*)malloc_or_exit(sizeof(Order));
            order->id = order_id;
            order->side = side;
            order->price_ticks = limit_price_ticks;
            order->quantity = remaining;
            order->time_stamp = next_time_stamp(book);
            heap_push(&book->bids, order);
        }
    } else {
        while (remaining > 0) {
            Order* best_bid = heap_peek(&book->bids);
            if (!best_bid) break;
            if (best_bid->price_ticks < limit_price_ticks) break;
            int32_t trade_qty = remaining < best_bid->quantity ? remaining : best_bid->quantity;
            remaining -= trade_qty;
            best_bid->quantity -= trade_qty;
            Trade t = make_trade(symbol, best_bid->id, order_id, best_bid->price_ticks, trade_qty);
            trades_push(&trades, &t);
            if (best_bid->quantity == 0) {
                (void)heap_pop(&book->bids);
                free(best_bid);
            } else {
                break;
            }
        }
        if (remaining > 0) {
            Order* order = (Order*)malloc_or_exit(sizeof(Order));
            order->id = order_id;
            order->side = side;
            order->price_ticks = limit_price_ticks;
            order->quantity = remaining;
            order->time_stamp = next_time_stamp(book);
            heap_push(&book->asks, order);
        }
    }

    return trades;
}

typedef struct { int64_t price; int32_t quantity; } PriceQuantity;

static int cmp_bids(const void* a, const void* b) {
    const PriceQuantity* x = (const PriceQuantity*)a;
    const PriceQuantity* y = (const PriceQuantity*)b;
    if (x->price == y->price) return 0;
    return x->price > y->price ? -1 : 1;
}

static int cmp_asks(const void* a, const void* b) {
    const PriceQuantity* x = (const PriceQuantity*)a;
    const PriceQuantity* y = (const PriceQuantity*)b;
    if (x->price == y->price) return 0;
    return x->price < y->price ? -1 : 1;
}

static size_t snapshot_side(SingleBook* book, int is_bid, BookLevel* out, size_t out_cap) {
    OrderHeap* heap = is_bid ? &book->bids : &book->asks;
    if (!heap->len || out_cap == 0) return 0;

    PriceQuantity* tmp = (PriceQuantity*)malloc_or_exit(heap->len * sizeof(PriceQuantity));
    for (size_t i = 0; i < heap->len; i++) {
        tmp[i].price = heap->a[i]->price_ticks;
        tmp[i].quantity = heap->a[i]->quantity;
    }
    qsort(tmp, heap->len, sizeof(PriceQuantity), is_bid ? cmp_bids : cmp_asks);

    size_t written = 0;
    for (size_t i = 0; i < heap->len && written < out_cap; ) {
        int64_t price = tmp[i].price;
        int32_t sum_quantity = 0;
        while (i < heap->len && tmp[i].price == price) {
            sum_quantity += tmp[i].quantity;
            i++;
        }
        out[written].price_ticks = price;
        out[written].quantity = sum_quantity;
        written++;
    }
    free(tmp);
    return written;
}

size_t engine_get_bids(OrderEngine* engine, const char* symbol, BookLevel* out_levels, size_t max_levels) {
    if (!engine || !symbol) return 0;
    SingleBook* book = map_get_or_create(&engine->books, symbol);
    return snapshot_side(book, 1, out_levels, max_levels);
}

size_t engine_get_asks(OrderEngine* engine, const char* symbol, BookLevel* out_levels, size_t max_levels) {
    if (!engine || !symbol) return 0;
    SingleBook* book = map_get_or_create(&engine->books, symbol);
    return snapshot_side(book, 0, out_levels, max_levels);
}

