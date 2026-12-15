# Seven-language benchmark suite

This suite compares Swan, C, C++, Rust, JavaScript, Python and Go on one GitHub-hosted Ubuntu x86_64 runner. Goose is intentionally excluded.

## Implemented workloads

1. **Indexed array reads:** each language initializes the same 256-element integer array and performs 10,000,000 indexed reads using the same deterministic index sequence.
2. **Nested-loop arithmetic:** 1,000 × 1,000 × 1,000 inner operations with a checked checksum.
3. **Integer counting:** count from 1 through 1,000,000,000 and calculate the checked sum.
4. **Pi chunk sorting:** generate the first 9,000,000 decimal digits of pi, group them into 1,000,000 consecutive 9-digit integers (preserving leading zeroes during parsing), and sort the integers in ascending order.
5. **Repeated 2-million-element sorting:** sort five 2,000,000-element datasets: deterministic random permutation, ascending, descending, nearly sorted (sparse 1% swaps), and duplicate-heavy data drawn from 4,096 values. Each language regenerates identical data from the same LCG sequence before sorting.

Each language implements the same loop bounds, arithmetic and checksum. The harness rejects mismatched checksums and does not rank failed implementations. The pi workload is generated once per CI run with mpmath and passed as identical standard input to all seven implementations. Swan uses the runtime's managed dynamic-array allocator and its in-place heapsort; each other language uses its standard/native sort implementation. The repeated sort workload regenerates its inputs in each implementation; it does not read language-specific fixtures. Each implementation validates ascending order and contributes the same aggregate checksum.

## Metrics

- Compilation time: wall-clock seconds for explicit ahead-of-time compilation of benchmark source. Compiler bootstrap is excluded. Python and JavaScript are N/A for explicit AOT compilation.
- Runtime: whole-process wall-clock seconds, including startup, work, validation and teardown.
- Memory: minimum and peak resident set size (RSS), sampled while the process is alive at 5 ms intervals.
- Three measured repetitions; median runtime. Raw samples and environment metadata are retained.
- Speed difference: (competitor_seconds - Swan_seconds) / competitor_seconds × 100. Positive means Swan is faster; negative means slower.

## Run

The Actions workflow builds Swan and runs the suite on Ubuntu 24.04. Use Actions → Seven-language performance benchmark → Run workflow. Raw result files are uploaded as a 90-day artifact. GitHub-hosted runners are shared virtual machines, so small differences between runs are noise-sensitive.
