# Assignment 2, Exercise 3: parallel A*

The design, correctness argument and results are in the report, section "The A* Algorithm in
the Parallel World" (`doc/sections/ex3_ParallelWorld.tex`).

| File | Content |
|---|---|
| `graph.hpp` | Graph and heuristics |
| `locks.hpp` | Spin lock, exponential backoff |
| `open_lists.hpp` | OPEN lists: heap, sorted list, coarse, optimistic, lazy, sharded |
| `astar.hpp`, `pareto.hpp` | Sequential and parallel A*, scalar and vector cost |
| `test_astar.cpp`, `mutation_test.sh` | Correctness tests, and a test of the tests |
| `bench_astar.cpp`, `summarize.py` | Benchmarks, tables and plots |
| `run_all.sh` | Builds, tests and benchmarks; results go to `results/<name>/` |
| `export_graph.py`, `check_export.py` | Make and check `data/*.graph` from Exercise 1's loader (need `networkx`) |
| `results/` | Measured results, one folder per platform |

## Run

Needs a C++20 compiler (GCC 11 or later). The plots need Python with `matplotlib`.

```bash
./run_all.sh platform1_name
```

Without a compiler on Windows, use Docker:

```bash
docker run --rm -v "${PWD}:/work" -w /work gcc:15 bash -c "apt-get update -qq && apt-get install -y -qq python3-matplotlib > /dev/null && bash run_all.sh platform1_name"
```

## Data

Map data © OpenStreetMap contributors, ODbL 1.0.
- `district1.graph`: exported from Exercise 1's `osm_district1.json`.
- `hcmc.graph.gz`: Overpass API, 2026-11-30, box 10.700,106.600 to 10.880,106.830, same road
  types as Exercise 1. `run_all.sh` unpacks it.
