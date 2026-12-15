const N: usize = 2_000_000;
fn next_random(state: &mut i64) -> i64 { *state = (*state * 48_271) % 2_147_483_647; *state }
fn main() {
    let mut values = vec![0i64; N];
    let mut total: i64 = 0;
    for pattern in 0..5 {
        let mut state = 1_234_567i64;
        match pattern {
            0 => { for (i,v) in values.iter_mut().enumerate() { *v=i as i64; } for i in (1..N).rev() { let j=(next_random(&mut state)%(i as i64+1)) as usize; values.swap(i,j); } }
            1 => for (i,v) in values.iter_mut().enumerate() { *v=i as i64; },
            2 => for (i,v) in values.iter_mut().enumerate() { *v=(N-i) as i64; },
            3 => { for (i,v) in values.iter_mut().enumerate() { *v=i as i64; } for i in (0..N).step_by(100) { let mut j=i+(next_random(&mut state)%1000) as usize; if j>=N {j=N-1;} values.swap(i,j); } }
            _ => for v in values.iter_mut() { *v=next_random(&mut state)%4096; },
        }
        values.sort_unstable();
        for i in 0..N { if i>0 && values[i-1]>values[i] { std::process::exit(4); } total+=values[i]; }
    }
    println!("checksum={total}");
}
