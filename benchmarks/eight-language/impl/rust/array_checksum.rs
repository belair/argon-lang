fn main(){let values:Vec<i64>=(0..256).collect(); let mut s:i64=0; for i in 0i64..10_000_000 {s+=values[((i*31+7)%256) as usize];} println!("checksum={}",s);}
