#!/usr/bin/env bash
# Builds, tests and benchmarks on this machine. Results go to results/<name>/.
#   ./run_all.sh platform1_hung
# Optional: PAIRS (default 5), REPS (default 3), CXX (default g++).
set -euo pipefail
cd "$(dirname "$0")"

if [[ $# -ne 1 ]]; then
    echo "usage: $0 <name>    (e.g. $0 platform2_trang)" >&2
    exit 1
fi
OUT="results/$1"
CXX="${CXX:-g++}"
PAIRS="${PAIRS:-5}"
REPS="${REPS:-3}"
mkdir -p "$OUT" build
[[ -f data/hcmc.graph ]] || gzip -dk data/hcmc.graph.gz

echo "==> Building"
for p in test_astar bench_astar; do
    "$CXX" -std=c++20 -O2 -Wall -Wextra -pthread "$p.cpp" -o "build/$p"
done

echo "==> System information"
{
    echo "name: $1"
    echo "date: $(date)"
    echo "uname: $(uname -srm)"
    case "$(uname -s)" in
        Linux)  lscpu | grep -E "Model name|^CPU\(s\)|Thread|Core|L[123]|Hypervisor" || true ;;
        Darwin) sysctl -n machdep.cpu.brand_string; sysctl hw.ncpu hw.physicalcpu ;;
        MINGW* | MSYS*) powershell.exe -NoProfile -Command \
            'Get-CimInstance Win32_Processor | Format-List Name, NumberOfCores, NumberOfLogicalProcessors' ;;
    esac
    echo "compiler: $("$CXX" --version | head -n 1)"
} > "$OUT/sysinfo.txt"
cat "$OUT/sysinfo.txt"

echo "==> Correctness tests"
build/test_astar data/district1.graph data/hcmc.graph | tee "$OUT/test.txt"

for e in cheap costly quality pareto; do
    echo "==> Benchmark: $e"
    build/bench_astar data/hcmc.graph "$e" "$PAIRS" "$REPS" > "$OUT/$e.csv"
done

PYTHON="$(command -v python3 || command -v python || true)"
if [[ -n "$PYTHON" ]] && "$PYTHON" -c "import matplotlib" 2>/dev/null; then
    "$PYTHON" summarize.py "$OUT"
else
    echo "(no matplotlib: later run  python summarize.py $OUT)"
fi

tar -czf "results_$1.tar.gz" -C results "$1"
echo
echo "Done. Send this file back: $(pwd)/results_$1.tar.gz"
