from flask import Flask, render_template, request, jsonify
import ctypes
import os

app = Flask(__name__)


# ----------------- Load C engine DLL -----------------

ROOT_DIR = os.path.dirname(os.path.abspath(__file__))
DLL_PATH = os.path.join(ROOT_DIR, "c_engine", "py_bridge.dll")

_lib = ctypes.CDLL(DLL_PATH)

# void engine_init(int ticks_per_unit)
_lib.engine_init.argtypes = [ctypes.c_int]
_lib.engine_init.restype = None

_lib.engine_init(100)  # 2 decimal places


def _c_side_code(side: str) -> int:
    return 0 if side.upper() == "BUY" else 1


def _c_kind_code(order_type: str) -> int:
    return 0 if order_type.upper() == "LIMIT" else 1


def _get_book_from_c(symbol: str) -> dict:
    MAX_LEVELS = 32

    bid_prices = (ctypes.c_double * MAX_LEVELS)()
    bid_qty = (ctypes.c_int * MAX_LEVELS)()
    ask_prices = (ctypes.c_double * MAX_LEVELS)()
    ask_qty = (ctypes.c_int * MAX_LEVELS)()
    bid_count = ctypes.c_int(0)
    ask_count = ctypes.c_int(0)

    _lib.engine_get_book_simple.argtypes = [
        ctypes.c_char_p,
        ctypes.POINTER(ctypes.c_double),
        ctypes.POINTER(ctypes.c_int),
        ctypes.POINTER(ctypes.c_int),
        ctypes.POINTER(ctypes.c_double),
        ctypes.POINTER(ctypes.c_int),
        ctypes.POINTER(ctypes.c_int),
        ctypes.c_int,
    ]
    _lib.engine_get_book_simple.restype = None

    _lib.engine_get_book_simple(
        symbol.encode("utf-8"),
        bid_prices,
        bid_qty,
        ctypes.byref(bid_count),
        ask_prices,
        ask_qty,
        ctypes.byref(ask_count),
        MAX_LEVELS,
    )

    bids = []
    for i in range(bid_count.value):
        bids.append({"price": float(bid_prices[i]), "qty": int(bid_qty[i])})

    asks = []
    for i in range(ask_count.value):
        asks.append({"price": float(ask_prices[i]), "qty": int(ask_qty[i])})

    return {"bids": bids, "asks": asks}


@app.route("/")
def index():
    return render_template("index.html")


@app.route("/api/order", methods=["POST"])
def place_order():
    data = request.get_json(force=True)
    try:
        symbol = data.get("symbol", "").strip().upper()
        side = data.get("side", "").strip().upper()
        qty = int(data.get("qty", 0))
        order_type = data.get("order_type", "LIMIT").strip().upper()
        price = data.get("price", None)
        if price in ("", None):
            price = None
        else:
            price = float(price)

        if not symbol:
            return jsonify({"error": "Symbol is required"}), 400
        if side not in ("BUY", "SELL"):
            return jsonify({"error": "Side must be BUY or SELL"}), 400
        if qty <= 0:
            return jsonify({"error": "Quantity must be positive"}), 400
        if order_type not in ("LIMIT", "MARKET"):
            return jsonify({"error": "Order type must be LIMIT or MARKET"}), 400
        if order_type == "LIMIT" and price is None:
            return jsonify({"error": "Limit order requires price"}), 400

        # Call C engine to place order
        MAX_TRADES = 32
        prices_arr = (ctypes.c_double * MAX_TRADES)()
        qty_arr = (ctypes.c_int * MAX_TRADES)()

        _lib.engine_place_order_simple.argtypes = [
            ctypes.c_char_p,
            ctypes.c_int,
            ctypes.c_int,
            ctypes.c_int,
            ctypes.c_double,
            ctypes.POINTER(ctypes.c_double),
            ctypes.POINTER(ctypes.c_int),
            ctypes.c_int,
        ]
        _lib.engine_place_order_simple.restype = ctypes.c_int

        trade_count = _lib.engine_place_order_simple(
            symbol.encode("utf-8"),
            _c_side_code(side),
            _c_kind_code(order_type),
            qty,
            0.0 if order_type == "MARKET" else float(price),
            prices_arr,
            qty_arr,
            MAX_TRADES,
        )

        new_trades = []
        for i in range(trade_count):
            new_trades.append(
                {
                    "symbol": symbol,
                    "price": float(prices_arr[i]),
                    "qty": int(qty_arr[i]),
                }
            )

        # Also refresh current book snapshot from C
        book = _get_book_from_c(symbol)

        return jsonify(
            {
                "ok": True,
                "symbol": symbol,
                "book": book,
                "trades": new_trades,
                "new_trades": new_trades,
            }
        )
    except Exception as e:
        return jsonify({"error": str(e)}), 400


@app.route("/api/book")
def get_book():
    symbol = request.args.get("symbol", "").strip().upper()
    if not symbol:
        return jsonify({"error": "Symbol is required"}), 400
    book = _get_book_from_c(symbol)
    # This simple version does not store trade history in C; UI mainly needs book.
    return jsonify({"symbol": symbol, "book": book, "trades": []})


if __name__ == "__main__":
    app.run(debug=True)

