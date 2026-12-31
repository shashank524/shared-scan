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
from datetime import date, timedelta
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


# start date, end date (exclusive), lowest discount, highest discount,
# quantity below, allowed regions (one bit each)
Agent = tuple[date, date, int, int, int, int]

FIRST_DAY, LAST_DAY = date(1992, 1, 1), date(1998, 12, 31)


def similar_agents() -> list[Agent]:
    """Whole years and near-identical quantity limits, so few different masks."""
    rng = random.Random(42)  # fixed seed: the same agents every time
    agents = []
    for _ in range(64):
        year = rng.randint(1993, 1997)
        discount = rng.randint(2, 9)
        quantity = rng.randint(24, 25)
        regions = rng.randint(1, 31)  # at least one allowed
        agents.append((date(year, 1, 1), date(year + 1, 1, 1),
                       discount - 1, discount + 1, quantity, regions))
    return agents


def varied_agents() -> list[Agent]:
    """Unrelated filters of every width."""
    rng = random.Random(43)
    agents = []
    for _ in range(64):
        start = FIRST_DAY + timedelta(days=rng.randint(0, 2300))
        end = start + timedelta(days=rng.randint(30, 1500))
        low = rng.randint(0, 10)
        agents.append((start, end, low, rng.randint(low, 10),
                       rng.randint(5, 51), rng.randint(1, 31)))
    return agents


def worst_agents() -> list[Agent]:
    """Filters built to give as many different masks as we could manage.

    A mask only changes where a value crosses the edge of a filter. So each agent
    filters one column and accepts everything in the others, which keeps every edge
    visible in the final mask. n staggered ranges give 2n different sets of agents.
    """
    agents = []
    for regions in (0b00111, 0b01101, 0b10110):  # a different set for each region
        agents.append((FIRST_DAY, LAST_DAY, 0, 10, 51, regions))
    for low in range(6):  # a different set for each of the 11 discounts
        agents.append((FIRST_DAY, LAST_DAY, low, low + 5, 51, 0b11111))
    for i in range(27):
        agents.append((FIRST_DAY, LAST_DAY, 0, 10, 2 + i * 49 // 27, 0b11111))
    for i in range(28):
        start = FIRST_DAY + timedelta(days=30 + i * 43)
        agents.append((start, start + timedelta(days=28 * 43), 0, 10, 51, 0b11111))
    # Mix the kinds, so that taking only the first few agents still gives some of each.
    random.Random(44).shuffle(agents)
    return agents


def write_agents(con: duckdb.DuckDBPyConnection, path: Path, agents: list[Agent]) -> None:
    """Write the agents and DuckDB's answer for each."""
    epoch = date(1970, 1, 1)
    lines = []
    for start, end, low, high, quantity, mask in agents:
        regions = [r for r in range(5) if mask >> r & 1]
        answer = con.execute(AGENT_QUERY, [start, end, low, high, quantity, regions]).fetchone()[0]
        lines.append(f"{(start - epoch).days} {(end - epoch).days} {low} {high} "
                     f"{quantity} {mask} {answer}\n")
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
    write_agents(con, out / "agents.txt", similar_agents())
    write_agents(con, out / "agents_varied.txt", varied_agents())
    write_agents(con, out / "agents_worst.txt", worst_agents())
    print(f"{out}: {len(columns['quantity']):,} rows, Q6 = {expected}")


if __name__ == "__main__":
    main()
