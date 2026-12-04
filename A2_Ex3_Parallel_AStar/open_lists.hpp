// OPEN lists: the sorted list of Exercise 2 turned into a priority queue.
//
// Differences from the Exercise 2 set:
//   - ordered by f, duplicates allowed (the set rejects equal keys);
//   - pop_min() finds and removes the minimum in one operation;
//   - no decrease-key: A* pushes a better entry and skips the old one when it is popped;
//   - popping "empty" is a normal answer. It does NOT mean that the search is over.
#pragma once

#include <atomic>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <string>
#include <vector>

#include "graph.hpp"
#include "locks.hpp"

struct Label;  // a path to a node, see astar.hpp

struct Entry {
    Cost f = 0;          // priority
    Cost tie = 0;        // breaks ties; integer keys make this a strict weak order
    Label* label = nullptr;
    unsigned epoch = 0;  // time step at which f was computed (dynamic h)
};

inline bool before(const Entry& a, const Entry& b) { return a.f != b.f ? a.f < b.f : a.tie < b.tie; }

class OpenList {
public:
    virtual ~OpenList() = default;
    virtual void push(const Entry& e, int tid) = 0;
    virtual bool pop_min(Entry& out, int tid) = 0;  // false: found nothing
};

// ---------------------------------------------------------------- sequential

class HeapOpen : public OpenList {
    struct After { bool operator()(const Entry& a, const Entry& b) const { return before(b, a); } };
    std::priority_queue<Entry, std::vector<Entry>, After> heap_;

public:
    void push(const Entry& e, int) override { heap_.push(e); }
    bool pop_min(Entry& out, int) override {
        if (heap_.empty()) return false;
        out = heap_.top();
        heap_.pop();
        return true;
    }
};

class SeqList : public OpenList {
    struct Node { Entry entry; Node* next = nullptr; };
    std::deque<Node> storage_;  // owns all nodes; addresses are stable
    Node* free_ = nullptr;      // popped nodes, ready for reuse
    Node* head_ = nullptr;

public:
    void push(const Entry& e, int = 0) override {
        Node* node = free_;
        if (node) free_ = node->next;
        else node = &storage_.emplace_back();
        node->entry = e;
        Node** link = &head_;
        while (*link && before((*link)->entry, e)) link = &(*link)->next;
        node->next = *link;
        *link = node;
    }
    bool pop_min(Entry& out, int = 0) override {
        Node* node = head_;
        if (!node) return false;
        head_ = node->next;
        out = node->entry;
        node->next = free_;
        free_ = node;
        return true;
    }
    Cost min_f() const { return head_ ? head_->entry.f : INF; }
};

// ------------------------------------------------- coarse: one lock per call

template <class Lock>
class CoarseList : public OpenList {
    Lock lock_;
    SeqList list_;

public:
    void push(const Entry& e, int) override {
        std::lock_guard<Lock> guard(lock_);
        list_.push(e);
    }
    bool pop_min(Entry& out, int) override {
        std::lock_guard<Lock> guard(lock_);
        return list_.pop_min(out);
    }
};

// Nodes of the two lists below are traversed without locks, so a popped node may
// still be read by another thread. They are only freed with the whole list, which
// lives as long as one query. This also rules out the ABA problem.
template <class Node>
class NodePools {
    struct alignas(64) Pool { std::deque<Node> nodes; };
    std::vector<Pool> pools_;

public:
    explicit NodePools(int threads) : pools_(threads) {}
    Node* make(const Entry& e, int tid) {
        Node& node = pools_[tid].nodes.emplace_back();
        node.entry = e;
        return &node;
    }
};

// -------------------- optimistic: traverse without locks, lock, then validate

class OptimisticList : public OpenList {
    struct Node {
        Entry entry;
        std::atomic<Node*> next{nullptr};
        BackoffLock lock;
    };
    NodePools<Node> pools_;
    Node head_, tail_;

    // pred must still be reachable and still point to curr: rescans from the head.
    bool validate(const Node* pred, const Node* curr) const {
        const Node* node = &head_;
        while (node && !before(pred->entry, node->entry)) {
            if (node == pred) return pred->next.load(std::memory_order_acquire) == curr;
            node = node->next.load(std::memory_order_acquire);
        }
        return false;
    }

public:
    explicit OptimisticList(int threads) : pools_(threads) {
        head_.entry.f = head_.entry.tie = std::numeric_limits<Cost>::min();
        tail_.entry.f = tail_.entry.tie = INF;
        head_.next = &tail_;
    }

    void push(const Entry& e, int tid) override {
        Node* node = pools_.make(e, tid);
        for (Backoff backoff;; backoff.pause()) {
            Node* pred = &head_;
            Node* curr = pred->next.load(std::memory_order_acquire);
            while (before(curr->entry, e)) {
                pred = curr;
                curr = curr->next.load(std::memory_order_acquire);
            }
            // Always left to right, so no deadlock.
            std::lock_guard<BackoffLock> a(pred->lock), b(curr->lock);
            if (!validate(pred, curr)) continue;
            node->next.store(curr, std::memory_order_relaxed);
            pred->next.store(node, std::memory_order_release);
            return;
        }
    }

    bool pop_min(Entry& out, int) override {
        for (Backoff backoff;; backoff.pause()) {
            Node* curr = head_.next.load(std::memory_order_acquire);
            if (curr == &tail_) return false;
            std::lock_guard<BackoffLock> a(head_.lock), b(curr->lock);
            if (!validate(&head_, curr)) continue;
            head_.next.store(curr->next.load(std::memory_order_relaxed), std::memory_order_release);
            out = curr->entry;
            return true;
        }
    }
};

// ------------------ lazy: remove a node logically first, unlink it later
//
// As in the lazy list of lecture 06, `removed` is set before the node is unlinked. Two
// differences: pop_min sets it with an atomic exchange instead of under the node's lock,
// so that two threads cannot both get the node; and push validates `unlinked` rather
// than `removed`, because a node that is removed but still linked is a valid place to insert.

class LazyList : public OpenList {
    struct Node {
        Entry entry;
        std::atomic<Node*> next{nullptr};
        std::atomic<bool> removed{false};  // logically removed by pop_min
        bool unlinked = false;             // physically removed; guarded by lock
        BackoffLock lock;
    };
    NodePools<Node> pools_;
    Node head_, tail_;

    // Unlinks the removed nodes at the front. If another thread is doing it, leave it to them.
    void clean_front() {
        if (!head_.lock.try_lock()) return;
        Node* node = head_.next.load(std::memory_order_relaxed);
        while (node->removed.load(std::memory_order_acquire)) {
            std::lock_guard<BackoffLock> guard(node->lock);  // waits for a push after this node
            node->unlinked = true;
            Node* next = node->next.load(std::memory_order_relaxed);
            head_.next.store(next, std::memory_order_release);
            node = next;
        }
        head_.lock.unlock();
    }

public:
    explicit LazyList(int threads) : pools_(threads) {
        head_.entry.f = head_.entry.tie = std::numeric_limits<Cost>::min();
        tail_.entry.f = tail_.entry.tie = INF;
        head_.next = &tail_;
    }

    void push(const Entry& e, int tid) override {
        Node* node = pools_.make(e, tid);
        for (Backoff backoff;; backoff.pause()) {
            Node* pred = &head_;
            Node* curr = pred->next.load(std::memory_order_acquire);
            while (before(curr->entry, e)) {
                pred = curr;
                curr = curr->next.load(std::memory_order_acquire);
            }
            // Unlinking curr needs the lock of the node before it, so locking pred alone is
            // enough. pred may be removed: until it is unlinked, inserting after it is valid.
            std::lock_guard<BackoffLock> guard(pred->lock);
            if (pred->unlinked || pred->next.load(std::memory_order_relaxed) != curr) continue;
            node->next.store(curr, std::memory_order_relaxed);
            pred->next.store(node, std::memory_order_release);
            return;
        }
    }

    // The exchange on `removed` decides which thread gets a node. An entry pushed behind
    // the scan is missed this time, so the result is only approximately the minimum:
    // this pop_min is not linearizable as a priority queue.
    bool pop_min(Entry& out, int) override {
        Node* node = head_.next.load(std::memory_order_acquire);
        for (; node != &tail_; node = node->next.load(std::memory_order_acquire)) {
            if (node->removed.load(std::memory_order_relaxed)) continue;
            if (node->removed.exchange(true, std::memory_order_acq_rel)) continue;
            out = node->entry;
            clean_front();
            return true;
        }
        return false;
    }
};

// ---- sharded: many short lists, each with its own lock (the MultiQueue idea)

class ShardedList : public OpenList {
    struct alignas(64) Shard {
        BackoffLock lock;
        SeqList list;
        std::atomic<Cost> min_f{INF};  // copy of the list's minimum, readable without the lock
    };
    struct alignas(64) Random { std::uint64_t state; };
    std::vector<Shard> shards_;
    std::vector<Random> random_;  // one generator per thread

    Shard& pick(int tid) {
        std::uint64_t& x = random_[tid].state;  // xorshift64
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        return shards_[(x >> 32) % shards_.size()];
    }

    static bool pop_locked(Shard& s, Entry& out) {
        bool found = s.list.pop_min(out);
        s.min_f.store(s.list.min_f(), std::memory_order_relaxed);
        s.lock.unlock();
        return found;
    }

public:
    explicit ShardedList(int threads) : shards_(4 * threads), random_(threads) {
        for (int i = 0; i < threads; i++) random_[i].state = 0x9E3779B97F4A7C15u * (i + 1);
    }

    void push(const Entry& e, int tid) override {
        Shard* s = &pick(tid);
        while (!s->lock.try_lock()) s = &pick(tid);
        s->list.push(e);
        s->min_f.store(s->list.min_f(), std::memory_order_relaxed);
        s->lock.unlock();
    }

    // Takes the better minimum of two random shards: not the global minimum, but close to it.
    bool pop_min(Entry& out, int tid) override {
        for (int attempt = 0; attempt < 8; attempt++) {
            Shard *a = &pick(tid), *b = &pick(tid);
            if (b->min_f.load(std::memory_order_relaxed) < a->min_f.load(std::memory_order_relaxed)) a = b;
            if (a->min_f.load(std::memory_order_relaxed) == INF) continue;
            if (a->lock.try_lock() && pop_locked(*a, out)) return true;
        }
        for (Shard& s : shards_) {  // nearly empty: look at every shard
            if (s.min_f.load(std::memory_order_relaxed) == INF) continue;
            s.lock.lock();
            if (pop_locked(s, out)) return true;
        }
        return false;
    }
};

// -----------------------------------------------------------------------------

inline std::unique_ptr<OpenList> make_open(const std::string& name, int threads) {
    if (name == "heap") return std::make_unique<HeapOpen>();
    if (name == "list") return std::make_unique<SeqList>();
    if (name == "coarse-mutex") return std::make_unique<CoarseList<std::mutex>>();
    if (name == "coarse-ttas") return std::make_unique<CoarseList<TtasLock>>();
    if (name == "coarse-backoff") return std::make_unique<CoarseList<BackoffLock>>();
    if (name == "optimistic") return std::make_unique<OptimisticList>(threads);
    if (name == "lazy") return std::make_unique<LazyList>(threads);
    if (name == "sharded") return std::make_unique<ShardedList>(threads);
    throw std::invalid_argument("unknown open list: " + name);
}

inline const std::vector<std::string> SEQUENTIAL_LISTS = {"heap", "list"};
inline const std::vector<std::string> CONCURRENT_LISTS = {"coarse-mutex", "coarse-ttas", "coarse-backoff",
                                                          "optimistic", "lazy", "sharded"};
