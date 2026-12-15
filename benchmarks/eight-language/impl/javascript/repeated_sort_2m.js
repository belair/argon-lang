const n = 2_000_000;
const values = new Array(n);
let total = 0;
function nextRandom(state) { state.value = (state.value * 48271) % 2147483647; return state.value; }
for (let pattern = 0; pattern < 5; pattern++) {
  const state = { value: 1234567 };
  if (pattern === 0) {
    for (let i=0;i<n;i++) values[i]=i;
    for (let i=n-1;i>0;i--) { const j=nextRandom(state)%(i+1); [values[i],values[j]]=[values[j],values[i]]; }
  } else if (pattern === 1) {
    for (let i=0;i<n;i++) values[i]=i;
  } else if (pattern === 2) {
    for (let i=0;i<n;i++) values[i]=n-i;
  } else if (pattern === 3) {
    for (let i=0;i<n;i++) values[i]=i;
    for (let i=0;i<n;i+=100) { let j=i+nextRandom(state)%1000; if(j>=n)j=n-1; [values[i],values[j]]=[values[j],values[i]]; }
  } else {
    for (let i=0;i<n;i++) values[i]=nextRandom(state)%4096;
  }
  values.sort((a,b)=>a-b);
  for (let i=0;i<n;i++) { if(i && values[i-1]>values[i]) throw new Error("sort validation failed"); total+=values[i]; }
}
console.log("checksum="+total);
