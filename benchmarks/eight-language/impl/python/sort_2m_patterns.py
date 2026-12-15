n=2_000_000; mod=1_000_000_007; total=0
values=[0]*n
for p in range(5):
    for i in range(n):
        x=i
        if p==0: x=(i*48271+12345)%2147483647
        elif p==2: x=n-i
        elif p==3:
            if i%1000==0: x=i+1
            elif i%1000==1: x=i-1
        elif p==4: x=(i*17)%1024
        values[i]=x
    values.sort(); h=0
    for i,value in enumerate(values):
        if i and values[i-1]>value: raise SystemExit(2)
        h=(h*31+value)%mod
    total=(total+h)%mod
print(f"checksum={total}")
