package main
import "fmt"
func main(){var values [256]int64; for i:=range values {values[i]=int64(i)}; var s int64; for i:=int64(0);i<10_000_000;i++ {s+=values[(i*31+7)%256]}; fmt.Printf("checksum=%d\n",s)}
