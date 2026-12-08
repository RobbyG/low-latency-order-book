# Data

## Source

The benchmarks replay real order data from the Hyperliquid exchange:

> Albers, J., Cucuringu, M., Howison, S., & Shestopaloff, A. Y. (2026).
> *An Open Book: Level 4 Order Book Data from the Hyperliquid Exchange* (v1.0) [Data set].
> Zenodo. https://doi.org/10.5281/zenodo.18184441

Licensed under CC BY 4.0. Record page: https://zenodo.org/records/18184441

"Level 4" means every individual order event, plus the address of the trader who placed it.

## Files used

| File | Size | Used for |
| `sol_orders_202512.tar.xz` | 6.3 GB | development and tests (SOL-PERP, December 2025) |
| `btc_orders_202512.tar.xz` | 19.3 GB | headline benchmarks (BTC-PERP, December 2025) |
| `SCHEMA.md`, `read_data.py`, `mapdir.tar.xz` | small | record format, reference reader, lookup tables |

## Reproducing

1. Download the files above from the record page into `data/raw/` (not committed to git).
2. Extract a single day from the archive (TODO: exact command and file name).
3. Run the converter (TODO: script name and arguments) to produce `data/processed/<file>.csv`.

## Conversion

TODO: which day and hour were used, and how many records they contain.

## Mapping to engine commands

TODO, once the schema is read:
- which order statuses become `AddCommand` / `CancelCommand`, and which are skipped
- price and size scaling to integer ticks (scale factor, `base`)
- time-in-force mapping
- timestamp units

Known decisions:
- Fills are not replayed: the engine does its own matching.
- Replay starts mid-stream, so orders that were already resting before the chosen hour are unknown
  to the engine. Their cancels are rejected and some fills differ from the exchange's. This is acceptable for
  benchmarking (realistic message flow), not for reproducing the exchange's exact fills.

## Test sample

`tests/data/` contains a small converted sample (a few thousand rows) so CI can run the engine on real
data without downloading the full archives. Same source and licence as above.