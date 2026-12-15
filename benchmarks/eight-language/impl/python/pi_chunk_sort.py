import sys
data = sys.stdin.buffer.read()
n = 1_000_000
if len(data) != n * 9:
    raise SystemExit(f"expected {n * 9} digits, got {len(data)}")
values = []
for offset in range(0, len(data), 9):
    chunk = data[offset:offset + 9]
    if not chunk.isdigit():
        raise SystemExit("invalid pi digit")
    values.append(int(chunk))
values.sort()
if any(values[i - 1] > values[i] for i in range(1, n)):
    raise SystemExit("sort validation failed")
print("checksum=" + str(sum(values)))
