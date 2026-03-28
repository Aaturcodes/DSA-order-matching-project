const form = document.getElementById("order-form");
const symbolInput = document.getElementById("symbol");
const sideSelect = document.getElementById("side");
const orderTypeSelect = document.getElementById("order-type");
const qtyInput = document.getElementById("qty");
const priceInput = document.getElementById("price");
const priceRow = document.getElementById("price-row");
const messageBox = document.getElementById("message");
const currentSymbolSpan = document.getElementById("current-symbol");
const bidsBody = document.getElementById("bids-body");
const asksBody = document.getElementById("asks-body");
const tradesBody = document.getElementById("trades-body");

orderTypeSelect.addEventListener("change", () => {
  if (orderTypeSelect.value === "MARKET") {
    priceRow.style.display = "none";
  } else {
    priceRow.style.display = "flex";
  }
});

function showMessage(text, isError = false) {
  messageBox.textContent = text;
  messageBox.className = "message " + (isError ? "error" : "success");
  if (text) {
    setTimeout(() => {
      messageBox.textContent = "";
      messageBox.className = "message";
    }, 3000);
  }
}

function renderBook(book) {
  bidsBody.innerHTML = "";
  asksBody.innerHTML = "";

  (book.bids || []).forEach((level) => {
    const tr = document.createElement("tr");
    tr.innerHTML = `<td>${level.price.toFixed(2)}</td><td>${level.qty}</td>`;
    bidsBody.appendChild(tr);
  });

  (book.asks || []).forEach((level) => {
    const tr = document.createElement("tr");
    tr.innerHTML = `<td>${level.price.toFixed(2)}</td><td>${level.qty}</td>`;
    asksBody.appendChild(tr);
  });
}

function renderTrades(trades) {
  tradesBody.innerHTML = "";
  trades.forEach((t) => {
    const tr = document.createElement("tr");
    tr.innerHTML = `<td>${t.price.toFixed(2)}</td><td>${t.qty}</td><td>${t.buy_order_id}</td><td>${t.sell_order_id}</td>`;
    tradesBody.appendChild(tr);
  });
}

async function fetchBook(symbol) {
  if (!symbol) return;
  try {
    const res = await fetch(`/api/book?symbol=${encodeURIComponent(symbol)}`);
    if (!res.ok) return;
    const data = await res.json();
    currentSymbolSpan.textContent = data.symbol || symbol;
    renderBook(data.book || { bids: [], asks: [] });
    renderTrades(data.trades || []);
  } catch (e) {
    // ignore background errors
  }
}

form.addEventListener("submit", async (e) => {
  e.preventDefault();
  const symbol = symbolInput.value.trim().toUpperCase();
  const side = sideSelect.value;
  const orderType = orderTypeSelect.value;
  const qty = parseInt(qtyInput.value, 10);
  const price =
    orderType === "LIMIT" ? parseFloat(priceInput.value || "0") : null;

  if (!symbol) {
    showMessage("Symbol is required", true);
    return;
  }
  if (!qty || qty <= 0) {
    showMessage("Quantity must be positive", true);
    return;
  }
  if (orderType === "LIMIT" && (!price || price <= 0)) {
    showMessage("Price must be positive for limit orders", true);
    return;
  }

  try {
    const res = await fetch("/api/order", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        symbol,
        side,
        qty,
        price: orderType === "LIMIT" ? price : null,
        order_type: orderType,
      }),
    });
    const data = await res.json();
    if (!res.ok || data.error) {
      showMessage(data.error || "Order failed", true);
      return;
    }

    currentSymbolSpan.textContent = data.symbol;
    renderBook(data.book || { bids: [], asks: [] });
    renderTrades(data.trades || []);

    const trades = data.new_trades || data.trades || [];
    if (trades.length > 0) {
      // show first execution price and total filled qty for this order
      const firstPrice = trades[0].price;
      const totalQty = trades.reduce((sum, t) => sum + (t.qty || 0), 0);
      showMessage(
        `Order matched: filled ${totalQty} @ ${firstPrice.toFixed(2)} (may be partial)`
      );
    } else {
      showMessage("Order placed in book (no match yet)");
    }
  } catch (err) {
    showMessage("Network error placing order", true);
  }
});

// Periodically refresh book for last-used symbol
setInterval(() => {
  const symbol = currentSymbolSpan.textContent.trim();
  if (symbol && symbol !== "-") {
    fetchBook(symbol);
  }
}, 3000);

