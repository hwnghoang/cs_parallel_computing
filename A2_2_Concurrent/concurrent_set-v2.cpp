#include "concurrent_set.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <iostream>
#include <limits>
#include <memory>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

// ============================================================================
// Variant 1: Coarse-Grained Locking Implementation
// ============================================================================

CoarseGrainedList::CoarseGrainedList() {
    tail_ = new Node(INT_MAX, nullptr);
    head_ = new Node(INT_MIN, tail_);
}

CoarseGrainedList::~CoarseGrainedList() {
    Node* curr = head_;
    while (curr != nullptr) {
        Node* next = curr->next;
        delete curr;
        curr = next;
    }
}

bool CoarseGrainedList::add(int key) {
    if (key == INT_MIN || key == INT_MAX) return false;

    std::lock_guard<std::mutex> lock(mtx_);
    Node* pred = head_;
    Node* curr = pred->next;

    while (curr->key < key) {
        pred = curr;
        curr = curr->next;
    }

    if (curr->key == key) {
        return false; // Key already exists
    }

    Node* new_node = new Node(key, curr);
    pred->next = new_node;
    return true;
}

bool CoarseGrainedList::remove(int key) {
    if (key == INT_MIN || key == INT_MAX) return false;

    std::lock_guard<std::mutex> lock(mtx_);
    Node* pred = head_;
    Node* curr = pred->next;

    while (curr->key < key) {
        pred = curr;
        curr = curr->next;
    }

    if (curr->key == key) {
        pred->next = curr->next;
        delete curr; // Safe to delete immediately under coarse lock
        return true;
    }

    return false;
}

bool CoarseGrainedList::contains(int key) {
    if (key == INT_MIN || key == INT_MAX) return false;

    std::lock_guard<std::mutex> lock(mtx_);
    Node* curr = head_->next;

    while (curr->key < key) {
        curr = curr->next;
    }

    return curr->key == key;
}

std::vector<int> CoarseGrainedList::to_vector() const {
    std::lock_guard<std::mutex> lock(mtx_);
    std::vector<int> result;
    Node* curr = head_->next;
    while (curr != tail_) {
        result.push_back(curr->key);
        curr = curr->next;
    }
    return result;
}

size_t CoarseGrainedList::size() const {
    return to_vector().size();
}

// ============================================================================
// Variant 2: Optimistic Synchronization Implementation
// ============================================================================

OptimisticList::OptimisticList() {
    tail_ = new Node(INT_MAX, nullptr);
    head_ = new Node(INT_MIN, tail_);
}

OptimisticList::~OptimisticList() {
    // Free active nodes
    Node* curr = head_;
    while (curr != nullptr) {
        Node* next = curr->next.load(std::memory_order_relaxed);
        delete curr;
        curr = next;
    }
    // Free retired (unlinked) nodes
    for (Node* node : retired_nodes_) {
        delete node;
    }
}

bool OptimisticList::validate(Node* pred, Node* curr) const {
    Node* node = head_;
    while (node != nullptr && node->key <= pred->key) {
        if (node == pred) {
            return pred->next.load(std::memory_order_acquire) == curr;
        }
        node = node->next.load(std::memory_order_acquire);
    }
    return false;
}

void OptimisticList::retire_node(Node* node) {
    std::lock_guard<std::mutex> lock(retired_mtx_);
    retired_nodes_.push_back(node);
}

void OptimisticList::exponential_backoff(int attempt) {
    constexpr int MAX_BACKOFF_US = 64;
    int limit = 1 << std::min(attempt, 6); // 1, 2, 4, 8, 16, 32, 64
    thread_local std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> dist(0, std::min(limit, MAX_BACKOFF_US));
    int delay = dist(rng);
    if (delay == 0) {
        std::this_thread::yield();
    } else {
        std::this_thread::sleep_for(std::chrono::microseconds(delay));
    }
}

bool OptimisticList::add(int key) {
    if (key == INT_MIN || key == INT_MAX) return false;

    int attempt = 0;
    while (true) {
        Node* pred = head_;
        Node* curr = pred->next.load(std::memory_order_acquire);

        while (curr->key < key) {
            pred = curr;
            curr = curr->next.load(std::memory_order_acquire);
        }

        // Always acquire locks in left-to-right order (pred then curr) to avoid deadlock
        std::unique_lock<std::mutex> lock_pred(pred->mtx);
        std::unique_lock<std::mutex> lock_curr(curr->mtx);

        if (validate(pred, curr)) {
            if (curr->key == key) {
                return false;
            }
            Node* new_node = new Node(key, curr);
            pred->next.store(new_node, std::memory_order_release);
            return true;
        }

        lock_curr.unlock();
        lock_pred.unlock();
        exponential_backoff(attempt++);
    }
}

bool OptimisticList::remove(int key) {
    if (key == INT_MIN || key == INT_MAX) return false;

    int attempt = 0;
    while (true) {
        Node* pred = head_;
        Node* curr = pred->next.load(std::memory_order_acquire);

        while (curr->key < key) {
            pred = curr;
            curr = curr->next.load(std::memory_order_acquire);
        }

        std::unique_lock<std::mutex> lock_pred(pred->mtx);
        std::unique_lock<std::mutex> lock_curr(curr->mtx);

        if (validate(pred, curr)) {
            if (curr->key == key) {
                Node* next_node = curr->next.load(std::memory_order_acquire);
                pred->next.store(next_node, std::memory_order_release);
                retire_node(curr);
                return true;
            }
            return false;
        }

        lock_curr.unlock();
        lock_pred.unlock();
        exponential_backoff(attempt++);
    }
}

bool OptimisticList::contains(int key) {
    if (key == INT_MIN || key == INT_MAX) return false;

    int attempt = 0;
    while (true) {
        Node* pred = head_;
        Node* curr = pred->next.load(std::memory_order_acquire);

        while (curr->key < key) {
            pred = curr;
            curr = curr->next.load(std::memory_order_acquire);
        }

        std::unique_lock<std::mutex> lock_pred(pred->mtx);
        std::unique_lock<std::mutex> lock_curr(curr->mtx);

        if (validate(pred, curr)) {
            return curr->key == key;
        }

        lock_curr.unlock();
        lock_pred.unlock();
        exponential_backoff(attempt++);
    }
}

std::vector<int> OptimisticList::to_vector() const {
    std::vector<int> result;
    Node* curr = head_->next.load(std::memory_order_acquire);
    while (curr != tail_) {
        result.push_back(curr->key);
        curr = curr->next.load(std::memory_order_acquire);
    }
    return result;
}

size_t OptimisticList::size() const {
    return to_vector().size();
}

// ============================================================================
// Priority Open-List API Adapted from the Câu 2 Sorted-List Implementations
// ============================================================================

namespace {
constexpr double PRIORITY_EPSILON = 1e-9;

void priority_backoff(int attempt) {
    constexpr int MAX_BACKOFF_US = 64;
    int limit = 1 << std::min(attempt, 6);
    thread_local std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> dist(0, std::min(limit, MAX_BACKOFF_US));
    int delay = dist(rng);
    if (delay == 0) {
        std::this_thread::yield();
    } else {
        std::this_thread::sleep_for(std::chrono::microseconds(delay));
    }
}

bool priority_before(const PriorityEntry& a, const PriorityEntry& b) {
    if (std::fabs(a.f - b.f) > PRIORITY_EPSILON) return a.f < b.f;
    if (std::fabs(a.h - b.h) > PRIORITY_EPSILON) return a.h < b.h;
    if (std::fabs(a.g - b.g) > PRIORITY_EPSILON) return a.g > b.g;
    return a.node_id < b.node_id;
}
}

CoarsePriorityOpenList::CoarsePriorityOpenList() {
    tail_ = new Node({INT_MAX, 0.0, 0.0,
                      std::numeric_limits<double>::infinity(), 0}, nullptr);
    head_ = new Node({INT_MIN, 0.0, 0.0,
                      -std::numeric_limits<double>::infinity(), 0}, tail_);
}

CoarsePriorityOpenList::~CoarsePriorityOpenList() {
    std::lock_guard<std::mutex> lock(mtx_);
    Node* curr = head_;
    while (curr != nullptr) {
        Node* next = curr->next;
        delete curr;
        curr = next;
    }
}

bool CoarsePriorityOpenList::before(const PriorityEntry& a, const PriorityEntry& b) {
    return priority_before(a, b);
}

void CoarsePriorityOpenList::push(const PriorityEntry& entry) {
    std::lock_guard<std::mutex> lock(mtx_);
    Node* pred = head_;
    Node* curr = pred->next;
    while (before(curr->entry, entry)) {
        pred = curr;
        curr = curr->next;
    }
    pred->next = new Node(entry, curr);
}

bool CoarsePriorityOpenList::pop_min(PriorityEntry& entry) {
    std::lock_guard<std::mutex> lock(mtx_);
    Node* curr = head_->next;
    if (curr == tail_) return false;
    head_->next = curr->next;
    entry = curr->entry;
    delete curr;
    return true;
}

OptimisticPriorityOpenList::OptimisticPriorityOpenList() {
    tail_ = new Node({INT_MAX, 0.0, 0.0,
                      std::numeric_limits<double>::infinity(), 0}, nullptr);
    head_ = new Node({INT_MIN, 0.0, 0.0,
                      -std::numeric_limits<double>::infinity(), 0}, tail_);
}

OptimisticPriorityOpenList::~OptimisticPriorityOpenList() {
    Node* curr = head_;
    while (curr != nullptr) {
        Node* next = curr->next.load(std::memory_order_relaxed);
        delete curr;
        curr = next;
    }
    for (Node* node : retired_nodes_) {
        delete node;
    }
}

bool OptimisticPriorityOpenList::before(const PriorityEntry& a, const PriorityEntry& b) {
    return priority_before(a, b);
}

bool OptimisticPriorityOpenList::validate(Node* pred, Node* curr) const {
    Node* node = head_;
    while (node != nullptr) {
        if (node == pred) {
            return pred->next.load(std::memory_order_acquire) == curr;
        }
        node = node->next.load(std::memory_order_acquire);
    }
    return false;
}

void OptimisticPriorityOpenList::retire_node(Node* node) {
    std::lock_guard<std::mutex> lock(retired_mtx_);
    retired_nodes_.push_back(node);
}

void OptimisticPriorityOpenList::push(const PriorityEntry& entry) {
    int attempt = 0;
    while (true) {
        Node* pred = head_;
        Node* curr = pred->next.load(std::memory_order_acquire);
        while (before(curr->entry, entry)) {
            pred = curr;
            curr = curr->next.load(std::memory_order_acquire);
        }

        std::unique_lock<std::mutex> lock_pred(pred->mtx);
        std::unique_lock<std::mutex> lock_curr(curr->mtx);
        if (validate(pred, curr)) {
            pred->next.store(new Node(entry, curr), std::memory_order_release);
            return;
        }
        lock_curr.unlock();
        lock_pred.unlock();
        priority_backoff(attempt++);
    }
}

bool OptimisticPriorityOpenList::pop_min(PriorityEntry& entry) {
    int attempt = 0;
    while (true) {
        Node* pred = head_;
        Node* curr = pred->next.load(std::memory_order_acquire);
        if (curr == tail_) return false;

        std::unique_lock<std::mutex> lock_pred(pred->mtx);
        std::unique_lock<std::mutex> lock_curr(curr->mtx);
        if (validate(pred, curr)) {
            Node* next_node = curr->next.load(std::memory_order_acquire);
            pred->next.store(next_node, std::memory_order_release);
            entry = curr->entry;
            retire_node(curr);
            return true;
        }
        lock_curr.unlock();
        lock_pred.unlock();
        priority_backoff(attempt++);
    }
}

// ============================================================================
// CLI Harness: Correctness Tests + Performance Benchmark
// Usage:
//   ./concurrent_set_test <coarse|optimistic> unit
//   ./concurrent_set_test <coarse|optimistic> priority
//   ./concurrent_set_test <coarse|optimistic> disjoint <threads> <ops_per_thread> <keys_per_thread>
//   ./concurrent_set_test <coarse|optimistic> stress   <threads> <ops_per_thread> <key_range>
//   ./concurrent_set_test <coarse|optimistic> bench    <threads> <duration_ms>    <key_range> <read_pct>
// ============================================================================

static std::unique_ptr<ConcurrentSet> create_set(const std::string& variant) {
    if (variant == "coarse") return std::make_unique<CoarseGrainedList>();
    if (variant == "optimistic") return std::make_unique<OptimisticList>();
    throw std::invalid_argument("Unknown variant: " + variant);
}

static bool check_strictly_sorted(const std::vector<int>& vec) {
    for (size_t i = 1; i < vec.size(); ++i) {
        if (vec[i - 1] >= vec[i]) return false;
    }
    return true;
}

static void run_priority_test(const std::string& variant) {
    std::unique_ptr<PriorityOpenList> open;
    if (variant == "coarse") {
        open = std::make_unique<CoarsePriorityOpenList>();
    } else if (variant == "optimistic") {
        open = std::make_unique<OptimisticPriorityOpenList>();
    } else {
        throw std::invalid_argument("PriorityOpenList requires coarse or optimistic");
    }

    open->push({30, 12.0, 8.0, 20.0, 1});
    open->push({10, 3.0, 4.0, 7.0, 1});
    open->push({20, 8.0, 3.0, 11.0, 1});
    open->push({10, 2.0, 4.0, 6.0, 2}); // decrease-key update

    std::vector<int> popped;
    PriorityEntry entry{};
    while (open->pop_min(entry)) popped.push_back(entry.node_id);

    bool ok = (popped == std::vector<int>{10, 10, 20, 30});
    std::cout << "{\"priority_passed\": " << (ok ? "true" : "false")
              << ", \"generation_stale_entries_kept\": true"
              << ", \"pop_order\": [";
    for (size_t i = 0; i < popped.size(); ++i) {
        if (i != 0) std::cout << ", ";
        std::cout << popped[i];
    }
    std::cout << "]}\n";
}

// Test 1: Sequential Functional Unit Test
static void run_unit_test(const std::string& variant) {
    auto s = create_set(variant);
    bool ok = true;

    ok &= (s->add(10) == true);
    ok &= (s->add(5) == true);
    ok &= (s->add(20) == true);
    ok &= (s->add(10) == false);
    ok &= (s->add(15) == true);

    ok &= (s->contains(5) == true);
    ok &= (s->contains(10) == true);
    ok &= (s->contains(15) == true);
    ok &= (s->contains(20) == true);
    ok &= (s->contains(99) == false);

    std::vector<int> expected1 = {5, 10, 15, 20};
    ok &= (s->to_vector() == expected1);

    ok &= (s->remove(10) == true);
    ok &= (s->remove(10) == false);
    ok &= (s->remove(5) == true);
    ok &= (s->remove(20) == true);
    ok &= (s->remove(100) == false);
    ok &= (s->contains(10) == false);
    ok &= (s->contains(15) == true);

    std::vector<int> expected2 = {15};
    ok &= (s->to_vector() == expected2);

    ok &= (s->remove(15) == true);
    ok &= (s->size() == 0);

    ok &= (s->add(42) == true);
    ok &= (s->contains(42) == true);

    std::cout << "{\"passed\": " << (ok ? "true" : "false")
              << ", \"sorted\": " << (check_strictly_sorted(s->to_vector()) ? "true" : "false")
              << ", \"final_size\": " << s->size() << "}\n";
}

// Test 2: Disjoint Key-Space Multi-threaded Exact Match Test
static void run_disjoint_test(const std::string& variant, int num_threads, int ops_per_thread, int keys_per_thread) {
    auto s = create_set(variant);
    std::vector<std::set<int>> expected_sets(num_threads);
    std::vector<bool> thread_ok(num_threads, true);
    std::vector<std::thread> threads;

    auto start = std::chrono::high_resolution_clock::now();

    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&, t]() {
            std::mt19937 rng(12345 + t * 997);
            std::uniform_int_distribution<int> key_dist(0, keys_per_thread - 1);
            std::uniform_int_distribution<int> op_dist(0, 2);

            for (int i = 0; i < ops_per_thread; ++i) {
                int key = key_dist(rng) * num_threads + t;
                int op = op_dist(rng);

                if (op == 0) {
                    bool res = s->add(key);
                    bool exp = expected_sets[t].insert(key).second;
                    if (res != exp) thread_ok[t] = false;
                } else if (op == 1) {
                    bool res = s->remove(key);
                    bool exp = (expected_sets[t].erase(key) > 0);
                    if (res != exp) thread_ok[t] = false;
                } else {
                    bool res = s->contains(key);
                    bool exp = (expected_sets[t].count(key) > 0);
                    if (res != exp) thread_ok[t] = false;
                }
            }
        });
    }

    for (auto& th : threads) th.join();
    auto end = std::chrono::high_resolution_clock::now();
    double elapsed_ms = std::chrono::duration<double, std::milli>(end - start).count();

    std::vector<int> expected_merged;
    for (const auto& es : expected_sets) {
        expected_merged.insert(expected_merged.end(), es.begin(), es.end());
    }
    std::sort(expected_merged.begin(), expected_merged.end());

    std::vector<int> actual = s->to_vector();
    bool all_return_values_match = std::all_of(thread_ok.begin(), thread_ok.end(), [](bool v) { return v; });
    bool exact_state_match = (actual == expected_merged);
    bool strictly_sorted = check_strictly_sorted(actual);

    std::cout << "{\"return_values_match\": " << (all_return_values_match ? "true" : "false")
              << ", \"exact_state_match\": " << (exact_state_match ? "true" : "false")
              << ", \"strictly_sorted\": " << (strictly_sorted ? "true" : "false")
              << ", \"expected_size\": " << expected_merged.size()
              << ", \"actual_size\": " << actual.size()
              << ", \"elapsed_ms\": " << elapsed_ms << "}\n";
}

// Test 3: High-Contention Stress Test (Shared Key-Space, Count Conservation & Invariants)
static void run_stress_test(const std::string& variant, int num_threads, int ops_per_thread, int key_range) {
    auto s = create_set(variant);

    int initial_size = 0;
    for (int k = 0; k < key_range; k += 2) {
        if (s->add(k)) initial_size++;
    }

    std::atomic<long long> successful_adds{0};
    std::atomic<long long> successful_removes{0};
    std::vector<std::thread> threads;

    auto start = std::chrono::high_resolution_clock::now();

    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&, t]() {
            std::mt19937 rng(54321 + t * 313);
            std::uniform_int_distribution<int> key_dist(0, key_range - 1);
            std::uniform_int_distribution<int> op_dist(0, 99);

            long long local_adds = 0;
            long long local_removes = 0;

            for (int i = 0; i < ops_per_thread; ++i) {
                int key = key_dist(rng);
                int op = op_dist(rng);

                if (op < 35) {
                    if (s->add(key)) local_adds++;
                } else if (op < 70) {
                    if (s->remove(key)) local_removes++;
                } else {
                    s->contains(key);
                }
            }
            successful_adds.fetch_add(local_adds, std::memory_order_relaxed);
            successful_removes.fetch_add(local_removes, std::memory_order_relaxed);
        });
    }

    for (auto& th : threads) th.join();
    auto end = std::chrono::high_resolution_clock::now();
    double elapsed_ms = std::chrono::duration<double, std::milli>(end - start).count();

    std::vector<int> actual = s->to_vector();
    long long expected_size = initial_size + successful_adds.load() - successful_removes.load();
    bool count_conserved = (static_cast<long long>(actual.size()) == expected_size);
    bool strictly_sorted = check_strictly_sorted(actual);

    bool contains_consistent = true;
    std::set<int> actual_set(actual.begin(), actual.end());
    for (int k = 0; k < key_range; ++k) {
        bool in_list = s->contains(k);
        bool in_set = (actual_set.count(k) > 0);
        if (in_list != in_set) {
            contains_consistent = false;
            break;
        }
    }

    double total_ops = static_cast<double>(num_threads) * ops_per_thread;
    double throughput = (elapsed_ms > 0.0) ? (total_ops / (elapsed_ms / 1000.0)) : 0.0;

    std::cout << "{\"count_conserved\": " << (count_conserved ? "true" : "false")
              << ", \"strictly_sorted\": " << (strictly_sorted ? "true" : "false")
              << ", \"contains_consistent\": " << (contains_consistent ? "true" : "false")
              << ", \"expected_size\": " << expected_size
              << ", \"actual_size\": " << actual.size()
              << ", \"successful_adds\": " << successful_adds.load()
              << ", \"successful_removes\": " << successful_removes.load()
              << ", \"elapsed_ms\": " << elapsed_ms
              << ", \"throughput_ops_sec\": " << throughput << "}\n";
}

// Mode 4: Fixed-Duration Performance Benchmark with Configurable Read-Write Ratio
static void run_benchmark(const std::string& variant, int num_threads, int duration_ms, int key_range, int read_pct) {
    auto s = create_set(variant);

    // Pre-populate 50% of key range so list length stays steady (~key_range / 2)
    for (int k = 0; k < key_range; k += 2) {
        s->add(k);
    }

    const int write_pct = 100 - read_pct;
    const int add_threshold = read_pct + (write_pct / 2);

    std::atomic<int> ready_count{0};
    std::atomic<bool> start_flag{false};
    std::atomic<bool> stop_flag{false};
    std::atomic<long long> total_ops{0};
    std::vector<std::thread> threads;

    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&, t]() {
            std::mt19937 rng(77777 + t * 1009);
            std::uniform_int_distribution<int> key_dist(0, key_range - 1);
            std::uniform_int_distribution<int> op_dist(0, 99);

            ready_count.fetch_add(1, std::memory_order_release);
            while (!start_flag.load(std::memory_order_acquire)) {
                std::this_thread::yield();
            }

            long long local_ops = 0;
            while (!stop_flag.load(std::memory_order_relaxed)) {
                int key = key_dist(rng);
                int op = op_dist(rng);

                if (op < read_pct) {
                    s->contains(key);
                } else if (op < add_threshold) {
                    s->add(key);
                } else {
                    s->remove(key);
                }
                local_ops++;
            }

            total_ops.fetch_add(local_ops, std::memory_order_relaxed);
        });
    }

    // Wait until all worker threads are ready
    while (ready_count.load(std::memory_order_acquire) < num_threads) {
        std::this_thread::yield();
    }

    auto t0 = std::chrono::high_resolution_clock::now();
    start_flag.store(true, std::memory_order_release);

    std::this_thread::sleep_for(std::chrono::milliseconds(duration_ms));
    stop_flag.store(true, std::memory_order_release);

    for (auto& th : threads) th.join();
    auto t1 = std::chrono::high_resolution_clock::now();

    double elapsed_sec = std::chrono::duration<double>(t1 - t0).count();
    long long ops = total_ops.load();
    double throughput = (elapsed_sec > 0.0) ? (static_cast<double>(ops) / elapsed_sec) : 0.0;

    std::cout << "{\"variant\": \"" << variant << "\""
              << ", \"threads\": " << num_threads
              << ", \"read_pct\": " << read_pct
              << ", \"write_pct\": " << write_pct
              << ", \"key_range\": " << key_range
              << ", \"total_ops\": " << ops
              << ", \"elapsed_sec\": " << elapsed_sec
              << ", \"throughput_ops_sec\": " << throughput << "}\n";
}

static void run_priority_benchmark(
    const std::string& variant,
    int num_threads,
    int duration_ms,
    int initial_size) {
    if (num_threads <= 0 || duration_ms <= 0 || initial_size < 0) {
        throw std::invalid_argument("threads and duration must be positive; initial size cannot be negative");
    }

    std::unique_ptr<PriorityOpenList> open;
    if (variant == "coarse") {
        open = std::make_unique<CoarsePriorityOpenList>();
    } else if (variant == "optimistic") {
        open = std::make_unique<OptimisticPriorityOpenList>();
    } else {
        throw std::invalid_argument("PriorityOpenList requires coarse or optimistic");
    }

    for (int i = 0; i < initial_size; ++i) {
        double priority = static_cast<double>(i);
        open->push({i, priority, 0.0, priority, 1});
    }

    std::atomic<int> next_id{initial_size};
    std::atomic<int> ready_count{0};
    std::atomic<bool> start_flag{false};
    std::atomic<bool> stop_flag{false};
    std::atomic<long long> total_pushes{0};
    std::atomic<long long> successful_pops{0};
    std::atomic<long long> empty_pops{0};
    std::vector<std::thread> workers;
    const int priority_max = std::max(initial_size * 4, 1000);

    for (int t = 0; t < num_threads; ++t) {
        workers.emplace_back([&, t]() {
            std::mt19937 rng(91421 + t * 811);
            std::uniform_int_distribution<int> op_dist(0, 1);
            std::uniform_int_distribution<int> priority_dist(0, priority_max);
            long long local_pushes = 0;
            long long local_pops = 0;
            long long local_empty_pops = 0;

            ready_count.fetch_add(1, std::memory_order_release);
            while (!start_flag.load(std::memory_order_acquire)) {
                std::this_thread::yield();
            }

            while (!stop_flag.load(std::memory_order_relaxed)) {
                if (op_dist(rng) == 0) {
                    int id = next_id.fetch_add(1, std::memory_order_relaxed);
                    double priority = static_cast<double>(priority_dist(rng));
                    open->push({id, priority, 0.0, priority, 1});
                    ++local_pushes;
                } else {
                    PriorityEntry entry{};
                    if (open->pop_min(entry)) {
                        ++local_pops;
                    } else {
                        ++local_empty_pops;
                    }
                }
            }

            total_pushes.fetch_add(local_pushes, std::memory_order_relaxed);
            successful_pops.fetch_add(local_pops, std::memory_order_relaxed);
            empty_pops.fetch_add(local_empty_pops, std::memory_order_relaxed);
        });
    }

    while (ready_count.load(std::memory_order_acquire) < num_threads) {
        std::this_thread::yield();
    }

    auto start = std::chrono::steady_clock::now();
    start_flag.store(true, std::memory_order_release);
    std::this_thread::sleep_for(std::chrono::milliseconds(duration_ms));
    stop_flag.store(true, std::memory_order_release);

    for (auto& worker : workers) {
        worker.join();
    }
    auto end = std::chrono::steady_clock::now();

    double elapsed_sec = std::chrono::duration<double>(end - start).count();
    long long pushes = total_pushes.load(std::memory_order_relaxed);
    long long pops = successful_pops.load(std::memory_order_relaxed);
    long long failed_pops = empty_pops.load(std::memory_order_relaxed);
    long long total_ops = pushes + pops + failed_pops;
    long long final_size = static_cast<long long>(initial_size) + pushes - pops;
    double throughput = elapsed_sec > 0.0 ? total_ops / elapsed_sec : 0.0;

    std::cout << "{\"variant\":\"" << variant << "\""
              << ",\"threads\":" << num_threads
              << ",\"duration_ms\":" << duration_ms
              << ",\"initial_size\":" << initial_size
              << ",\"pushes\":" << pushes
              << ",\"successful_pops\":" << pops
              << ",\"empty_pops\":" << failed_pops
              << ",\"total_ops\":" << total_ops
              << ",\"final_size\":" << final_size
              << ",\"elapsed_sec\":" << elapsed_sec
              << ",\"throughput_ops_sec\":" << throughput << "}\n";
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "Usage: " << argv[0]
                  << " <coarse|optimistic> <unit|priority|priority-bench|disjoint|stress|bench> [args...]\n";
        return 1;
    }

    std::string variant = argv[1];
    std::string mode = argv[2];

    try {
        if (mode == "unit") {
            run_unit_test(variant);
        } else if (mode == "priority") {
            run_priority_test(variant);
        } else if (mode == "priority-bench") {
            int threads = (argc > 3) ? std::stoi(argv[3]) : 4;
            int duration_ms = (argc > 4) ? std::stoi(argv[4]) : 1000;
            int initial_size = (argc > 5) ? std::stoi(argv[5]) : 1000;
            run_priority_benchmark(variant, threads, duration_ms, initial_size);
        } else if (mode == "disjoint") {
            int threads = (argc > 3) ? std::stoi(argv[3]) : 4;
            int ops = (argc > 4) ? std::stoi(argv[4]) : 5000;
            int keys_per_thread = (argc > 5) ? std::stoi(argv[5]) : 200;
            run_disjoint_test(variant, threads, ops, keys_per_thread);
        } else if (mode == "stress") {
            int threads = (argc > 3) ? std::stoi(argv[3]) : 4;
            int ops = (argc > 4) ? std::stoi(argv[4]) : 5000;
            int key_range = (argc > 5) ? std::stoi(argv[5]) : 100;
            run_stress_test(variant, threads, ops, key_range);
        } else if (mode == "bench") {
            int threads = (argc > 3) ? std::stoi(argv[3]) : 4;
            int duration_ms = (argc > 4) ? std::stoi(argv[4]) : 300;
            int key_range = (argc > 5) ? std::stoi(argv[5]) : 1000;
            int read_pct = (argc > 6) ? std::stoi(argv[6]) : 80;
            run_benchmark(variant, threads, duration_ms, key_range, read_pct);
        } else {
            std::cerr << "Unknown test mode: " << mode << "\n";
            return 1;
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
