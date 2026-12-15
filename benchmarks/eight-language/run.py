#!/usr/bin/env python3
"""Seven-language benchmark harness.

Each workload has one source file per language under impl/<language>/<workload>.<ext>.
Programs accept no arguments, perform their workload, and print exactly one
line: checksum=<signed integer>. The checksum is validated across languages
before a result can be ranked.
"""
from __future__ import annotations
import argparse, csv, json, os, platform, shutil, statistics, subprocess, sys, threading, time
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
WORKLOADS = ("array_checksum", "nested_loop", "count_to_billion", "pi_chunk_sort", "repeated_sort_2m")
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

def timed_compile(command):
    start = time.perf_counter()
    p = subprocess.run(command, capture_output=True, text=True)
    elapsed = time.perf_counter() - start
    if p.returncode:
        raise RuntimeError((p.stdout + p.stderr)[-5000:])
    return elapsed

def measured_run(command, timeout, stdin_path=None):
    input_handle = open(stdin_path, "rb") if stdin_path else None
    proc = subprocess.Popen(command, stdin=input_handle, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    rss, stop = [], threading.Event()
    try:
        import psutil
        process = psutil.Process(proc.pid)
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
        if input_handle: input_handle.close()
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
    root = Path(__file__).resolve().parent
    out = Path(args.output); out.mkdir(parents=True, exist_ok=True)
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
                    compile_seconds = timed_compile(COMPILE[language](source, executable))
                    command = [str(executable)]
                else:
                    command = RUN[language](source, executable)
                samples = []
                for _ in range(args.repetitions):
                    input_path = (root.parent.parent / "benchmark-data" / "pi_digits_9m.txt") if workload == "pi_chunk_sort" else None
                    samples.append(measured_run(command, args.timeout, input_path))
                observed = {sample[3] for sample in samples}
                if len(observed) != 1:
                    raise RuntimeError(f"non-deterministic checksum across repetitions: {sorted(observed)}")
                checksum = observed.pop()
                if workload == "pi_chunk_sort":
                    expected_checksum = Path(str(root.parent.parent / "benchmark-data" / "pi_digits_9m.txt") + ".checksum").read_text().strip()
                    if checksum != expected_checksum:
                        raise RuntimeError(f"independent pi checksum mismatch: expected {expected_checksum}, got {checksum}")
                elif workload == "repeated_sort_2m" and checksum != "8004094332906":
                    raise RuntimeError(f"independent repeated-sort checksum mismatch: expected 8004094332906, got {checksum}")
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
                    "runtime_samples_seconds": runtimes,
                    "peak_rss_samples_mb": peaks,
                })
            except Exception as exc:
                failures.append({"workload": workload, "language": language, "error": str(exc)})
                rows.append({"workload": workload, "language": language, "compile_seconds": compile_seconds,
                             "runtime_seconds": None, "min_rss_mb": None, "peak_rss_mb": None,
                             "status": "failed", "checksum": None, "error": str(exc)})

    # Only workloads with all seven validated implementations are eligible for a winner.
    report = ["# Seven-language benchmark results", "",
              f"Host: {platform.platform()} ({platform.machine()}); CPUs: {os.cpu_count()}.",
              f"Repetitions: {args.repetitions}; runtime statistic: median; memory: sampled RSS.", ""]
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
