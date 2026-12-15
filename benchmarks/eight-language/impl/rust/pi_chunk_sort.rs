use std::io::{self, Read};
fn main() {
    const N: usize = 1_000_000;
    let mut input = Vec::new();
    io::stdin().read_to_end(&mut input).unwrap();
    if input.len() != N * 9 { eprintln!("expected {} digits, got {}", N * 9, input.len()); std::process::exit(3); }
    let mut values = Vec::with_capacity(N);
    for chunk in input.chunks_exact(9) {
        let mut value = 0u32;
        for &digit in chunk {
            if !digit.is_ascii_digit() { std::process::exit(3); }
            value = value * 10 + u32::from(digit - b'0');
        }
        values.push(value);
    }
    values.sort_unstable();
    if values.windows(2).any(|pair| pair[0] > pair[1]) { std::process::exit(4); }
    let checksum: u64 = values.iter().map(|&value| u64::from(value)).sum();
    println!("checksum={checksum}");
}
