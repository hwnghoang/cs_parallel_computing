"""Convert an OSM extract to the text graph read by graph.hpp.

Usage: python export_graph.py <osm.json> <out.graph>

Reuses load_osm from Exercise 1, so both exercises search the same network.
Keeps only the largest strongly connected component: every pair is reachable.

Weights become integers (mm and ms), rounded UP, while the heuristic is rounded
DOWN (graph.hpp). Rounding in opposite directions keeps h admissible, and integer
sums do not depend on the order of additions, so costs can be compared with ==.
"""
import math
import sys
from pathlib import Path

import networkx as nx

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "A2_Ex1_SequentialWorld"))
from astar import load_osm  # noqa: E402


def main():
    source, out = sys.argv[1], Path(sys.argv[2])
    graph = load_osm(source)
    nodes = sorted(max(nx.strongly_connected_components(graph), key=len))
    index = {osm_id: i for i, osm_id in enumerate(nodes)}

    edges = []
    for u, v, data in graph.edges(data=True):
        if u in index and v in index:
            edges.append((index[u], index[v],
                          math.ceil(data["length"] * 1000), math.ceil(data["time"] * 1000)))
    edges.sort()
    max_speed = max(data["speed"] for _, _, data in graph.edges(data=True))

    with out.open("w", newline="\n") as f:
        f.write(f"{len(nodes)} {len(edges)} {max_speed!r}\n")
        for osm_id in nodes:
            lat, lon = graph.nodes[osm_id]["pos"]
            f.write(f"{osm_id} {lat!r} {lon!r}\n")
        for u, v, length, time in edges:
            f.write(f"{u} {v} {length} {time}\n")
    print(f"{out}: {len(nodes)} nodes, {len(edges)} edges "
          f"(dropped {graph.number_of_nodes() - len(nodes)} nodes outside the largest SCC)")


if __name__ == "__main__":
    main()
