#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#define N 2000000
#define MOD UINT64_C(1000000007)
static int cmp(const void*a,const void*b){int64_t x=*(const int64_t*)a,y=*(const int64_t*)b;return (x>y)-(x<y);}
int main(void){
 int64_t *v=malloc((size_t)N*sizeof(*v));if(!v)return 2;uint64_t total=0;
 for(int p=0;p<5;p++){
  for(int64_t i=0;i<N;i++){int64_t x=i;
   if(p==0)x=(i*48271+12345)%2147483647;
   else if(p==1)x=i;
   else if(p==2)x=N-i;
   else if(p==3){if(i%1000==0)x=i+1;else if(i%1000==1)x=i-1;}
   else x=(i*17)%1024;
   v[i]=x;
  }
  qsort(v,N,sizeof(*v),cmp);uint64_t h=0;
  for(int i=0;i<N;i++){if(i&&v[i-1]>v[i]){free(v);return 3;}h=(h*31+(uint64_t)v[i])%MOD;}
  total=(total+h)%MOD;
 }
 printf("checksum=%llu\n",(unsigned long long)total);free(v);return 0;
}