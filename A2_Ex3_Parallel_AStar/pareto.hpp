// Sequential and parallel A* with a vector cost: the Pareto front of (length, time).
// A node keeps a set of nondominated labels instead of one best label.
#pragma once

#include "astar.hpp"

struct ParetoResult { std::vector<Route> front; Stats stats; };

inline bool dominates(const Label& a, Cost length, Cost time) { return a.length <= length && a.time <= time; }

struct LabelSet {
    std::vector<Label*> live;

    bool dominated(Cost length, Cost time) const {
        for (const Label* l : live)
            if (dominates(*l, length, time)) return true;
        return false;
    }
    // Requires !dominated(label). Removes the labels that the new one dominates.
    void insert(Label* label) {
        std::erase_if(live, [&](Label* l) {
            if (!dominates(*label, l->length, l->time)) return false;
            l->dominated.store(true, std::memory_order_release);
            return true;
        });
        live.push_back(label);
    }
};

// OPEN is ordered lexicographically: f = length part, tie = time part.
inline Entry vector_entry(Label* l, const Heuristic& h) {
    return {l->length + h(l->node, 0), l->time + h.time(l->node), l, 0};
}

// True if every way to continue to the target is dominated there.
// Uses g + h if h is a lower bound, otherwise g alone.
inline bool hopeless(const LabelSet& goal, const Entry& e, const Heuristic& h) {
    return h.admissible() ? goal.dominated(e.f, e.tie) : goal.dominated(e.label->length, e.label->time);
}

inline std::vector<Route> make_front(const LabelSet& set) {
    std::vector<Route> front;
    for (const Label* l : set.live) front.push_back(make_route(l));
    std::sort(front.begin(), front.end(), [](const Route& a, const Route& b) { return a.length < b.length; });
    return front;
}

inline ParetoResult seq_pareto(const Graph& graph, int source, int target, const Heuristic& h, OpenList& open) {
    auto t0 = std::chrono::steady_clock::now();
    ParetoResult result;
    std::deque<Label> labels;
    std::vector<LabelSet> sets(graph.size());

    Label* start = &labels.emplace_back();
    start->node = source;
    sets[source].insert(start);
    open.push(vector_entry(start, h), 0);

    Entry e;
    while (open.pop_min(e, 0)) {
        Label* u = e.label;
        if (u->node == target || u->dominated.load(std::memory_order_relaxed)) continue;
        if (hopeless(sets[target], e, h)) continue;
        result.stats.expanded++;
        for (int i = graph.first[u->node]; i < graph.first[u->node + 1]; i++) {
            const Graph::Edge& edge = graph.edges[i];
            if (sets[edge.to].dominated(u->length + edge.length, u->time + edge.time)) continue;
            Label* v = &labels.emplace_back();
            extend(v, u, i, edge);
            sets[edge.to].insert(v);
            open.push(vector_entry(v, h), 0);
        }
    }
    result.front = make_front(sets[target]);
    result.stats.seconds = seconds_since(t0);
    return result;
}

inline ParetoResult par_pareto(const Graph& graph, int source, int target, const Heuristic& h,
                               OpenList& open, int threads) {
    auto t0 = std::chrono::steady_clock::now();
    struct LockedSet { BackoffLock lock; LabelSet set; };
    std::vector<ThreadData> data(threads);
    std::vector<LockedSet> sets(graph.size());
    Pending pending;
    std::atomic<bool> stopped{false};  // never set: the whole front is needed

    Label* start = &data[0].labels.emplace_back();
    start->node = source;
    sets[source].set.insert(start);
    pending.add();
    open.push(vector_entry(start, h), 0);

    auto worker = [&](int tid) {
        ThreadData& mine = data[tid];

        auto process = [&](const Entry& e) {
            Label* u = e.label;
            if (u->node == target || u->dominated.load(std::memory_order_acquire)) return;
            {
                std::lock_guard<BackoffLock> guard(sets[target].lock);
                if (hopeless(sets[target].set, e, h)) return;
            }
            mine.expanded++;
            for (int i = graph.first[u->node]; i < graph.first[u->node + 1]; i++) {
                const Graph::Edge& edge = graph.edges[i];
                Label* v;
                {
                    // Checking for dominance and inserting must be one atomic step.
                    std::lock_guard<BackoffLock> guard(sets[edge.to].lock);
                    if (sets[edge.to].set.dominated(u->length + edge.length, u->time + edge.time)) continue;
                    v = &mine.labels.emplace_back();
                    extend(v, u, i, edge);
                    sets[edge.to].set.insert(v);
                }
                pending.add();
                open.push(vector_entry(v, h), tid);
            }
        };
        work_loop(open, pending, stopped, tid, process);
    };
    run_threads(threads, worker);

    ParetoResult result;
    result.front = make_front(sets[target].set);
    for (const ThreadData& d : data) result.stats.expanded += d.expanded;
    result.stats.seconds = seconds_since(t0);
    return result;
}
