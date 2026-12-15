s=0
for i in range(10_000_000): s+=(i*31+7)%1_000_003
print(f"checksum={s}")
