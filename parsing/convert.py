"""Convert one hour of Hyperliquid order statuses into engine commands (CSV).

Each output row is one command for the engine:
    A = add a new limit order        C = cancel an order we added earlier
Prices and quantities are integers with a fixed number of decimals (printed at the end).

Run from anywhere:  python3 parsing/convert.py
"""

import gzip
from pathlib import Path

import numpy as np
import pandas as pd

# ---------------------------------------------------------------------------
# Settings
# ---------------------------------------------------------------------------

REPO_ROOT = Path(__file__).resolve().parent.parent
DATA_FILE = REPO_ROOT / "data" / "raw" / "20251201" / "sol_14.data.gz"
OUT_FILE = REPO_ROOT / "data" / "processed" / "sol_20251201_14.csv"

# True if the engine's own self-trade prevention will cancel these orders itself
ENGINE_HANDLES_SELF_TRADE = True

# Record layout from the dataset's SCHEMA.md / read_data.py
# (Albers et al., DOI 10.5281/zenodo.18184441, CC BY 4.0)
RECORD_DTYPE = np.dtype([
    ("ts",               "<u8"),
    ("userId",           "<u4"),
    ("isBuilder",        "?"),
    ("statusId",         "<u1"),
    ("isAsk",            "?"),
    ("limitPx",          "<u4"),
    ("sz",               "<u4"),
    ("oid",              "<u8"),
    ("timestampDiff",    "<u4"),
    ("triggerCondition", "<i4"),
    ("triggered",        "?"),
    ("isTrigger",        "?"),
    ("hasChildren",      "?"),
    ("isPositionTpsl",   "?"),
    ("reduceOnly",       "?"),
    ("orderTypeId",      "<u1"),
    ("tifId",            "<u1"),
    ("triggerPx",        "<u4"),
    ("origSz",           "<u4"),
])

# status codes (mapdir/statuses.csv)
NEW_ORDER_STATUSES = [1, 4, 5]                  # open, iocCancelRejected, filled
CANCEL_STATUSES = [2, 7, 10, 11, 13, 14, 16]    # removed from the book without trading
SELF_TRADE_CANCELED = 12

# time in force codes (mapdir/tifs.csv): post-only and GTC rest, the rest are immediate
TIF_NAMES = {0: "GTC", 1: "GTC", 2: "IOC", 4: "IOC", 5: "IOC"}


def decode_fixed(encoded, scale):
    """Dataset's packed (decimals, value) numbers -> integers with `scale` decimals."""
    encoded = encoded.to_numpy(dtype=np.uint32)
    decimals = (encoded >> 29).astype(np.int64)
    value = (encoded & 0x1FFFFFFF).astype(np.int64)
    return value * 10 ** (scale - decimals)


# ---------------------------------------------------------------------------
# 1. Read the binary file into a table
# ---------------------------------------------------------------------------

with gzip.open(DATA_FILE, "rb") as f:
    raw = f.read()

assert len(raw) % RECORD_DTYPE.itemsize == 0, "file is not a whole number of records"

records = np.frombuffer(raw, dtype=RECORD_DTYPE)
df = pd.DataFrame(records)
print("records read:", len(df))

KEEP = ["ts", "oid", "statusId", "isAsk", "limitPx", "origSz",
        "orderTypeId", "tifId", "isTrigger", "timestampDiff", "userId"]
df = df[KEEP]

# ---------------------------------------------------------------------------
# 2. Keep only the orders the engine can replay
# ---------------------------------------------------------------------------

df = df[~df["isTrigger"]]                           # no stop / take-profit orders
df = df[df["orderTypeId"].isin([0, 1])]             # limit and market only
df = df[df["tifId"].isin(list(TIF_NAMES))].copy()   # drop "null" TIF
print("after filtering order kinds:", len(df))

# ---------------------------------------------------------------------------
# 3. Find the new orders (adds)
# ---------------------------------------------------------------------------

# the first record of each order in this hour (rows stay in file order)
df["first"] = ~df.duplicated("oid")

# when the order was submitted; before the file's first timestamp = already resting
submitted_ns = df["ts"].astype(np.int64) - df["timestampDiff"].astype(np.int64) * 1_000_000
file_start_ns = int(records["ts"].min())          # the hour's first timestamp, before any filtering
existed_before = submitted_ns < file_start_ns

is_add = df["first"] & df["statusId"].isin(NEW_ORDER_STATUSES) & ~existed_before
adds = df[is_add].copy()

# ---------------------------------------------------------------------------
# 4. Find the cancels of orders we added
# ---------------------------------------------------------------------------

cancel_statuses = list(CANCEL_STATUSES)
if not ENGINE_HANDLES_SELF_TRADE:
    cancel_statuses.append(SELF_TRADE_CANCELED)

is_cancel = df["statusId"].isin(cancel_statuses) & df["oid"].isin(adds["oid"])
cancels = df[is_cancel].copy()
cancels = cancels[~cancels.duplicated("oid")]       # at most one cancel per order

# ---------------------------------------------------------------------------
# 5. Translate into the engine's vocabulary
# ---------------------------------------------------------------------------

price_scale = int((adds["limitPx"].to_numpy(dtype=np.uint32) >> 29).max())
qty_scale = int((adds["origSz"].to_numpy(dtype=np.uint32) >> 29).max())

adds["cmd"] = "A"
adds["price"] = decode_fixed(adds["limitPx"], price_scale)
adds["qty"] = decode_fixed(adds["origSz"], qty_scale)
adds["side"] = adds["isAsk"].map({True: "S", False: "B"})
adds["type"] = "LIMIT"                              # market orders are IOC limit orders
adds["tif"] = adds["tifId"].map(TIF_NAMES)

cancels["cmd"] = "C"
cancels["price"] = 0
cancels["qty"] = 0
cancels["side"] = ""
cancels["type"] = ""
cancels["tif"] = ""

# put adds and cancels back together, in the original file order
out = pd.concat([adds, cancels]).sort_index()
out = out.rename(columns={"ts": "t_ns", "userId": "stp_id"})

OUTPUT = ["t_ns", "cmd", "oid", "price", "qty", "stp_id", "side", "type", "tif"]
out = out[OUTPUT]

# ---------------------------------------------------------------------------
# 6. Write the CSV and report
# ---------------------------------------------------------------------------

OUT_FILE.parent.mkdir(parents=True, exist_ok=True)
out.to_csv(OUT_FILE, index=False)

print("orders that existed before the hour (skipped):", int((df["first"] & existed_before).sum()))
print("adds:", len(adds), " cancels:", len(cancels))
print("price decimals:", price_scale, " quantity decimals:", qty_scale)
print("wrote", OUT_FILE)