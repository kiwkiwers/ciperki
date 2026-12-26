// Chooses the corners of the built-in kits by ear: tries many seeds per drum, listens, keeps the best and writes it into model.js.
const fs=require('fs'),path=require('path'),ck=require('../engine/tests/ck.js'),M=ck.model,file=path.join(__dirname,'model.js');
(async()=>{const e=await ck.load(),hear=f=>{e.put(f);return e.F(e.e.ck_ear(.85),113).slice()};M.CORNERS.length=0;const out=[];
 for(let k=0;k<M.KITS.length;k++){const W=M.KITS[k].wild,aim=M.AIM(W);out.push(M.freshState(k).pads.map((p,j)=>{const C=hear(M.flatEar(p,p.c));let best=null;
  for(let n=0;n<48;n++){const seed=1+k*1000+j*50+n,q=JSON.parse(JSON.stringify(p));M.rollPad(q,W,M.rng(seed));const f=q.v.map(s=>hear(M.flatEar(p,s)));let s=0;f.forEach((a,i)=>{s+=M.heardAlone(a,C,i,W)+.9*Math.min(1,M.apart(a,C)/aim);let m=1;f.forEach((b,l)=>{if(l!==i)m=Math.min(m,M.apart(a,b)/aim)});s+=1.6*m});if(!best||s>best.s)best={s,seed,v:q.v,f}}
  const used=[];best.v.forEach((s,i)=>used.push(M.heardName({s,f:best.f[i]},{s:p.c,f:C},used)));return[best.seed,used.join()]}));console.log(M.KITS[k].n,'done')}
 const s=fs.readFileSync(file,'utf8');fs.writeFileSync(file,s.replace(/^const CORNERS=.*$/m,'const CORNERS='+JSON.stringify(out)+';'))})();
