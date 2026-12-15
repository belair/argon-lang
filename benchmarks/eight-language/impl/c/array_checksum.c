#include <stdio.h>
#include <stdint.h>
int main(void){int values[256]; for(int i=0;i<256;i++)values[i]=i; int64_t s=0; for(int64_t i=0;i<10000000;i++)s+=values[(i*31+7)%256]; printf("checksum=%lld\n",(long long)s);}
