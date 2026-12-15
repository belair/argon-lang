#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
int main(void){int64_t *values=malloc(256*sizeof(*values));if(!values)return 2;for(int i=0;i<256;i++)values[i]=i;int64_t sum=0;for(int64_t i=0;i<10000000;i++)sum+=values[(i*31+7)%256];printf("checksum=%lld\n",(long long)sum);free(values);return 0;}