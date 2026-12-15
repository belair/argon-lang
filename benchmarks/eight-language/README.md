# Seven-language one-billion-operation nested-loop benchmark

This benchmark compares Swan, C, C++, Rust, JavaScript, Python and Go on the same GitHub-hosted Ubuntu 24.04 x86_64 runner. Goose is excluded.

## Single workload

Each implementation performs exactly 1,000 × 1,000 × 1,000 iterations (1,000,000,000 inner-loop operations):

```
checksum = sum((i * 31 + j * 17 + k) % 1009)
for i in 0..999:
  for j in 0..999:
    for k in 0..999:
      checksum += (i * 31 + j * 17 + k) % 1009
```

All implementations use the same loop bounds, arithmetic, signed 64-bit accumulator and output checksum. The harness verifies that every language returns the same checksum before ranking any result.

## Metrics

- Compilation time: wall-clock time for AOT compilation; Python and JavaScript are N/A.
- Runtime: whole-process wall-clock time, including startup and output.
- Memory: minimum and peak process-tree RSS sampled every 5 ms.
- Three measured runs per language; median runtime is reported.
- The raw JSON, CSV and Markdown report are uploaded as a GitHub Actions artifact.

Only this workload runs. No sorting, array, counting, or pi-data preparation is performed.
