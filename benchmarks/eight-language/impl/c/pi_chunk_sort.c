#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#define N 1000000
static int compare_u32(const void *a, const void *b) {
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return (x > y) - (x < y);
}
int main(void) {
    uint32_t *values = malloc((size_t)N * sizeof(*values));
    if (!values) return 2;
    for (int i = 0; i < N; ++i) {
        uint32_t chunk = 0;
        for (int d = 0; d < 9; ++d) {
            int c = getchar_unlocked();
            if (c < '0' || c > '9') { fprintf(stderr, "invalid pi digit at chunk %d\n", i); free(values); return 3; }
            chunk = chunk * 10u + (uint32_t)(c - '0');
        }
        values[i] = chunk;
    }
    qsort(values, N, sizeof(*values), compare_u32);
    uint64_t checksum = 0;
    for (int i = 0; i < N; ++i) {
        if (i && values[i - 1] > values[i]) { free(values); return 4; }
        checksum += values[i];
    }
    printf("checksum=%llu\n", (unsigned long long)checksum);
    free(values);
    return 0;
}
