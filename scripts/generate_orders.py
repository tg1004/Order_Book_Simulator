#!/usr/bin/env python3
"""Generate synthetic order CSV files for the order book simulator."""

import argparse
import csv
import random
from pathlib import Path


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", default="data/sample_orders.csv")
    parser.add_argument("--count", type=int, default=1000)
    parser.add_argument("--symbol", default="RELIANCE")
    parser.add_argument("--base-price", type=int, default=250000)
    parser.add_argument("--seed", type=int, default=42)
    args = parser.parse_args()

    rng = random.Random(args.seed)
    output = Path(args.output)
    output.parent.mkdir(parents=True, exist_ok=True)

    with output.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.writer(handle)
        writer.writerow(
            ["order_id", "symbol", "side", "type", "price", "quantity", "timestamp_ns"]
        )

        timestamp = 1_000_000_000_000
        for order_id in range(1, args.count + 1):
            side = "BUY" if rng.random() < 0.5 else "SELL"
            roll = rng.random()
            if roll < 0.8:
                order_type = "LIMIT"
                price = args.base_price + rng.randint(-500, 500)
            elif roll < 0.9:
                order_type = "MARKET"
                price = 0
            else:
                order_type = "IOC"
                price = args.base_price + rng.randint(-200, 200)

            writer.writerow(
                [
                    order_id,
                    args.symbol,
                    side,
                    order_type,
                    price,
                    rng.randint(1, 500),
                    timestamp,
                ]
            )
            timestamp += 1

    print(f"Wrote {args.count} orders to {output}")


if __name__ == "__main__":
    main()
