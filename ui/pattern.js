/* ciperki: patterns. Four of them, each with 11 lanes. A lane plays one drum and has its own length, speed and timing.
   A step is 0 when it is off, or {v: how hard, one value per split, p: chance, q: its own spot on the map or null, t: a little early or late}. */
'use strict';
const LANES=11,SPEEDS=[[.125,'1/32'],[1/6,'1/16 triplet'],[.25,'1/16'],[1/3,'1/8 triplet'],[.5,'1/8'],[1,'1/4']],MULT=[[.5,'Half'],[1,'Normal'],[2,'Double']];
const newLane=(pad,len=16,rate=2)=>({pad,len,rate,push:0,s:Array(len).fill(0)}),step=(v,p=1,q=null)=>({v:Array.isArray(v)?v:[v],p,q});
/* the drums a pattern uses first, then the rest of the kit in order, so every lane plays something */
const fillLanes=L=>{const u=new Set(L.map(l=>l.pad));for(const i of[0,2,4,5,3,6,7,8,10,9,11,1,12,13,14,15])if(L.length<LANES&&!u.has(i))L.push(newLane(i));return L.slice(0,LANES)};
const newPattern=(n,lanes,swing=0)=>({n,swing,lilt:0,dens:1,mul:1,wild:.4,lanes:fillLanes(lanes),base:null});
function fromGroove(g){const rate=(g.per||4)===8?0:2;return newPattern(g.n,Object.keys(g.t).map(k=>{const t=g.t[k],l=newLane(+k,t.length,rate);l.push=g.push?.[k]||0;l.s=[...t].map(c=>c==='.'?0:step(+c/10));return l}),g.swing||0)}
/* a groove taken from a recording keeps its timing: every step remembers how early or late it was */
function fromEvents(o){const by={},n=Math.min(64,Math.round(o.len*4));for(const[b,pad,v]of o.ev){const i=Math.round(b*4)%n,l=by[pad]??=newLane(pad,n),t=+(b-Math.round(b*4)/4).toFixed(4);if(l.s[i])l.s[i].v.push(v);else l.s[i]={...step(v),t}}return newPattern(o.n,Object.values(by))}
/* a lane that should run faster or slower than its pattern gets shorter or longer steps, if there are any that fit */
const rateBy=(rate,x)=>{const i=SPEEDS.findIndex(q=>Math.abs(q[0]-SPEEDS[rate][0]/x)<1e-6);return i<0?rate:i};
/* the same lane from the back to the front. The first step stays where it is, so the bar still starts with it */
const turned=l=>{const s=l.s.slice();for(let i=0;i<l.len;i++){const q=l.s[(l.len-i)%l.len];s[i]=q?{...q,v:q.v.slice().reverse()}:0;if(q?.t)s[i].t=-q.t}return{...l,s}};
/* a rhythm from rhythms.js as a whole pattern, every stroke on a drum of the right pitch. On top: the other lanes stay as they are */
function world(p,w,pads,own,top,mul=1){const P=partsOfW(w),cast=castOf(w,pads,own),by={},rate=top?rateBy(RATE[w[4]],mul/p.mul):RATE[w[4]];for(const r in P){const pad=cast[r],l=by[pad]??=newLane(pad,P[r].length,rate);P[r].forEach((v,i)=>{if(v&&(!l.s[i]||l.s[i].v[0]<(v[0]??v)))l.s[i]=step(Array.isArray(v)?v.slice():v)})}
 const N=Object.values(by).sort((a,b)=>pitchOf(pads[a.pad])-pitchOf(pads[b.pad])),L=top?p.lanes.filter(l=>!(l.pad in by)&&l.s.slice(0,l.len).some(Boolean)):[];return{...newPattern(top?p.n:w[0],[...N,...L],top?p.swing:0),lilt:p.lilt||0,wn:top?p.wn||p.n:w[0],wild:p.wild,mul:top?p.mul:mul}}
/* the same for one lane: every stroke together, or just one part. The lane keeps its drum and its timing */
function worldLane(l,w,part,ratio=1){const P=partsOfW(w),rs=part?[part]:Object.keys(P),n=P[rs[0]].length,o=newLane(l.pad,n,rateBy(RATE[w[4]],ratio));o.push=l.push;for(let i=0;i<n;i++){let b=0;for(const r of rs){const v=P[r][i];if(v&&(!b||(v[0]??v)>(b[0]??b)))b=v}if(b)o.s[i]=step(Array.isArray(b)?b.slice():b)}return o}
const setLen=(l,n)=>{n=clamp(Math.round(n),1,64);while(l.s.length<n)l.s.push(0);l.len=n},split=(v,n)=>Array.from({length:n},(_,j)=>v[Math.floor(j*v.length/n)]);
const viewOf=p=>Math.max(1,...p.lanes.filter(l=>l.s.slice(0,l.len).some(Boolean)).map(l=>l.len*SPEEDS[l.rate][0]));
/* swing pushes every second sixteenth late; splits inside it are squeezed along, so nothing falls out of order */
const warp=(t,s)=>{if(!s)return t;const b=Math.floor(t*2),f=t*2-b;return(b+(f<.5?f*(1+s):(1+s)/2+(f-.5)*(1-s)))/2};
const unwarp=(t,s)=>{if(!s)return t;const b=Math.floor(t*2),f=t*2-b,m=(1+s)/2;return(b+(f<m?f/(1+s):.5+(f-m)/(1-s)))/2};
/* lilt bends the beat before swing does: the steps keep their order, and every time round takes as long as before */
const bend=(a,b,per,t)=>{const c=Math.floor(t/per+1e-9),f=t-c*per;let i=0;while(i<a.length-2&&f>=a[i+1])i++;return c*per+b[i]+(f-a[i])/(a[i+1]-a[i])*(b[i+1]-b[i])};
const liltAt=(L,t)=>L?bend(L.from,L.to,L.per,t):t,unlilt=(L,t)=>L?bend(L.to,L.from,L.per,t):t;
/* when something x beats into the pattern sounds, and the way back */
const when=(p,x,L=liltOf(p))=>warp(L?liltAt(L,x)/p.mul:x/p.mul,p.swing),whence=(p,t,L=liltOf(p))=>unlilt(L,unwarp(t,p.swing)*p.mul);
const dice=(a,b,c)=>{let h=Math.imul(a+1,73856093)^Math.imul(b+1,19349663)^Math.imul(c+7,83492791);h=Math.imul(h^h>>>13,1274126177);return((h^h>>>16)>>>0)/4294967296};
/* which lanes sound: "on" holds keys, 12 per pattern. The first key of an octave is the whole pattern, the next 11 are its lanes */
const sounding=on=>{const o=[];for(let p=0;p<4;p++)for(let l=0;l<LANES;l++)if(on.has(p*12)||on.has(p*12+1+l))o.push([p,l]);return o};
/* every hit between two beats, as [beat, drum, strength, x, y]. The same beat always gives the same answer, also where chance is involved; the engine
   (engine/Pattern.h) works it out the same way while it plays */
const stepHits=(p,l,id,k,salt=0)=>{const s=l.s[k%l.len];if(!s||l.off||s.p<1&&dice(id,k,5+salt)>=s.p)return[];const sl=SPEEDS[l.rate][0],L=liltOf(p),n=s.v.length,least=(1-p.dens)*.95,o=[];for(let j=0;j<n;j++)if(s.v[j]>.02&&s.v[j]>=least)o.push([when(p,(k+j/n)*sl,L)+l.push+(s.t||0),l.pad,s.v[j],s.q?s.q[0]:-1,s.q?s.q[1]:0]);return o};
const tidy=o=>{o.sort((a,b)=>a[0]-b[0]);const last={};return o.filter(e=>{const q=last[e[1]];if(q&&e[0]-q[0]<.012){if(e[2]>q[2]&&e[0]-q[0]<1e-5){q[2]=e[2];q[3]=e[3];q[4]=e[4]}return false}last[e[1]]=e;return true})};
function hitsIn(seq,on,from,to,salt=0){const o=[];for(const[pi,li]of sounding(on)){const p=seq.list[pi],l=p.lanes[li],sl=SPEEDS[l.rate][0]/p.mul;for(let far=4+Math.ceil(liltOf(p)?.6/sl/p.mul:0),k=Math.max(0,Math.floor(from/sl)-far),e=to/sl+far;k<e;k++)for(const h of stepHits(p,l,pi*16+li,k,salt))if(h[0]>=from&&h[0]<to)o.push(h)}return tidy(o)}
/* once around: as many beats as it takes until all lanes start together again, 32 at most */
const gcd=(a,b)=>b?gcd(b,a%b):a;function roundOf(p){let n=48;for(const l of p.lanes)if(!l.off&&l.s.slice(0,l.len).some(Boolean)){const u=Math.round(l.len*SPEEDS[l.rate][0]/p.mul*48);n=n/gcd(n,u)*u}const L=liltOf(p);if(L){const u=Math.round(L.per/p.mul*48);n=n/gcd(n,u)*u}return Math.min(32,n/48)}
const once=(p,pi=0)=>{const len=roundOf(p),o=[];p.lanes.forEach((l,li)=>{const sl=SPEEDS[l.rate][0]/p.mul;for(let k=0;k<len/sl-1e-6;k++)for(const h of stepHits(p,l,pi*16+li,k)){h[0]=clamp(h[0],0,len-.01);o.push(h)}});return{len,ev:tidy(o)}};
/* the four patterns as plain numbers for the engine. The order must match engine/Pattern.h */
const flatPats=seq=>{const o=[];for(const p of seq.list){o.push(p.swing,p.dens,p.mul);for(const l of p.lanes){const at=[];for(let i=0;i<l.len;i++)if(l.s[i])at.push(i);o.push(l.pad,l.len,l.rate,l.push,l.off?1:0,at.length);for(const i of at){const s=l.s[i];o.push(i,s.v.length,s.p,s.q?s.q[0]:-1,s.q?s.q[1]:0,s.t||0,...s.v)}}}for(const p of seq.list){const L=liltOf(p);L?o.push(L.per,L.d.length,...L.from.slice(1),...L.to.slice(1)):o.push(0,0)}return o};
/* Roll: starts from the same rhythm every time. Strong beats hold longest; near Wild lanes get odd lengths, bursts and spots of their own */
function rollPattern(p,a,r=Math.random,only=-1){const src=only<0&&p.base||JSON.parse(JSON.stringify({lanes:p.lanes.map((l,i)=>{const{base,...q}=i===only&&l.base?{...l.base,pad:l.pad}:l;return q}),swing:p.swing}));const N=JSON.parse(JSON.stringify(src)),strong=(i,rate)=>{const b=i*SPEEDS[rate][0];return b%4===0?1:b%2===0?.8:b%1===0?.65:b%.5===0?.35:.15};
 N.lanes.forEach((l,li)=>{if(only>=0&&li!==only)return;const used=l.s.slice(0,l.len).some(Boolean),low=l.pad<2,back=l.pad===2||l.pad===3;if(!used){if(r()>a*a*.3)return;const n=[5,7,9,11,16][r()*5|0];setLen(l,n);for(let i=0;i<n;i++)if(r()<.28)l.s[i]=step(.35+.4*r())}
  for(let i=0;i<l.len;i++){const w=strong(i,l.rate),q=l.s[i];if(q){if(r()<a*.5*(1-w*(low||back?1:.75))){const j=i+(r()<.5?-1:1);l.s[i]=0;if(r()<.65&&j>=0&&j<l.len&&!l.s[j])l.s[j]=q;continue}q.v=q.v.map(v=>clamp(v+gauss(r)*(.05+a*.14),.12));}
   else if(r()<a*(low?.07:back?.09:.16)*(1.3-w))l.s[i]=step(.22+.45*r()*(.6+a))}
  for(let i=0;i<l.len;i++){const q=l.s[i];if(!q)continue;const w=strong(i,l.rate);if(q.v.length===1&&r()<a*a*(low?.1:.24)){const n=[2,2,3,4,3,6,8][Math.min(6,r()*(2.5+5*a)|0)],v=q.v[0],up=r()<.5;q.v=Array.from({length:n},(_,j)=>clamp(v*(up?.35+.65*(j+1)/n:1-.62*j/n),.1))}if(w<.7&&r()<a*.3)q.p=+(.45+.45*r()).toFixed(2)}
  if(a>.45&&!low&&!back&&r()<(a-.4)*.8)setLen(l,l.rate===0?[14,18,22,26,28][r()*5|0]:[5,7,9,11,13,14,15][r()*7|0]);
  if(r()<a*.55){let x=r(),y=r();const st=.1+.35*a;l.s.forEach(q=>{if(!q)return;x=clamp(x+gauss(r)*st);y=clamp(y+gauss(r)*st);if(r()<.35+.6*a)q.q=[+x.toFixed(2),+y.toFixed(2)]})}});
 /* one lane alone: it always starts from what it was before the first roll, and nothing else moves */
 if(only>=0){const l=N.lanes[only];l.base=src.lanes[only];return{...p,lanes:p.lanes.map((q,i)=>i===only?l:q)}}
 return{...p,lanes:N.lanes,swing:clamp(N.swing+gauss(r)*a*.05,0,.5),base:src}}
/* four to start with. The second one shows what lanes can do */
function newSeq(){const G=GROOVES.map(fromGroove),b=G[1],l=q=>b.lanes.find(x=>x.pad===q);const h=l(4);[2,3,6,7,10,11,14].forEach((i,n)=>{if(h.s[i])h.s[i].q=[.15+.1*n,.2+.55*(n%2)]});h.s[14]&&(h.s[14].v=[.35,.5,.65,.8]);const w=l(11);setLen(w,7);w.s=[step(.6),0,0,step(.45),0,step(.5),0];const m=l(7);if(m)m.s[14]=step([.5,.4,.3],.5);
 return{sel:1,lane:1,cast:{},list:[G[0],b,G[4],G[5]]}}
if(typeof module!=='undefined')Object.assign(module.exports,{SPEEDS,LANES,newSeq,newPattern,newLane,step,world,worldLane,rateBy,turned,rollPattern,hitsIn,once,roundOf,flatPats,sounding,warp,unwarp,liltAt,unlilt,when,whence,dice,fromGroove,fromEvents,setLen,split,viewOf});
