/* ciperki: patterns. Four of them, each with 11 lanes. A lane plays one drum and has its own length, speed and timing.
   A step is 0 when it is off, or {v: how hard, one value per split, p: chance, q: its own spot on the map or null, t: a little early or late}. */
'use strict';
const LANES=11,SPEEDS=[[.125,'1/32'],[1/6,'1/16 triplet'],[.25,'1/16'],[1/3,'1/8 triplet'],[.5,'1/8'],[1,'1/4']],MULT=[[.5,'Half'],[1,'Normal'],[2,'Double']],LOOP=16;
const newLane=(pad,len=16,rate=2)=>({pad,len,rate,push:0,s:Array(len).fill(0)}),step=(v,p=1,q=null)=>({v:Array.isArray(v)?v:[v],p,q});
/* the drums a pattern uses first, then the rest of the kit in order, so every lane plays something */
const fillLanes=L=>{const u=new Set(L.map(l=>l.pad));for(const i of[0,2,4,5,3,6,7,8,10,9,11,1,12,13,14,15])if(L.length<LANES&&!u.has(i))L.push(newLane(i));return L.slice(0,LANES)};
const newPattern=(n,lanes,swing=0)=>({n,swing,dens:1,mul:1,wild:.4,lanes:fillLanes(lanes),base:null});
function fromGroove(g){const rate=(g.per||4)===8?0:2;return newPattern(g.n,Object.keys(g.t).map(k=>{const t=g.t[k],l=newLane(+k,t.length,rate);l.push=g.push?.[k]||0;l.s=[...t].map(c=>c==='.'?0:step(+c/10));return l}),g.swing||0)}
/* a groove taken from a recording keeps its timing: every step remembers how early or late it was */
function fromEvents(o){const by={},n=Math.min(64,Math.round(o.len*4));for(const[b,pad,v]of o.ev){const i=Math.round(b*4)%n,l=by[pad]??=newLane(pad,n),t=+(b-Math.round(b*4)/4).toFixed(4);if(l.s[i])l.s[i].v.push(v);else l.s[i]={...step(v),t}}return newPattern(o.n,Object.values(by))}
/* a rhythm from rhythms.js as a whole pattern, every stroke on a drum of the right pitch. On top: the other lanes stay as they are */
function world(p,w,pads,own,top){const P=partsOfW(w),cast=castOf(w,pads,own),by={};for(const r in P){const pad=cast[r],l=by[pad]??=newLane(pad,P[r].length,RATE[w[4]]);P[r].forEach((v,i)=>{if(v&&(!l.s[i]||l.s[i].v[0]<(v[0]??v)))l.s[i]=step(Array.isArray(v)?v.slice():v)})}
 const N=Object.values(by).sort((a,b)=>pitchOf(pads[a.pad])-pitchOf(pads[b.pad])),L=top?p.lanes.filter(l=>!(l.pad in by)&&l.s.slice(0,l.len).some(Boolean)):[];return{...newPattern(top?p.n:w[0],[...N,...L],top?p.swing:0),wild:p.wild}}
/* the same for one lane: every stroke together, or just one part. The lane keeps its drum and its timing */
function worldLane(l,w,part){const P=partsOfW(w),rs=part?[part]:Object.keys(P),n=P[rs[0]].length,o=newLane(l.pad,n,RATE[w[4]]);o.push=l.push;for(let i=0;i<n;i++){let b=0;for(const r of rs){const v=P[r][i];if(v&&(!b||(v[0]??v)>(b[0]??b)))b=v}if(b)o.s[i]=step(Array.isArray(b)?b.slice():b)}return o}
const setLen=(l,n)=>{n=clamp(Math.round(n),1,64);while(l.s.length<n)l.s.push(0);l.len=n},split=(v,n)=>Array.from({length:n},(_,j)=>v[Math.floor(j*v.length/n)]);
const viewOf=p=>Math.max(1,...p.lanes.filter(l=>l.s.slice(0,l.len).some(Boolean)).map(l=>l.len*SPEEDS[l.rate][0]));
/* swing pushes every second sixteenth late; splits inside it are squeezed along, so nothing falls out of order */
const warp=(t,s)=>{if(!s)return t;const b=Math.floor(t*2),f=t*2-b;return(b+(f<.5?f*(1+s):(1+s)/2+(f-.5)*(1-s)))/2};
const unwarp=(t,s)=>{if(!s)return t;const b=Math.floor(t*2),f=t*2-b,m=(1+s)/2;return(b+(f<m?f/(1+s):.5+(f-m)/(1-s)))/2};
const dice=(a,b,c)=>{let h=Math.imul(a+1,73856093)^Math.imul(b+1,19349663)^Math.imul(c+7,83492791);h=Math.imul(h^h>>>13,1274126177);return((h^h>>>16)>>>0)/4294967296};
/* which lanes sound: "on" holds keys, 12 per pattern. The first key of an octave is the whole pattern, the next 11 are its lanes */
const sounding=on=>{const o=[];for(let p=0;p<4;p++)for(let l=0;l<LANES;l++)if(on.has(p*12)||on.has(p*12+1+l))o.push([p,l]);return o};
/* every hit between two beats, as [beat, drum, strength, x, y]. The same beat always gives the same answer, also where chance is involved */
function hitsIn(seq,on,from,to){const o=[];for(const[pi,li]of sounding(on)){const p=seq.list[pi],l=p.lanes[li],sl=SPEEDS[l.rate][0]/p.mul,least=(1-p.dens)*.95;if(l.off)continue;
  for(let k=Math.max(0,Math.floor(from/sl)-1),e=to/sl+1;k<e;k++){const i=k%l.len,s=l.s[i];if(!s||s.p<1&&dice(pi*16+li,k,5)>=s.p)continue;const n=s.v.length;for(let j=0;j<n;j++){if(s.v[j]<=.02||s.v[j]<least)continue;const b=warp((k+j/n)*sl,p.swing)+l.push+(s.t||0);if(b>=from&&b<to)o.push([b,l.pad,s.v[j],s.q?s.q[0]:-1,s.q?s.q[1]:0])}}}
 o.sort((a,b)=>a[0]-b[0]);const last={};return o.filter(e=>{const q=last[e[1]];if(q&&e[0]-q[0]<.012){if(e[2]>q[2]){q[2]=e[2];q[3]=e[3];q[4]=e[4]}return false}last[e[1]]=e;return true})}
/* what the engine loops: 16 beats, always filled with what comes next, so lanes of any length keep drifting past each other */
const eventsFrom=(seq,on,beat)=>hitsIn(seq,on,Math.max(0,beat-1),Math.max(0,beat-1)+LOOP).map(e=>[((e[0]%LOOP)+LOOP)%LOOP,e[1],e[2],e[3],e[4]]).sort((a,b)=>a[0]-b[0]).slice(0,4096);
/* Roll: starts from the same rhythm every time. Strong beats hold longest; near Wild lanes get odd lengths, bursts and spots of their own */
function rollPattern(p,a,r=Math.random){const src=p.base||JSON.parse(JSON.stringify({lanes:p.lanes,swing:p.swing}));const N=JSON.parse(JSON.stringify(src)),strong=(i,rate)=>{const b=i*SPEEDS[rate][0];return b%4===0?1:b%2===0?.8:b%1===0?.65:b%.5===0?.35:.15};
 N.lanes.forEach(l=>{const used=l.s.slice(0,l.len).some(Boolean),low=l.pad<2,back=l.pad===2||l.pad===3;if(!used){if(r()>a*a*.3)return;const n=[5,7,9,11,16][r()*5|0];setLen(l,n);for(let i=0;i<n;i++)if(r()<.28)l.s[i]=step(.35+.4*r())}
  for(let i=0;i<l.len;i++){const w=strong(i,l.rate),q=l.s[i];if(q){if(r()<a*.5*(1-w*(low||back?1:.75))){const j=i+(r()<.5?-1:1);l.s[i]=0;if(r()<.65&&j>=0&&j<l.len&&!l.s[j])l.s[j]=q;continue}q.v=q.v.map(v=>clamp(v+gauss(r)*(.05+a*.14),.12));}
   else if(r()<a*(low?.07:back?.09:.16)*(1.3-w))l.s[i]=step(.22+.45*r()*(.6+a))}
  for(let i=0;i<l.len;i++){const q=l.s[i];if(!q)continue;const w=strong(i,l.rate);if(q.v.length===1&&r()<a*a*(low?.1:.24)){const n=[2,2,3,4,3,6,8][Math.min(6,r()*(2.5+5*a)|0)],v=q.v[0],up=r()<.5;q.v=Array.from({length:n},(_,j)=>clamp(v*(up?.35+.65*(j+1)/n:1-.62*j/n),.1))}if(w<.7&&r()<a*.3)q.p=+(.45+.45*r()).toFixed(2)}
  if(a>.45&&!low&&!back&&r()<(a-.4)*.8)setLen(l,l.rate===0?[14,18,22,26,28][r()*5|0]:[5,7,9,11,13,14,15][r()*7|0]);
  if(r()<a*.55){let x=r(),y=r();const st=.1+.35*a;l.s.forEach(q=>{if(!q)return;x=clamp(x+gauss(r)*st);y=clamp(y+gauss(r)*st);if(r()<.35+.6*a)q.q=[+x.toFixed(2),+y.toFixed(2)]})}});
 return{...p,lanes:N.lanes,swing:clamp(N.swing+gauss(r)*a*.05,0,.5),base:src}}
/* four to start with. The second one shows what lanes can do */
function newSeq(){const G=GROOVES.map(fromGroove),b=G[1],l=q=>b.lanes.find(x=>x.pad===q);const h=l(4);[2,3,6,7,10,11,14].forEach((i,n)=>{if(h.s[i])h.s[i].q=[.15+.1*n,.2+.55*(n%2)]});h.s[14]&&(h.s[14].v=[.35,.5,.65,.8]);const w=l(11);setLen(w,7);w.s=[step(.6),0,0,step(.45),0,step(.5),0];const m=l(7);if(m)m.s[14]=step([.5,.4,.3],.5);
 return{sel:1,lane:1,cast:{},list:[G[0],b,G[4],G[5]]}}
if(typeof module!=='undefined')module.exports={SPEEDS,LANES,LOOP,newSeq,newPattern,newLane,step,world,worldLane,rollPattern,hitsIn,eventsFrom,sounding,warp,unwarp,fromGroove,fromEvents,setLen,split,viewOf};
