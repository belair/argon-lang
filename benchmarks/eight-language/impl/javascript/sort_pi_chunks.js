const fs=require("fs"); const n=1000000, mod=1000000007;
const bytes=fs.readFileSync(process.env.SWAN_BENCH_PI_FILE); if(bytes.length!==n*8)process.exit(2);
const values=new Float64Array(n); for(let i=0;i<n;i++)values[i]=Number(bytes.readBigUInt64LE(i*8));
values.sort(); let h=0;
for(let i=0;i<n;i++){if(i&&values[i-1]>values[i])process.exit(3);h=(h*31+values[i])%mod;}
console.log("checksum="+h);
