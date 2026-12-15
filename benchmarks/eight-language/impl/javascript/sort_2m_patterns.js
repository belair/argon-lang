const n=2000000,mod=1000000007;const values=new Float64Array(n);let total=0;
for(let p=0;p<5;p++){for(let i=0;i<n;i++){let x=i;if(p===0)x=(i*48271+12345)%2147483647;else if(p===2)x=n-i;else if(p===3){if(i%1000===0)x=i+1;else if(i%1000===1)x=i-1;}else if(p===4)x=(i*17)%1024;values[i]=x;}
values.sort();let h=0;for(let i=0;i<n;i++){if(i&&values[i-1]>values[i])process.exit(2);h=(h*31+values[i])%mod;}total=(total+h)%mod;}
console.log("checksum="+total);
