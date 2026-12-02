# A2 - Sequential A* Algorithm

## Report

See [BAO_CAO_A2_ASTAR.md](./BAO_CAO_A2_ASTAR.md) for the assignment comparison,
algorithm details, correctness tests, measured results, and limitations.

## CLI demo

The CLI source is written in full, with explicit functions for argument parsing,
heuristic calculation, road drawing, source and target drawing, scalar A*,
vector Pareto A*, and JSON/PNG output.

Install the required packages:

```powershell
python -m pip install networkx matplotlib
```

Run scalar A* with two latitude/longitude pairs:

```powershell
python cli_astar.py 10.7765 106.6925 10.7810 106.7040
```

Arguments:

- `source_lat source_lon`: source latitude and longitude.
- `target_lat target_lon`: target latitude and longitude.
- `--mode scalar|vector`: select scalar or vector Pareto A*.
- `--dynamic`: re-prioritize live OPEN entries after heuristic changes.
- `--uncertain`: add bounded random uncertainty to the heuristic.
- `--png`: output image name. Default: `output/astar_route.png`.
- `--json`: output JSON name. Default: `output/astar_result.json`.

Example with dynamic and uncertain vector heuristic:

```powershell
python cli_astar.py 10.7765 106.6925 10.7810 106.7040 --mode vector --dynamic --uncertain
```

The command prints the result, writes it to JSON, and creates a PNG route map.
