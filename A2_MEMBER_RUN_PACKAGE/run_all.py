import csv
import json
import platform
import subprocess
import sys
import time
from pathlib import Path


ROOT = Path(__file__).resolve().parent
OUTPUT = ROOT / "output"
OUTPUT.mkdir(parents=True, exist_ok=True)


def python_command(*args):
    return [sys.executable, str(ROOT / args[0]), *map(str, args[1:])]


def get_package_versions():
    import networkx
    import matplotlib
    return {
        "networkx": getattr(networkx, "__version__", "unknown"),
        "matplotlib": getattr(matplotlib, "__version__", "unknown"),
    }


def get_cpu_name():
    if sys.platform.startswith("win"):
        try:
            import winreg
            with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE,
                                r"HARDWARE\DESCRIPTION\System\CentralProcessor\0") as key:
                return winreg.QueryValueEx(key, "ProcessorNameString")[0].strip()
        except Exception:
            pass
    try:
        if Path("/proc/cpuinfo").exists():
            for line in Path("/proc/cpuinfo").read_text(encoding="utf-8").splitlines():
                if line.lower().startswith("model name"):
                    return line.split(":", 1)[1].strip()
    except Exception:
        pass
    return platform.processor() or "Unknown"


def get_memory_gb():
    if sys.platform.startswith("win"):
        try:
            import ctypes
            class MemoryStatus(ctypes.Structure):
                _fields_ = [
                    ("Length", ctypes.c_ulong),
                    ("MemoryLoad", ctypes.c_ulong),
                    ("TotalPhysical", ctypes.c_ulonglong),
                    ("AvailablePhysical", ctypes.c_ulonglong),
                    ("TotalPage", ctypes.c_ulonglong),
                    ("AvailablePage", ctypes.c_ulonglong),
                    ("TotalVirtual", ctypes.c_ulonglong),
                    ("AvailableVirtual", ctypes.c_ulonglong),
                    ("AvailableExtendedVirtual", ctypes.c_ulonglong),
                ]
            status = MemoryStatus()
            status.Length = ctypes.sizeof(status)
            ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status))
            return round(status.TotalPhysical / (1024**3), 2)
        except Exception:
            pass
    try:
        import psutil
        return round(psutil.virtual_memory().total / (1024**3), 2)
    except Exception:
        return None


info = {
    "platform": platform.platform(),
    "system": platform.system(),
    "release": platform.release(),
    "machine": platform.machine(),
    "processor": get_cpu_name(),
    "logical_cpu_count": __import__("os").cpu_count(),
    "memory_gb": get_memory_gb(),
    "python": platform.python_version(),
    "python_executable": sys.executable,
    "packages": get_package_versions(),
}
(OUTPUT / "platform_info.json").write_text(
    json.dumps(info, ensure_ascii=False, indent=2), encoding="utf-8"
)

print("=== THONG TIN NEN TANG ===")
print(json.dumps(info, ensure_ascii=False, indent=2))

print("\n=== CHAY TEST TINH DUNG ===")
test = subprocess.run(python_command("test_astar.py"), cwd=ROOT,
                      text=True, capture_output=True)
(OUTPUT / "test_astar.txt").write_text(
    test.stdout + test.stderr, encoding="utf-8"
)
print(test.stdout)
print(test.stderr, file=sys.stderr)

if test.returncode != 0:
    raise SystemExit(test.returncode)

coordinates = ["10.7765", "106.6925", "10.7810", "106.7040"]
runs = []

for mode in ("scalar", "vector"):
    print(f"\n=== CHAY {mode.upper()} ===")
    png = OUTPUT / f"astar_{mode}.png"
    json_file = OUTPUT / f"astar_{mode}.json"
    args = python_command(
        "cli_astar.py",
        *coordinates,
        "--mode", mode,
        "--png", str(png),
        "--json", str(json_file),
    )

    elapsed = []
    process = None
    for i in range(5):
        start = time.perf_counter()
        process = subprocess.run(args, cwd=ROOT, text=True,
                                 capture_output=True)
        elapsed.append(time.perf_counter() - start)
        if process.returncode != 0:
            print(process.stdout)
            print(process.stderr, file=sys.stderr)
            raise SystemExit(process.returncode)
        print(f"Lan {i + 1}: {elapsed[-1]:.4f} giay")

    runs.append({
        "mode": mode,
        "run_1_s": elapsed[0],
        "run_2_s": elapsed[1],
        "run_3_s": elapsed[2],
        "run_4_s": elapsed[3],
        "run_5_s": elapsed[4],
        "average_s": sum(elapsed) / len(elapsed),
        "minimum_s": min(elapsed),
    })

    (OUTPUT / f"{mode}_terminal.txt").write_text(
        (process.stdout + process.stderr), encoding="utf-8"
    )

with (OUTPUT / "benchmark.csv").open("w", newline="", encoding="utf-8") as f:
    writer = csv.DictWriter(f, fieldnames=runs[0].keys())
    writer.writeheader()
    writer.writerows(runs)

summary = {
    "platform": info,
    "test_output": json.loads(test.stdout),
    "benchmark": runs,
}
(OUTPUT / "member_summary.json").write_text(
    json.dumps(summary, ensure_ascii=False, indent=2), encoding="utf-8"
)

print("\n=== BENCHMARK ===")
print(json.dumps(runs, ensure_ascii=False, indent=2))
print("\nDa luu tat ca ket qua trong:", OUTPUT)
