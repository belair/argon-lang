# Seven-language benchmark suite

This suite compares Swan, C, C++, Rust, JavaScript, Python and Go on one GitHub-hosted Ubuntu x86_64 runner. Goose is intentionally excluded.

## Implemented workloads

1. **Array-style indexed arithmetic:** 10,000,000 deterministic index-derived arithmetic updates. This is an arithmetic/index-pattern workload, not a heap-array allocation benchmark.
2. **Nested-loop arithmetic:** 1,000 × 1,000 × 1,000 inner operations with a checked checksum.
3. **Integer counting:** count from 1 through 1,000,000,000 and calculate the checked sum.

Each language implements the same loop bounds, arithmetic and checksum. The harness rejects mismatched checksums and does not rank failed implementations. Large sorting workloads (including pi-derived chunks and repeated 2-million-element sorts) are not included yet: Swan's currently exposed source-level array API does not provide a practical dynamic-capacity constructor for those data sizes. They must not be represented by smaller or semantically different substitutes.

## Metrics

- Compilation time: wall-clock seconds for explicit ahead-of-time compilation of benchmark source. Compiler bootstrap is excluded. Python and JavaScript are N/A for explicit AOT compilation.
- Runtime: whole-process wall-clock seconds, including startup, work, validation and teardown.
- Memory: minimum and peak resident set size (RSS), sampled while the process is alive at 5 ms intervals.
- Three measured repetitions; median runtime. Raw samples and environment metadata are retained.
- Speed difference: (competitor_seconds - Swan_seconds) / competitor_seconds × 100. Positive means Swan is faster; negative means slower.

## Run

The Actions workflow builds Swan and runs the suite on Ubuntu 24.04. Use Actions → Seven-language performance benchmark → Run workflow. Raw result files are uploaded as a 90-day artifact. GitHub-hosted runners are shared virtual machines, so small differences between runs are noise-sensitive.
