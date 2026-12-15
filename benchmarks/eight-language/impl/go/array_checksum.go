package main
import "fmt"
func main(){var s int64; for i:=int64(0);i<10_000_000;i++ {s+=(i*31+7)%1_000_003}; fmt.Printf("checksum=%d\n",s)}
