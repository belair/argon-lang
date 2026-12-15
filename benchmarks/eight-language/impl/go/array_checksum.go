package main
import "fmt"
func main(){values:=make([]int64,256);for i:=range values{values[i]=int64(i)};var sum int64;for i:=int64(0);i<10000000;i++{sum+=values[(i*31+7)%256]};fmt.Printf("checksum=%d\n",sum)}