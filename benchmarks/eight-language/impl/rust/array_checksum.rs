fn main(){let mut s:i64=0; for i in 0i64..10_000_000 {s+=(i*31+7)%1_000_003;} println!("checksum={}",s);}
