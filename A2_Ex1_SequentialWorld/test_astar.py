#Independent Dijkstra and exhaustive-path checks; no test framework.#
import json
import math
import random
import argparse
import importlib
from pathlib import Path
import subprocess
import sys
import tempfile
import networkx as nx
from astar import load_osm, distance


def check_route(graph, s, t, result, weights):
    edges = result['edges']
    node, costs = s, [0.0]*len(weights)
    for u, v, key in edges:
        assert u == node and graph.has_edge(u, v, key)
        for i, w in enumerate(weights):
            costs[i] += graph[u][v][key][w]
        node = v
    assert node == t
    expected = (result['cost'],) if len(weights) == 1 else result['cost']
    assert all(math.isclose(a, b, rel_tol=1e-10, abs_tol=1e-8) for a, b in zip(costs, expected))


def brute_front(graph, source, target):
    #Enumerate simple edge paths, independent of A* label relaxation.#
    costs = set()
    if source == target:
        costs.add((0.0, 0.0))
    else:
        for path in nx.all_simple_edge_paths(graph, source, target):
            costs.add(tuple(sum(graph[u][v][k][w] for u, v, k in path) for w in ('length', 'time')))
    return {c for c in costs if not any(d != c and all(a <= b for a, b in zip(d, c)) for d in costs)}


def run(module='astar'):
    implementation = importlib.import_module(module)
    scalar_astar = implementation.scalar_astar
    pareto_astar = implementation.pareto_astar
    checks = 0
    def verify(graph, s, t):
        nonlocal checks
        try:
            expected = nx.dijkstra_path_length(graph, s, t, weight='length')
        except nx.NetworkXNoPath:
            expected = None
        for mode in ('static', 'dynamic', 'uncertain'):
            h = (lambda n, goal, step: 0.0) if mode == 'static' else (lambda n, goal, step: ((n*37+step*19)%101)-20.0)
            r = scalar_astar(graph, s, t, h, safe=mode != 'static', dynamic=mode == 'dynamic')
            assert r['cost'] == expected, (mode, r, expected)
            if expected is not None:
                check_route(graph, s, t, r, ('length',))
            checks += 1
            hv = lambda n, goal, step: (h(n, goal, step), -h(n, goal, step))
            p = pareto_astar(graph, s, t, hv, dynamic=mode == 'dynamic')
            assert {tuple(x['cost']) for x in p['front']} == brute_front(graph, s, t)
            for result in p['front']:
                check_route(graph, s, t, result, ('length', 'time'))
            checks += 1

    graph = nx.MultiDiGraph()
    graph.add_nodes_from(range(5))
    for u, v, length, time in [(0,1,4,1),(0,2,1,4),(2,1,1,1),(1,3,1,3),(2,3,8,1),(0,1,5,0),(3,0,0,0)]:
        graph.add_edge(u,v,length=length,time=time)
    for pair in [(0,3),(0,0),(0,4),(4,0)]:
        verify(graph, *pair)
    # Admissible but inconsistent h: node 1 must reopen after node 2 improves it.
    reopen = nx.MultiDiGraph()
    for u,v,w in [(0,1,3),(0,2,1),(2,1,1),(1,3,3)]:
        reopen.add_edge(u,v,length=w,time=w)
    h = {0:0, 1:0, 2:4, 3:0}
    assert scalar_astar(reopen,0,3,lambda n,t,k:h[n])['cost'] == 5
    checks += 1
    # Overestimate makes early goal exit wrong; exhaustive safe mode repairs it.
    trap = nx.MultiDiGraph()
    for u,v,w in [(0,2,10),(0,1,1),(1,2,1)]:
        trap.add_edge(u,v,length=w,time=w)
    h = lambda n,t,k:100 if n == 1 else 0
    assert scalar_astar(trap,0,2,h,safe=True)['cost'] == 2
    checks += 1
    rng = random.Random(20261105)
    for _ in range(30):
        g = nx.MultiDiGraph()
        g.add_nodes_from(range(6))
        for u in g:
            for v in g:
                if u != v and rng.random() < .24:
                    for _ in range(1 + (rng.random() < .15)):
                        g.add_edge(u,v,length=rng.randint(0,12),time=rng.randint(0,12))
        verify(g,0,5)
    for bad in [-1, math.inf, math.nan]:
        g = nx.MultiDiGraph()
        g.add_edge(0,1,length=bad,time=1)
        for call in [lambda:scalar_astar(g,0,1,lambda *args:0), lambda:pareto_astar(g,0,1,lambda *args:(0,0))]:
            try:
                call()
            except ValueError:
                checks += 1
            else:
                raise AssertionError('Invalid weight accepted')
    try:
        scalar_astar(graph,99,0,lambda *args:0)
    except nx.NodeNotFound:
        checks += 1
    else:
        raise AssertionError('Missing node accepted')
    # Real-network correctness against Dijkstra over multiple directions/pairs.
    path = Path(__file__).parent/'data/osm_district1.json'
    real_checks = 0
    if path.exists():
        road = load_osm(path)
        nodes = list(road)
        for _ in range(20):
            s,t = rng.sample(nodes,2)
            heuristic = lambda n,goal,k: distance(road.nodes[n]['pos'],road.nodes[goal]['pos'])
            result = scalar_astar(road,s,t,heuristic)
            try:
                expected = nx.dijkstra_path_length(road,s,t,weight='length')
            except nx.NetworkXNoPath:
                expected = None
            assert (result['cost'] is None and expected is None) or (expected is not None and math.isclose(result['cost'],expected,rel_tol=1e-10))
            if expected is not None:
                check_route(road,s,t,result,('length',))
            real_checks += 1

    cli_path = Path(__file__).parent/'cli_astar.py'
    if module == 'astar' and cli_path.exists():
        coordinates = ['10.7765', '106.6925', '10.7810', '106.7040']
        with tempfile.TemporaryDirectory() as tmp:
            temp_path = Path(tmp)
            results = {}
            for mode in ('static', 'dynamic'):
                result_path = temp_path / f'{mode}.json'
                image_path = temp_path / f'{mode}.png'
                command = [
                    sys.executable,
                    str(cli_path),
                    *coordinates,
                    '--mode', 'scalar',
                    '--json', str(result_path),
                    '--png', str(image_path),
                ]
                if mode == 'dynamic':
                    command.append('--dynamic')
                subprocess.run(
                    command,
                    check=True,
                    capture_output=True,
                    text=True,
                )
                results[mode] = json.loads(
                    result_path.read_text(encoding='utf-8')
                )['result']

        assert math.isclose(
            results['dynamic']['cost'],
            results['static']['cost'],
            rel_tol=1e-12,
            abs_tol=1e-8,
        )
        assert results['dynamic']['expanded'] >= results['static']['expanded']
        checks += 1

    return dict(status='PASS', tested_module=module, algorithm_checks=checks, real_network_checks=real_checks,
                random_seed=20261105, random_graphs=30)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--module', default='astar', help='Module containing the two A* functions, e.g. member_astar')
    print(json.dumps(run(parser.parse_args().module), indent=2))