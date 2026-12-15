#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
int main(){
 constexpr std::size_t n=1000000; constexpr std::uint64_t mod=1000000007ULL;
 const char* path=std::getenv("SWAN_BENCH_PI_FILE"); if(!path)return 2;
 FILE* f=std::fopen(path,"rb"); if(!f)return 3;
 std::vector<std::int64_t> v(n); const auto got=std::fread(v.data(),sizeof(v[0]),n,f); std::fclose(f); if(got!=n)return 4;
 std::sort(v.begin(),v.end()); std::uint64_t h=0;
 for(std::size_t i=0;i<n;i++){if(i&&v[i-1]>v[i])return 5;h=(h*31+static_cast<std::uint64_t>(v[i]))%mod;}
 std::printf("checksum=%llu\n",static_cast<unsigned long long>(h)); return 0;
}