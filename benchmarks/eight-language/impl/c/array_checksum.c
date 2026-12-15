#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
int main(void){const char *s=getenv("SWAN_BENCH_ARRAY_SEED");int64_t seed=s?strtoll(s,0,10):37;int64_t *values=malloc(256*sizeof(*values));if(!values)return 2;for(int64_t i=0;i<256;i++)values[i]=(i*seed+7)%256;int64_t sum=0;for(int64_t i=0;i<10000000;i++)sum+=values[(i*31+7)%256];printf("checksum=%lld\n",(long long)sum);free(values);return 0;}