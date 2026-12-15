N = 2_000_000
def next_random(state):
    state[0] = (state[0] * 48271) % 2147483647
    return state[0]
values = [0] * N
total = 0
for pattern in range(5):
    state = [1234567]
    if pattern == 0:
        values[:] = range(N)
        for i in range(N - 1, 0, -1):
            j = next_random(state) % (i + 1)
            values[i], values[j] = values[j], values[i]
    elif pattern == 1:
        values[:] = range(N)
    elif pattern == 2:
        values[:] = range(N, 0, -1)
    elif pattern == 3:
        values[:] = range(N)
        for i in range(0, N, 100):
            j = i + next_random(state) % 1000
            if j >= N: j = N - 1
            values[i], values[j] = values[j], values[i]
    else:
        for i in range(N):
            values[i] = next_random(state) % 4096
    values.sort()
    if any(values[i - 1] > values[i] for i in range(1, N)):
        raise SystemExit("sort validation failed")
    total += sum(values)
print("checksum=" + str(total))
