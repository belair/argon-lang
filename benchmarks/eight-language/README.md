# Seven-language benchmark suite

This suite compares Swan, C, C++, Rust, JavaScript, Python and Go on one GitHub-hosted Ubuntu x86_64 runner. Goose is intentionally excluded. All implementations run on the same machine and use deterministic inputs.

## Workloads

1. Array checksum: 10,000,000 deterministic indexed reads and arithmetic updates.
2. Nested-loop arithmetic: 1,000 × 1,000 × 1,000 inner operations with a checked checksum.
3. Integer counting: count from 1 through 1,000,000,000 and calculate a checked sum.
4. Pi-derived sort: sort 1,000,000 fixed-width integer chunks generated from the decimal expansion of pi.
5. Repeated large sort: sort 2,000,000 deterministic integers five times, with a different input permutation each pass.

The pi workload uses 9-digit chunks, not individual decimal digits (which have only ten possible values and do not exercise a general sort). Every implementation must emit the same validation checksum before timing is accepted.

## Metrics

- Compilation time: wall-clock seconds for explicit ahead-of-time compilation of benchmark source. Compiler bootstrap is excluded. Python and JavaScript are N/A for explicit AOT compilation.
- Runtime: whole-process wall-clock seconds, including startup, input generation, work, validation and teardown.
- Memory: minimum and peak resident set size (RSS), sampled while the process is alive.
- Three measured repetitions; median runtime and peak RSS determine rankings. Raw samples and environment metadata are retained.
- Speed difference: (competitor_seconds - Swan_seconds) / competitor_seconds × 100. Positive means Swan is faster; negative means slower.

Only implementations that complete and pass checksum validation are ranked. Failed, timed-out or unsupported implementations are marked unavailable. No result is inferred or fabricated.

## Run

The Actions workflow builds Swan and runs the suite on Ubuntu 24.04. Use Actions → Seven-language performance benchmark → Run workflow. Raw result files are uploaded as a 90-day artifact. GitHub-hosted runners are shared virtual machines, so small differences between runs are noise-sensitive.
