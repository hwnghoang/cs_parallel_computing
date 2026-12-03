"""Summarize the CSV files of one platform: python summarize.py results/<name>

Writes summary.md (tables) and one PNG per experiment.
Time per pair = median over repetitions; a table cell = mean over the pairs.
"""
import csv
import sys
from collections import defaultdict
from pathlib import Path
from statistics import mean, median

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

PARALLEL = ["coarse-mutex", "coarse-ttas", "coarse-backoff", "optimistic", "lazy", "sharded"]
COLORS = dict(zip(PARALLEL, ["#2a78d6", "#eb6834", "#1baf7a", "#eda100", "#e87ba4", "#008300"]))
MARKERS = dict(zip(PARALLEL, "osD^vP"))


def load(path):
    with path.open() as f:
        return list(csv.DictReader(f))


def mean_of_medians(rows, value):
    by_pair = defaultdict(list)
    for r in rows:
        by_pair[r["pair"]].append(value(r))
    return mean(median(v) for v in by_pair.values())


def ms(r):
    return float(r["ms"])


def expanded(r):
    return int(r["expanded"])


def scaling(name, rows, out):
    """Times and work of the sequential and parallel versions for every thread count."""
    threads = sorted({int(r["threads"]) for r in rows})

    def cell(algo, open_list, n, value):
        return mean_of_medians([r for r in rows if r["algo"] == algo and r["open"] == open_list
                                and int(r["threads"]) == n], value)

    heap, seq_list = cell("seq", "heap", 1, ms), cell("seq", "list", 1, ms)
    base = cell("seq", "heap", 1, expanded)
    lines = [f"## {name}", "",
             f"Sequential: heap {heap:.1f} ms, sorted list {seq_list:.1f} ms, {base:.0f} expansions.", "",
             "Time in ms:", "",
             "| OPEN list | " + " | ".join(f"{n} thr" for n in threads) + " |",
             "|---" * (len(threads) + 1) + "|"]
    times = {o: [cell("par", o, n, ms) for n in threads] for o in PARALLEL}
    for o in PARALLEL:
        lines.append(f"| {o} | " + " | ".join(f"{t:.1f}" for t in times[o]) + " |")
    lines += ["", "Expansions relative to the sequential heap version:", "",
              "| OPEN list | " + " | ".join(f"{n} thr" for n in threads) + " |",
              "|---" * (len(threads) + 1) + "|"]
    for o in PARALLEL:
        lines.append(f"| {o} | " + " | ".join(f"{cell('par', o, n, expanded) / base:.2f}" for n in threads) + " |")

    fig, ax = plt.subplots(figsize=(8, 4.8), facecolor="#fcfcfb")
    ax.set_facecolor("#fcfcfb")
    for o in PARALLEL:
        ax.plot(range(len(threads)), [heap / t for t in times[o]], color=COLORS[o], marker=MARKERS[o],
                linewidth=2, markersize=7, label=o)
    ax.axhline(1, color="#52514e", linewidth=1, linestyle="--", label="sequential heap")
    ax.axhline(heap / seq_list, color="#52514e", linewidth=1, linestyle=":", label="sequential list")
    ax.set_xticks(range(len(threads)), threads)
    ax.set_xlabel("Threads")
    ax.set_ylabel("Speedup over the sequential heap")
    ax.set_ylim(bottom=0)
    ax.set_title(f"Parallel A* on HCMC roads: {name}")
    ax.grid(axis="y", color="#e5e4e0", linewidth=0.8)
    ax.spines[["top", "right"]].set_visible(False)
    ax.legend(loc="upper left", bbox_to_anchor=(1, 1), frameon=False)
    fig.tight_layout()
    fig.savefig(out / f"{name}.png", dpi=160)
    plt.close(fig)
    return lines + [""]


def quality(rows):
    """How far routes are from the optimum, and what stopping early saves."""
    most = max(int(r["threads"]) for r in rows)
    lines = [f"## quality (parallel versions with {most} threads)", "",
             "Excess = route length / optimal length - 1. 'Optimal' counts runs, not pairs.", "",
             "| h | stop | OPEN list | ms | optimal | mean excess | max excess |", "|---|---|---|---|---|---|---|"]
    groups = defaultdict(list)
    for r in rows:
        if r["algo"] == "seq" or int(r["threads"]) == most:
            label = f"{r['algo']} {r['open']}"
            groups[r["h"], r["stop"], label].append(r)
    for (h, stop, label), g in groups.items():
        excess = [int(r["cost"]) / int(r["optimal"]) - 1 for r in g]
        good = sum(r["cost"] == r["optimal"] for r in g)
        lines.append(f"| {h} | {stop} | {label} | {mean_of_medians(g, ms):.1f} | {good}/{len(g)} "
                     f"| {100 * mean(excess):.3f} % | {100 * max(excess):.3f} % |")
    return lines + [""]


def main():
    out = Path(sys.argv[1])
    lines = [f"# {out.name}", ""]
    for name in ("cheap", "costly", "pareto"):
        if (out / f"{name}.csv").exists():
            lines += scaling(name, load(out / f"{name}.csv"), out)
    if (out / "quality.csv").exists():
        lines += quality(load(out / "quality.csv"))
    (out / "summary.md").write_text("\n".join(lines), encoding="utf-8")
    print(f"wrote {out / 'summary.md'}")


if __name__ == "__main__":
    main()
