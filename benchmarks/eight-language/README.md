# Seven-language benchmark suite

This suite compares Swan, C, C++, Rust, JavaScript, Python and Go on one GitHub-hosted Ubuntu 24.04 x86_64 runner. Goose is intentionally excluded.

## Workloads

1. **Indexed array reads:** each language allocates a 256-element integer array and performs 10,000,000 deterministic indexed reads.
2. **Nested-loop arithmetic:** 1,000 × 1,000 × 1,000 inner operations with a checked checksum.
3. **Integer counting:** count from 1 through 1,000,000,000 and calculate the checked sum.
4. **Pi-derived sorting:** sort 1,000,000 consecutive 9-digit chunks taken from the decimal expansion of pi (9,000,000 fractional digits total).
5. **Repeated 2-million-element sorting:** sort five 2,000,000-element inputs: deterministic pseudo-random, ascending, descending, nearly sorted (adjacent swaps every 1,000 elements), and duplicate-heavy (1,024 distinct values).

All languages receive identical data and use their conventional in-place sorting implementation (Swan heapsort, C qsort, C++ std::sort, Rust sort_unstable, JavaScript typed-array sort, Python list sort, and Go sort.Slice). The pi dataset is generated once before timing with gmpy2 and is loaded from the same little-endian 64-bit binary file by every implementation. Dataset generation is excluded from compile/runtime measurements; file loading, allocation, sorting, validation and teardown are included in runtime.

Every implementation prints one deterministic checksum. The harness rejects checksum mismatches and failed sorted-order validation; a workload is ranked only when all seven languages pass.

## Metrics

- Compilation time: wall-clock seconds for explicit ahead-of-time compilation of benchmark source. Compiler bootstrap is excluded. Python and JavaScript are N/A for explicit AOT compilation.
- Runtime: whole-process wall-clock seconds, including startup, input loading, work, validation and teardown.
- Memory: minimum and peak resident set size (RSS) of the process tree, sampled at 5 ms intervals.
- Three measured repetitions; median runtime. Raw samples and host metadata are retained.
- Speed difference: (competitor_seconds - Swan_seconds) / competitor_seconds × 100. Positive means Swan is faster; negative means slower.

## Run

The Actions workflow builds Swan and runs all five workloads on Ubuntu 24.04. Raw JSON, CSV, Markdown report and the generated pi input are uploaded as a 90-day artifact. GitHub-hosted runners are shared virtual machines, so small differences between runs are noise-sensitive.
