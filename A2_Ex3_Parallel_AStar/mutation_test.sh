#!/usr/bin/env bash
# Breaks a COPY of the code in one place at a time and checks that test_astar notices.
# Each line should end with CAUGHT. "survived" means the tests did not see the bug.
# Mutants marked "slow" only make the search slower; surviving is the right outcome for them.
set -uo pipefail
cd "$(dirname "$0")"
CXX="${CXX:-g++}"
DIR="${MUTANT_DIR:-build/mutants}"  # e.g. /tmp/mutants inside a container
rm -rf "$DIR"; mkdir -p "$DIR"

mutant() {  # name, file, sed expression, [slow]
    local d="$DIR/$1"
    mkdir -p "$d"
    cp ./*.hpp test_astar.cpp "$d/"
    sed -i -e "$3" "$d/$2"
    if [[ $1 != control ]] && cmp -s "$2" "$d/$2"; then echo "$1: ERROR, the sed expression matched nothing"; return; fi
    if ! "$CXX" -std=c++20 -O2 -pthread "$d/test_astar.cpp" -o "$d/test" 2> "$d/build.txt"; then
        echo "$1: ERROR, does not compile"; return
    fi
    local rc=126
    for _ in 1 2 3 4 5; do  # 126: Windows Defender is still scanning the new program
        timeout 120 "$d/test" data/district1.graph > "$d/out.txt" 2>&1
        rc=$?
        [[ $rc -ne 126 ]] && break
        sleep 3
    done
    case $rc in
        0)   if [[ ${4:-} == slow ]]; then echo "$1: survived, as expected (results stay correct)"
             else echo "$1: survived"; fi ;;
        126|127) echo "$1: ERROR, could not run" ;;
        124) echo "$1: CAUGHT (hang)" ;;
        1)   echo "$1: CAUGHT ($(grep -m1 -oE 'FAIL.*' "$d/out.txt" | cut -c1-90))" ;;
        *)   echo "$1: CAUGHT (crash, exit code $rc)" ;;
    esac
}

mutant control             astar.hpp 's/^//'  # nothing changed: must survive
# Open lists
mutant no-validate         open_lists.hpp 's/if (!validate(pred, curr)) continue;//'
mutant lazy-no-check       open_lists.hpp 's/if (pred->unlinked || .*) continue;//'
mutant lazy-no-unlinked    open_lists.hpp 's/if (pred->unlinked || /if (/'
mutant lazy-double-take    open_lists.hpp 's/node->taken.exchange(true, std::memory_order_acq_rel)/(node->taken.store(true), false)/'
mutant coarse-no-lock      open_lists.hpp '/void push/,/}/ s/std::lock_guard<Lock> guard(lock_);//'
# Parallel A*
# A thread that leaves early cannot lose work: the thread that pushed an entry pops again later.
mutant no-pending          astar.hpp 's/return count_.load(std::memory_order_acquire) == 0;/return true;/' slow
mutant done-too-early      astar.hpp '/process(e);/{N;s/process(e);\n *pending.done();/pending.done(); process(e);/}' slow
mutant store-not-cas       astar.hpp 's/while (improved \&\& !best.*/best[edge.to].store(v); if (false) while (!best[edge.to].compare_exchange_weak(/'
mutant cas-keeps-worse     astar.hpp 's/improved = !old || length < old->length;/improved = true;/'
mutant stop-at-first-goal  astar.hpp 's/if (edge.to == target) lower(bound, length);/if (edge.to == target) { lower(bound, length); stopped = true; }/'
mutant prune-inadmissible  astar.hpp 's/h.admissible() ? e.f : u->length/e.f/; s/h.admissible() ? length + hv : length/length + hv/'
# Vector A*
mutant pareto-no-lock      pareto.hpp 's/std::lock_guard<BackoffLock> guard(sets\[edge.to\].lock);//'
mutant pareto-scalar-prune pareto.hpp 's/return a.length <= length \&\& a.time <= time;/return a.length <= length;/'
