# /// script
# requires-python = ">=3.10"
# dependencies = ["duckdb==1.4.4", "numpy"]
# ///
"""Compare the C++ scans with DuckDB on the same data, agents and thread count.

    cmake --build --preset release
    uv run scripts/compare.py

Prints a table and writes results/comparison.json. Every time is the median of
several runs, in milliseconds, to answer ALL the agents.
"""

import json
import platform
import statistics
import subprocess
import time
from pathlib import Path

import duckdb
import numpy as np

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / "data" / "sf1"
AGENT_COUNTS = [1, 2, 4, 8, 16, 32, 64]
RUNS = 5

CPP_NAMES = {
    "BM_SeparateScans": "separate",
    "BM_SharedScan": "shared",
    "BM_SharedScanLookup": "shared_lookup",
    "BM_SharedScanGrouped": "shared_grouped",
}


def run_cpp() -> dict[str, dict[int, float]]:
    """Run the C++ benchmark, which checks its own answers against DuckDB's."""
    command = [ROOT / "build/release/agents_bench", "--benchmark_format=json",
               "--benchmark_filter=/similar/", "--benchmark_min_time=0.05s", f"--benchmark_repetitions={RUNS}",
               "--benchmark_report_aggregates_only=true"]
    output = subprocess.run(command, check=True, capture_output=True, text=True).stdout

    times: dict[str, dict[int, float]] = {name: {} for name in CPP_NAMES.values()}
    for row in json.loads(output)["benchmarks"]:
        if row.get("error_occurred"):
            raise SystemExit(f"{row['name']}: {row['error_message']}")
        if row["aggregate_name"] == "median":
            name, _, count = row["run_name"].split("/")
            times[CPP_NAMES[name]][int(count)] = row["real_time"]
    return times


def load_agents() -> tuple[list[str], list[int]]:
    """Return each agent's SQL condition and its expected answer."""
    conditions, expected = [], []
    for line in (DATA / "agents.txt").read_text().splitlines():
        start, end, low, high, quantity, mask, answer = map(int, line.split())
        regions = ", ".join(str(r) for r in range(5) if mask >> r & 1)
        conditions.append(
            f"shipdate >= {start} AND shipdate < {end} AND discount BETWEEN {low} AND {high} "
            f"AND quantity < {quantity} AND region IN ({regions})")
        expected.append(answer)
    return conditions, expected


def prepare_masks(con: duckdb.DuckDBPyConnection, count: int) -> None:
    """Prepare the lookup-mask idea in SQL, the fastest DuckDB version we found.

    Join each column to a small table of agent masks, group rows by their combined
    mask, then split those few groups into one total per agent.
    """
    accepts = {
        "shipdate": "v >= date_from AND v < date_until",
        "discount": "v BETWEEN discount_min AND discount_max",
        "quantity": "v < quantity_below",
        "region": "(regions >> v) & 1 = 1",
    }
    for column, condition in accepts.items():
        con.execute(f"""
            CREATE TABLE {column}_masks_{count} AS
            SELECT v, coalesce(bit_or(1::UBIGINT << k) FILTER (WHERE {condition}), 0)::UBIGINT AS mask
            FROM (SELECT DISTINCT {column} AS v FROM lineitem) CROSS JOIN agents
            WHERE k < {count}
            GROUP BY v""")

    joins = " ".join(f"JOIN {c}_masks_{count} AS {c}_m ON lineitem.{c} = {c}_m.v" for c in accepts)
    mask = " & ".join(f"{c}_m.mask" for c in accepts)
    sums = ", ".join(f"sum(revenue) FILTER (WHERE (mask >> {k}) & 1 = 1)" for k in range(count))
    con.execute(f"""
        PREPARE masks_{count} AS
        WITH grouped AS MATERIALIZED (
            SELECT {mask} AS mask, sum(price::BIGINT * discount) AS revenue
            FROM lineitem {joins}
            WHERE ({mask}) <> 0
            GROUP BY 1)
        SELECT {sums} FROM grouped""")


def run_duckdb() -> dict[str, dict[int, float]]:
    con = duckdb.connect()
    con.execute("SET threads = 1")
    columns = {name: np.fromfile(DATA / f"{name}.bin", dtype="<i4")
               for name in ["quantity", "price", "discount", "shipdate", "region"]}
    con.register("source", columns)
    con.execute("CREATE TABLE lineitem AS SELECT * FROM source")  # DuckDB's own storage
    con.unregister("source")

    conditions, expected = load_agents()
    revenue = "sum(price::BIGINT * discount)"

    con.execute("""CREATE TABLE agents (k INT, date_from INT, date_until INT, discount_min INT,
                   discount_max INT, quantity_below INT, regions INT)""")
    con.executemany("INSERT INTO agents VALUES (?, ?, ?, ?, ?, ?, ?)", [
        (k, *map(int, line.split()[:6]))
        for k, line in enumerate((DATA / "agents.txt").read_text().splitlines())])

    # Planning and building the mask tables happen here, outside the timed part.
    # That favours DuckDB: the C++ times include building the masks.
    for k, condition in enumerate(conditions):
        con.execute(f"PREPARE agent_{k} AS SELECT {revenue} FROM lineitem WHERE {condition}")
    for count in AGENT_COUNTS:
        sums = ", ".join(f"{revenue} FILTER (WHERE {c})" for c in conditions[:count])
        con.execute(f"PREPARE merged_{count} AS SELECT {sums} FROM lineitem")
        prepare_masks(con, count)

    def separate(count: int) -> list[int]:
        return [con.execute(f"EXECUTE agent_{k}").fetchone()[0] for k in range(count)]

    def merged(count: int) -> list[int]:
        return list(con.execute(f"EXECUTE merged_{count}").fetchone())

    def masks(count: int) -> list[int]:
        return list(con.execute(f"EXECUTE masks_{count}").fetchone())

    times: dict[str, dict[int, float]] = {}
    for name, run in [("duckdb_separate", separate), ("duckdb_merged", merged),
                      ("duckdb_masks", masks)]:
        times[name] = {}
        for count in AGENT_COUNTS:
            # The first run warms up and checks the answers. It is not timed.
            answers = [int(a or 0) for a in run(count)]
            if answers != expected[:count]:
                raise SystemExit(f"{name} gave wrong answers for {count} agents")
            samples = []
            for _ in range(RUNS):
                start = time.perf_counter()
                run(count)
                samples.append((time.perf_counter() - start) * 1000)
            times[name][count] = statistics.median(samples)
    return times


def main() -> None:
    times = run_cpp() | run_duckdb()

    results = ROOT / "results" / "comparison.json"
    results.parent.mkdir(exist_ok=True)
    results.write_text(json.dumps({
        "rows": (DATA / "price.bin").stat().st_size // 4,
        "threads": 1,
        "runs": RUNS,
        "machine": platform.platform(),
        "duckdb": duckdb.__version__,
        "median_ms": times,
    }, indent=2) + "\n")

    print("agents" + "".join(f"{name:>17}" for name in times))
    for count in AGENT_COUNTS:
        print(f"{count:>6}" + "".join(f"{t[count]:>14.1f} ms" for t in times.values()))
    print(f"\nWrote {results}")


if __name__ == "__main__":
    main()
