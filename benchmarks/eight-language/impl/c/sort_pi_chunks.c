#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#define N 1000000
#define MOD UINT64_C(1000000007)
static int compare_i64(const void *a,const void *b){int64_t x=*(const int64_t*)a,y=*(const int64_t*)b;return (x>y)-(x<y);}
int main(void){
 const char *path=getenv("SWAN_BENCH_PI_FILE"); if(!path)return 2;
 FILE *f=fopen(path,"rb"); if(!f)return 3;
 int64_t *v=(int64_t*)malloc((size_t)N*sizeof(*v)); if(!v){fclose(f);return 4;}
 size_t got=fread(v,sizeof(*v),N,f); fclose(f); if(got!=N){free(v);return 5;}
 qsort(v,N,sizeof(*v),compare_i64);
 uint64_t h=0;
 for(size_t i=0;i<N;i++){if(i&&v[i-1]>v[i]){free(v);return 6;}h=(h*31+(uint64_t)v[i])%MOD;}
 printf("checksum=%llu\n",(unsigned long long)h); free(v); return 0;
}