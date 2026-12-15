#include <cstdint>
#include <cstdio>
#include <vector>
int main(){std::vector<std::int64_t> values(256);for(int i=0;i<256;i++)values[i]=i;std::int64_t sum=0;for(std::int64_t i=0;i<10000000;i++)sum+=values[(i*31+7)%256];std::printf("checksum=%lld\n",static_cast<long long>(sum));return 0;}