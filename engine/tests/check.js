// node engine/tests/check.js : plays every kit through the engine and checks what comes out
const ck=require('./ck.js'),M=ck.model,dB=v=>20*Math.log10(v+1e-9),r1=v=>Math.round(v*10)/10;let bad=0;const ok=(name,pass,info)=>{if(!pass)bad++;console.log(pass?'ok  ':'FAIL',name,info)};
const energy=(x,a,b)=>{let s=0;for(let i=a;i<b;i++)s+=x[i]*x[i];return Math.sqrt(s/(b-a))};
const above=(x,sr,fc)=>{let y=0,a=1-Math.exp(-2*Math.PI*fc/sr),h=0,t=0;for(const v of x){y+=(v-y)*a;h+=(v-y)**2;t+=v*v}return h/t};
(async()=>{const e=await ck.load();
 for(let k=0;k<M.KITS.length;k++){const s=M.freshState(k);e.init();e.state(s);e.e.ck_preview(1);const o=e.run(8,{playing:true,bpm:s.bpm}),z=o.L?o:{L:o[0],R:o[1]},a=ck.stats(z.L,48000),n=e.hits().length;ok(`kit ${k} ${M.KITS[k].n||''}`,!a.bad&&a.pk<1&&a.pk>.2,`peak ${r1(dB(a.pk))} dB, level ${r1(dB(energy(z.L,0,z.L.length)))} dB, dc ${dB(Math.abs(z.L.reduce((p,q)=>p+q,0)/z.L.length)).toFixed(0)} dB`)}
 const play=(f,g=[{t:.05,i:0}],sec=1.2)=>{const s=M.freshState(0);s.rep=true;f(s);e.init();e.state(s);const q=g.slice(),o=e.run(sec,{block:64,at:t=>{while(q.length&&q[0].t<=t){const h=q.shift();e.e.ck_hit(h.i,.9)}}});return o.L||o[0]};
 const names=M.freshState(0).pads.map(p=>p.name);const open=names.findIndex(n=>/Open|Cymbal/.test(n)),kick=names.findIndex(n=>/Kick/.test(n));
 const mk=d=>s=>{s.duck=d;s.dpad=kick;s.pads[kick].lvl=0};const A=play(mk(0),[{t:.05,i:open},{t:.2,i:kick}]),B=play(mk(1),[{t:.05,i:open},{t:.2,i:kick}]);const w=(x,a,b)=>energy(x,a*48000|0,b*48000|0);
 ok('duck dips the others',dB(w(B,.21,.25))-dB(w(A,.21,.25))<-6,`during the kick ${r1(dB(w(B,.21,.25))-dB(w(A,.21,.25)))} dB, 0.5 s later ${r1(dB(w(B,.7,.9))-dB(w(A,.7,.9)))} dB`);
 const D=[0,.5,1].map(d=>play(s=>{s.dust=d},[{t:.05,i:open},{t:.3,i:kick}]));ok('dust darkens and stays level',above(D[2],48000,9000)<above(D[0],48000,9000)*.6,D.map(x=>`above 9k ${(100*above(x,48000,9000)).toFixed(1)}% at ${r1(dB(energy(x,0,x.length)))} dB`).join(' | '));
 for(const sr of [44100,96000]){const s=M.freshState(0);e.init(sr);e.state(s);e.e.ck_preview(1);const o=e.run(4,{playing:true,bpm:s.bpm}),a=ck.stats(o.L||o[0],sr);ok(`${sr} Hz`,!a.bad&&a.pk<1&&a.pk>.2,`peak ${r1(dB(a.pk))} dB`)}
 console.log(bad?`${bad} failed`:'all passed');process.exit(bad?1:0)})();
