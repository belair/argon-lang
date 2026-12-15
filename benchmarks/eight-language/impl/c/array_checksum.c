#include <stdio.h>
#include <stdint.h>
int main(void){ int64_t s=0; for(int64_t i=0;i<10000000;i++) s+=(i*31+7)%1000003; printf("checksum=%lld\n",(long long)s); }
