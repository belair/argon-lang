const fs = require("node:fs");
const input = fs.readFileSync(0);
const n = 1_000_000;
if (input.length !== n * 9) throw new Error(`expected ${n * 9} digits, got ${input.length}`);
const values = new Array(n);
let offset = 0;
for (let i = 0; i < n; i++) {
  let value = 0;
  for (let d = 0; d < 9; d++) {
    const digit = input[offset++] - 48;
    if (digit < 0 || digit > 9) throw new Error("invalid pi digit");
    value = value * 10 + digit;
  }
  values[i] = value;
}
values.sort((a, b) => a - b);
let checksum = 0;
for (let i = 0; i < n; i++) {
  if (i && values[i - 1] > values[i]) throw new Error("sort validation failed");
  checksum += values[i];
}
console.log("checksum=" + checksum);
