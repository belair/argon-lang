use std::io::Read;

fn main() {
    let mut seed = [0_u8; 1];
    std::io::stdin().read_exact(&mut seed).expect("benchmark seed");
    let mut checksum: i64 = seed[0] as i64;
    let limit = checksum * 20 + 20;
    for i in 0_i64..limit {
        for j in 0_i64..limit {
            for k in 0_i64..limit {
                checksum = (checksum * 1_664_525 + i * 101 + j * 17 + k) & 2_147_483_647;
            }
        }
    }
    println!("checksum={}", checksum);
}
