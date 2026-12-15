package main
import("encoding/binary";"fmt";"os";"sort")
func main(){
 const n=1000000;const mod uint64=1000000007
 raw,err:=os.ReadFile(os.Getenv("SWAN_BENCH_PI_FILE"));if err!=nil||len(raw)!=n*8{panic("invalid pi input")}
 values:=make([]int64,n);for i:=0;i<n;i++{values[i]=int64(binary.LittleEndian.Uint64(raw[i*8:]))}
 sort.Slice(values,func(i,j int)bool{return values[i]<values[j]})
 var h uint64;for i,v:=range values{if i>0&&values[i-1]>v{panic("sort validation failed")};h=(h*31+uint64(v))%mod}
 fmt.Printf("checksum=%d\n",h)
}