#!/usr/bin/env python3
"""Seven-language benchmark harness with equivalent checked workloads."""
from __future__ import annotations
import argparse, array, csv, json, math, os, platform, shutil, statistics, subprocess, sys, threading, time
from pathlib import Path

LANGS = {
    "Swan": ("swan", ".swan"),
    "C": ("c", ".c"),
    "C++": ("cpp", ".cpp"),
    "Rust": ("rust", ".rs"),
    "JavaScript": ("javascript", ".js"),
    "Python": ("python", ".py"),
    "Go": ("go", ".go"),
}
WORKLOADS = ("array_checksum", "nested_loop", "count_to_billion",
             "sort_pi_chunks", "sort_2m_patterns")
COMPILE = {
    "Swan": lambda src, exe: [os.environ["SWANC"], "-O3", str(src), "-o", str(exe)],
    "C": lambda src, exe: ["clang", "-O3", "-march=native", str(src), "-o", str(exe)],
    "C++": lambda src, exe: ["clang++", "-O3", "-march=native", "-std=c++20", str(src), "-o", str(exe)],
    "Rust": lambda src, exe: ["rustc", "-O", str(src), "-o", str(exe)],
    "Go": lambda src, exe: ["go", "build", "-trimpath", "-o", str(exe), str(src)],
}
RUN = {
    "JavaScript": lambda src, exe: ["node", str(src)],
    "Python": lambda src, exe: [sys.executable, str(src)],
}

def prepare_pi_chunks(path: Path) -> None:
    """Generate one million exact 9-digit chunks from pi, stored as LE uint64."""
    import gmpy2
    from array import array
    decimal_digits = 9_000_000
    context = gmpy2.get_context()
    previous_precision = context.precision
    try:
        context.precision = math.ceil((decimal_digits + 4) * math.log2(10)) + 128
        digits, exponent, _ = gmpy2.const_pi().digits(10, decimal_digits + 1)
        if exponent != 1 or not digits.startswith("314159265358979323846264338327950288419716939937510"):
            raise RuntimeError("gmpy2 did not return the expected decimal expansion of pi")
        fractional = digits[1:decimal_digits + 1]
        if len(fractional) != decimal_digits:
            raise RuntimeError(f"expected {decimal_digits} pi digits, received {len(fractional)}")
        values = array("Q", (int(fractional[i:i + 9]) for i in range(0, decimal_digits, 9)))
        if values.itemsize != 8:
            raise RuntimeError("host array('Q') is not 64-bit")
        if sys.byteorder != "little":
            values.byteswap()
        path.parent.mkdir(parents=True, exist_ok=True)
        with path.open("wb") as handle:
            values.tofile(handle)
        if path.stat().st_size != 1_000_000 * 8:
            raise RuntimeError("generated pi chunk file has an unexpected size")
    finally:
        context.precision = previous_precision

def timed_compile(command):
    start = time.perf_counter()
    p = subprocess.run(command, capture_output=True, text=True)
    elapsed = time.perf_counter() - start
    if p.returncode:
        raise RuntimeError((p.stdout + p.stderr)[-5000:])
    return elapsed

def measured_run(command, timeout):
    proc = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    rss, stop = [], threading.Event()
    try:
        import psutil
        process = psutil.Process(proc.pid)
        try:
            initial_rss = process.memory_info().rss
            for child in process.children(recursive=True):
                try: initial_rss += child.memory_info().rss
                except psutil.Error: pass
            rss.append(initial_rss / (1024 * 1024))
        except psutil.Error:
            pass
        def sample():
            while not stop.is_set():
                try:
                    total = process.memory_info().rss
                    for child in process.children(recursive=True):
                        try: total += child.memory_info().rss
                        except psutil.Error: pass
                    rss.append(total / (1024 * 1024))
                except psutil.Error:
                    pass
                stop.wait(0.005)
        thread = threading.Thread(target=sample, daemon=True); thread.start()
    except ImportError:
        thread = None
    start = time.perf_counter()
    try:
        stdout, stderr = proc.communicate(timeout=timeout)
    except subprocess.TimeoutExpired:
        proc.kill(); stdout, stderr = proc.communicate()
        raise TimeoutError(f"exceeded {timeout}s")
    finally:
        stop.set()
        if thread: thread.join(timeout=1)
    elapsed = time.perf_counter() - start
    if proc.returncode:
        raise RuntimeError((stdout + stderr)[-5000:])
    if not rss:
        raise RuntimeError("RSS sampling produced no samples; install psutil")
    lines = [line.strip() for line in stdout.splitlines() if line.strip()]
    if len(lines) != 1 or not lines[0].startswith("checksum="):
        raise RuntimeError(f"expected one checksum line, got stdout={stdout!r}")
    return elapsed, min(rss), max(rss), lines[0].split("=", 1)[1]

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--swan-compiler", required=True)
    ap.add_argument("--output", required=True)
    ap.add_argument("--repetitions", type=int, default=3)
    ap.add_argument("--timeout", type=int, default=1800)
    args = ap.parse_args()
    if args.repetitions < 1: ap.error("--repetitions must be positive")
    os.environ["SWANC"] = str(Path(args.swan_compiler).resolve())
    os.environ["SWAN_BENCH_ARRAY_SEED"] = "37"
    root = Path(__file__).resolve().parent
    out = Path(args.output); out.mkdir(parents=True, exist_ok=True)
    os.environ["SWAN_BENCH_PI_FILE"] = str((out / "data" / "pi_chunks.bin").resolve())
    print("[data] generating the 1,000,000 pi-derived chunks", flush=True)
    prepare_pi_chunks(Path(os.environ["SWAN_BENCH_PI_FILE"]))
    print(f"[data] ready: {Path(os.environ['SWAN_BENCH_PI_FILE']).stat().st_size} bytes", flush=True)
    rows, failures, checksums = [], [], {}
    build = out / "build"; build.mkdir(exist_ok=True)

    for workload in WORKLOADS:
        checksums[workload] = {}
        for language, (folder, extension) in LANGS.items():
            source = root / "impl" / folder / (workload + extension)
            if not source.is_file():
                failures.append({"workload": workload, "language": language, "error": f"missing implementation: {source.relative_to(root)}"})
                continue
            executable = build / (folder + "-" + workload)
            compile_seconds = None
            try:
                if language in COMPILE:
                    print(f"[{workload}] {language}: compiling", flush=True)
                    compile_seconds = timed_compile(COMPILE[language](source, executable))
                    command = [str(executable)]
                else:
                    command = RUN[language](source, executable)
                samples = []
                for repetition in range(args.repetitions):
                    print(f"[{workload}] {language}: run {repetition + 1}/{args.repetitions}", flush=True)
                    samples.append(measured_run(command, args.timeout))
                observed = {sample[3] for sample in samples}
                if len(observed) != 1:
                    raise RuntimeError(f"non-deterministic checksum across repetitions: {sorted(observed)}")
                checksum = observed.pop()
                print(f"[{workload}] {language}: checksum={checksum}", flush=True)
                previous = checksums[workload]
                if language == "Swan":
                    previous[language] = checksum
                else:
                    expected = previous.get("Swan")
                    if expected is None:
                        raise RuntimeError("Swan baseline did not complete; cross-language comparison is invalid")
                    if checksum != expected:
                        raise RuntimeError(f"checksum mismatch: expected Swan={expected}, got {language}={checksum}")
                    previous[language] = checksum
                runtimes = [sample[0] for sample in samples]
                mins = [sample[1] for sample in samples]
                peaks = [sample[2] for sample in samples]
                rows.append({
                    "workload": workload, "language": language,
                    "compile_seconds": compile_seconds,
                    "runtime_seconds": statistics.median(runtimes),
                    "min_rss_mb": min(mins), "peak_rss_mb": max(peaks),
                    "status": "ok", "checksum": checksum,
                    "runtime_samples_seconds": runtimes, "min_rss_samples_mb": mins,
                    "peak_rss_samples_mb": peaks,
                })
            except Exception as exc:
                print(f"[{workload}] {language}: FAILED: {exc}", flush=True)
                failures.append({"workload": workload, "language": language, "error": str(exc)})
                rows.append({"workload": workload, "language": language, "compile_seconds": compile_seconds,
                             "runtime_seconds": None, "min_rss_mb": None, "peak_rss_mb": None,
                             "status": "failed", "checksum": None, "error": str(exc)})

    report = ["# Seven-language benchmark results", "",
              f"Host: {platform.platform()} ({platform.machine()}); CPUs: {os.cpu_count()}.",
              f"Repetitions: {args.repetitions}; runtime statistic: median; memory: sampled process-tree RSS.", "",
              "Pi dataset: 1,000,000 consecutive 9-digit chunks from the decimal expansion of pi; data generation is outside timed runs.", ""]
    for workload in WORKLOADS:
        good = [r for r in rows if r["workload"] == workload and r["status"] == "ok"]
        report += [f"## {workload}", ""]
        if len(good) != len(LANGS):
            report += [f"Not ranked: {len(good)}/{len(LANGS)} languages completed and validated.", ""]
        else:
            winner = min(good, key=lambda r: r["runtime_seconds"])
            report += [f"Runtime winner: **{winner['language']}** ({winner['runtime_seconds']:.6f}s).", "",
                       "| Language | Compile (s) | Runtime median (s) | Min RSS (MiB) | Peak RSS (MiB) | Swan vs language |",
                       "|---|---:|---:|---:|---:|---:|"]
            swan = next(r for r in good if r["language"] == "Swan")
            for r in sorted(good, key=lambda x: x["runtime_seconds"]):
                diff = "—" if r["language"] == "Swan" else f"{(r['runtime_seconds']-swan['runtime_seconds'])/r['runtime_seconds']*100:+.2f}%"
                comp = "N/A" if r["compile_seconds"] is None else f"{r['compile_seconds']:.6f}"
                report.append(f"| {r['language']} | {comp} | {r['runtime_seconds']:.6f} | {r['min_rss_mb']:.2f} | {r['peak_rss_mb']:.2f} | {diff} |")
            report.append("")
    if failures:
        report += ["## Failures / missing implementations", ""]
        report += [f"- **{f['workload']} / {f['language']}**: {f['error']}" for f in failures]
        report.append("")
    payload = {
        "suite": "swan-seven-language-v2",
        "host": {"platform": platform.platform(), "machine": platform.machine(), "processor": platform.processor(), "python": sys.version, "cpu_count": os.cpu_count()},
        "languages": list(LANGS), "workloads": list(WORKLOADS), "repetitions": args.repetitions,
        "pi_dataset": {"chunks": 1_000_000, "digits_per_chunk": 9, "decimal_digits": 9_000_000, "format": "little-endian uint64"},
        "results": rows, "failures": failures,
        "status": "complete" if len(rows) == len(LANGS)*len(WORKLOADS) and not failures else "incomplete",
    }
    (out / "results.json").write_text(json.dumps(payload, indent=2) + "\n")
    with (out / "results.csv").open("w", newline="") as handle:
        fields = ["workload","language","compile_seconds","runtime_seconds","min_rss_mb","peak_rss_mb","status","checksum"]
        writer = csv.DictWriter(handle, fieldnames=fields); writer.writeheader()
        writer.writerows({k:r.get(k) for k in fields} for r in rows)
    (out / "report.md").write_text("\n".join(report) + "\n")
    if payload["status"] != "complete":
        raise SystemExit(f"Benchmark incomplete: {len(failures)} implementation failures; see report.md")

if __name__ == "__main__":
    main()
