#ifndef CONCURRENT_SET_HPP
#define CONCURRENT_SET_HPP

#include <atomic>
#include <climits>
#include <cstddef>
#include <mutex>
#include <vector>

/**
 * Abstract base class for Concurrent Set (Sorted Linked List)
 */
class ConcurrentSet {
public:
    virtual ~ConcurrentSet() = default;
    virtual bool add(int key) = 0;
    virtual bool remove(int key) = 0;
    virtual bool contains(int key) = 0;

    // Non-concurrent helper methods (call only after all worker threads join)
    virtual std::vector<int> to_vector() const = 0;
    virtual size_t size() const = 0;
};

/**
 * Variant 1: Coarse-Grained Locking Sorted Linked List
 * Uses a single std::mutex to synchronize all operations on the list.
 */
class CoarseGrainedList : public ConcurrentSet {
private:
    struct Node {
        int key;
        Node* next;
        explicit Node(int k, Node* n = nullptr) : key(k), next(n) {}
    };

    Node* head_;
    Node* tail_;
    mutable std::mutex mtx_;

public:
    CoarseGrainedList();
    ~CoarseGrainedList() override;

    CoarseGrainedList(const CoarseGrainedList&) = delete;
    CoarseGrainedList& operator=(const CoarseGrainedList&) = delete;

    bool add(int key) override;
    bool remove(int key) override;
    bool contains(int key) override;

    std::vector<int> to_vector() const override;
    size_t size() const override;
};

/**
 * Variant 2: Optimistic Synchronization Sorted Linked List
 * Traverses without locks, then locks pred & curr (std::mutex) and validates.
 * Uses exponential backoff on validation failure and deferred reclamation
 * to avoid Use-After-Free in C++.
 */
class OptimisticList : public ConcurrentSet {
private:
    struct Node {
        int key;
        std::atomic<Node*> next;
        std::mutex mtx;

        explicit Node(int k, Node* n = nullptr) : key(k), next(n) {}
    };

    Node* head_;
    Node* tail_;

    // Deferred memory reclamation list to prevent Use-After-Free
    // during lock-free traversal. Freed safely in destructor.
    std::mutex retired_mtx_;
    std::vector<Node*> retired_nodes_;

    bool validate(Node* pred, Node* curr) const;
    void retire_node(Node* node);
    static void exponential_backoff(int attempt);

public:
    OptimisticList();
    ~OptimisticList() override;

    OptimisticList(const OptimisticList&) = delete;
    OptimisticList& operator=(const OptimisticList&) = delete;

    bool add(int key) override;
    bool remove(int key) override;
    bool contains(int key) override;

    std::vector<int> to_vector() const override;
    size_t size() const override;
};

/**
 * Priority entry for using the Câu 2 sorted-list implementations as an open list.
 * f is the primary key, h breaks ties, node_id provides deterministic ordering,
 * and generation marks stale entries created before decrease-key updates.
 */
struct PriorityEntry {
    int node_id;
    double g;
    double h;
    double f;
    unsigned long long generation;
};

class PriorityOpenList {
public:
    virtual ~PriorityOpenList() = default;
    virtual void push(const PriorityEntry& entry) = 0;
    virtual bool pop_min(PriorityEntry& entry) = 0;
};

class CoarsePriorityOpenList : public PriorityOpenList {
private:
    struct Node {
        PriorityEntry entry;
        Node* next;
        Node(const PriorityEntry& e, Node* n = nullptr) : entry(e), next(n) {}
    };

    Node* head_;
    Node* tail_;
    mutable std::mutex mtx_;

    static bool before(const PriorityEntry& a, const PriorityEntry& b);

public:
    CoarsePriorityOpenList();
    ~CoarsePriorityOpenList() override;
    void push(const PriorityEntry& entry) override;
    bool pop_min(PriorityEntry& entry) override;
};

class OptimisticPriorityOpenList : public PriorityOpenList {
private:
    struct Node {
        PriorityEntry entry;
        std::atomic<Node*> next;
        std::mutex mtx;

        Node(const PriorityEntry& e, Node* n = nullptr) : entry(e), next(n) {}
    };

    Node* head_;
    Node* tail_;
    std::mutex retired_mtx_;
    std::vector<Node*> retired_nodes_;

    bool validate(Node* pred, Node* curr) const;
    void retire_node(Node* node);
    static bool before(const PriorityEntry& a, const PriorityEntry& b);

public:
    OptimisticPriorityOpenList();
    ~OptimisticPriorityOpenList() override;
    void push(const PriorityEntry& entry) override;
    bool pop_min(PriorityEntry& entry) override;
};

#endif // CONCURRENT_SET_HPP
