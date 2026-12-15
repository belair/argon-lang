package main
import("fmt";"sort")
func main(){
 const n=2000000;const mod uint64=1000000007;values:=make([]int64,n);var total uint64
 for p:=0;p<5;p++{for i:=0;i<n;i++{x:=int64(i);switch p{case 0:x=(x*48271+12345)%2147483647;case 2:x=n-int64(i);case 3:if i%1000==0{x++}else if i%1000==1{x--};case 4:x=(x*17)%1024};values[i]=x}
 sort.Slice(values,func(i,j int)bool{return values[i]<values[j]});var h uint64
 for i,v:=range values{if i>0&&values[i-1]>v{panic("sort validation failed")};h=(h*31+uint64(v))%mod};total=(total+h)%mod}
 fmt.Printf("checksum=%d\n",total)
}