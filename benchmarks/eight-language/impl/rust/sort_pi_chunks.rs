use std::{env,fs};
fn main(){
 const N:usize=1_000_000; const MOD:u64=1_000_000_007;
 let path=env::var("SWAN_BENCH_PI_FILE").unwrap(); let bytes=fs::read(path).unwrap(); assert_eq!(bytes.len(),N*8);
 let mut values:Vec<i64>=bytes.chunks_exact(8).map(|b|i64::from_le_bytes([b[0],b[1],b[2],b[3],b[4],b[5],b[6],b[7]])).collect();
 values.sort_unstable(); let mut h=0u64;
 for i in 0..N {if i>0{assert!(values[i-1]<=values[i]);}h=(h*31+values[i] as u64)%MOD;}
 println!("checksum={}",h);
}