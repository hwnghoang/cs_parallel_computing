import heapq
import itertools
import json
import math
from pathlib import Path

import networkx as nx


def distance(a, b):
    # Great-circle distance in metres, a/b are latitude and longitude
    lat1, lon1, lat2, lon2 = map(math.radians, (*a, *b))
    x = math.sin((lat2-lat1)/2)**2 + math.cos(lat1)*math.cos(lat2)*math.sin((lon2-lon1)/2)**2
    return 6371009 * 2 * math.asin(math.sqrt(min(1, max(0, x))))


def load_osm(path):
    # Keep raw OSM segments, parallel edges, direction and way IDs.
    raw = json.loads(Path(path).read_text(encoding="utf-8"))
    if raw.get("remark") or not raw.get("elements"):
        raise ValueError("Empty or incomplete Overpass response")
    nodes = {e['id']: (e['lat'], e['lon']) for e in raw['elements'] if e['type'] == 'node'}
    graph = nx.MultiDiGraph()
    defaults = {'motorway': 60, 'trunk': 50, 'primary': 40, 'secondary': 35,
                'tertiary': 30, 'unclassified': 25, 'residential': 25,
                'living_street': 10, 'service': 15}
    for way in raw['elements']:
        if way['type'] != 'way':
            continue
        tags = way.get('tags', {})
        access = tags.get('motorcar', tags.get('motor_vehicle', tags.get('vehicle', tags.get('access', 'yes'))))
        if access in {'no', 'private'}:
            continue
        road = tags.get('highway', '').removesuffix('_link')
        if road not in defaults:
            continue
        speed = defaults[road]
        # Only an unambiguous numeric km/h limit overrides the documented model.
        try:
            parsed = float(tags.get('maxspeed', ''))
            if math.isfinite(parsed) and parsed > 0:
                speed = parsed
        except ValueError:
            pass
        oneway = tags.get('oneway', 'yes' if tags.get('junction') == 'roundabout' or road == 'motorway' else 'no')
        for i, (u, v) in enumerate(zip(way['nodes'], way['nodes'][1:])):
            if u not in nodes or v not in nodes:
                raise ValueError('Missing OSM node')
            length = distance(nodes[u], nodes[v])
            attrs = dict(length=length, time=length/(speed/3.6), speed=speed/3.6,
                         way=way['id'], name=tags.get('name', ''), highway=tags['highway'])
            for a, b in ([(v, u)] if oneway == '-1' else [(u, v)] if oneway in {'yes', '1', 'true'} else [(u, v), (v, u)]):
                graph.add_node(a, pos=nodes[a])
                graph.add_node(b, pos=nodes[b])
                graph.add_edge(a, b, key=(way['id'], i), **attrs)
    if not graph.number_of_edges():
        raise ValueError('No usable roads')
    return graph


def nearest(graph, point):
    if not all(math.isfinite(x) for x in point) or not (-90 <= point[0] <= 90 and -180 <= point[1] <= 180):
        raise ValueError('Invalid latitude/longitude')
    return min(graph, key=lambda n: distance(point, graph.nodes[n]['pos']))


def validate(graph, source, target, weights):
    if source not in graph or target not in graph:
        raise nx.NodeNotFound('Source or target is absent')
    for _, _, data in graph.edges(data=True):
        for key in weights:
            if not math.isfinite(data[key]) or data[key] < 0:
                raise ValueError('Edge weights must be finite and nonnegative')


def scalar_astar(graph, source, target, heuristic, weight='length', *, safe=False, dynamic=False):
    # Early exit needs admissible h and h(goal)=0. safe=True exhausts OPEN
    # dynamic=True refreshes ALL live priorities before each expansion.
    validate(graph, source, target, (weight,))
    serial = itertools.count()
    best, parent = {source: 0.0}, {}
    expanded = 0

    def entry(node, cost):
        h = heuristic(node, target, expanded)
        if not math.isfinite(h):
            raise ValueError('Heuristic must be finite')
        return (cost+h, next(serial), node, cost)

    queue = [entry(source, 0.0)]
    while queue:
        if dynamic:
            # O(OPEN) rekey per expansion; use versioned updates for large graphs.
            queue = [entry(n, g) for _, _, n, g in queue if g == best[n]]
            heapq.heapify(queue)
            if not queue:
                break
        _, _, u, cost = heapq.heappop(queue)
        if cost != best[u]:
            continue
        expanded += 1
        if u == target and not safe:
            break
        for _, v, key, data in graph.out_edges(u, keys=True, data=True):
            candidate = cost + data[weight]
            if candidate < best.get(v, math.inf):
                best[v] = candidate
                parent[v] = (u, v, key)
                heapq.heappush(queue, entry(v, candidate))
    if target not in best:
        return dict(cost=None, edges=[], expanded=expanded)
    edges, node = [], target
    while node != source:
        edge = parent[node]
        edges.append(edge)
        node = edge[0]
    return dict(cost=best[target], edges=list(reversed(edges)), expanded=expanded)


def dominates(a, b):
    # Weak dominance also removes duplicate cost vectors
    return all(x <= y for x, y in zip(a, b))


def pareto_astar(graph, source, target, heuristic, *, dynamic=False):
    # Return all nondominated (metres, seconds) costs, one path per cost.
    # Heap order is lexicographic f; optimality comes from dominance and exhaustion.
    
    validate(graph, source, target, ('length', 'time'))
    labels = [(source, (0.0, 0.0), None, None)]
    live = {n: set() for n in graph}
    live[source].add(0)
    expanded = 0

    def entry(i):
        node, cost, _, _ = labels[i]
        h = heuristic(node, target, expanded)
        if len(h) != 2 or not all(math.isfinite(x) for x in h):
            raise ValueError('Vector heuristic needs two finite components')
        return (tuple(x+y for x, y in zip(cost, h)), i)

    queue = [entry(0)]
    while queue:
        if dynamic:
            queue = [entry(i) for _, i in queue if i in live[labels[i][0]]]
            heapq.heapify(queue)
            if not queue:
                break
        _, i = heapq.heappop(queue)
        u, cost, _, _ = labels[i]
        if i not in live[u]:
            continue
        expanded += 1
        if u == target:
            continue
        for _, v, key, data in graph.out_edges(u, keys=True, data=True):
            candidate = (cost[0]+data['length'], cost[1]+data['time'])
            if any(dominates(labels[j][1], candidate) for j in live[v]):
                continue
            live[v] = {j for j in live[v] if not dominates(candidate, labels[j][1])}
            new = len(labels)
            labels.append((v, candidate, i, (u, v, key)))
            live[v].add(new)
            heapq.heappush(queue, entry(new))
    results = []
    for i in sorted(live[target], key=lambda j: labels[j][1]):
        edges, j = [], i
        while labels[j][2] is not None:
            edges.append(labels[j][3])
            j = labels[j][2]
        results.append(dict(cost=labels[i][1], edges=list(reversed(edges))))
    return dict(front=results, expanded=expanded, labels=len(labels))