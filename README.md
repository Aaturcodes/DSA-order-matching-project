## Option Chain Order Matching DSA Project

This project implements a **fast order matching engine for an option chain** using classic data structures, plus a **simple web interface** to visualize and interact with the order book.

### Features

- **Order book per option contract** (e.g. `NIFTY 22000 CE`)
- **Efficient matching** via:
  - Max-heap for buy orders (best bid on top)
  - Min-heap for sell orders (best ask on top)
  - Price–time priority
- **Order types**:
  - Limit orders (BUY/SELL at a specific price)
  - Market orders (BUY/SELL at the best available price)
- **Web UI** to:
  - Submit new orders
  - View order book (bids/asks)
  - View recent trades

### Tech Stack

- **Python 3.9+**
- **Flask** for a lightweight backend API
- **HTML/CSS/JavaScript** for a simple front-end

### Getting Started (Windows)

1. **Create a virtual environment (recommended)**

   ```bash
   cd "C:\Users\Acer\dsa project order matching"
   py -3 -m venv venv
   venv\Scripts\activate
   ```

2. **Install dependencies**

   ```bash
   pip install -r requirements.txt
   ```

3. **Run the app**

   ```bash
   python app.py
   ```

4. **Open in browser**

   Go to `http://127.0.0.1:5000` to access the UI.

---

## C (Data Structures) Implementation

This repo also includes a **pure C** implementation of the same core idea (heaps + price–time priority) in `c_engine/`.

### Build (Windows)

You need a C compiler. Easiest options:

- **MSYS2 / MinGW-w64** (recommended) with `gcc` + `make`
- **WSL** (Ubuntu) with `build-essential`

Then:

```bash
cd "C:\Users\Acer\dsa project order matching\c_engine"
make
./demo
```

### Notes

- Prices are stored as **integer ticks** (`price_ticks`) to avoid floating point issues.
  - Example: with `ticks_per_unit=100`, price `100.25` becomes `10025`.
- Execution price is the **resting order price** (typical exchange behavior). If you place a BUY limit above best ask, it executes at the best ask.

### Project Structure

- `app.py` – Flask app + simple in-memory engine wiring
- `engine/order_book.py` – Core data structures and matching logic
- `templates/index.html` – Web UI template
- `static/main.css` – Basic styling
- `static/main.js` – Front-end logic (fetching data & submitting orders)
- `c_engine/` – Pure C implementation (heaps + matching + demo)

### DSA Notes

The engine is intentionally implemented **without external data-structure libraries** to highlight DSA concepts:

- **Heaps (`heapq`)** for best-price selection in $O(\log n)$
- **Monotonic timestamps** to enforce FIFO within the same price
- **Dictionaries** to manage multiple option contracts independently

This makes the code a good base for study and extension (e.g. adding cancellations, partial visibility, risk checks, etc.).

