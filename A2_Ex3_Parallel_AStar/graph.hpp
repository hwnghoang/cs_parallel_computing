// Road network in CSR form, plus the heuristics of Exercise 1.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using Cost = std::int64_t;  // millimetres or milliseconds
constexpr Cost INF = std::numeric_limits<Cost>::max();

struct Graph {
    struct Edge { int from, to; Cost length, time; };

    std::vector<long long> osm_id;
    std::vector<double> lat, lon;
    std::vector<int> first;    // out-edges of u are edges[first[u] .. first[u+1])
    std::vector<Edge> edges;   // sorted by `from`
    double max_speed = 1;      // m/s

    int size() const { return static_cast<int>(lat.size()); }

    void add_node(double la, double lo) {
        osm_id.push_back(size());
        lat.push_back(la);
        lon.push_back(lo);
    }

    // Call once after all nodes and edges have been added.
    void build() {
        std::stable_sort(edges.begin(), edges.end(),
                         [](const Edge& a, const Edge& b) { return a.from < b.from; });
        first.assign(size() + 1, 0);
        for (const Edge& e : edges) first[e.from + 1]++;
        for (int u = 0; u < size(); u++) first[u + 1] += first[u];
    }
};

inline Graph load_graph(const std::string& path) {
    std::ifstream in(path);
    Graph g;
    std::size_t n = 0, m = 0;
    if (!(in >> n >> m >> g.max_speed)) throw std::runtime_error("cannot read " + path);
    g.osm_id.resize(n);
    g.lat.resize(n);
    g.lon.resize(n);
    g.edges.resize(m);
    for (std::size_t i = 0; i < n; i++) in >> g.osm_id[i] >> g.lat[i] >> g.lon[i];
    for (Graph::Edge& e : g.edges) in >> e.from >> e.to >> e.length >> e.time;
    if (!in) throw std::runtime_error("truncated graph file " + path);
    g.build();
    return g;
}

// Great-circle distance in metres (same formula and radius as Exercise 1).
inline double distance_m(const Graph& g, int a, int b) {
    constexpr double RAD = 3.14159265358979323846 / 180;
    double la = g.lat[a] * RAD, lb = g.lat[b] * RAD;
    double s1 = std::sin((lb - la) / 2), s2 = std::sin((g.lon[b] - g.lon[a]) * RAD / 2);
    double x = s1 * s1 + std::cos(la) * std::cos(lb) * s2 * s2;
    return 6371009 * 2 * std::asin(std::sqrt(std::min(1.0, x)));
}

enum class HMode { Zero, Static, Uncertain, Dynamic };

struct Heuristic {
    const Graph& graph;
    int target;
    HMode mode = HMode::Static;
    int repeat = 1;          // evaluate the distance this many times: an artificially expensive h
    std::uint64_t seed = 1;  // for Uncertain

    // Static and Dynamic never overestimate. Uncertain can, by up to 20 %.
    bool admissible() const { return mode != HMode::Uncertain; }

    // Estimated remaining length. `epoch` is the time step, used by Dynamic only.
    Cost operator()(int node, unsigned epoch) const {
        if (mode == HMode::Zero) return 0;
        double d = metres(node);
        if (mode == HMode::Uncertain) d *= 0.8 + 0.4 * noise(node);
        if (mode == HMode::Dynamic) {
            // Speed profile of the reference notebook; 300 is its minimum, so the factor is <= 1.
            static constexpr double speeds[] = {350, 350, 500, 500, 600, 600, 550, 500, 400, 300,
                                                600, 550, 500, 400, 300, 600, 550, 500, 400, 300};
            d *= 300 / speeds[epoch % 20];
        }
        return round_down(d * 1000);
    }

    // Estimated remaining time (second component of the vector cost).
    Cost time(int node) const {
        if (mode == HMode::Zero) return 0;
        double d = metres(node);
        if (mode == HMode::Uncertain) d *= 0.8 + 0.4 * noise(node);
        return round_down(d / graph.max_speed * 1000);
    }

private:
    double metres(int node) const {
        if (repeat == 1) return distance_m(graph, node, target);
        // Reading the target through a volatile stops the compiler from computing the
        // distance once and reusing it.
        volatile int other = target;
        double d = 0;
        for (int i = 0; i < repeat; i++) d = distance_m(graph, node, other);
        return d;
    }

    // The 0.01 absorbs floating-point error in distance_m.
    static Cost round_down(double x) { return std::max<Cost>(0, static_cast<Cost>(std::floor(x - 0.01))); }

    // Pseudo-random number in [0,1) that depends only on (node, seed): reproducible and thread-safe.
    double noise(int node) const {
        std::uint64_t z = seed * 0x9E3779B97F4A7C15u + static_cast<std::uint64_t>(node) + 1;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9u;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBu;
        return static_cast<double>((z ^ (z >> 31)) >> 11) / 9007199254740992.0;
    }
};
