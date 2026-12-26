// node engine/tests/check.js : plays every kit through the engine and checks what comes out
const ck=require('./ck.js'),M=ck.model,dB=v=>20*Math.log10(v+1e-9),r1=v=>Math.round(v*10)/10;let bad=0;const ok=(name,pass,info='')=>{if(!pass)bad++;console.log(pass?'ok  ':'FAIL',name,info)};
const SR=48000,energy=(x,a,b)=>{let s=0;for(let i=a;i<b;i++)s+=x[i]*x[i];return Math.sqrt(s/(b-a))},w=(x,a,b)=>dB(energy(x,a*SR|0,b*SR|0));
const above=(x,sr,fc)=>{let y=0,a=1-Math.exp(-2*Math.PI*fc/sr),h=0,t=0;for(const v of x){y+=(v-y)*a;h+=(v-y)**2;t+=v*v}return h/t};
const jump=x=>{let m=0;for(let i=2;i<x.length;i++)m=Math.max(m,Math.abs(x[i]-2*x[i-1]+x[i-2]));return m};
(async()=>{const e=await ck.load(),X=e.e;
 for(let k=0;k<M.KITS.length;k++){const s=M.freshState(k);e.init();e.state(s);X.ck_preview(1);const[L]=e.run(8,{playing:true,bpm:s.bpm}),a=ck.stats(L,SR);ok(`kit ${k} ${M.KITS[k].n}`,!a.bad&&a.pk<1&&a.pk>.2,`peak ${r1(dB(a.pk))} dB, level ${r1(w(L,0,8))} dB, dc ${dB(Math.abs(L.reduce((p,q)=>p+q,0)/L.length)).toFixed(0)} dB`)}
 const names=M.freshState(0).pads.map(p=>p.name),at=n=>names.indexOf(n),kick=at('Kick'),open=at('Open'),snare=at('Snare');
 // ev: [time, what, ...]; hit(pad, velocity, held), off(pad), or any function
 const play=(f,ev=[[.05,'hit',kick]],sec=1.2,opt={})=>{const s=M.freshState(0);s.rep=true;s.air=0;s.pads.forEach(p=>{p.sc=0;p.mods=[]});f(s);e.init();e.state(s);X.ck_preview(0);while(X.ck_pop());const q=ev.slice();const o=e.run(sec,{block:32,...opt,at:t=>{while(q.length&&q[0][0]<=t+1e-6){const[,k,a,b,c]=q.shift();if(k==='hit')X.ck_hit(a,b??.9,c??0);else if(k==='off')X.ck_off(a);else k()}}});return opt.sum?o[0].map((v,i)=>(v+o[1][i])*.7):o[0]};
 const mk=d=>s=>{s.duck=d;s.dpad=kick;s.pads[kick].lvl=0},E2=[[.05,'hit',open],[.2,'hit',kick]],A=play(mk(0),E2),B=play(mk(1),E2);
 ok('duck dips the others',w(B,.21,.25)-w(A,.21,.25)<-6,`during the kick ${r1(w(B,.21,.25)-w(A,.21,.25))} dB, 0.5 s later ${r1(w(B,.7,.9)-w(A,.7,.9))} dB`);
 const D=[0,.5,1].map(d=>play(s=>{s.dust=d},[[.05,'hit',open],[.3,'hit',kick]]));ok('dust darkens and stays level',above(D[2],SR,9000)<above(D[0],SR,9000)*.6,D.map(x=>`above 9k ${(100*above(x,SR,9000)).toFixed(1)}% at ${r1(dB(energy(x,0,x.length)))} dB`).join(' | '));
 // note length
 const G=play(s=>{s.pads[open].note.gate=true},[[.05,'hit',open,.9,1],[.2,'off',open]]),G0=play(()=>{},[[.05,'hit',open,.9,1],[.2,'off',open]]);ok('a short note cuts the drum',w(G,.3,.4)<-75&&w(G0,.3,.4)>-60&&jump(G)<jump(G0)*1.05,`0.1 s after release ${r1(w(G,.3,.4))} dB, without ${r1(w(G0,.3,.4))} dB`);
 // rolls
 const times=()=>{const o=[];while(X.ck_pop())o.push(Array.from(e.F(X.ck_info(),100)));return o};
 let L=play(s=>{Object.assign(s.pads[snare].note,{rolls:-1,rate:5});s.pads[snare].lvl=.7},[[.05,'hit',snare,.9,1],[1.05,'off',snare]],2),n=times().length;ok('a held roll repeats until release',n===16||n===17,`${n} hits in one second of 1/32 at 120 bpm`);
 play(s=>{Object.assign(s.pads[snare].note,{rolls:12,rate:3,acc:.6,pit:.5,lev:-.4})},[[.05,'hit',snare]],2);let h=times();ok('a counted roll stops and fades',h.length===12&&h[11][1]<h[0][1]*.5,`${h.length} hits, velocity ${h[0][1].toFixed(2)} to ${h[11][1].toFixed(2)}`);
 // backwards
 const rev=(b,p,len=3)=>play(s=>{Object.assign(s.pads[p].note,{back:b,len})},[[.05,'hit',p]],1.6);
 for(const p of[kick,snare,open]){const R1=rev(1,p),R2=rev(2,p),F=play(()=>{},[[.05,'hit',p]],1.6),end=.55;const a=ck.stats(R1,SR);ok(`${names[p]} backwards swells and stops`,!a.bad&&w(R1,end-.03,end)>w(R1,end-.4,end-.35)+3&&w(R1,end+.02,end+.1)<w(R1,end-.03,end)-35,`${[.4,.2,.1,.03].map(t=>r1(w(R1,end-t,end-t+.03))).join(' ')} then ${r1(w(R1,end+.02,end+.1))} dB; forward ${r1(w(F,.05,.08))} dB`);
  ok(`${names[p]} swell leads into the hit`,Math.abs(w(R2,end,end+.05)-w(F,.05,.1))<4,`hit ${r1(w(R2,end,end+.05))} dB, plain ${r1(w(F,.05,.1))} dB`)}
 { // the swell should be the forward hit mirrored in time
  const env=x=>{const o=[];for(let i=0;i+480<=x.length;i+=480)o.push(dB(energy(x,i,i+480)));return o};const F=env(play(()=>{},[[0,'hit',snare]],.5)),R=env(rev(1,snare).slice(.05*SR,.55*SR)).reverse();let d=0;for(let i=1;i<30;i++)d+=Math.abs(F[i]-R[i])/29;ok('backwards mirrors the forward decay',d<6,`average difference ${r1(d)} dB`)}
 // filter
 const noise=f=>play(s=>{s.pads[open].flt=f},[[.05,'hit',open]],.6),f0=noise(0);ok('filter closes to the left and opens to the right',w(noise(-.7),.05,.3)<w(f0,.05,.3)-20&&above(noise(.8),SR,6000)>above(f0,SR,6000),`centre ${r1(w(f0,.05,.3))}, left ${r1(w(noise(-.7),.05,.3))}, right ${r1(w(noise(.8),.05,.3))} dB`);
 {const m=play(s=>{s.pads[kick].res=.95;s.pads[kick].mods=[{s:0,d:'flt',a:1}];s.src[0].rate=6},[[.05,'hit',kick],[.3,'hit',kick]],1),a=ck.stats(m,SR);ok('a fast resonant sweep stays under control',!a.bad&&a.pk<1,`peak ${r1(dB(a.pk))} dB`)}
 // echo
 const Ec=play(s=>{s.pads[snare].echo=.6;s.pads[snare].echoT=4},[[.05,'hit',snare]],2,{sum:1}),sp=[.3,.55,.8].map(t=>w(Ec,t,t+.06)),gp=w(Ec,.5,.54);ok('echo repeats on the grid and fades',sp[0]>gp+8&&sp[0]>sp[1]+2&&sp[1]>sp[2]+2,`repeats ${sp.map(r1).join(', ')} dB, between ${r1(gp)} dB`);
 // controllers
 const pitch=x=>{let c=0,a=0,b=0;for(let i=0.15*SR|0;i<.5*SR;i++)if(x[i-1]<0&&x[i]>=0){if(!c)a=i;b=i;c++}return(c-1)/(b-a)*SR};const b=v=>pitch(play(s=>{s.pads[1].click=0;Object.assign(s.pads[1].tw,{body:-1,air:-1,smack:-1,click:-1});s.pads[1].c.hb=0;s.bend=12},[[.05,'hit',1],[.06,()=>X.ck_bend(v)]],.6)),b0=b(0),b1=b(1);ok('pitch bend moves by its range',Math.abs(b1/b0-2)<.12,`${r1(b0)} to ${r1(b1)} Hz`);
 {const p=v=>play(s=>{s.pads[open].mods=[{s:7,d:'y',a:-1},{s:8,d:'echo',a:.7}]},[[.05,'hit',open,.9,1],[.1,()=>{X.ck_press(-1,v);X.ck_wheel(v)}]],1);const x=p(0),y=p(1);let d=0;for(let i=0;i<x.length;i++)d+=(x[i]-y[i])**2;X.ck_meters();ok('pressure and mod wheel reach the sound',dB(Math.sqrt(d/x.length))>-50&&e.F(X.ck_info(),40)[18]>.9,`difference ${r1(dB(Math.sqrt(d/x.length)))} dB`)}
 // repeatable
 {const go=()=>{const s=M.freshState(5);s.rep=true;Object.assign(s.pads[2].note,{rolls:3,rate:6});s.pads[7].echo=.5;e.init();e.state(s);X.ck_preview(1);return e.run(4,{playing:true,bpm:176})[0]},a=go(),c=go();let d=0;for(let i=0;i<a.length;i++)d+=(a[i]-c[i])**2;ok('same every time',dB(Math.sqrt(d/a.length))<-90,`difference ${dB(Math.sqrt(d/a.length)).toFixed(0)} dB`)}
 // a found piece of a recording plays
 {e.init();e.state(M.freshState(0));X.ck_preview(0);const t=new Float32Array(4000).map((_,i)=>.5*Math.sin(i*.1));e.put(t);X.ck_snip(4000,24000,0,4000);const[l]=e.run(.4);ok('recorded pieces can be heard',w(l,.02,.15)>-14&&w(l,.25,.4)<-80,`${r1(w(l,.02,.15))} dB`)}
 { // every ingredient, every effect, soft and hard, forward and backward: finite and in range
  let worst=0,broken=[],quiet=[];for(let tx=0;tx<8;tx++)for(let bk=0;bk<4;bk++)for(const v of[.15,1])for(const back of[0,2]){const x=play(s=>{const p=s.pads[snare];M.choose(p,'tx',tx);M.choose(p,'bk',bk);p.note.back=back;p.note.len=2;p.c.sh=bk?0:.8;p.c.w=.7;p.c.hb=1},[[.05,'hit',snare,v]],1),a=ck.stats(x,SR);worst=Math.max(worst,a.pk);if(a.bad)broken.push(tx+'/'+bk);if(a.rms<(v<.5?.0015:.02))quiet.push(tx+'/'+bk+'@'+v+(back?'b':''))}ok('every texture on every body',!broken.length&&!quiet.length&&worst<1,`peak ${r1(dB(worst))} dB ${broken} ${quiet}`);
  const lev=f=>w(play(s=>Object.assign(s.pads[snare],f),[[.05,'hit',snare]],1),.05,.2),z=lev({});const E=[['ring',{ring:1}],...[0,1,2,3,4].map(d=>['drive '+d,{drive:1,drvK:d}]),['bits',{crush:1}],['codec',{crush:1,crK:1}],['squash',{squash:1}],['donut',{flt:-.5,fltK:1,res:.6,open:.5}],['attack',{att:1}],['sustain',{sus:1}]].map(([n,f])=>[n,lev(f)-z]);ok('effects keep the loudness',E.every(q=>Math.abs(q[1])<9&&isFinite(q[1])),E.map(q=>q[0]+' '+r1(q[1])).join(', '))}
 {const go=sp=>play(s=>{s.air=.8;s.spring=sp;s.pads.forEach(p=>p.space=.5)},[[.05,'hit',snare]],3),a=go(0),b=go(1);ok('room and spring are about as loud',Math.abs(w(a,.4,1)-w(b,.4,1))<6,`tail ${r1(w(a,.4,1))} against ${r1(w(b,.4,1))} dB, after 2 s ${r1(w(a,2,2.5))} and ${r1(w(b,2,2.5))}`);let c=0;for(const[x,y]of[[0,.7],[.7,0],[1,0]]){const s=M.freshState(0);s.spring=x;e.init();e.state(s);X.ck_hit(snare,.9,0);e.run(.1);s.spring=y;e.state(s);const[l]=e.run(.3);if(!l.every(Number.isFinite))c++}ok('moving between room and spring is safe',!c)}
 for(const sr of [44100,96000]){const s=M.freshState(0);e.init(sr);e.state(s);X.ck_preview(1);const[l]=e.run(4,{playing:true,bpm:s.bpm}),a=ck.stats(l,sr);ok(`${sr} Hz`,!a.bad&&a.pk<1&&a.pk>.2,`peak ${r1(dB(a.pk))} dB`)}
 console.log(bad?`${bad} failed`:'all passed');process.exit(bad?1:0)})();
