# Command-line program for finding routes on the OSM map.
# This file supports scalar A* and vector Pareto A*.

import argparse
import json
import random
from pathlib import Path

import matplotlib

# Use a non-interactive drawing backend for terminal execution.
matplotlib.use("Agg")

import matplotlib.pyplot as plt

from astar import distance, load_osm, nearest, pareto_astar, scalar_astar


def check_location(lat, lon):
    # Latitude must be in the range [-90, 90].
    if lat < -90 or lat > 90:
        raise argparse.ArgumentTypeError("Invalid latitude")

    # Longitude must be in the range [-180, 180].
    if lon < -180 or lon > 180:
        raise argparse.ArgumentTypeError("Invalid longitude")


def get_path_points(graph, edges):
    # Return graph coordinates for drawing a route.
    if not edges:
        return []

    points = [graph.nodes[edges[0][0]]["pos"]]

    for u, v, key in edges:
        points.append(graph.nodes[v]["pos"])

    return points


def draw_roads(graph, plot):
    # Draw all road segments on the map.
    for u, v in graph.edges():
        pos_u = graph.nodes[u]["pos"]
        pos_v = graph.nodes[v]["pos"]

        plot.plot(
            [pos_u[1], pos_v[1]],
            [pos_u[0], pos_v[0]],
            color="#CBD5E1",
            linewidth=0.35,
            alpha=0.70,
        )


def draw_points(graph, start, finish, plot):
    # Mark the source with S and the target with T.
    pos_start = graph.nodes[start]["pos"]
    pos_finish = graph.nodes[finish]["pos"]

    plot.scatter(
        pos_start[1],
        pos_start[0],
        s=55,
        color="#16A34A",
        edgecolors="white",
        zorder=5,
    )
    plot.scatter(
        pos_finish[1],
        pos_finish[0],
        s=55,
        color="#2563EB",
        edgecolors="white",
        zorder=5,
    )

    plot.annotate(
        "S",
        (pos_start[1], pos_start[0]),
        xytext=(4, -1),
        textcoords="offset points",
        fontweight="bold",
        zorder=6,
    )
    plot.annotate(
        "T",
        (pos_finish[1], pos_finish[0]),
        xytext=(4, -1),
        textcoords="offset points",
        fontweight="bold",
        zorder=6,
    )


def setup_plot(plot, title):
    plot.set_xlabel("Longitude")
    plot.set_ylabel("Latitude")
    plot.set_title(title)
    plot.grid(alpha=0.20)


def draw_scalar_map(graph, start, finish, result, image_file):
    fig, plot = plt.subplots(figsize=(10, 8))
    draw_roads(graph, plot)

    points = get_path_points(graph, result["edges"])
    if points:
        lats = []
        lons = []

        for lat, lon in points:
            lats.append(lat)
            lons.append(lon)

        label = "Shortest route: {:.1f} m".format(result["cost"])
        plot.plot(
            lons,
            lats,
            color="#DC2626",
            linewidth=2.5,
            label=label,
        )

    draw_points(graph, start, finish, plot)

    title = (
        "Sequential A*: District 1, Ho Chi Minh City\n"
        "Map data: OpenStreetMap contributors (ODbL)"
    )
    setup_plot(plot, title)
    plot.legend()

    fig.tight_layout()
    fig.savefig(image_file, dpi=160)
    plt.close(fig)


def draw_vector_map(graph, start, finish, result, image_file):
    fig, plot = plt.subplots(figsize=(10, 8))
    draw_roads(graph, plot)

    colors = plt.cm.tab10.colors
    color_index = 0

    for route in result["front"]:
        points = get_path_points(graph, route["edges"])
        if not points:
            color_index += 1
            continue

        lats = []
        lons = []

        for lat, lon in points:
            lats.append(lat)
            lons.append(lon)

        length = route["cost"][0]
        seconds = route["cost"][1]
        label = "{:.0f} m / {:.0f} s".format(length, seconds)

        plot.plot(
            lons,
            lats,
            color=colors[color_index % len(colors)],
            linewidth=2.0,
            label=label,
        )
        color_index += 1

    draw_points(graph, start, finish, plot)

    title = (
        "Vector A* Pareto routes: District 1, Ho Chi Minh City\n"
        "Map data: OpenStreetMap contributors (ODbL)"
    )
    setup_plot(plot, title)
    plot.legend(fontsize=8)

    fig.tight_layout()
    fig.savefig(image_file, dpi=160)
    plt.close(fig)


def make_parser():
    parser = argparse.ArgumentParser(
        description="Find a route on the OSM map using sequential A*."
    )

    parser.add_argument("source_lat", type=float)
    parser.add_argument("source_lon", type=float)
    parser.add_argument("target_lat", type=float)
    parser.add_argument("target_lon", type=float)
    parser.add_argument(
        "--mode",
        choices=["scalar", "vector"],
        default="scalar",
    )
    parser.add_argument("--dynamic", action="store_true")
    parser.add_argument("--uncertain", action="store_true")
    parser.add_argument("--seed", type=int, default=20261105)
    parser.add_argument("--data", default="data/osm_district1.json")
    parser.add_argument("--png", default="output/astar_route.png")
    parser.add_argument("--json", default="output/astar_result.json")

    return parser


def run_scalar(graph, start, finish, guess, opt):
    return scalar_astar(
        graph,
        start,
        finish,
        guess,
        weight="length",
        safe=opt.uncertain or opt.dynamic,
        dynamic=opt.dynamic,
    )


def run_vector(graph, start, finish, guess, opt):
    return pareto_astar(
        graph,
        start,
        finish,
        guess,
        dynamic=opt.dynamic,
    )


def main():
    parser = make_parser()
    opt = parser.parse_args()

    check_location(opt.source_lat, opt.source_lon)
    check_location(opt.target_lat, opt.target_lon)

    folder = Path(__file__).resolve().parent
    data_file = folder / opt.data
    image_file = folder / opt.png
    result_file = folder / opt.json

    image_file.parent.mkdir(parents=True, exist_ok=True)
    result_file.parent.mkdir(parents=True, exist_ok=True)

    graph = load_osm(data_file)
    start = nearest(graph, (opt.source_lat, opt.source_lon))
    finish = nearest(graph, (opt.target_lat, opt.target_lon))

    rand = random.Random(opt.seed)

    def guess(node, goal, step):
        pos_node = graph.nodes[node]["pos"]
        pos_goal = graph.nodes[goal]["pos"]
        h = distance(pos_node, pos_goal)

        if opt.dynamic:
            h *= 0.8 + 0.2 * (step % 5) / 4

        if opt.uncertain:
            h = h * rand.uniform(0.8, 1.2)

        return h

    def vector_guess(node, goal, step):
        h = guess(node, goal, step)
        speed = 13.4
        return (h, h / speed)

    if opt.mode == "scalar":
        result = run_scalar(graph, start, finish, guess, opt)
        draw_scalar_map(graph, start, finish, result, image_file)
    else:
        result = run_vector(graph, start, finish, vector_guess, opt)
        draw_vector_map(graph, start, finish, result, image_file)

    output = {
        "source_point": [opt.source_lat, opt.source_lon],
        "target_point": [opt.target_lat, opt.target_lon],
        "nearest_source_node": start,
        "nearest_target_node": finish,
        "mode": opt.mode,
        "dynamic": opt.dynamic,
        "uncertain": opt.uncertain,
        "result": result,
        "png": str(image_file),
    }

    text = json.dumps(output, ensure_ascii=False, indent=2)
    result_file.write_text(text, encoding="utf-8")

    print(json.dumps(output, ensure_ascii=False, indent=2))
    print("")
    print("Image: " + str(image_file))
    print("JSON: " + str(result_file))


if __name__ == "__main__":
    main()
