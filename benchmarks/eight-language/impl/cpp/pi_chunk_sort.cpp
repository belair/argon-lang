#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <vector>
int main() {
    constexpr std::size_t n = 1'000'000;
    std::vector<std::uint32_t> values(n);
    for (auto &value : values) {
        std::uint32_t chunk = 0;
        for (int d = 0; d < 9; ++d) {
            int c = std::getchar();
            if (c < '0' || c > '9') return 3;
            chunk = chunk * 10u + static_cast<std::uint32_t>(c - '0');
        }
        value = chunk;
    }
    std::sort(values.begin(), values.end());
    std::uint64_t checksum = 0;
    for (std::size_t i = 0; i < n; ++i) {
        if (i && values[i - 1] > values[i]) return 4;
        checksum += values[i];
    }
    std::printf("checksum=%llu\n", static_cast<unsigned long long>(checksum));
    return 0;
}
