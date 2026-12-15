fn main(){let mut s:i64=0; for i in 0i64..1000 {for j in 0i64..1000 {for k in 0i64..1000 {s+=(i*31+j*17+k)%1009;}}} println!("checksum={}",s);}
