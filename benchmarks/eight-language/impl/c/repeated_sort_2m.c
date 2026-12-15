#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#define N 2000000
static int compare_int(const void *a, const void *b) {
    int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return (x > y) - (x < y);
}
static int64_t next_random(int64_t *state) { *state = (*state * 48271) % 2147483647; return *state; }
int main(void) {
    int64_t *values = malloc((size_t)N * sizeof(*values));
    if (!values) return 2;
    int64_t total = 0;
    for (int pattern = 0; pattern < 5; ++pattern) {
        int64_t state = 1234567;
        if (pattern == 0) {
            for (int i = 0; i < N; ++i) values[i] = i;
            for (int i = N - 1; i > 0; --i) { int j = (int)(next_random(&state) % (i + 1)); int64_t t=values[i]; values[i]=values[j]; values[j]=t; }
        } else if (pattern == 1) {
            for (int i = 0; i < N; ++i) values[i] = i;
        } else if (pattern == 2) {
            for (int i = 0; i < N; ++i) values[i] = N - i;
        } else if (pattern == 3) {
            for (int i = 0; i < N; ++i) values[i] = i;
            for (int i = 0; i < N; i += 100) { int j=i+(int)(next_random(&state)%1000); if(j>=N)j=N-1; int64_t t=values[i];values[i]=values[j];values[j]=t; }
        } else {
            for (int i = 0; i < N; ++i) values[i] = next_random(&state) % 4096;
        }
        qsort(values, N, sizeof(*values), compare_int);
        for (int i = 0; i < N; ++i) { if (i && values[i-1] > values[i]) { free(values); return 4; } total += values[i]; }
    }
    printf("checksum=%lld\n", (long long)total);
    free(values);
    return 0;
}
