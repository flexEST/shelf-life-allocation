# Shelf-Life Allocation

Allocate warehouse lots to destination orders without sending stock that will be too old on arrival. This offline, read-only C++17 tool emits a deterministic allocation, explains shortages, and lists stock left over. It does not update orders or reserve stock.

## Try it

```sh
make
./shelf-life-allocation examples/dispatch.tsv
make test
```

The demo sends five early-expiry yogurt units to the local delivery and four later-expiry units to the distant customer. The wholesale order is four units short after earlier claims, while a butter order is short because there was no eligible inventory to begin with. Two expired units are left unallocated. The command exits 1 for the intentionally short demo.

## Input (tab-separated; no header)

| Record | Fields following the record type |
| --- | --- |
| `DAY` | as-of day |
| `LOT` | unique lot ID, SKU, expiry day, quantity |
| `ORDER` | unique order ID, SKU, arrival day, minimum days remaining, quantity, priority |

Use a consistent integer day index throughout (for example, days since 1970-01-01). A lot meets the requirement when expiry day minus arrival day is at least the requested minimum. A zero difference means the item expires on arrival day; encode a minimum of one if that is not allowed. All input integers must be in 0 through 1,000,000,000; quantities must be positive. Orders cannot arrive before the as-of day. Lines beginning with `#` and blank lines are ignored. Lot splits and partial fills are allowed; there are no cross-SKU substitutions, inbound stock, fixed lot multiples, or vehicle constraints.

## Policy and output

Highest numeric priority is served first. Equal priority is ordered by earlier arrival, then by order ID. Choose the earliest-expiring eligible units, breaking lot ties by ID. For this model the rule maximizes the ordered vector of fulfilled quantities: replacing a selected later-expiring unit with an eligible earlier unit can only leave later orders at least as much flexibility. This is a priority policy, not a promise to maximize the number of fully fulfilled orders.

- `ALLOC`: order, lot, units and remaining days on arrival.
- `SHORT`: order, SKU, unfilled units and relevant inventory counts. `short_without_earlier_orders` is the shortage against original eligible stock; `short_after_earlier_claims` isolates the additional shortfall due to earlier allocations.
- `LEFT`: lot, SKU, unallocated units, expiry day and expired flag.

Exit status: 0 all orders filled, 1 shortage reported, 2 invalid input or usage. This implementation scans each order's SKU lots; intended for dispatch batches rather than whole-enterprise inventory feeds. Tests include an independent exhaustive allocation oracle on small seeded cases.

MIT licensed. Build dependencies: a C++17 compiler and Make; tests additionally use Python 3.
