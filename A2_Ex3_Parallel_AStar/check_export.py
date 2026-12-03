"""Check an exported graph against Exercise 1: python check_export.py <osm.json> <file.graph>

Rounding adds at most 1 mm per edge, so for every pair
    0 <= integer cost - Exercise 1 cost <= 1 mm * (edges of the Exercise 1 route).
"""
import random
import sys
from pathlib import Path

import networkx as nx

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "A2_Ex1_SequentialWorld"))
from astar import distance, load_osm, scalar_astar  # noqa: E402


def load_exported(path):
    with open(path) as f:
        n, m, _ = f.readline().split()
        ids = [int(f.readline().split()[0]) for _ in range(int(n))]
        graph = nx.MultiDiGraph()
        for _ in range(int(m)):
            u, v, length, _time = map(int, f.readline().split())
            graph.add_edge(ids[u], ids[v], length=length)
    return graph


osm, exported = load_osm(sys.argv[1]), load_exported(sys.argv[2])


def h(node, goal, _step):
    return distance(osm.nodes[node]["pos"], osm.nodes[goal]["pos"])


pairs = [(8359904042, 7529106312)] if 8359904042 in exported else []  # the pair of Exercise 1's demo
pairs += [tuple(random.Random(i).sample(sorted(exported), 2)) for i in range(50)]
for s, t in pairs:
    route = scalar_astar(osm, s, t, h)
    diff = nx.dijkstra_path_length(exported, s, t, weight="length") - route["cost"] * 1000
    assert -1e-3 <= diff <= len(route["edges"]) + 1e-3, (s, t, diff)
print(f"PASS: {len(pairs)} pairs agree with Exercise 1")
