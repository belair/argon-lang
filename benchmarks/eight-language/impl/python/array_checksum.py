import os
seed=int(os.environ["SWAN_BENCH_ARRAY_SEED"])
values=[(i*seed+7)%256 for i in range(256)]
s=0
for i in range(10_000_000): s+=values[(i*31+7)%256]
print(f"checksum={s}")
