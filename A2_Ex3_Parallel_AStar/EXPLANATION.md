# Exercise 3: what you need to know, and how it is solved

Read in this order: part 1 (knowledge), part 2 (solution), then the code:
`locks.hpp` → `open_lists.hpp` → `astar.hpp` → `pareto.hpp`.

---

## Part 1. Knowledge

### 1.1 A* in one paragraph

A* keeps a list OPEN of discovered nodes and repeatedly takes the one with the
smallest `f = g + h`: `g` is the cost of the best known path from the source, `h`
estimates the remaining cost.

- **h is admissible** (never overestimates): when the target is popped, its path is optimal.
- **h is consistent** (`h(u) ≤ w(u,v) + h(v)`): each node also needs expanding only once.
- **h is not admissible** (the "uncertain" case): stopping at the first target can be
  wrong. To stay exact, continue until no entry has `g` below the best route found.
  This works for any h, because edge weights are not negative.
- **Vector cost** (length, time): there is no single best path, but a *Pareto front*, the
  paths no other path beats in both. A node keeps a *set* of labels. A label is dropped
  when another is at least as good in both components (*dominance*).

### 1.2 The four list locking strategies (lecture 06)

| Strategy | Idea | Cost |
|---|---|---|
| Coarse | one lock around every call | one thread at a time |
| Fine | lock nodes hand over hand | a lock per node walked |
| Optimistic | walk without locks, lock, **validate by walking again** | two walks |
| Lazy | mark a node as removed first, unlink it later; validate with flags | one walk, no rescan |

### 1.3 Atomic operations

- **CAS(x, expected, new)**: write `new` only if `x` still equals `expected`, in one
  indivisible step. If it fails you learn the current value and decide again.
- **exchange(x, v)**: write `v`, return the old value. If several threads exchange `true`
  into a flag, exactly one gets `false` back. That thread "won".
- **release / acquire**: a reader that sees a release-stored pointer with an acquire load
  also sees everything written before the store. This makes it safe to fill a node and
  then publish it.

### 1.4 Safe memory reclamation and ABA (lecture 07)

A thread that walks without a lock may stand on a node that another thread just removed.
Freeing it is use-after-free. Reusing its address can fool a comparison (ABA). The
simplest safe rule: **free nothing until the query is over**.

### 1.5 Exponential backoff

After a failed attempt wait 1, 2, 4, ... pauses. It lowers traffic on the contended cache
line. Waits must be short: `sleep_for(1 µs)` on Windows can take far longer than requested,
often a millisecond or more. So we use the CPU `PAUSE` instruction.

### 1.6 Linearizable or relaxed priority queue

A *linearizable* `pop_min` always returns the true minimum. All threads then compete for
the same element. A *relaxed* queue may return something close to the minimum. Threads
collide less, but expand some nodes that sequential A* would not (*search overhead*).
Parallel A* can afford this **only if its stopping rule does not rely on the order**.

### 1.7 When can it be faster?

- The time of a parallel A* is (number of expansions) × (time per expansion) / threads, plus waiting.
- Expanding a road node is tiny: about 2 edges and a distance formula. If OPEN operations
  take longer than that, threads mostly wait for each other (Amdahl's law with OPEN as the serial part).
- A sorted-list insert is O(n), a heap insert O(log n). So the honest baseline is the
  sequential **heap**, not the sequential list.

---

## Part 2. Solution

### 2.1 Why the direct merge fails, and what was changed

The assignment says merging "may not work without any modification". These are the reasons:

| # | Problem | Change | Where |
|---|---|---|---|
| 1 | A set rejects equal keys; two nodes may have equal f | order by `(f, tie)`, duplicates allowed | `before` |
| 2 | The set has no "remove the smallest" | `pop_min`, find and remove in one operation | each list |
| 3 | When g improves, the key in the list must change | no decrease-key: push a new entry, skip the old one when popped | `u != best[...]` |
| 4 | Cost and parent are two variables; another thread can see half an update | one immutable `Label` holds both; one CAS on a pointer publishes it | `par_astar` |
| 5 | OPEN empty no longer means finished: another thread may be about to push. At the start OPEN holds one entry, so all threads but one would leave | `Pending` counter | `work_loop` |
| 6 | The first target popped may not be the best: a better path may be in another thread's hands | keep the best cost as `bound`; **skip** entries that cannot beat it, never stop on them | `process` |
| 7 | Nodes are expanded out of order, so "closed" nodes can still improve | no CLOSED set; an improved node is pushed again | `par_astar` |
| 8 | Unlocked walks and freed memory | per-thread pools freed after the query | `NodePools` |

### 2.2 Why the result is correct (the argument to defend)

**Termination.** `add()` happens before a push. `done()` happens after the entry was
processed, so after its children were added. The counter can therefore be 0 only if no
entry is in OPEN and no thread is processing one. Nobody can push any more, so stopping is safe.

Note that the counter is needed for **speed, not for correctness**. A thread that leaves
early cannot lose work: whoever pushed an entry will pop again later, and the last thread
left sees the whole list. Without the counter, though, all threads but one leave at the
start, when OPEN holds a single entry. The mutation test confirms this: removing the counter
(`no-pending`) or decrementing it too early (`done-too-early`) still gives correct routes.

**Optimality.** Take an optimal path. While its cost is not yet in `bound`, some node on it
has its optimal g, and its entry is in OPEN or being processed.
With admissible h its `f ≤ optimal < bound`, so it is never skipped. Processing it moves the
argument one node further along the path. Hence `pending == 0` is impossible before the
optimum is found. (A node's entry may be replaced by one with equal or better g; an
equal one is not pushed, and the first still counts.) With inadmissible h, replace f by g.
The argument never uses the order of the pops, so it also holds for relaxed queues.

**Valid path.** A label never changes after it is published and points to its parent
*label*, not to the parent *node*. Following parents gives exactly the path whose cost was added up.

**Dynamic h.** An entry stores the time step (`epoch`) of its f. If h has grown since then,
it is pushed again with the new f when popped. Every version of h is admissible, so even an
old f is a valid lower bound and can be used for skipping.
Exercise 1 refreshes the *whole* OPEN before each expansion instead; with many threads that
would need a lock on the whole list.

**Integer costs.** Weights are rounded up to mm/ms and h is rounded down. This keeps h
admissible. Integer sums do not depend on the order of additions, so tests can use `==`.

### 2.3 The OPEN lists

| Name | From | pop_min |
|---|---|---|
| `heap`, `list` | sequential baselines | exact |
| `coarse-mutex`, `coarse-ttas`, `coarse-backoff` | Ex. 2 coarse, three locks (shows the effect of backoff) | exact |
| `optimistic` | Ex. 2 optimistic, validates by rescanning | exact |
| `lazy` | lecture's lazy scheme, adapted | relaxed |
| `sharded` | 4 × threads short lists, coarse lock each (MultiQueue idea) | relaxed |

- **lazy**: `pop_min` walks from the head and does `exchange(taken, true)`; the winner owns the
  node. Unlinking is left to whoever gets the head's lock. `push` locks only the predecessor
  and checks `unlinked`. It may insert after a *taken* node, because that node is still reachable.
- **sharded**: push to a random list. Pop looks at two random lists and takes from the one with the
  smaller minimum. Lists are shorter, so inserts are also faster.

### 2.4 Vector version

The CAS on one pointer becomes a small lock per node, because "check dominance, then insert"
must be atomic. A label is skipped if it is dominated at its node, or if `g + h` is already
dominated by a route at the target. Dynamic h is implemented for the scalar version only.

### 2.5 How correctness is tested

1. **Lists**: sequential order; stress test in which every entry must be popped exactly once.
2. **Scalar A\***: random graphs (including unreachable targets and source = target) for every
   list × 1/2/4/8/16 threads × 4 kinds of h against **Bellman-Ford**; every path is re-walked.
3. **Vector A\***: small graphs against **enumeration of all simple paths**.
4. **Road networks**: District 1 and all of HCMC against Bellman-Ford.
5. **Export**: `check_export.py` compares the graph with Exercise 1's `scalar_astar`.
6. **Do the tests detect bugs?** `mutation_test.sh` breaks copies of the code on purpose.

Tests cannot prove the absence of races, so ThreadSanitizer was run as well (Linux, in Docker):
`g++ -std=c++20 -O1 -g -fsanitize=thread -pthread test_astar.cpp -o build/test_tsan`.
It reported no data race over the whole test suite. In Docker, start the container with
`--security-opt seccomp=unconfined`: otherwise TSan sometimes crashes at start, because Docker
blocks the system call it uses to turn off address randomization.

Mutation test result: all 11 mutants that break correctness are caught (wrong result, hang
or crash). The 2 that survive only slow the search down; see 2.2.

### 2.6 How performance is measured

Four experiments on HCMC (296,145 nodes, 598,793 edges), in `bench_astar.cpp`:

| Experiment | Question |
|---|---|
| `cheap` | Does parallel A* pay off on the road network as it is? |
| `costly` | And when h is expensive (computed 100×)? The reference notebook has such an h: a full shortest-path search per call |
| `quality` | How far from optimal is the fast "first goal" stop, for static, uncertain and dynamic h? |
| `pareto` | The same scaling question for vector cost |

Always look at **two** numbers: time, and expansions relative to sequential. Good scaling
with many extra expansions is wasted work.

### 2.7 Results, platform 1

i5-13400F (6 performance + 4 efficiency cores, 16 hardware threads), Linux in Docker
(WSL2) on Windows 11, GCC 15.3 `-O2`. 5 random pairs 12–18 km apart, 3 repetitions.
A pair's time is the median of its repetitions; a table value is the mean over the 5 pairs,
so long searches weigh more. Raw data, tables and plots: `results/platform1_hung_linux/`.

Time in ms, and speedup over the sequential **heap**:

| Version | cheap | costly | pareto |
|---|---|---|---|
| sequential heap | 11.1 (1.0×) | 97.9 (1.0×) | 29.4 (1.0×) |
| sequential sorted list | 43.6 (0.25×) | 129.7 (0.75×) | 200.8 (0.15×) |
| coarse, best thread count | 46.6 (0.24×, 1 thr) | 81.4 (1.2×, ttas, 4 thr) | 193.6 (0.15×, 1 thr) |
| optimistic, 16 threads | 31.9 (0.35×) | 36.7 (2.7×) | 88.4 (0.33×) |
| lazy, 16 threads | 19.0 (0.58×) | 24.2 (4.0×) | 39.3 (0.75×) |
| sharded, 16 threads | **6.5 (1.7×)** | **16.6 (5.9×)** | 22.3 (1.3×); 18.9 (1.6×) with 8 |

What the numbers show:

1. **The sorted list is the main cost.** Inserting into it is O(n): even sequentially it is
   4× slower than the heap on `cheap`. Every version built on one exact list starts far behind.
2. **Coarse locking does not scale**, whatever the lock. With `std::mutex`, going from 1 to 2
   threads makes it 3.8× *slower* (46.6 → 176.7 ms): waiting threads are put to sleep and woken
   by the OS. Spin locks lose less. On `cheap`, backoff beats plain spinning up to 8 threads
   (66 vs 83 ms), but at 16 it waits too long (114 vs 95 ms).
3. **Optimistic scales** (101 → 32 ms) although each validation walks the list again: the walks
   run in parallel, and only the head is contended.
4. **Lazy is faster** than optimistic: it never walks twice, and `pop_min` does not wait for a
   lock. It pays with up to 10 % extra expansions at 16 threads (relaxed order).
5. **Sharded is the only version faster than the sequential heap on the real road network.**
   Lists are shorter, and threads rarely meet. Extra expansions: 6 % (`cheap`) to 14 % (`costly`).
6. **Granularity decides**: the same code reaches 1.7× when an expansion is cheap and 5.9× when
   it is expensive. Short searches (pairs of 4–7 ms) gain only 1.1–1.9×: starting threads and
   the narrow start of the search, with only a few entries in OPEN, take a large share.
7. From 8 to 16 threads the gain is small. The CPU has only 6 performance cores: beyond 6
   threads, threads share a core (hyper-threading) or run on the slower efficiency cores.

Quality (`quality` experiment, 16 threads, 15 runs per row):

| h | Stop | Optimal routes | Worst excess | Note |
|---|---|---|---|---|
| any | exact | 15/15 for every version | 0 | also checked inside the benchmark |
| static | first goal | 15/15 sequential, coarse, optimistic; 12/15 lazy; 13/15 sharded | +0.20 % | relaxed order breaks the textbook stop |
| uncertain | first goal | 6/15 even sequentially | +1.33 % | h overestimates |
| dynamic | first goal | 10–15/15 in parallel | +0.28 % | another thread may hold a better path |

The price of being exact when h is uncertain: the sequential heap needs 77.2 ms instead of
14.2 ms, because only `g` can be used for skipping. Sharded with 16 threads brings it down to
31.5 ms (2.5×). With dynamic h, sharded is 3.7× faster than the sequential heap (11.4 vs 41.8 ms).

Limits of this study: one platform so far, inside a virtual machine; 5 pairs. The other
members' platforms are still needed (`HUONG_DAN.md`).

---

## Part 3. Problems found in the references and earlier exercises

**`osm-astar.ipynb`** (do not copy it; the slides say it is "not yet verified"):
- `f_score_neighbor = g_score + h_score` uses the *parent's* g and h, so the new f is wrong.
- `t` is changed inside the neighbour loop, so later neighbours start at a later time.
- The heuristic computes Euclidean distance in *degrees* but divides by metres per minute, so h is close to 0.
- `graph[u].items()` on an osmnx MultiDiGraph gives a dict of parallel edges, so
  `edge_data.get('length', 1)` returns the default 1.

**Slide 9**: skipping neighbours in the closed set C is correct only for a consistent h.

**Exercise 1**: `vector_guess` uses a top speed of 13.4 m/s, but the District 1 data contains
16.67 m/s, so that h overestimates. The result is still right, because `pareto_astar` does not prune with h.

**Exercise 2** (priority list):
- `priority_before` compares with an epsilon. "Equal" is then not transitive, so it is not a valid sort order.
- `OptimisticPriorityOpenList::validate` scans to the end of the list when `pred` was removed; the
  set version stops early.
- `priority_backoff` uses `sleep_for`, see 1.5.

These are the reasons the lists were adapted here instead of linked directly.

---

## Questions you may be asked

1. *Why not stop when the target is popped?* → 2.1 row 6; mutant `stop-at-first-goal`.
2. *Why is "OPEN is empty" not enough?* → 2.2 Termination. The result would still be right, but the threads would leave too early.
3. *Why is a CAS on one pointer better than atomic g plus atomic parent?* → 2.1 row 4.
4. *Can ABA happen?* → No: no address is reused during a query (the coarse and sharded lists do reuse nodes, but only under their lock).
5. *`lazy` may miss a smaller entry. Is the result still optimal?* → Yes, 2.2 Optimality does not use the order.
6. *Why compare with a heap?* → 1.7.
7. *Is `lazy` linearizable?* → Not as a priority queue: an entry pushed behind a scan can be missed.
8. *Can `optimistic` deadlock?* → No: locks are always taken from left to right.
