#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <vector>
static std::int64_t next_random(std::int64_t &state) { state = (state * 48271) % 2147483647; return state; }
int main() {
    constexpr int n = 2'000'000;
    std::vector<std::int64_t> values(n);
    std::int64_t total = 0;
    for (int pattern = 0; pattern < 5; ++pattern) {
        std::int64_t state = 1234567;
        if (pattern == 0) {
            for (int i=0;i<n;++i) values[i]=i;
            for (int i=n-1;i>0;--i) { int j=static_cast<int>(next_random(state)%(i+1)); std::swap(values[i],values[j]); }
        } else if (pattern == 1) {
            for (int i=0;i<n;++i) values[i]=i;
        } else if (pattern == 2) {
            for (int i=0;i<n;++i) values[i]=n-i;
        } else if (pattern == 3) {
            for (int i=0;i<n;++i) values[i]=i;
            for (int i=0;i<n;i+=100) { int j=i+static_cast<int>(next_random(state)%1000); if(j>=n)j=n-1; std::swap(values[i],values[j]); }
        } else {
            for (int i=0;i<n;++i) values[i]=next_random(state)%4096;
        }
        std::sort(values.begin(),values.end());
        for (int i=0;i<n;++i) { if(i && values[i-1]>values[i]) return 4; total+=values[i]; }
    }
    std::printf("checksum=%lld\n", static_cast<long long>(total));
    return 0;
}
