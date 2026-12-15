package main
import (
    "fmt"
    "sort"
)
const n = 2_000_000
func nextRandom(state *int64) int64 { *state=(*state*48271)%2147483647; return *state }
func main() {
    values:=make([]int64,n)
    var total int64
    for pattern:=0;pattern<5;pattern++ {
        state:=int64(1234567)
        switch pattern {
        case 0:
            for i:=0;i<n;i++ { values[i]=int64(i) }
            for i:=n-1;i>0;i-- { j:=int(nextRandom(&state)%int64(i+1)); values[i],values[j]=values[j],values[i] }
        case 1:
            for i:=0;i<n;i++ { values[i]=int64(i) }
        case 2:
            for i:=0;i<n;i++ { values[i]=int64(n-i) }
        case 3:
            for i:=0;i<n;i++ { values[i]=int64(i) }
            for i:=0;i<n;i+=100 { j:=i+int(nextRandom(&state)%1000); if j>=n {j=n-1}; values[i],values[j]=values[j],values[i] }
        default:
            for i:=0;i<n;i++ { values[i]=nextRandom(&state)%4096 }
        }
        sort.Slice(values,func(i,j int)bool{return values[i]<values[j]})
        for i,v:=range values { if i>0 && values[i-1]>v { panic("sort validation failed") }; total+=v }
    }
    fmt.Printf("checksum=%d\n",total)
}
