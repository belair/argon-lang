fn main(){
 const N:usize=2_000_000;const MOD:u64=1_000_000_007;let mut v=vec![0i64;N];let mut total=0u64;
 for p in 0..5{for i in 0..N{let x=i as i64;v[i]=match p{0=>(x*48271+12345)%2147483647,1=>x,2=>N as i64-x,3=>if i%1000==0{x+1}else if i%1000==1{x-1}else{x},_ =>(x*17)%1024};}
 v.sort_unstable();let mut h=0u64;for i in 0..N{if i>0{assert!(v[i-1]<=v[i]);}h=(h*31+v[i] as u64)%MOD;}total=(total+h)%MOD;}
 println!("checksum={}",total);
}