#!/usr/bin/env python3
"""
Correctness Test & Performance Benchmark Suite for Concurrent Set (Assignment 2 - Question 2)
1. Compiles C++ implementations (Coarse-Grained Locking & Optimistic Synchronization).
2. Evaluates 6 concurrency correctness criteria (including ThreadSanitizer if available).
3. Runs performance benchmarks across thread counts and Read-Write ratios.
4. Exports benchmark data to CSV and plots comparative charts (PNG).
"""

import csv
import json
import os
import platform
import re
import subprocess
import sys
from typing import Dict, List, Tuple

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

# Automatically detect concurrent_set-v2.cpp or concurrent_set.cpp
CPP_FILE = "concurrent_set-v2.cpp" if os.path.exists("concurrent_set-v2.cpp") else "concurrent_set.cpp"
HPP_FILE = "concurrent_set.hpp"
OUTPUT_DIR = ""
EXE_NAME = ""
TSAN_EXE_NAME = ""
CSV_OUTPUT = ""
CHART_OUTPUT = ""
PRIORITY_CSV_OUTPUT = ""
PRIORITY_CHART_OUTPUT = ""

# Benchmark configuration
THREAD_COUNTS = [1, 2, 4, 8, 12]
WORKLOADS = [
    ("Read-Heavy (80%R / 20%W)", 80),
    ("Balanced (50%R / 50%W)", 50),
    ("Write-Heavy (10%R / 90%W)", 10),
]
BENCH_DURATION_MS = 350   # Duration per trial in ms
BENCH_KEY_RANGE = 100000  # List size ~50000 elements (50% pre-populated)
BENCH_TRIALS = 3          # Number of trials to average per data point
PRIORITY_BENCH_DURATION_MS = 1000
PRIORITY_INITIAL_SIZE = 1000


def sanitize_machine_name(name: str) -> str:
    safe_name = re.sub(r'[<>:"/\\|?*\x00-\x1f]', "_", name.strip())
    safe_name = re.sub(r"\s+", "_", safe_name).strip(" .")
    if not safe_name or safe_name in {".", ".."}:
        raise ValueError("Machine name must contain at least one valid character.")
    if re.match(r"^(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(?:\..*)?$", safe_name, re.IGNORECASE):
        safe_name = "_" + safe_name
    return safe_name


def configure_output_paths(machine_name: str) -> None:
    global OUTPUT_DIR, EXE_NAME, TSAN_EXE_NAME, CSV_OUTPUT, CHART_OUTPUT
    global PRIORITY_CSV_OUTPUT, PRIORITY_CHART_OUTPUT

    OUTPUT_DIR = f"output_{sanitize_machine_name(machine_name)}"
    executable = "concurrent_set_test.exe" if platform.system() == "Windows" else "concurrent_set_test"
    EXE_NAME = os.path.join(OUTPUT_DIR, executable)
    TSAN_EXE_NAME = os.path.join(OUTPUT_DIR, "concurrent_set_tsan")
    CSV_OUTPUT = os.path.join(OUTPUT_DIR, "benchmark_results.csv")
    CHART_OUTPUT = os.path.join(OUTPUT_DIR, "benchmark_comparison.png")
    PRIORITY_CSV_OUTPUT = os.path.join(OUTPUT_DIR, "priority_benchmark_results.csv")
    PRIORITY_CHART_OUTPUT = os.path.join(OUTPUT_DIR, "priority_benchmark_comparison.png")
    os.makedirs(OUTPUT_DIR, exist_ok=True)


def compile_cpp(output_bin: str, extra_flags: List[str] = None) -> Tuple[bool, str]:
    flags = ["g++", "-std=c++17", "-O2", "-Wall", "-Wextra", "-pthread", CPP_FILE, "-o", output_bin]
    if extra_flags:
        flags.extend(extra_flags)
    res = subprocess.run(flags, capture_output=True, text=True)
    return res.returncode == 0, res.stderr.strip()


def run_test_cmd(binary: str, args: List[str], timeout_sec: int = 30) -> Tuple[bool, Dict, str]:
    cmd = [binary] + args
    try:
        res = subprocess.run(cmd, capture_output=True, text=True, timeout=timeout_sec)
        if res.returncode != 0:
            return False, {}, f"Exit code {res.returncode}: {res.stderr.strip()}"
        data = json.loads(res.stdout.strip())
        return True, data, res.stderr.strip()
    except subprocess.TimeoutExpired:
        return False, {}, f"TIMEOUT after {timeout_sec}s (Possible Deadlock / Livelock!)"
    except json.JSONDecodeError as e:
        return False, {}, f"Invalid JSON output: {e}"


def print_header(title: str) -> None:
    print("\n" + "=" * 82)
    print(f"  {title}")
    print("=" * 82)


# ============================================================================
# PART 1: CORRECTNESS EVALUATION
# ============================================================================

def evaluate_variant(variant: str, tsan_available: bool) -> List[Tuple[str, bool, str]]:
    results: List[Tuple[str, bool, str]] = []

    # 1. Sequential Functional Correctness
    ok, data, err = run_test_cmd(EXE_NAME, [variant, "unit"])
    passed = ok and data.get("passed", False) and data.get("sorted", False)
    detail = (
        f"add/remove/contains & edge cases OK (final_size={data.get('final_size')})"
        if passed else f"FAILED: {err or data}"
    )
    results.append(("1. Sequential Functional Correctness", passed, detail))

    # 2. Disjoint Key-Space Exactness
    ok, data, err = run_test_cmd(EXE_NAME, [variant, "disjoint", "8", "5000", "200"])
    passed = (
        ok
        and data.get("return_values_match", False)
        and data.get("exact_state_match", False)
        and data.get("strictly_sorted", False)
    )
    detail = (
        f"8 threads x 5,000 ops | ret_match={data.get('return_values_match')}, "
        f"state_match={data.get('exact_state_match')} "
        f"(size {data.get('actual_size')}/{data.get('expected_size')})"
        if ok else f"FAILED: {err}"
    )
    results.append(("2. Disjoint Key-Space Exactness (8 threads)", passed, detail))

    # 3 & 4. High-Contention Stress Test: Count Conservation & Structural Invariant
    ok, data, err = run_test_cmd(EXE_NAME, [variant, "stress", "8", "10000", "50"])
    count_ok = ok and data.get("count_conserved", False)
    sorted_ok = ok and data.get("strictly_sorted", False)
    contains_ok = ok and data.get("contains_consistent", False)

    results.append((
        "3. Element Count Conservation (High Contention)",
        count_ok,
        (
            f"expected={data.get('expected_size')}, actual={data.get('actual_size')} "
            f"(+adds={data.get('successful_adds')}, -rems={data.get('successful_removes')})"
            if ok else f"FAILED: {err}"
        ),
    ))

    results.append((
        "4. Structural Invariant (Strictly Sorted & Unique)",
        sorted_ok and contains_ok,
        (
            f"strictly_sorted={sorted_ok}, contains_consistent={contains_ok}"
            if ok else f"FAILED: {err}"
        ),
    ))

    # 5. Deadlock / Livelock Freedom
    ok, data, err = run_test_cmd(EXE_NAME, [variant, "stress", "16", "5000", "10"], timeout_sec=20)
    passed = ok and data.get("count_conserved", False) and data.get("strictly_sorted", False)
    detail = (
        f"16 threads on 10 keys completed in {data.get('elapsed_ms', 0):.1f} ms (No deadlock)"
        if passed else f"FAILED: {err or data}"
    )
    results.append(("5. Deadlock/Livelock Freedom (16 threads, 10 keys)", passed, detail))

    # 6. Data-Race Freedom (ThreadSanitizer)
    if tsan_available:
        ok, data, err = run_test_cmd(TSAN_EXE_NAME, [variant, "stress", "4", "3000", "40"], timeout_sec=30)
        no_race = ok and ("WARNING: ThreadSanitizer" not in err) and data.get("count_conserved", False)
        detail = (
            "0 data races detected by ThreadSanitizer (TSan)"
            if no_race else f"TSan issue: {err[:120]}"
        )
        results.append(("6. Data-Race Freedom (ThreadSanitizer)", no_race, detail))

    return results


# ============================================================================
# PART 2: PERFORMANCE BENCHMARKING
# ============================================================================

def run_benchmarks() -> List[Dict]:
    print_header(
        f"PERFORMANCE BENCHMARK (key_range={BENCH_KEY_RANGE}, "
        f"duration={BENCH_DURATION_MS}ms x {BENCH_TRIALS} trials)"
    )
    print(f"{'Workload':<26} | {'Threads':>7} | {'Coarse (ops/s)':>16} | {'Optimistic (ops/s)':>18} | {'Opt/Coarse':>10}")
    print("-" * 86)

    records: List[Dict] = []

    for wl_name, read_pct in WORKLOADS:
        for t in THREAD_COUNTS:
            avg_tp = {}
            for var_key in ["coarse", "optimistic"]:
                trial_tps = []
                for _ in range(BENCH_TRIALS):
                    ok, data, err = run_test_cmd(
                        EXE_NAME,
                        [var_key, "bench", str(t), str(BENCH_DURATION_MS), str(BENCH_KEY_RANGE), str(read_pct)],
                        timeout_sec=120,
                    )
                    if not ok:
                        print(f"[WARN] Benchmark failed for {var_key} t={t} read={read_pct}%: {err}")
                        trial_tps.append(0.0)
                    else:
                        trial_tps.append(float(data["throughput_ops_sec"]))
                avg_tp[var_key] = float(np.mean(trial_tps))
                std_tp = float(np.std(trial_tps))
                records.append({
                    "workload": wl_name,
                    "read_pct": read_pct,
                    "write_pct": 100 - read_pct,
                    "threads": t,
                    "variant": var_key,
                    "throughput_ops_sec": round(avg_tp[var_key], 2),
                    "std_ops_sec": round(std_tp, 2),
                })

            ratio = (avg_tp["optimistic"] / avg_tp["coarse"]) if avg_tp["coarse"] > 0 else 0.0
            print(
                f"{wl_name:<26} | {t:>7} | {avg_tp['coarse']:>16,.0f} | "
                f"{avg_tp['optimistic']:>18,.0f} | {ratio:>9.2f}x"
            )

    # Save CSV
    with open(CSV_OUTPUT, "w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(
            f,
            fieldnames=["workload", "read_pct", "write_pct", "threads", "variant", "throughput_ops_sec", "std_ops_sec"],
        )
        writer.writeheader()
        writer.writerows(records)
    print(f"\n[OK] Saved raw benchmark data to '{CSV_OUTPUT}'.")
    return records


# ============================================================================
# PART 3: PLOTTING COMPARISON CHARTS
# ============================================================================

def plot_benchmarks(records: List[Dict]) -> None:
    plt.style.use("seaborn-v0_8-whitegrid")

    fig = plt.figure(figsize=(15, 9.5), dpi=150)
    gs = fig.add_gridspec(2, 6, height_ratios=[1, 1], hspace=0.38, wspace=0.45)

    colors = {"coarse": "#D95F02", "optimistic": "#1B9E77"}
    labels = {"coarse": "Coarse-Grained Locking", "optimistic": "Optimistic Synchronization"}
    markers = {"coarse": "s", "optimistic": "o"}

    # Helper to lookup throughput array by workload & variant
    def get_series(wl_name: str, var_key: str) -> Tuple[List[float], List[float]]:
        means, stds = [], []
        for t in THREAD_COUNTS:
            rec = next(r for r in records if r["workload"] == wl_name and r["threads"] == t and r["variant"] == var_key)
            means.append(rec["throughput_ops_sec"] / 1e3)  # in K ops/sec
            stds.append(rec["std_ops_sec"] / 1e3)
        return means, stds

    # Row 1: 3 subplots (Throughput vs Threads for each Read-Write Workload)
    for idx, (wl_name, _) in enumerate(WORKLOADS):
        ax = fig.add_subplot(gs[0, idx * 2 : (idx + 1) * 2])
        for var_key in ["coarse", "optimistic"]:
            means, stds = get_series(wl_name, var_key)
            ax.errorbar(
                THREAD_COUNTS,
                means,
                yerr=stds,
                label=labels[var_key],
                color=colors[var_key],
                marker=markers[var_key],
                linewidth=2.2,
                markersize=6.5,
                capsize=3.5,
            )
        ax.set_title(wl_name, fontsize=11.5, fontweight="bold", pad=8)
        ax.set_xlabel("Number of Threads", fontsize=10)
        if idx == 0:
            ax.set_ylabel("Throughput (K ops/sec)", fontsize=10)
        ax.set_xticks(THREAD_COUNTS)
        ax.set_ylim(bottom=0)
        ax.grid(True, linestyle="--", alpha=0.6)
        if idx == 0:
            ax.legend(loc="best", frameon=True, fontsize=8.5)

    # Row 2 Left: Grouped Bar Chart comparing Read-Write Ratios at Max Threads
    max_t = THREAD_COUNTS[-1]
    ax_bar = fig.add_subplot(gs[1, 0:3])
    x = np.arange(len(WORKLOADS))
    width = 0.34

    coarse_max = [
        next(r["throughput_ops_sec"] for r in records if r["workload"] == wl and r["threads"] == max_t and r["variant"] == "coarse") / 1e3
        for wl, _ in WORKLOADS
    ]
    opt_max = [
        next(r["throughput_ops_sec"] for r in records if r["workload"] == wl and r["threads"] == max_t and r["variant"] == "optimistic") / 1e3
        for wl, _ in WORKLOADS
    ]

    bars1 = ax_bar.bar(x - width / 2, coarse_max, width, label=labels["coarse"], color=colors["coarse"], alpha=0.9)
    bars2 = ax_bar.bar(x + width / 2, opt_max, width, label=labels["optimistic"], color=colors["optimistic"], alpha=0.9)

    for b in bars1:
        h = b.get_height()
        ax_bar.annotate(f"{h:,.0f}K", xy=(b.get_x() + b.get_width() / 2, h), xytext=(0, 3),
                        textcoords="offset points", ha="center", va="bottom", fontsize=8.5, fontweight="bold")
    for idx, b in enumerate(bars2):
        h = b.get_height()
        ratio = opt_max[idx] / coarse_max[idx] if coarse_max[idx] > 0 else 0
        ax_bar.annotate(f"{h:,.0f}K\n({ratio:.2f}x)", xy=(b.get_x() + b.get_width() / 2, h), xytext=(0, 3),
                        textcoords="offset points", ha="center", va="bottom", fontsize=8.5, fontweight="bold", color="#0F6B4E")

    ax_bar.set_title(f"Throughput by Read-Write Ratio ({max_t} Threads)", fontsize=11.5, fontweight="bold", pad=8)
    ax_bar.set_xticks(x)
    ax_bar.set_xticklabels(["Read-Heavy\n(80%R / 20%W)", "Balanced\n(50%R / 50%W)", "Write-Heavy\n(10%R / 90%W)"], fontsize=9.5)
    ax_bar.set_ylabel("Throughput (K ops/sec)", fontsize=10)
    ax_bar.set_ylim(0, max(max(coarse_max), max(opt_max)) * 1.25)
    ax_bar.legend(loc="upper right", frameon=True, fontsize=8.5)
    ax_bar.grid(True, axis="y", linestyle="--", alpha=0.6)

    # Row 2 Right: Scalability Speedup (Relative to 1-Thread Baseline) on Read-Heavy & Write-Heavy
    ax_spd = fig.add_subplot(gs[1, 3:6])
    for wl_name, style, alpha_val in [
        ("Read-Heavy (80%R / 20%W)", "-", 1.0),
        ("Write-Heavy (10%R / 90%W)", "--", 0.75),
    ]:
        short_wl = "80%R" if "80%" in wl_name else "10%R"
        for var_key in ["coarse", "optimistic"]:
            means, _ = get_series(wl_name, var_key)
            base = means[0] if means[0] > 0 else 1.0
            speedup = [m / base for m in means]
            ax_spd.plot(
                THREAD_COUNTS,
                speedup,
                linestyle=style,
                alpha=alpha_val,
                color=colors[var_key],
                marker=markers[var_key],
                linewidth=2.0,
                markersize=6,
                label=f"{'Coarse' if var_key == 'coarse' else 'Optimistic'} ({short_wl})",
            )

    ax_spd.axhline(1.0, color="gray", linestyle=":", linewidth=1.2, label="1x Baseline")
    ax_spd.set_title("Scalability Speedup (Relative to 1-Thread)", fontsize=11.5, fontweight="bold", pad=8)
    ax_spd.set_xlabel("Number of Threads", fontsize=10)
    ax_spd.set_ylabel("Speedup (Throughput_N / Throughput_1)", fontsize=10)
    ax_spd.set_xticks(THREAD_COUNTS)
    ax_spd.set_ylim(bottom=0)
    ax_spd.legend(loc="best", frameon=True, fontsize=8.5, ncol=2)
    ax_spd.grid(True, linestyle="--", alpha=0.6)

    fig.suptitle(
        f"Concurrent Set Performance: Coarse-Grained vs Optimistic Synchronization\n"
        f"(Sorted Linked List, Key Range = {BENCH_KEY_RANGE}, ~{BENCH_KEY_RANGE // 2} Elements)",
        fontsize=13.5,
        fontweight="bold",
        y=0.98,
    )

    plt.savefig(CHART_OUTPUT, bbox_inches="tight")
    plt.close(fig)
    print(f"[OK] Saved comparison chart to '{CHART_OUTPUT}'.")

def run_priority_benchmarks() -> List[Dict]:
    print_header(
        f"PRIORITY OPEN-LIST BENCHMARK "
        f"(initial_size={PRIORITY_INITIAL_SIZE}, "
        f"duration={PRIORITY_BENCH_DURATION_MS}ms x {BENCH_TRIALS} trials)"
    )
    print(f"{'Variant':<12} | {'Threads':>7} | {'Throughput (ops/s)':>20} | {'Std dev':>12}")
    print("-" * 62)

    records: List[Dict] = []
    for variant in ("coarse", "optimistic"):
        for threads in THREAD_COUNTS:
            trial_throughputs = []
            trial_pushes = []
            trial_pops = []
            for trial in range(BENCH_TRIALS):
                ok, data, err = run_test_cmd(
                    EXE_NAME,
                    [
                        variant,
                        "priority-bench",
                        str(threads),
                        str(PRIORITY_BENCH_DURATION_MS),
                        str(PRIORITY_INITIAL_SIZE),
                    ],
                    timeout_sec=120,
                )
                if not ok:
                    print(f"[FAIL] {variant} t={threads} trial={trial + 1}: {err}")
                    sys.exit(1)

                expected_size = (
                    data["initial_size"] + data["pushes"] - data["successful_pops"]
                )
                expected_ops = (
                    data["pushes"] + data["successful_pops"] + data["empty_pops"]
                )
                if data["final_size"] != expected_size or data["total_ops"] != expected_ops:
                    print(f"[FAIL] Invalid priority benchmark counters: {data}")
                    sys.exit(1)

                trial_throughputs.append(float(data["throughput_ops_sec"]))
                trial_pushes.append(int(data["pushes"]))
                trial_pops.append(int(data["successful_pops"]))

            mean_throughput = float(np.mean(trial_throughputs))
            std_throughput = float(np.std(trial_throughputs))
            records.append({
                "variant": variant,
                "threads": threads,
                "initial_size": PRIORITY_INITIAL_SIZE,
                "duration_ms": PRIORITY_BENCH_DURATION_MS,
                "trials": BENCH_TRIALS,
                "throughput_ops_sec": round(mean_throughput, 2),
                "std_ops_sec": round(std_throughput, 2),
                "avg_pushes": round(float(np.mean(trial_pushes)), 2),
                "avg_successful_pops": round(float(np.mean(trial_pops)), 2),
            })
            print(
                f"{variant:<12} | {threads:>7} | {mean_throughput:>20,.0f} | "
                f"{std_throughput:>12,.0f}"
            )

    with open(PRIORITY_CSV_OUTPUT, "w", newline="", encoding="utf-8") as output_file:
        writer = csv.DictWriter(output_file, fieldnames=list(records[0].keys()))
        writer.writeheader()
        writer.writerows(records)
    print(f"[OK] Saved priority benchmark data to '{PRIORITY_CSV_OUTPUT}'.")
    return records


def plot_priority_benchmarks(records: List[Dict]) -> None:
    plt.style.use("seaborn-v0_8-whitegrid")
    fig, ax = plt.subplots(figsize=(9, 5.5), dpi=150)
    colors = {"coarse": "#D95F02", "optimistic": "#1B9E77"}
    labels = {"coarse": "Coarse-Grained", "optimistic": "Optimistic"}

    for variant in ("coarse", "optimistic"):
        variant_records = [record for record in records if record["variant"] == variant]
        ax.errorbar(
            [record["threads"] for record in variant_records],
            [record["throughput_ops_sec"] / 1e3 for record in variant_records],
            yerr=[record["std_ops_sec"] / 1e3 for record in variant_records],
            label=labels[variant],
            color=colors[variant],
            marker="o",
            linewidth=2,
            capsize=4,
        )

    ax.set_title("Priority Open-List Throughput")
    ax.set_xlabel("Number of threads")
    ax.set_ylabel("Throughput (thousand operations/sec)")
    ax.set_xticks(THREAD_COUNTS)
    ax.set_ylim(bottom=0)
    ax.legend()
    fig.tight_layout()
    fig.savefig(PRIORITY_CHART_OUTPUT, bbox_inches="tight")
    plt.close(fig)
    print(f"[OK] Saved priority benchmark chart to '{PRIORITY_CHART_OUTPUT}'.")


def main() -> None:
    import argparse

    parser = argparse.ArgumentParser(description="Run concurrent set tests and benchmarks.")
    parser.add_argument("--priority-only", action="store_true", help="Run only priority-list benchmarks.")
    parser.add_argument("--machine-name", help="Machine name used for the output directory.")
    args = parser.parse_args()

    machine_name = args.machine_name
    while True:
        if not machine_name or not machine_name.strip():
            machine_name = input("Nhập tên máy để đặt tên thư mục output: ").strip()
        try:
            machine_name = sanitize_machine_name(machine_name)
            break
        except ValueError as error:
            if args.machine_name:
                parser.error(str(error))
            print(error)
            machine_name = None
    configure_output_paths(machine_name)
    print(f"Output directory: '{OUTPUT_DIR}'")

    if not os.path.exists(CPP_FILE) or not os.path.exists(HPP_FILE):
        print(f"Error: Ensure '{CPP_FILE}' and '{HPP_FILE}' are in the current directory.")
        sys.exit(1)

    print_header(f"COMPILING C++ CONCURRENT SET ({CPP_FILE})")
    ok, err = compile_cpp(EXE_NAME)
    if not ok:
        print(f"[FAIL] Compilation failed:\n{err}")
        sys.exit(1)
    print(f"[OK] Compiled '{EXE_NAME}' cleanly (C++17, -O2, -pthread).")
    if err:
        print(f"Compiler warnings:\n{err}")

    if args.priority_only:
        records = run_priority_benchmarks()
        plot_priority_benchmarks(records)
        print("\nPriority benchmark done!")
        return

    tsan_available = False
    if platform.system() != "Windows":
        tsan_ok, _ = compile_cpp(TSAN_EXE_NAME, extra_flags=["-fsanitize=thread", "-g"])
        if tsan_ok:
            smoke_ok, _, _ = run_test_cmd(TSAN_EXE_NAME, ["coarse", "unit"], timeout_sec=10)
            tsan_available = smoke_ok
            if tsan_available:
                print(f"[OK] Compiled '{TSAN_EXE_NAME}' with ThreadSanitizer (-fsanitize=thread).")

    # --- Run Correctness Tests ---
    variants = [("coarse", "Coarse-Grained Locking"), ("optimistic", "Optimistic Synchronization")]
    summary = {}

    for var_key, var_name in variants:
        print_header(f"CORRECTNESS EVALUATION: {var_name.upper()}")
        results = evaluate_variant(var_key, tsan_available)
        passed_count = sum(1 for _, p, _ in results if p)
        summary[var_name] = (passed_count, len(results))

        for name, passed, detail in results:
            status = "PASS" if passed else "FAIL"
            print(f"[{status}] {name}")
            print(f"       -> {detail}")

    print_header("FINAL CORRECTNESS SUMMARY")
    all_passed = True
    for var_name, (p_cnt, total) in summary.items():
        pct = (p_cnt / total) * 100.0 if total else 0.0
        status = "ALL PASSED" if p_cnt == total else "SOME FAILED"
        if p_cnt != total:
            all_passed = False
        print(f"  {var_name:<30}: {p_cnt}/{total} criteria passed ({pct:.1f}%) -> {status}")

    if not all_passed:
        print("\n[ABORT] Skipping benchmarks because correctness tests failed.")
        sys.exit(1)

    # --- Run Performance Benchmarks & Plot Charts ---
    records = run_benchmarks()
    plot_benchmarks(records)
    priority_records = run_priority_benchmarks()
    plot_priority_benchmarks(priority_records)
    print("\nDone!")


if __name__ == "__main__":
    main()
