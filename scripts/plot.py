# /// script
# requires-python = ">=3.10"
# dependencies = ["matplotlib"]
# ///
"""Draw the charts in results/ from results/comparison.json.

    uv run scripts/plot.py
"""

import json
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

RESULTS = Path(__file__).resolve().parent.parent / "results"
INK, MUTED, GRID = "#191919", "#666666", "#e6e6e6"

# (key, label, colour), in a fixed colour-blind-safe order.
SERIES = [
    ("shared_grouped", "Shared scan (this project)", "#257de0"),
    ("duckdb_separate", "DuckDB, one query per agent", "#f47230"),
    ("separate", "Separate scans (C++)", "#00b894"),
    ("duckdb_masks", "DuckDB, best shared SQL", "#f2a600"),
]


def draw_comparison(data: dict) -> None:
    fig, ax = plt.subplots(figsize=(9, 5), facecolor="white")

    for key, label, color in SERIES:
        times = {int(count): ms for count, ms in data["median_ms"][key].items()}
        counts = sorted(times)
        ax.plot(counts, [times[c] for c in counts], color=color, linewidth=2, marker="o",
                markersize=8, markeredgecolor="white", markeredgewidth=2,
                solid_capstyle="round", clip_on=False, zorder=3)
        ax.annotate(f"{label}\n{times[counts[-1]]:.0f} ms", (counts[-1], times[counts[-1]]),
                    xytext=(12, 0), textcoords="offset points", va="center", color=INK)

    ax.set_xscale("log", base=2)
    ax.set_yscale("log")
    ax.set_xticks(counts, [str(c) for c in counts])
    ax.set_yticks([3, 10, 30, 100, 300, 1000], ["3", "10", "30", "100", "300", "1,000"])
    ax.minorticks_off()
    ax.set_ylim(3, 1000)
    ax.set_xlabel("Agents querying at once", color=MUTED)
    ax.set_ylabel("Time to answer every agent (ms, log scale)", color=MUTED)
    ax.tick_params(colors=MUTED, length=0)
    ax.grid(axis="y", color=GRID, linewidth=1)
    ax.set_axisbelow(True)
    ax.spines[:].set_visible(False)

    fig.suptitle("One shared scan stays fast as agents are added", x=0.02, ha="left",
                 fontsize=14, fontweight="bold")
    fig.text(0.02, 0.895, f"{data['rows'] / 1e6:.0f}M rows, one thread, median of "
             f"{data['runs']} runs. Lower is better.", color=MUTED)
    fig.subplots_adjust(left=0.08, right=0.72, top=0.86, bottom=0.12)
    fig.savefig(RESULTS / "comparison.png", dpi=160)


def draw_steps(data: dict) -> None:
    """Show how much each step contributes at 64 agents."""
    steps = [("Separate scans", "separate"),
             ("One shared scan,\nchecking every agent", "shared"),
             ("One shared scan,\nwith lookup tables", "shared_lookup"),
             ("One shared scan,\ngrouped by mask", "shared_grouped")]
    times = [data["median_ms"][key]["64"] for _, key in steps]

    fig, ax = plt.subplots(figsize=(9, 3.6), facecolor="white")
    ax.barh(range(len(steps)), times, height=0.45, color="#257de0")
    for y, ms in enumerate(times):
        ax.annotate(f"{ms:.0f} ms", (ms, y), xytext=(8, 0), textcoords="offset points",
                    va="center", color=INK)
    ax.set_yticks(range(len(steps)), [label for label, _ in steps])
    ax.invert_yaxis()
    ax.set_xticks([])
    ax.set_xlim(0, max(times) * 1.12)
    ax.tick_params(length=0, labelcolor=INK)
    ax.spines[:].set_visible(False)
    fig.suptitle("Most of the speedup comes from the lookup tables", x=0.02, ha="left",
                 fontsize=14, fontweight="bold")
    fig.text(0.02, 0.86, "Time to answer 64 agents in C++. Lower is better.", color=MUTED)
    fig.subplots_adjust(left=0.22, right=0.98, top=0.82, bottom=0.03)
    fig.savefig(RESULTS / "steps.png", dpi=160)


def main() -> None:
    data = json.loads((RESULTS / "comparison.json").read_text())
    plt.rcParams.update({"font.family": "sans-serif", "font.size": 11, "text.color": INK})
    draw_comparison(data)
    draw_steps(data)


if __name__ == "__main__":
    main()
