# Eight-language benchmark suite

This suite compares Swan, Goose, C, C++, Rust, JavaScript, Python and Go on one GitHub-hosted Ubuntu x86_64 runner. All languages see the same machine, kernel and deterministic input fixtures.

## Workloads

1. Array checksum: 10,000,000 deterministic indexed reads and arithmetic updates.
2. Nested-loop arithmetic: 1,000 × 1,000 × 1,000 inner operations with a checked checksum.
3. Integer counting: count from 1 through 1,000,000,000 and calculate a checked sum.
4. Pi-derived sort: sort 1,000,000 fixed-width integer chunks generated from the decimal expansion of pi.
5. Repeated large sort: sort 2,000,000 deterministic integers five times, with a different input permutation each pass.

The pi workload uses 9-digit chunks, not individual decimal digits (which have only ten possible values and do not exercise a general sort). Every implementation must emit the same validation checksum before timing is accepted.

## Metrics and interpretation

- Compilation time: wall-clock seconds for the benchmark source's explicit ahead-of-time compile/build command. Compiler bootstrap time is excluded. Python and JavaScript have no explicit AOT compile step and are marked N/A, not misleadingly reported as zero.
- Runtime: whole-process wall-clock seconds, including process startup, input generation, work, validation and teardown.
- Memory: minimum and peak resident set size (RSS), sampled while the process is alive. This is physical resident memory, not virtual address-space reservation.
- Three measured repetitions are recorded; median runtime and peak RSS are used for ranking. Raw samples and environment metadata are retained as JSON.

The report computes speed difference as (competitor_seconds - Swan_seconds) / competitor_seconds × 100. Positive means Swan is faster; negative means Swan is slower. A language is ranked only when it completed the workload and passed checksum validation. Failed, timed-out or unsupported implementations are unavailable.

## Run

The GitHub Actions workflow builds both language compilers from their public repositories and runs the suite on Ubuntu 24.04. Use Actions → Eight-language performance benchmark → Run workflow to launch it manually. Raw JSON, CSV and Markdown reports are uploaded as a 90-day artifact.

Do not compare runs from different runner images as controlled hardware experiments. GitHub-hosted runners are shared virtual machines; small differences are noise-sensitive.