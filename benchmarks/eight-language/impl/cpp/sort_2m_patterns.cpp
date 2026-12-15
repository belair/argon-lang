#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <vector>
int main(){
 constexpr std::int64_t n=2000000;constexpr std::uint64_t mod=1000000007ULL;
 std::vector<std::int64_t> v(n);std::uint64_t total=0;
 for(int p=0;p<5;p++){
  for(std::int64_t i=0;i<n;i++){std::int64_t x=i;
   if(p==0)x=(i*48271+12345)%2147483647;
   else if(p==2)x=n-i;
   else if(p==3){if(i%1000==0)x=i+1;else if(i%1000==1)x=i-1;}
   else if(p==4)x=(i*17)%1024;
   v[i]=x;
  }
  std::sort(v.begin(),v.end());std::uint64_t h=0;
  for(std::size_t i=0;i<v.size();i++){if(i&&v[i-1]>v[i])return 2;h=(h*31+static_cast<std::uint64_t>(v[i]))%mod;}
  total=(total+h)%mod;
 }
 std::printf("checksum=%llu\n",static_cast<unsigned long long>(total));return 0;
}