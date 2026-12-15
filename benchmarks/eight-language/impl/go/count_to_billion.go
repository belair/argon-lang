package main
import "fmt"
func main(){var s int64; for i:=int64(1);i<=1_000_000_000;i++ {s+=i}; fmt.Printf("checksum=%d\n",s)}
