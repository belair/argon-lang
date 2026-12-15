package main
import "fmt"
func main(){var s int64; for i:=int64(0);i<1000;i++ {for j:=int64(0);j<1000;j++ {for k:=int64(0);k<1000;k++ {s+=(i*31+j*17+k)%1009}}}; fmt.Printf("checksum=%d\n",s)}
