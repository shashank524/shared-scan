# /// script
# requires-python = ">=3.10"
# dependencies = ["duckdb==1.4.4", "numpy"]
# ///
"""Generate TPC-H lineitem with DuckDB and write each column as raw int32 values.

    uv run scripts/generate_data.py --sf 0.01   # 60 thousand rows, for tests
    uv run scripts/generate_data.py --sf 1      # 6 million rows, for benchmarks
"""

import argparse
import random
from datetime import date
from pathlib import Path

import duckdb

# Decimals become integers (cents, hundredths) so results can be compared exactly.
COLUMNS = """
    SELECT CAST(l_quantity AS INTEGER)            AS quantity,
           CAST(l_extendedprice * 100 AS INTEGER) AS price,
           CAST(l_discount * 100 AS INTEGER)      AS discount,
           l_shipdate - DATE '1970-01-01'         AS shipdate,
           n_regionkey                            AS region
    FROM lineitem
    JOIN supplier ON l_suppkey = s_suppkey
    JOIN nation ON s_nationkey = n_nationkey
    ORDER BY l_orderkey, l_linenumber
"""

# Runs on the original table, not our converted columns, so it also checks the conversion.
Q6 = """
    SELECT CAST(sum(l_extendedprice * l_discount) * 10000 AS BIGINT)
    FROM lineitem
    WHERE l_shipdate >= DATE '1994-01-01' AND l_shipdate < DATE '1995-01-01'
      AND l_discount BETWEEN 0.05 AND 0.07 AND l_quantity < 24
"""


AGENT_QUERY = """
    SELECT CAST(coalesce(sum(l_extendedprice * l_discount), 0) * 10000 AS BIGINT)
    FROM lineitem
    JOIN supplier ON l_suppkey = s_suppkey
    JOIN nation ON s_nationkey = n_nationkey
    WHERE l_shipdate >= ? AND l_shipdate < ?
      AND l_discount * 100 BETWEEN ? AND ? AND l_quantity < ?
      AND list_contains(?, n_regionkey)
"""


def write_agents(con: duckdb.DuckDBPyConnection, path: Path, count: int = 64) -> None:
    """Write agents with random filters and permissions, and DuckDB's answer for each."""
    rng = random.Random(42)  # fixed seed: the same agents every time
    epoch = date(1970, 1, 1)
    lines = []
    for _ in range(count):
        year = rng.randint(1993, 1997)
        start, end = date(year, 1, 1), date(year + 1, 1, 1)
        discount = rng.randint(2, 9)
        quantity = rng.randint(24, 25)
        mask = rng.randint(1, 31)  # one bit per region, at least one allowed
        regions = [r for r in range(5) if mask >> r & 1]

        query = [start, end, discount - 1, discount + 1, quantity, regions]
        answer = con.execute(AGENT_QUERY, query).fetchone()[0]
        lines.append(f"{(start - epoch).days} {(end - epoch).days} {discount - 1} "
                     f"{discount + 1} {quantity} {mask} {answer}\n")
    path.write_text("".join(lines))


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--sf", type=float, default=0.01, help="TPC-H scale factor")
    sf = parser.parse_args().sf

    out = Path(__file__).resolve().parent.parent / "data" / f"sf{sf:g}"
    out.mkdir(parents=True, exist_ok=True)

    con = duckdb.connect()
    con.execute("INSTALL tpch; LOAD tpch;")
    con.execute(f"CALL dbgen(sf={sf})")

    columns = con.execute(COLUMNS).fetchnumpy()
    for name, values in columns.items():
        values.astype("<i4").tofile(out / f"{name}.bin")

    expected = con.execute(Q6).fetchone()[0]
    (out / "q6_expected.txt").write_text(f"{expected}\n")
    write_agents(con, out / "agents.txt")
    print(f"{out}: {len(columns['quantity']):,} rows, Q6 = {expected}")


if __name__ == "__main__":
    main()
