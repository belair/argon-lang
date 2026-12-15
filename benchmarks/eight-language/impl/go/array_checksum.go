package main
import("fmt";"os";"strconv")
func main(){seed,_:=strconv.ParseInt(os.Getenv("SWAN_BENCH_ARRAY_SEED"),10,64);values:=make([]int64,256);for i:=range values{values[i]=(int64(i)*seed+7)%256};var sum int64;for i:=int64(0);i<10_000_000;i++{sum+=values[(i*31+7)%256]};fmt.Printf("checksum=%d\n",sum)}