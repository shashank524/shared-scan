# Shared scan

Many AI agents may query the same table at once, each allowed to see different
rows. The usual approach scans the table once per query. This C++23 prototype
answers up to 64 agents in **one scan**, and enforces each agent's own row
permissions inside it.

With 64 agents and 6 million rows, on one thread, it is:

- **31x faster** than scanning once per agent
- **60x faster** than DuckDB running one query per agent
- **5x faster** than the best shared SQL query I found for DuckDB

These are for agents with similar filters. [Less similar agents](#different-agents)
give different speedups.

![Time to answer every agent, from 1 to 64 agents](results/comparison.png)

## How it works

Every agent asks for a filtered sum, and has a list of regions it may see. Each
row gets a 64-bit mask with one bit per agent. A bit is 1 only if that agent
asked for the row **and** is allowed to see it.

| Row | Agent 2 | Agent 1 | Agent 0 | Mask |
|---|---|---|---|---|
| Region 1, discount 6 | yes | not allowed | yes | `101` |
| Region 2, discount 5 | yes | yes | didn't ask | `110` |

Checking 64 agents on 6 million rows takes 384 million checks. Instead, the scan
first builds a small table for each column that says which agents accept each
value. That takes about 166,000 checks. Each row then needs four lookups and
three ANDs, however many agents there are.

Adding a row to every agent in its mask is then the slow part. But rows with the same
mask always go to the same agents, and masks repeat a lot: these 6 million rows have
only 156 different ones. So the scan adds each row once, to a running total for its
mask, and splits the totals among the agents.

The totals live in a hash table with 65,536 slots. When a new mask needs a slot that
another mask holds, the old total is handed to its agents first. The table's size
therefore affects speed, but never the answers.

![Time for each version at 64 agents](results/steps.png)

## Results

Median time in milliseconds to answer all agents, on 6 million rows with one
thread of an Apple M4 Pro:

| | 1 agent | 8 agents | 64 agents |
|---|---|---|---|
| Separate scans | 4.7 | 40.6 | 334 |
| Shared scan, checking every agent | 7.9 | 35.8 | 208 |
| Shared scan with lookup tables | 7.5 | 9.4 | 24.7 |
| **Shared scan, grouped by mask** | 11.7 | 11.5 | 10.8 |
| DuckDB, one query per agent | 7.7 | 80.9 | 650 |
| DuckDB, merged query with `FILTER` | 14.6 | 98.9 | 2,238 |
| DuckDB, lookup tables and grouping in SQL | 34.1 | 38.7 | 53.9 |

Every answer is checked against DuckDB. DuckDB's times leave out query planning
and building its lookup tables; the C++ times include building them.

The last row is this project's technique written in SQL. It makes DuckDB about 12x
faster than its own separate queries, so most of the gain comes from the idea
rather than from hand-written C++.

### Different agents

The agents above have similar filters, such as whole-year dates. That suits grouping,
so the C++ scans were also run on two harder sets of 64 agents (single benchmark run,
in milliseconds):

| | Similar | Varied | Worst case |
|---|---|---|---|
| Different masks | 156 | 1,526 | 86,240 |
| Separate scans | 342 | 487 | 787 |
| Shared scan with lookup tables | 25.4 | 52.1 | 140 |
| **Shared scan, grouped by mask** | 11.0 | 12.6 | 104 |

Varied agents have unrelated random filters. The worst case is built to give as many
different masks as I could manage. DuckDB was only timed on the similar agents.

## Limits

- **It handles one kind of query:** a sum over one table, with a range filter on
  each column.
- **Sharing needs company.** With one agent, a separate scan is faster (4.7 ms
  against 11.7 ms). With up to about 8 similar agents, lookup tables without grouping
  are faster too.
- **Grouping needs masks to repeat.** Its lead shrinks when there are more different
  masks than slots in the table, as in the worst case above.
- **All queries arrive together.** A real server would have to batch them as they
  come in.
- **Columns need few distinct values.** For larger ranges, the tables could store
  only the points where an agent's range starts or ends: at most 128 for 64 agents.
- **Conditions across columns**, such as `price > cost`, don't fit in per-column
  tables.
- **An index is better** when each query needs only a few rows.
- **Timing isn't protected.** Agents only get answers from rows they may see, but
  how long a scan takes could still reveal something about the others.

Shared scans are not new: see [Crescando](https://doi.org/10.14778/1687627.1687707)
and [SharedDB](https://arxiv.org/abs/1203.0056). This project looks at combining them
with per-agent permissions.

## Setup

Needs CMake 3.25+, a C++23 compiler and [uv](https://docs.astral.sh/uv/).

```bash
uv run scripts/generate_data.py --sf 0.01   # test data
uv run scripts/generate_data.py --sf 1      # benchmark data
cmake --preset debug && cmake --preset release
```

## Test and benchmark

```bash
cmake --build --preset debug && ctest --preset debug
cmake --build --preset release && ./build/release/agents_bench
uv run scripts/compare.py   # compare with DuckDB, about a minute
uv run scripts/plot.py      # redraw the charts
```

Debug builds use address and undefined-behaviour sanitizers. Only benchmark
release builds.

Data and queries are derived from TPC-H. These are not official TPC-H results.

## License

MIT
