# Assignment 2, Exercise 3: parallel A*

Design and correctness argument: [EXPLANATION.md](EXPLANATION.md).
Step-by-step guide for running it on a team member's machine (Vietnamese): [HUONG_DAN.md](HUONG_DAN.md).

| File | Content |
|---|---|
| `graph.hpp` | Graph and heuristics |
| `locks.hpp` | Spin lock, exponential backoff |
| `open_lists.hpp` | OPEN lists: heap, sorted list, coarse, optimistic, lazy, sharded |
| `astar.hpp`, `pareto.hpp` | Sequential and parallel A*, scalar and vector cost |
| `test_astar.cpp`, `mutation_test.sh` | Correctness tests, and a test of the tests |
| `bench_astar.cpp`, `summarize.py` | Benchmark, tables and plots |
| `export_graph.py`, `check_export.py` | Make and check `data/*.graph` (need `networkx`) |

## Run on your machine

Needs a C++20 compiler (GCC 11+ or Clang 15+; on Windows use the *MSYS2 UCRT64* shell).
Plug in the laptop, close other programs, then:

```bash
./run_all.sh platform2_name      # tests and benchmarks; results/platform2_name/
```

The plots need `matplotlib`. Without it, run `python summarize.py results/platform2_name` elsewhere.

On Windows, "Permission denied" when starting a program that was just built means that Smart
App Control blocked it. Use Linux, or a machine without it.

## Data

Map data © OpenStreetMap contributors, ODbL 1.0.
- `district1.graph`: exported from Exercise 1's `osm_district1.json`.
- `hcmc.graph.gz`: Overpass API, 2026-11-30, box 10.700,106.600 to 10.880,106.830, same road
  types as Exercise 1. `run_all.sh` unpacks it.
