import os, sys
from array import array
n=1_000_000
with open(os.environ["SWAN_BENCH_PI_FILE"],"rb") as f: raw=f.read()
if len(raw)!=n*8: raise SystemExit(2)
values=array("Q"); values.frombytes(raw)
if sys.byteorder!="little": values.byteswap()
items=list(values); items.sort()
h=0; mod=1_000_000_007
for i,value in enumerate(items):
    if i and items[i-1]>value: raise SystemExit(3)
    h=(h*31+value)%mod
print(f"checksum={h}")
