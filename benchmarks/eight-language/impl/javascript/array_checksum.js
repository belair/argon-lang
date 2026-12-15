const values=Array.from({length:256},(_,i)=>i); let s=0; for(let i=0;i<10_000_000;i++)s+=values[(i*31+7)%256]; console.log("checksum="+s);
