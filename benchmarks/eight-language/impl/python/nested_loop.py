s=0
for i in range(1000):
 for j in range(1000):
  for k in range(1000): s+=(i*31+j*17+k)%1009
print(f"checksum={s}")
