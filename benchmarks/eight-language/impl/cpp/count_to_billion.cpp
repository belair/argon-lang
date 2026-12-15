#include <cstdio>
#include <cstdint>
int main(){int64_t s=0; for(int64_t i=1;i<=1000000000;i++)s+=i; std::printf("checksum=%lld\n",(long long)s);}
