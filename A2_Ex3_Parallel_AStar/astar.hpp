// Sequential and parallel A* with a scalar cost (length), plus what vector A* shares with it.
#pragma once

#include <atomic>
#include <chrono>
#include <deque>
#include <thread>
#include <vector>

#include "graph.hpp"
#include "open_lists.hpp"

// One path to `node`, stored as its last edge plus the path before it. Never changes once
// published, so (cost, parent) can never be read half-updated.
struct Label {
    int node = -1;
    int edge = -1;
    Cost length = 0, time = 0;
    Label* parent = nullptr;
    std::atomic<bool> dominated{false};  // vector A* only
};

struct Route {
    Cost length = INF, time = INF;
    std::vector<int> edges;
};

struct Stats {
    long expanded = 0;
    double seconds = 0;
};

struct ScalarResult { Route route; Stats stats; };

// Exact: stop only when nothing left can beat the best route found.
// FirstGoal: stop as soon as the target is popped, as in the textbook. In parallel, or when h
// overestimates, the route may not be optimal.
enum class Stop { Exact, FirstGoal };

constexpr long EXPANSIONS_PER_EPOCH = 1024;  // dynamic h: how often time advances

inline Route make_route(const Label* label) {
    if (!label) return {};
    Route r{label->length, label->time, {}};
    for (; label->parent; label = label->parent) r.edges.push_back(label->edge);
    std::reverse(r.edges.begin(), r.edges.end());
    return r;
}

inline double seconds_since(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

// Fills a new label for the path "u, then edge i".
inline void extend(Label* v, Label* u, int i, const Graph::Edge& edge) {
    v->node = edge.to;
    v->edge = i;
    v->length = u->length + edge.length;
    v->time = u->time + edge.time;
    v->parent = u;
}

// ---------------------------------------------------------------- sequential

inline ScalarResult seq_astar(const Graph& graph, int source, int target, const Heuristic& h,
                              OpenList& open, Stop stop = Stop::Exact) {
    auto t0 = std::chrono::steady_clock::now();
    ScalarResult result;
    std::deque<Label> labels;
    std::vector<Label*> best(graph.size(), nullptr);
    Cost bound = INF;  // cost of the best complete route

    Label* start = best[source] = &labels.emplace_back();
    start->node = source;
    if (source == target) bound = 0;
    Cost h0 = h(source, 0);
    open.push({h0, h0, start, 0}, 0);

    Entry e;
    while (open.pop_min(e, 0)) {
        Label* u = e.label;
        if (u != best[u->node]) continue;  // outdated: a better path was pushed later
        if (stop == Stop::Exact) {
            if (h.admissible() && e.f >= bound) break;  // entries come in order of f
            if (u->length >= bound) continue;
        }
        unsigned epoch = static_cast<unsigned>(result.stats.expanded / EXPANSIONS_PER_EPOCH);
        if (h.mode == HMode::Dynamic && e.epoch != epoch) {  // h has changed: refresh f
            Cost hu = h(u->node, epoch);
            if (u->length + hu > e.f) {
                open.push({u->length + hu, hu, u, epoch}, 0);
                continue;
            }
        }
        if (u->node == target) break;  // FirstGoal
        result.stats.expanded++;

        for (int i = graph.first[u->node]; i < graph.first[u->node + 1]; i++) {
            const Graph::Edge& edge = graph.edges[i];
            Cost length = u->length + edge.length;
            if (best[edge.to] && best[edge.to]->length <= length) continue;
            Cost hv = h(edge.to, epoch);
            if (stop == Stop::Exact && (h.admissible() ? length + hv : length) >= bound) continue;
            Label* v = best[edge.to] = &labels.emplace_back();
            extend(v, u, i, edge);
            if (edge.to == target) bound = length;
            open.push({length + hv, hv, v, epoch}, 0);
        }
    }
    result.route = make_route(best[target]);
    result.stats.seconds = seconds_since(t0);
    return result;
}

// ------------------------------------------------------------------ parallel

// Runs fn(0) .. fn(threads-1) in parallel; the caller is thread 0.
template <class Fn>
void run_threads(int threads, Fn fn) {
    std::vector<std::thread> pool;
    for (int tid = 1; tid < threads; tid++) pool.emplace_back(fn, tid);
    fn(0);
    for (std::thread& t : pool) t.join();
}

// Counts entries that were pushed but are not completely processed. A push is counted
// before it happens, and an entry is "done" only after its own children were counted. So
// the counter is 0 exactly when OPEN is empty AND no thread can still push.
// An empty OPEN alone proves nothing: another thread may be in the middle of an expansion.
class Pending {
    alignas(64) std::atomic<long> count_{0};

public:
    void add() { count_.fetch_add(1, std::memory_order_relaxed); }
    void done() { count_.fetch_sub(1, std::memory_order_acq_rel); }
    bool none() const { return count_.load(std::memory_order_acquire) == 0; }
};

struct alignas(64) ThreadData {
    std::deque<Label> labels;
    long expanded = 0;
};

// Atomic bound = min(bound, value).
inline void lower(std::atomic<Cost>& bound, Cost value) {
    Cost old = bound.load(std::memory_order_relaxed);
    while (value < old && !bound.compare_exchange_weak(old, value, std::memory_order_acq_rel)) {}
}

// Pops and processes entries until no work is left or `stopped` is set.
template <class Process>
void work_loop(OpenList& open, Pending& pending, const std::atomic<bool>& stopped, int tid, Process process) {
    Backoff idle;
    Entry e;
    while (!stopped.load(std::memory_order_acquire)) {
        if (open.pop_min(e, tid)) {
            idle.reset();
            process(e);
            pending.done();
        } else if (pending.none()) {
            return;
        } else {
            idle.pause();
        }
    }
}

inline ScalarResult par_astar(const Graph& graph, int source, int target, const Heuristic& h,
                              OpenList& open, int threads, Stop stop = Stop::Exact) {
    auto t0 = std::chrono::steady_clock::now();
    std::vector<ThreadData> data(threads);
    std::vector<std::atomic<Label*>> best(graph.size());
    Pending pending;
    alignas(64) std::atomic<Cost> bound{INF};
    alignas(64) std::atomic<unsigned> clock{0};
    alignas(64) std::atomic<bool> stopped{false};
    std::atomic<Label*> first_goal{nullptr};

    Label* start = &data[0].labels.emplace_back();
    start->node = source;
    best[source] = start;
    if (source == target) bound = 0;
    Cost h0 = h(source, 0);
    pending.add();
    open.push({h0, h0, start, 0}, 0);

    auto worker = [&](int tid) {
        ThreadData& mine = data[tid];

        auto process = [&](const Entry& e) {
            Label* u = e.label;
            if (u != best[u->node].load(std::memory_order_acquire)) return;  // outdated
            if (stop == Stop::Exact) {
                // Skip this entry, but do not stop: entries are popped only approximately in
                // order, and another thread may be about to push a better one.
                if ((h.admissible() ? e.f : u->length) >= bound.load(std::memory_order_acquire)) return;
            }
            unsigned epoch = clock.load(std::memory_order_relaxed);
            if (h.mode == HMode::Dynamic && e.epoch != epoch) {  // h has changed: refresh f
                Cost hu = h(u->node, epoch);
                if (u->length + hu > e.f) {
                    pending.add();
                    open.push({u->length + hu, hu, u, epoch}, tid);
                    return;
                }
            }
            if (u->node == target) {  // FirstGoal
                Label* none = nullptr;
                first_goal.compare_exchange_strong(none, u);
                stopped.store(true, std::memory_order_release);
                return;
            }
            if (++mine.expanded % EXPANSIONS_PER_EPOCH == 0) clock.fetch_add(1, std::memory_order_relaxed);

            for (int i = graph.first[u->node]; i < graph.first[u->node + 1]; i++) {
                const Graph::Edge& edge = graph.edges[i];
                Cost length = u->length + edge.length;
                Label* old = best[edge.to].load(std::memory_order_acquire);
                if (old && old->length <= length) continue;
                Cost hv = h(edge.to, epoch);
                if (stop == Stop::Exact &&
                    (h.admissible() ? length + hv : length) >= bound.load(std::memory_order_acquire)) continue;

                // Publish cost and parent with one CAS. If it fails, `old` becomes the label
                // that another thread published in the meantime: compare again.
                Label* v = &mine.labels.emplace_back();
                extend(v, u, i, edge);
                bool improved = true;
                while (improved && !best[edge.to].compare_exchange_weak(
                                       old, v, std::memory_order_acq_rel, std::memory_order_acquire))
                    improved = !old || length < old->length;
                if (!improved) continue;

                if (edge.to == target) lower(bound, length);
                pending.add();
                open.push({length + hv, hv, v, epoch}, tid);
            }
        };
        work_loop(open, pending, stopped, tid, process);
    };
    run_threads(threads, worker);

    ScalarResult result;
    result.route = make_route(stop == Stop::FirstGoal ? first_goal.load() : best[target].load());
    for (const ThreadData& d : data) result.stats.expanded += d.expanded;
    result.stats.seconds = seconds_since(t0);
    return result;
}
