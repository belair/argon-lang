#include <stdio.h>
#include <stdint.h>
int main(void){int64_t s=0; for(int i=0;i<1000;i++)for(int j=0;j<1000;j++)for(int k=0;k<1000;k++)s+=(i*31+j*17+k)%1009; printf("checksum=%lld\n",(long long)s);}
