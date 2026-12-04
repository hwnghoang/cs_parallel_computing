// Benchmark. Prints CSV, one row per run.
// Usage: bench_astar <graph> <experiment> [pairs] [reps]
//   cheap     exact, static h                  (road network as it is)
//   costly    exact, static h computed 100x    (expansion dominates the OPEN list)
//   quality   exact and first-goal stop, with static, uncertain and dynamic h
//   pareto    vector cost
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <utility>

#include "pareto.hpp"

struct Config {
    const Graph& graph;
    std::string experiment;
    std::vector<std::pair<int, int>> pairs;
    int reps;
    std::vector<int> threads;
};

static const char* mode_name(HMode m) {
    switch (m) {
        case HMode::Zero: return "zero";
        case HMode::Static: return "static";
        case HMode::Uncertain: return "uncertain";
        case HMode::Dynamic: return "dynamic";
    }
    return "?";
}

// 1, 2, 4, ... and all hardware threads.
static std::vector<int> thread_counts() {
    int all = std::max(1u, std::thread::hardware_concurrency());
    std::vector<int> out;
    for (int n = 1; n < all; n *= 2) out.push_back(n);
    out.push_back(all);
    return out;
}

// Random pairs whose straight-line distance lies in [min_m, max_m].
static std::vector<std::pair<int, int>> pick_pairs(const Graph& g, int count, double min_m, double max_m) {
    std::mt19937 rng(20261201);
    std::uniform_int_distribution<int> node(0, g.size() - 1);
    std::vector<std::pair<int, int>> out;
    while (static_cast<int>(out.size()) < count) {
        int s = node(rng), t = node(rng);
        double d = distance_m(g, s, t);
        if (d >= min_m && d <= max_m) out.push_back({s, t});
    }
    return out;
}

static void row(const Config& c, const std::string& algo, const std::string& open, int threads, HMode mode, Stop stop,
                std::size_t pair, int rep, const Stats& stats, Cost cost, Cost optimal, std::size_t routes) {
    std::printf("%s,%s,%s,%d,%s,%s,%zu,%d,%.4f,%ld,%lld,%lld,%zu\n", c.experiment.c_str(), algo.c_str(), open.c_str(),
                threads, mode_name(mode), stop == Stop::Exact ? "exact" : "first", pair, rep, stats.seconds * 1000,
                stats.expanded, static_cast<long long>(cost), static_cast<long long>(optimal), routes);
    std::fflush(stdout);
}

static void scalar(const Config& c, HMode mode, Stop stop, int repeat) {
    for (std::size_t p = 0; p < c.pairs.size(); p++) {
        auto [s, t] = c.pairs[p];
        Cost optimal = seq_astar(c.graph, s, t, {c.graph, t}, *make_open("heap", 1)).route.length;
        Heuristic h{c.graph, t, mode, repeat};
        for (int rep = 0; rep < c.reps; rep++) {
            auto run = [&](const std::string& algo, const std::string& open, int n) {
                auto list = make_open(open, n);
                ScalarResult r = algo == "seq" ? seq_astar(c.graph, s, t, h, *list, stop)
                                               : par_astar(c.graph, s, t, h, *list, n, stop);
                if (stop == Stop::Exact && r.route.length != optimal) {
                    std::fprintf(stderr, "WRONG RESULT: %s, %d threads, pair %zu\n", open.c_str(), n, p);
                    std::exit(1);
                }
                row(c, algo, open, n, mode, stop, p, rep, r.stats, r.route.length, optimal, 1);
            };
            for (const std::string& open : SEQUENTIAL_LISTS) run("seq", open, 1);
            for (const std::string& open : CONCURRENT_LISTS)
                for (int n : c.threads) run("par", open, n);
        }
    }
}

static void pareto(const Config& c) {
    for (std::size_t p = 0; p < c.pairs.size(); p++) {
        auto [s, t] = c.pairs[p];
        Heuristic h{c.graph, t};
        std::vector<Route> expected = seq_pareto(c.graph, s, t, h, *make_open("heap", 1)).front;
        for (int rep = 0; rep < c.reps; rep++) {
            auto run = [&](const std::string& algo, const std::string& open, int n) {
                auto list = make_open(open, n);
                ParetoResult r = algo == "seq" ? seq_pareto(c.graph, s, t, h, *list)
                                               : par_pareto(c.graph, s, t, h, *list, n);
                bool same = r.front.size() == expected.size();
                for (std::size_t i = 0; same && i < expected.size(); i++)
                    same = r.front[i].length == expected[i].length && r.front[i].time == expected[i].time;
                if (!same) {
                    std::fprintf(stderr, "WRONG FRONT: %s, %d threads, pair %zu\n", open.c_str(), n, p);
                    std::exit(1);
                }
                row(c, algo, open, n, HMode::Static, Stop::Exact, p, rep, r.stats, r.front[0].length,
                    expected[0].length, r.front.size());
            };
            for (const std::string& open : SEQUENTIAL_LISTS) run("seq", open, 1);
            for (const std::string& open : CONCURRENT_LISTS)
                for (int n : c.threads) run("par", open, n);
        }
    }
}

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: %s <graph> <cheap|costly|quality|pareto> [pairs] [reps]\n", argv[0]);
        return 1;
    }
    Graph g = load_graph(argv[1]);
    std::string experiment = argv[2];
    int pairs = argc > 3 ? std::atoi(argv[3]) : 5, reps = argc > 4 ? std::atoi(argv[4]) : 3;

    std::printf("experiment,algo,open,threads,h,stop,pair,rep,ms,expanded,cost,optimal,routes\n");
    double min_m = experiment == "pareto" ? 3000 : 12000, max_m = experiment == "pareto" ? 5000 : 18000;
    Config c{g, experiment, pick_pairs(g, pairs, min_m, max_m), reps, thread_counts()};

    if (experiment == "cheap") scalar(c, HMode::Static, Stop::Exact, 1);
    else if (experiment == "costly") scalar(c, HMode::Static, Stop::Exact, 100);
    else if (experiment == "pareto") pareto(c);
    else if (experiment == "quality") {
        for (HMode mode : {HMode::Static, HMode::Uncertain, HMode::Dynamic})
            for (Stop stop : {Stop::Exact, Stop::FirstGoal}) scalar(c, mode, stop, 1);
    } else {
        std::fprintf(stderr, "unknown experiment %s\n", experiment.c_str());
        return 1;
    }
}
