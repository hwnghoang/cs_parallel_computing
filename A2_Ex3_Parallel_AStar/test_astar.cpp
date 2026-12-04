// Correctness tests. Usage: test_astar [graph files...]
// The oracles share no code with A*: Bellman-Ford, and enumeration of all simple paths.
#include <cstdio>
#include <cstdlib>
#include <random>
#include <set>
#include <utility>

#include "pareto.hpp"

static long checks = 0;

#define CHECK(cond, ...)                                                   \
    do {                                                                   \
        checks++;                                                          \
        if (!(cond)) {                                                     \
            std::printf("FAIL %s:%d: %s: ", __FILE__, __LINE__, #cond);    \
            std::printf(__VA_ARGS__);                                      \
            std::printf("\n");                                             \
            std::exit(1);                                                  \
        }                                                                  \
    } while (0)

using Rng = std::mt19937;

static int randint(Rng& rng, int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); }

// ------------------------------------------------------------------- oracles

static std::vector<Cost> bellman_ford(const Graph& g, int source) {
    std::vector<Cost> dist(g.size(), INF);
    dist[source] = 0;
    for (bool changed = true; changed;) {
        changed = false;
        for (const Graph::Edge& e : g.edges)
            if (dist[e.from] != INF && dist[e.from] + e.length < dist[e.to]) {
                dist[e.to] = dist[e.from] + e.length;
                changed = true;
            }
    }
    return dist;
}

using Point = std::pair<Cost, Cost>;

static void all_paths(const Graph& g, int u, int target, Point cost, std::vector<char>& used, std::set<Point>& out) {
    if (u == target) {
        out.insert(cost);
        return;
    }
    used[u] = 1;
    for (int i = g.first[u]; i < g.first[u + 1]; i++) {
        const Graph::Edge& e = g.edges[i];
        if (!used[e.to]) all_paths(g, e.to, target, {cost.first + e.length, cost.second + e.time}, used, out);
    }
    used[u] = 0;
}

static std::set<Point> brute_front(const Graph& g, int source, int target) {
    std::vector<char> used(g.size(), 0);
    std::set<Point> all, front;
    all_paths(g, source, target, {0, 0}, used, all);
    for (Point p : all) {
        bool dominated = false;
        for (Point q : all) dominated |= q != p && q.first <= p.first && q.second <= p.second;
        if (!dominated) front.insert(p);
    }
    return front;
}

// --------------------------------------------------------------- test inputs

// Random coordinates; an edge is 1 to 2 times as long as the straight line, so h is admissible.
static Graph random_graph(Rng& rng, int n, int m) {
    Graph g;
    std::uniform_real_distribution<double> offset(0, 0.02), stretch(1, 2);
    for (int i = 0; i < n; i++) {
        g.lat.push_back(10.76 + offset(rng));
        g.lon.push_back(106.69 + offset(rng));
    }
    g.max_speed = 20;
    for (int i = 0; i < m; i++) {
        int u = randint(rng, 0, n - 1), v = randint(rng, 0, n - 1);
        Cost length = static_cast<Cost>(std::ceil(distance_m(g, u, v) * 1000 * stretch(rng)));
        g.edges.push_back({u, v, length, length / randint(rng, 1, 20) + 1});
    }
    g.build();
    return g;
}

// ---------------------------------------------------------------- open lists

static void test_open_order() {
    Rng rng(1);
    std::vector<std::string> names = SEQUENTIAL_LISTS;
    names.insert(names.end(), CONCURRENT_LISTS.begin(), CONCURRENT_LISTS.end());
    for (const std::string& name : names) {
        auto open = make_open(name, 1);
        Entry e;
        CHECK(!open->pop_min(e, 0), "%s: pop on empty", name.c_str());
        std::multiset<Point> expected;
        for (int i = 0; i < 500; i++) {
            Entry x{randint(rng, 0, 50), randint(rng, 0, 5)};  // many duplicates
            open->push(x, 0);
            expected.insert({x.f, x.tie});
        }
        Point last{-1, -1};
        for (int i = 0; i < 500; i++) {
            CHECK(open->pop_min(e, 0), "%s: lost an entry", name.c_str());
            Point p{e.f, e.tie};
            if (name != "sharded") CHECK(last <= p, "%s: wrong order", name.c_str());
            last = p;
            auto it = expected.find(p);
            CHECK(it != expected.end(), "%s: invented an entry", name.c_str());
            expected.erase(it);
        }
        CHECK(!open->pop_min(e, 0), "%s: not empty at the end", name.c_str());
    }
}

// Every pushed entry must be popped exactly once, by exactly one thread.
static void test_open_stress(const std::string& name, int threads, int per_thread, int key_range) {
    auto open = make_open(name, threads);
    std::vector<std::atomic<int>> popped(threads * per_thread);
    run_threads(threads, [&](int tid) {
        Rng rng(100 + tid);
        Entry e;
        for (int i = 0; i < per_thread; i++) {
            open->push({randint(rng, 0, key_range), 0, nullptr, static_cast<unsigned>(tid * per_thread + i)}, tid);
            if (randint(rng, 0, 9) < 8 && open->pop_min(e, tid)) popped[e.epoch]++;
        }
    });
    Entry e;
    Cost last = -1;
    while (open->pop_min(e, 0)) {  // all threads are done: the rest must come out in order
        popped[e.epoch]++;
        if (name != "sharded") CHECK(last <= e.f, "%s: list not sorted", name.c_str());
        last = e.f;
    }
    for (const auto& count : popped) CHECK(count == 1, "%s: an entry was popped %d times", name.c_str(), count.load());
}

// ------------------------------------------------------------------------ A*

// The route must be a connected chain of real edges whose weights sum to its cost.
static void check_route(const Graph& g, int s, int t, const Route& r, const char* what) {
    Cost length = 0, time = 0;
    int node = s;
    for (int i : r.edges) {
        CHECK(g.edges[i].from == node, "%s: broken path", what);
        node = g.edges[i].to;
        length += g.edges[i].length;
        time += g.edges[i].time;
    }
    CHECK(node == t, "%s: path does not end at the target", what);
    CHECK(length == r.length && time == r.time, "%s: cost does not match the path", what);
}

static void check_scalar(const Graph& g, int s, int t, Cost expected, HMode mode, const std::vector<int>& threads) {
    Heuristic h{g, t, mode};
    auto check = [&](const ScalarResult& r, const std::string& name, int n) {
        CHECK(r.route.length == expected, "%s, %d threads, h mode %d: cost %lld, expected %lld", name.c_str(), n,
              static_cast<int>(mode), static_cast<long long>(r.route.length), static_cast<long long>(expected));
        if (expected != INF) check_route(g, s, t, r.route, name.c_str());
    };
    for (const std::string& name : SEQUENTIAL_LISTS) check(seq_astar(g, s, t, h, *make_open(name, 1)), name, 1);
    for (const std::string& name : CONCURRENT_LISTS)
        for (int n : threads) check(par_astar(g, s, t, h, *make_open(name, n), n), name, n);
}

static const HMode ALL_MODES[] = {HMode::Zero, HMode::Static, HMode::Uncertain, HMode::Dynamic};

static void test_scalar_random(int graphs, const std::vector<int>& threads) {
    Rng rng(20261201);
    for (int i = 0; i < graphs; i++) {
        int n = randint(rng, 2, 60);
        Graph g = random_graph(rng, n, n * randint(rng, 1, 5));  // sparse ones have unreachable targets
        int s = randint(rng, 0, n - 1), t = i % 10 == 0 ? s : randint(rng, 0, n - 1);
        for (HMode mode : ALL_MODES) check_scalar(g, s, t, bellman_ford(g, s)[t], mode, threads);
    }
}

static void test_road(const Graph& g, int pairs, const std::vector<int>& threads) {
    Rng rng(7);
    for (int i = 0; i < pairs; i++) {
        int s = randint(rng, 0, g.size() - 1), t = randint(rng, 0, g.size() - 1);
        Cost expected = bellman_ford(g, s)[t];
        for (HMode mode : ALL_MODES) check_scalar(g, s, t, expected, mode, threads);
    }
}

// FirstGoal must return a valid path, but may return a longer one. Prints how often it does.
static void test_first_goal(int graphs) {
    Rng rng(99);
    int worse = 0, total = 0;
    for (int i = 0; i < graphs; i++) {
        Graph g = random_graph(rng, 60, 240);
        int s = randint(rng, 0, 59), t = randint(rng, 0, 59);
        Cost best = bellman_ford(g, s)[t];
        Heuristic h{g, t, HMode::Uncertain};
        for (const std::string& name : CONCURRENT_LISTS) {
            ScalarResult r = par_astar(g, s, t, h, *make_open(name, 4), 4, Stop::FirstGoal);
            CHECK((r.route.length == INF) == (best == INF), "%s: reachability", name.c_str());
            if (best == INF) continue;
            check_route(g, s, t, r.route, name.c_str());
            CHECK(r.route.length >= best, "%s: better than optimal", name.c_str());
            total++;
            worse += r.route.length > best;
        }
    }
    std::printf("     first-goal stop with uncertain h: %d of %d routes not optimal (expected, not a failure)\n",
                worse, total);
}

static void check_pareto(const Graph& g, int s, int t, const std::set<Point>& expected, HMode mode,
                         const std::vector<int>& threads) {
    Heuristic h{g, t, mode};
    auto check = [&](const ParetoResult& r, const std::string& name) {
        std::set<Point> front;
        for (const Route& route : r.front) {
            check_route(g, s, t, route, name.c_str());
            front.insert({route.length, route.time});
        }
        CHECK(front == expected && front.size() == r.front.size(), "%s: wrong front, %zu routes instead of %zu",
              name.c_str(), r.front.size(), expected.size());
    };
    for (const std::string& name : SEQUENTIAL_LISTS) check(seq_pareto(g, s, t, h, *make_open(name, 1)), name);
    for (const std::string& name : CONCURRENT_LISTS)
        for (int n : threads) check(par_pareto(g, s, t, h, *make_open(name, n), n), name);
}

static void test_pareto(int graphs, const std::vector<int>& threads) {
    Rng rng(5);
    for (int i = 0; i < graphs; i++) {
        Graph g = random_graph(rng, 8, 24);
        int s = randint(rng, 0, 7), t = randint(rng, 0, 7);
        for (HMode mode : {HMode::Zero, HMode::Static, HMode::Uncertain})
            check_pareto(g, s, t, brute_front(g, s, t), mode, threads);
    }
    // Larger graphs (too large to enumerate): against the sequential result with h = 0.
    for (int i = 0; i < graphs / 5; i++) {
        Graph g = random_graph(rng, 60, 200);
        int s = randint(rng, 0, 59), t = randint(rng, 0, 59);
        std::set<Point> expected;
        for (const Route& r : seq_pareto(g, s, t, {g, t, HMode::Zero}, *make_open("heap", 1)).front)
            expected.insert({r.length, r.time});
        for (HMode mode : {HMode::Static, HMode::Uncertain}) check_pareto(g, s, t, expected, mode, threads);
    }
}

int main(int argc, char** argv) {
    const std::vector<int> threads = {1, 2, 4, 8, 16};
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    test_open_order();
    std::printf("PASS open lists: order\n");
    for (const std::string& name : CONCURRENT_LISTS)
        for (int n : threads)
            for (int range : {0, 10, 1000}) test_open_stress(name, n, 5000, range);
    std::printf("PASS open lists: every entry popped exactly once\n");
    test_scalar_random(100, threads);
    std::printf("PASS scalar A*: random graphs against Bellman-Ford\n");
    test_first_goal(100);
    std::printf("PASS scalar A*: first-goal stop returns valid paths\n");
    test_pareto(50, threads);
    std::printf("PASS vector A*: random graphs against brute force\n");
    for (int i = 1; i < argc; i++) {
        Graph g = load_graph(argv[i]);
        test_road(g, g.size() < 10000 ? 20 : 2, g.size() < 10000 ? threads : std::vector<int>{8});
        std::printf("PASS scalar A*: %s (%d nodes) against Bellman-Ford\n", argv[i], g.size());
    }
    std::printf("ALL PASS, %ld checks\n", checks);
}
