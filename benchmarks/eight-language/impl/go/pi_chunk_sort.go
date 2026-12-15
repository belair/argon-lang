package main
import (
    "bufio"
    "fmt"
    "io"
    "os"
    "sort"
)
func main() {
    const n = 1_000_000
    input, err := io.ReadAll(bufio.NewReader(os.Stdin))
    if err != nil || len(input) != n*9 { fmt.Fprintln(os.Stderr, "invalid pi digit input"); os.Exit(3) }
    values := make([]uint32, n)
    offset := 0
    for i := 0; i < n; i++ {
        var value uint32
        for d := 0; d < 9; d++ {
            digit := input[offset] - '0'
            if digit > 9 { os.Exit(3) }
            value = value*10 + uint32(digit)
            offset++
        }
        values[i] = value
    }
    sort.Slice(values, func(i, j int) bool { return values[i] < values[j] })
    var checksum uint64
    for i, value := range values {
        if i > 0 && values[i-1] > value { os.Exit(4) }
        checksum += uint64(value)
    }
    fmt.Printf("checksum=%d\n", checksum)
}
