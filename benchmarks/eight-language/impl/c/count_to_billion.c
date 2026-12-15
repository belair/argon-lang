#include <stdio.h>
#include <stdint.h>
int main(void){int64_t s=0; for(int64_t i=1;i<=1000000000;i++)s+=i; printf("checksum=%lld\n",(long long)s);}
