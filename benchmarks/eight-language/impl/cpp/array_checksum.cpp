#include <cstdio>
#include <cstdint>
int main(){int values[256]; for(int i=0;i<256;i++)values[i]=i; int64_t s=0; for(int64_t i=0;i<10000000;i++)s+=values[(i*31+7)%256]; std::printf("checksum=%lld\n",(long long)s);}
