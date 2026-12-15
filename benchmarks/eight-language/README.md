# Swan vs Rust one-billion-operation nested-loop benchmark

This benchmark compares Swan and Rust on the same GitHub-hosted Ubuntu 24.04 x86_64 runner.

## Single workload

Each implementation performs exactly 1,000 × 1,000 × 1,000 iterations (1,000,000,000 inner-loop operations):

```
checksum = sum((i * 31 + j * 17 + k) % 1009)
for i in 0..999:
  for j in 0..999:
    for k in 0..999:
      checksum += (i * 31 + j * 17 + k) % 1009
```

Both implementations use the same loop bounds, arithmetic, signed 64-bit accumulator and output checksum. The harness verifies that every language returns the same checksum before ranking any result.

## Metrics

- Compilation time: wall-clock time for AOT compilation.
- Runtime: whole-process wall-clock time, including startup and output.
- Memory: minimum and peak process-tree RSS sampled every 5 ms.
- One measured run per language to keep the direct comparison short; runtime is the measured wall-clock time.
- The raw JSON, CSV and Markdown report are uploaded as a GitHub Actions artifact.

Only this workload runs. No sorting, array, counting, or pi-data preparation is performed.
