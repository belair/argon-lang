#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
int main(){const char*s=std::getenv("SWAN_BENCH_ARRAY_SEED");std::int64_t seed=s?std::strtoll(s,nullptr,10):37;std::vector<std::int64_t> values(256);for(std::int64_t i=0;i<256;i++)values[i]=(i*seed+7)%256;std::int64_t sum=0;for(std::int64_t i=0;i<10000000;i++)sum+=values[(i*31+7)%256];std::printf("checksum=%lld\n",static_cast<long long>(sum));return 0;}