/* ciperki: what a drum is, how variations are made, the kits and grooves, and how all of it is handed to the engine.
   The engine itself is engine/Engine.h; nothing here makes sound. */
'use strict';
const $=i=>document.getElementById(i),TAU=Math.PI*2;
const clamp=(v,a=0,b=1)=>v<a?a:v>b?b:v,lerp=(a,b,t)=>a+(b-a)*t;
const rng=s=>()=>{s=s+0x6D2B79F5|0;let t=Math.imul(s^s>>>15,1|s);t=t+Math.imul(t^t>>>7,61|t)^t;return((t^t>>>14)>>>0)/4294967296};
const gauss=r=>Math.sqrt(-2*Math.log(r()+1e-9))*Math.cos(TAU*r());
const calm=typeof matchMedia!=='undefined'&&matchMedia('(prefers-reduced-motion:reduce)').matches;
const fit=c=>{const d=Math.min((devicePixelRatio||1)*(self.ZOOM||1),3),w=c.clientWidth,h=c.clientHeight;if(c.width!==Math.round(w*d)||c.height!==Math.round(h*d)){c.width=Math.round(w*d);c.height=Math.round(h*d)}const g=c.getContext('2d');g.setTransform(d,0,0,d,0,0);g.clearRect(0,0,w,h);return[g,w,h]};
const hex=h=>[1,3,5].map(i=>parseInt(h.slice(i,i+2),16));


/* ───────── parts of a sound: one hue each, used everywhere ───────── */
const PARTS=[
 {k:'click',n:'Click',c:'#f1da8f',i:'Click: how bright and hard the first instant is.'},
 {k:'smack',n:'Smack',c:'#f2a398',i:'Smack: midrange punch and saturation.'},
 {k:'air',n:'Air',c:'#9fd2ee',i:'Air: snare wires, sizzle and noise.'},
 {k:'body',n:'Body',c:'#9cd9bd',i:'Body: the object that rings, such as skin, wood or metal.'},
 {k:'tail',n:'Tail',c:'#cfb0ea',i:'Tail: how long the object rings. Low feels like a hand on the drum.'},
 {k:'boom',n:'Boom',c:'#a5b0fa',i:'Boom: how much low end sits under the hit.'}];
const PC=Object.fromEntries(PARTS.map(p=>[p.k,p]));
const DST=[...PARTS,{k:'p',n:'Pitch',c:PC.body.c},{k:'x',n:'Left and right',c:'#fff'},{k:'y',n:'Up and down',c:'#fff'},{k:'flt',n:'Filter',c:'#fff'},{k:'res',n:'Resonance',c:'#fff'},{k:'echo',n:'Echo',c:'#fff'}];
/* everything that belongs to one part, for keeping a part while the rest is rolled */
const PARTKEYS={click:['click','ct'],smack:['smack'],air:['air','at','al','mb','b'],body:['p','body','mat','m'],tail:['tail','w'],boom:['boom','bp','bl','bd']};

/* ───────── sound model: every hit is numbers from 0 to 1 plus 12 resonances ───────── */
const KEYS=['p','boom','bp','bl','bd','body','mat','tail','click','ct','smack','air','at','al','mb','w'];
const F0=v=>45*2**(v*5.5),FB=v=>32*2**(v*2),TB=v=>.06*2**(v*4.3),TT=v=>.03*2**(v*6),FA=v=>500*2**(v*4.6),TA=v=>.012*2**(v*6.6);
const iF0=f=>Math.log2(f/45)/5.5,iFB=f=>Math.log2(f/32)/2,iTB=t=>Math.log2(t/.06)/4.3,iTT=t=>Math.log2(t/.03)/6,iFA=f=>Math.log2(f/500)/4.6,iTA=t=>Math.log2(t/.012)/6.6;
const RAT=[[1,1.594,2.136,2.296,2.653,2.918,3.156,3.501,3.6,3.652,4.06,4.154],[1,2.756,3.9,5.404,6.6,8.933,10.1,11.7,13.3,14.6,16,17.5],[1,1.34,1.83,2.41,2.92,3.47,4.15,4.86,5.6,6.5,7.6,8.9]];
const genModes=mat=>{const a=mat<.5?0:1,t=mat<.5?mat*2:mat*2-1,m=[];for(let i=0;i<12;i++)m.push(lerp(Math.log2(RAT[a][i]),Math.log2(RAT[a+1][i]),t),(i+1)**-(1.5-mat*1.1),1/(1+i*(.6-.5*mat)));return m};
/* air: eight noise bands, each with a level and its own decay */
const BF=[250,500,1000,2000,4000,7000,11000,15500],BW_=[250,375,750,1500,2500,3500,4500,7000],LF=BF.map(f=>Math.log2(f/250));
const unitB=b=>{let e=1e-9;for(let i=0;i<8;i++)e+=b[i]**2;e=1/Math.sqrt(e);return b.map((v,i)=>i<8?v*e:v)};
const genBands=at=>{const fa=FA(at),L=[],D=[];BF.forEach((f,i)=>{const x=f/fa,d=Math.hypot(1-x*x,.9*x);L.push(Math.hypot(.75*x*x,.5*x)/d*Math.sqrt(BW_[i])/Math.sqrt(1+(f/21000)**4));D.push(clamp((f/Math.max(900,fa*1.4))**-.24,.4,1.7))});return unitB([...L,...D])};
const shiftBands=(b,oct)=>{const o=new Array(16);for(let k=0;k<8;k++){const f=LF[k]-oct;let j=0;while(j<6&&LF[j+1]<f)j++;const t=clamp((f-LF[j])/(LF[j+1]-LF[j])),e=f<0?2**(f*2):f>LF[7]?2**((LF[7]-f)*.5):1;o[k]=lerp(b[j],b[j+1],t)*e;o[k+8]=lerp(b[j+8],b[j+9],t)}return o};
const ROLES=[ // p boom bp bl bd body mat tail click ct smack air at al mb w
 ['Kick',.24,.9,.42,.5,.55,.35,.05,.2,.5,.6,.5,.08,.4,.15,0,0],['Sub',.16,1,.22,.8,.35,.28,.02,.3,.25,.4,.3,.05,.3,.2,0,0],
 ['Snare',.37,.18,.9,.15,.3,.6,.12,.34,.5,.6,.75,.7,.62,.52,0,0],['Clap',.6,0,.6,.1,.2,.12,.3,.15,.3,.5,.65,.85,.42,.5,.9,0],
 ['Hat',.85,0,.6,.1,0,.3,.95,.18,.5,.9,.08,.7,.88,.25,0,0],['Open',.84,0,.6,.1,0,.32,.95,.55,.45,.9,.08,.72,.85,.7,0,0],
 ['Shaker',.8,0,.6,.1,0,.06,.6,.1,.08,.8,.05,.72,.78,.36,.25,0],['Rim',.74,0,.6,.1,0,.85,.5,.13,.7,.7,.5,.1,.6,.15,0,0],
 ['Lo tom',.165,.5,.7,.45,.3,.85,.03,.55,.35,.4,.4,.12,.35,.35,0,0],['Hi tom',.275,.3,1,.35,.3,.88,.04,.5,.38,.5,.4,.1,.45,.3,0,0],
 ['Conga',.42,.06,.9,.2,.2,.92,.08,.42,.45,.45,.45,.1,.5,.2,0,0],['Wood',.76,0,.6,.1,0,.95,.5,.2,.5,.6,.2,.04,.6,.1,0,0],
 ['Bell',.76,0,.6,.1,0,.95,.9,.76,.4,.8,.05,.03,.8,.3,0,0],['Cymbal',.7,0,.6,.1,0,.5,1,.8,.4,.9,.1,.75,.84,.82,0,0],
 ['Zap',.5,.6,1,.3,1,.5,.3,.25,.4,.6,.4,.15,.6,.3,0,.45],['Glass',.9,0,.6,.1,0,.9,.8,.52,.7,.9,.1,.2,.9,.4,0,.25]];
const roleSound=r=>{const s={};KEYS.forEach((k,i)=>s[k]=r[i+1]);s.m=genModes(s.mat);s.b=genBands(s.at);return s};
const copyS=s=>({...s,m:s.m.slice(),b:s.b.slice()});
function mixS(list,w){const o={};for(const k of KEYS){let v=0;for(let i=0;i<list.length;i++)v+=list[i][k]*w[i];o[k]=v}const m=o.m=new Array(36);for(let j=0;j<36;j++){let v=0;for(let i=0;i<list.length;i++)v+=list[i].m[j]*w[i];m[j]=v}const b=o.b=new Array(16);for(let j=0;j<16;j++){let v=0;for(let i=0;i<list.length;i++)v+=list[i].b[j]*w[i];b[j]=v}return o}
const POS=[[.5,.5],[0,0],[1,0],[0,1],[1,1]];                    // original, then the four corners
function weights(x,y){let t=0;const w=POS.map(([a,b])=>{const v=((x-a)**2+(y-b)**2+2e-4)**-1.35;t+=v;return v});return w.map(v=>v/t)}
const TW=['click','smack','boom','body','air','tail','bp','bl','p','at','al','ct','bd','mat','mb','w'];
function soundAt(pad,x,y,anch){const s=mixS(anch||anchors(pad),weights(clamp(x),clamp(y)));for(const k of TW)if(pad.tw[k])s[k]=clamp(s[k]+pad.tw[k]);
 if(pad.tw.at)s.b=unitB(shiftBands(s.b,pad.tw.at*4.6));if(pad.tw.mat){const g=genModes(s.mat),d=Math.min(1,Math.abs(pad.tw.mat)*1.7);for(let i=0;i<36;i++)s.m[i]=lerp(s.m[i],g[i],d)}return tuned(s)}
/* tuning: pulls body and boom to the nearest note of the kit's key */
const NOTES=['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B'],SCALES=[['minor',[0,2,3,5,7,8,10]],['major',[0,2,4,5,7,9,11]],['pentatonic',[0,3,5,7,10]]];
const midi=f=>69+12*Math.log2(f/440),noteName=f=>{const m=Math.round(midi(f));return NOTES[(m%12+12)%12]+(Math.floor(m/12)-1)};
const snapF=f=>{const m=midi(f),sc=SCALES[S.scale][1];let b=0,bd=99;for(let n=Math.floor(m)-4;n<=Math.floor(m)+5;n++)if(sc.includes(((n-S.key)%12+12)%12)&&Math.abs(n-m)<bd){bd=Math.abs(n-m);b=n}return 440*2**((b-69)/12)};
const tuned=s=>{if(S.key<0)return s;s.p=clamp(iF0(snapF(F0(s.p))));s.bp=clamp(iFB(snapF(FB(s.bp))));return s};
/* where on the map a hit lands: a still point, or somewhere along a drawn path */
const PATHBY=[['8 hits',0],['1 bar',4],['2 bars',8],['4 bars',16]];
function posAt(pad,t,n){const q=pad.path;if(!q||!q.on||q.pts.length<2)return pad.pos;const b=PATHBY[q.by][1],u=b?Host.beat()/b:Math.max(0,n-1)/8,f=(u-Math.floor(u))*(q.pts.length-1),i=Math.floor(f),A=q.pts[i],B=q.pts[Math.min(i+1,q.pts.length-1)];return[lerp(A[0],B[0],f-i),lerp(A[1],B[1],f-i)]}
/* loudness of each part over time, for drawing: the same envelopes the engine uses */
function partsAt(s,t){const al=TA(s.al);let ae=Math.exp(-t/al),bd=0,bn=0;if(s.mb>.05)ae=lerp(ae,t<.034?Math.exp(-(t%.0115)/.0032):Math.exp(-(t-.034)/al),s.mb);
 const T=TT(s.tail);for(let i=0;i<12;i++){const a=s.m[i*3+1];bn+=a;bd+=a*Math.exp(-t/(T*s.m[i*3+2]))}
 return{boom:.95*s.boom**1.2*Math.exp(-t/TB(s.bl)),body:.8*s.body**1.4*bd/(bn||1),air:.62*s.air**1.3*ae,smack:.8*s.smack**1.2*Math.exp(-t/.026),click:.8*s.click**1.2*Math.exp(-t/.0045)}}

/* ───────── variations: guided mutation, scored so weak ones never reach you ───────── */
const SPREAD={p:.3,boom:.6,bp:.3,bl:.5,bd:.6,body:.7,mat:1,tail:.5,click:.7,ct:.6,smack:.7,air:.8,at:.45,al:.45,mb:.3,w:.6};
const BRIGHT={at:.17,p:.07,click:.12,ct:.12,boom:-.13},LONG={tail:.17,al:.16,bl:.15};
function variant(c,dx,dy,wild,r){
 const a=.09+.5*wild,s={};
 for(const k of KEYS)s[k]=clamp(c[k]+gauss(r)*a*SPREAD[k]+(BRIGHT[k]||0)*dy+(LONG[k]||0)*dx);
 if(c.mb<.1&&!(wild>.55&&r()<.2))s.mb=c.mb;if(wild<.45)s.w=Math.min(s.w,c.w+.08);
 if(c.boom<.1&&wild<.6)s.boom=c.boom;
 const g=genModes(s.mat),d=Math.min(1,Math.abs(s.mat-c.mat)*1.7);
 s.m=c.m.map((v,i)=>{const n=lerp(v,g[i],d);return i%3===0&&i?Math.max(0,n+gauss(r)*a*.22):i%3===1?clamp(n*(1+gauss(r)*a)):clamp(n,.02,1)});
 const tl=gauss(r)*a*.5,td=gauss(r)*a*.35;s.b=unitB(shiftBands(c.b,(s.at-c.at)*4.6).map((v,i)=>i<8?v*2**(tl*(i-4)):clamp(v*2**(td*(i-12)),.1,2.5)));
 return s}
const LOOK={boom:1,body:.7,mat:1,tail:.8,click:.5,smack:.6,air:1,at:.6,al:.6,p:.8,mb:.8,w:.9};
const dist=(a,b)=>{let d=0;for(const k in LOOK)d+=LOOK[k]*(a[k]-b[k])**2;return Math.sqrt(d)};
function score(s,c,wild,ref){
 const lvl=s.boom*1.1+s.body+s.smack*.6+s.air*.7+s.click*.3,harsh=Math.max(0,s.air*s.at+s.mat*s.body*s.p-.95);
 return -Math.max(0,ref*.8-lvl)*3-harsh*2-Math.abs(dist(s,c)-(.5+.95*wild))}
const WORDS=[['boom','Boomier','Thinner',1],['mat',0,0,1.1],['w','Warped','Cleaner',1.3],['mb','Flammed','Single',1],['air','Airier','Drier',1],['click','Clickier','Blunter',.8],['smack','Punchier','Gentler',.8],['tail','Ringing','Muted',.8],['p','Higher','Deeper',1.2],['body','Fuller','Hollow',.8]];
function nameIt(s,c,used){
 const l=WORDS.map(([k,u,d,g])=>{const v=s[k]-c[k];return[Math.abs(v)*g,k==='mat'?(s.mat<.28?'Skin-like':s.mat<.68?'Wooden':'Metallic'):v>0?u:d]}).sort((a,b)=>b[0]-a[0]);
 return(l.find(e=>!used.includes(e[1]))||l[0])[1]}
/* sounds learned from the user's own samples, by kind of drum: {n, by:{kind:[sound…]}}. Rolls lean toward them by TASTE.lean */
let TASTE=null;const setTaste=t=>{TASTE=t};
const kindOf=p=>{if(p.kind>=0)return p.kind;let b=0,bd=9e9;ROLES.forEach((R,i)=>{const d=dist(p.c,roleSound(R));if(d<bd){bd=d;b=i}});return p.kind=b};
const KIN={1:[0],5:[13,4],6:[4],7:[11],9:[8,10],10:[9,8],11:[7],13:[5],15:[12],14:[]};           // where to look when nothing of that kind was learned
const learnedFor=k=>{if(!TASTE)return[];for(const q of[k,...(KIN[k]||[])])if(TASTE.by[q]?.length)return TASTE.by[q];return[]};
function rollPad(pad,wild,r=Math.random){
 const own=TASTE&&TASTE.lean>0?learnedFor(kindOf(pad)):[];
 const c=pad.c,ref=c.boom*1.1+c.body+c.smack*.6+c.air*.7+c.click*.3,kept=[];
 for(let i=0;i<4;i++){
  if(pad.lock[i]){kept.push(pad.v[i]);continue}
  const dx=i%2?1:-1,dy=i<2?1:-1;let best,bs=-1e9;
  for(let n=0;n<10;n++){let s=variant(c,dx,dy,wild,r);if(own.length&&r()<.35+.65*TASTE.lean){const t=TASTE.lean*(.25+.5*r())*(.6+.4*wild);s=mixS([s,own[r()*own.length|0]],[1-t,t]);s.b=unitB(s.b)}
   for(const k in pad.hold||{})if(pad.hold[k])for(const q of PARTKEYS[k])s[q]=q==='m'||q==='b'?c[q].slice():c[q];const q=score(s,c,wild,ref)+.5*Math.min(1,...kept.map(k=>dist(k,s)));if(q>bs){bs=q;best=s}}
  pad.v[i]=best;kept.push(best)}
 renamePad(pad)}
const renamePad=pad=>{const used=[];pad.v.forEach((s,i)=>{if(pad.lock[i]&&pad.n[i]||pad.own[i])used.push(pad.n[i])});pad.v.forEach((s,i)=>{if(pad.lock[i]&&pad.n[i]||pad.own[i])return;pad.n[i]=nameIt(s,pad.c,used);used.push(pad.n[i])})};
/* what one note does: gate cuts the drum when the note ends, rolls is 0 (off), -1 (while held) or how many */
const NOTE0={gate:false,rolls:0,rate:3,acc:0,pit:0,lev:0,back:0,len:0};
const newPad=(name,c,ch)=>({name,c,v:[],n:['','','',''],lock:[false,false,false,false],own:[0,0,0,0],pos:[.5,.5],sc:.05,path:{on:false,by:2,pts:[]},tw:{},ch,mods:[],mute:false,solo:false,choke:0,out:0,lvl:.8,pan:.5,flt:0,res:0,echo:0,echoT:4,note:{...NOTE0},keep:false,hold:{},kind:-1});


/* ───────── kits ───────── */
const KITS=[
 {n:'Half and half',ch:[.36,.44,.2],wild:.6,sx:0,g:0,bg:'#3b3d4b'},
 {n:'Skin and wood',ch:[.9,.05,.05],wild:.45,sx:1,g:3,air:.36,fin:.35,bg:'#554a40'},
 {n:'Clean circuits',ch:[.04,.92,.04],wild:.5,sx:2,g:0,air:.18,fin:.5,duck:.2,bg:'#28444f'},
 {n:'Broken furniture',ch:[.18,.06,.76],wild:.85,sx:3,g:1,bg:'#4d394c'},
 {n:'Dusty swing',ch:[.6,.3,.1],wild:.55,sx:4,g:4,air:.3,fin:.62,dust:.42,duck:.45,bpm:88,bg:'#5a4a3a'},
 {n:'Breakneck',ch:[.62,.1,.28],wild:.7,sx:5,g:5,air:.2,fin:.7,dust:.08,bpm:176,bg:'#463238'}];
function makeKit(i){
 const K=KITS[i],r=rng(71+i*13),pads=ROLES.map((R,j)=>{
  const s=roleSound(R);
  if(K.sx===1){s.bd*=.5;s.click*=.8;s.boom*=.85;s.air*=.85;s.mat*=.85}
  if(K.sx===2){s.bl=clamp(s.bl*1.15);s.body*=.85;s.smack*=.85;s.p=clamp(s.p+.02)}
  if(K.sx===3){s.w=clamp(s.w+.25);s.tail=clamp(s.tail+.06);s.mat=clamp(s.mat+gauss(r)*.2)}
  if(K.sx===4){s.at=clamp(s.at-.1);s.click*=.75;s.tail*=.85;s.al=clamp(s.al*.92);if(j===2||j===3){s.p=clamp(s.p-.05);s.air=clamp(s.air*.9);s.smack=clamp(s.smack+.08)}if(j<2){s.bl=clamp(s.bl+.08);s.bd*=.6}}
  if(K.sx===5){s.tail*=.62;s.al*=.72;s.click=clamp(s.click+.2);s.smack=clamp(s.smack+.15);s.bl*=.7;if(j===2)s.p=clamp(s.p+.08)}
  s.m=genModes(s.mat);s.b=genBands(s.at);
  const ch=K.ch.map(v=>Math.max(.01,v+(r()-.5)*.24)),t=ch[0]+ch[1]+ch[2],p=newPad(R[0],s,ch.map(v=>v/t));
  p.pan=[.5,.5,.5,.52,.6,.62,.36,.42,.36,.62,.66,.33,.68,.4,.5,.3][j];p.lvl=[.92,.9,.85,.78,.6,.58,.5,.65,.8,.78,.72,.62,.55,.6,.65,.52][j];
  if(j===4||j===5)p.choke=1;p.kind=j;
  rollPad(p,K.wild,r);return p});
 pads[2].pos=[.62,.4];pads[2].sc=.09;pads[4].sc=.1;
 pads[2].mods=[{s:4,d:'tail',a:.4}];pads[4].mods=[{s:4,d:'tail',a:.35},{s:3,d:'air',a:.25}];pads[0].mods=[{s:6,d:'smack',a:.25}];pads[14].mods=[{s:0,d:'p',a:.3}];
 pads.forEach(p=>p.mods.push({s:7,d:'x',a:.6}));                 // press harder after the hit and it slides toward its longer side
 if(K.sx===4){pads[7].echo=.3;pads[7].echoT=5}if(K.sx===5){pads[15].echo=.24;pads[15].echoT=4}if(K.sx===3){pads[15].note.back=2;pads[15].note.len=2;pads[14].echo=.35;pads[14].echoT=3}
 return pads}
const SRC2=()=>[{k:'press',n:'Pressure',curve:.5},{k:'wheel',n:'Mod wheel',smooth:.15}];
const freshState=k=>{const K=KITS[k];return{v:3,name:'',own:null,bend:2,kit:k,pads:makeKit(k),bpm:K.bpm||112,groove:K.g,air:K.air??.28,fin:K.fin??.45,dust:K.dust??0,duck:K.duck??0,dpad:0,rep:false,keys:-1,danger:.5,sel:2,key:-1,scale:0,src:[
 {k:'lfo',n:'LFO 1',shape:0,rate:3},{k:'lfo',n:'LFO 2',shape:4,rate:4},{k:'env',n:'Envelope',pts:[[0,0],[.12,1],[.45,.3],[1,0]],len:.5},{k:'drift',n:'Drift',speed:.35},
 {k:'steps',n:'Steps',v:[.1,.2,1,.1,.3,.2,.8,.35]},{k:'follow',n:'Follow',pad:0,rel:.4},{k:'touch',n:'Touch',by:0,curve:.5,max:.6},...SRC2()]}};
/* projects saved by earlier versions */
const migrate=s=>{if(!s||s.pads?.length!==16||!s.src)return null;
 if(s.v===1){s.key??=-1;s.scale??=0;const o=s.src,all=s.pads.flatMap(p=>p.mods),steps=all.some(m=>m.s===4),count=all.some(m=>m.s===7),gap=all.filter(m=>m.s===6).length;
  s.pads.forEach(p=>{p.path??={on:false,by:2,pts:[]};p.mods=p.mods.filter(m=>!(m.s===8&&m.d==='click')).map(m=>({...m,s:m.s===7?4:m.s===8?6:m.s}))});
  if(count&&!steps&&o[7]?.every)o[4].v=Array.from({length:o[7].every},(_,i)=>i===o[7].every-1?1:.05);
  s.src=[...o.slice(0,6),{k:'touch',n:'Touch',by:gap?1:0,curve:.5,max:o[6]?.max??.6}];s.dust=0;s.duck=0;s.dpad=0;s.rep=false;s.keys=-1;s.v=2}
 if(s.v===2){if(s.src.length!==7)return null;s.pads.forEach(p=>[p.c,...p.v].forEach(q=>q.b??=genBands(q.at)));s.src.push(...SRC2());s.bend=2;s.own=null;s.name='';s.pads.forEach((p,i)=>{p.flt=p.res=p.echo=0;p.echoT=4;p.note={...NOTE0};p.keep=false;p.hold={};p.kind=i});s.v=3}
 return s.v===3&&s.src.length===9?s:null};

/* ───────── what one note does, in words ───────── */
const ROLLS=[[0,'Off'],[-1,'While held'],...[2,3,4,6,8,12,16,24,32].map(n=>[n,n+' hits'])],ROLLB=[1,.5,1/3,.25,1/6,.125,1/12,1/16,1/32],RATEN=['1/4','1/8','1/8 triplet','1/16','1/16 triplet','1/32','1/32 triplet','1/64','1/128'],
 BACKN=['Off','Backwards','Leads into the hit'],BACKB=[0,.25,.5,1,2,4],BLENN=['Its own length','1/16','1/8','1/4','1/2','1 bar'],ECHON=['1/32','1/16 triplet','1/16','1/8 triplet','1/8','1/8 dotted','1/4','1/4 dotted'];
const FLP=v=>20500*2**(-v*8.1),FHP=v=>18*2**(v*8.7),iFLP=f=>-clamp(Math.log2(20500/f)/8.1),iFHP=f=>clamp(Math.log2(f/18)/8.7);
/* ───────── kinds of drum the listener can name, and the pad each belongs on ───────── */
const EARS=['Kick','Snare','Clap','Hat','Cymbal','Shaker','Tom','Block','Bell'],PLACE=[0,2,3,4,13,6,8,7,12];
const placeOf=(cls,pitch,decay)=>cls===3||cls===4?(cls===4?(decay>.5?13:5):decay>.42?5:4):cls===6?(pitch>150?9:8):cls===7?(pitch>700?7:11):PLACE[cls];
/* sample packs usually say what a file is, in its name or its folder */
const HINT=[[/kick|\bkik|\bbd/,0],[/snare|\bsnr|\bsn\b|\bsd/,2],[/clap|\bcp/,3],[/open.?h|\boh|hat.?open/,5],[/hat|\bc?hh/,4],[/shak|tamb|cabasa|maraca/,6],[/rim|stick/,7],[/hi.?tom|\bht/,9],[/lo.?tom|\blt/,8],[/tom/,8],[/conga|bongo|tabla|djemb/,10],[/wood|clave|block/,11],[/bell|triang|glock/,12],[/crash|ride|cymb|splash|china/,13]];
const hintOf=path=>{const l=path.toLowerCase().replace(/\.[a-z0-9]+$/,'').replace(/[_\d-]+/g,' ').split(/[\\/]/).reverse();for(const q of l.slice(0,3)){const h=HINT.find(([r])=>r.test(q));if(h)return h[1]}return-1};
/* tags are worked out from the sound, so nobody has to type them */
const ROLEN=ROLES.map(r=>r[0]);
const soundTags=(s,ch)=>{const t=[['Organic','Electronic','Experimental'][ch.indexOf(Math.max(...ch))]],br=s.air*s.at+s.click*.25-s.boom*.35;t.push(br>.42?'Bright':br<.12?'Dark':'Warm');const len=Math.max(s.boom>.1?TB(s.bl):0,s.body>.1?TT(s.tail):0,s.air>.1?TA(s.al):0);t.push(len<.09?'Short':len>.35?'Long':'Medium');return t};
const drumTags=p=>[ROLEN[kindOf(p)],...soundTags(p.c,p.ch)];
const kitTags=S=>{const m=[0,1,2].map(i=>S.pads.reduce((a,p)=>a+p.ch[i],0)),n={};S.pads.forEach(p=>soundTags(p.c,p.ch).slice(1).forEach(t=>n[t]=(n[t]||0)+1));const t=[['Organic','Electronic','Experimental'][m.indexOf(Math.max(...m))]];t.push(n.Bright>5?'Bright':n.Dark>7?'Dark':'Warm',(n.Long||0)>4?'Long':(n.Short||0)>7?'Short':'Medium');if(S.dust>.25)t.push('Dusty');return t};
/* a groove as a standard MIDI file, notes 36 to 51 */
function midiFile(q,name,bpm){const PPQ=480,out=[],vl=n=>{const o=[n&127];while(n>>=7)o.unshift(n&127|128);return o},ev=[];q.ev.forEach(([b,p,v])=>{const t=Math.round(b*PPQ);ev.push([t,1,[0x90,36+p,clamp(Math.round(v*127),1,127)]],[t+PPQ/8|0,0,[0x80,36+p,0]])});ev.sort((a,b)=>a[0]-b[0]||a[1]-b[1]);const nm=[...name].map(c=>c.charCodeAt(0)&127),us=Math.round(6e7/bpm);out.push(0,255,3,nm.length,...nm,0,255,81,3,us>>16&255,us>>8&255,us&255);let at=0;for(const[t,,m]of ev){out.push(...vl(t-at),...m);at=t}const end=Math.max(at,Math.round(q.len*PPQ));out.push(...vl(end-at),255,47,0);const u4=n=>[n>>>24,n>>16&255,n>>8&255,n&255];return Uint8Array.from([77,84,104,100,0,0,0,6,0,0,0,1,PPQ>>8,PPQ&255,77,84,114,107,...u4(out.length),...out])}

/* ───────── modulators ───────── */
const RATES=[['4 bars',16],['2 bars',8],['1 bar',4],['1/2',2],['1/4',1],['1/8',.5],['1/16',.25]],SHAPES=['Sine','Triangle','Saw','Square','Random'];
const MODINFO={lfo:'Repeats in time with the beat.',env:'Starts on every hit and bends it while it rings.',drift:'Wanders slowly and never repeats.',steps:'Moves one step on each hit of the drum.',follow:'Rises when another drum plays, then fades.',touch:'Follows how the drum is played.',press:'Follows how hard you keep pressing a pad after the hit.',wheel:'Follows the mod wheel.'};
const hash=n=>{const x=Math.sin(n*127.1+11.7)*43758.5453;return x-Math.floor(x)};
const shape=(k,ph)=>{const f=ph-Math.floor(ph);return k===0?Math.sin(TAU*f):k===1?1-4*Math.abs(((f+.75)%1)-.5):k===2?1-2*f:k===3?(f<.5?1:-1):hash(Math.floor(ph))*2-1};
const envAt=(m,t)=>{const x=t/m.len,q=m.pts;if(x<=0)return q[0][1];for(let i=1;i<q.length;i++)if(x<=q[i][0])return lerp(q[i-1][1],q[i][1],(x-q[i-1][0])/Math.max(.001,q[i][0]-q[i-1][0]));return q[q.length-1][1]};
const driftAt=(m,t,o=0)=>{const x=t*(.1+m.speed*3)+o,i=Math.floor(x),f=x-i,u=f*f*(3-2*f);return lerp(hash(i),hash(i+1),u)*2-1};
function modVal(m,i,t,th,h){switch(m.k){
 case'lfo':return shape(m.shape,t*S.bpm/60/RATES[m.rate][1]);case'env':return envAt(m,th);case'drift':return driftAt(m,t,i*9);
 case'steps':return m.v[(h.n-1+m.v.length*99)%m.v.length];case'follow':return Math.exp(-Math.max(0,t-RT[m.pad].last)/(.05+m.rel));
 case'touch':return(m.by?clamp(h.gap/m.max):clamp(h.vel??.8))**(2**(m.curve*4-2))}return 0}


/* ───────── words for differences, and preview grooves ───────── */
const diffWords=(a,b)=>WORDS.map(([k,u,d,g])=>{const v=a[k]-b[k];return[Math.abs(v)*g,k==='mat'?(v>0?'more metallic':'more skin-like'):(v>0?u:d).toLowerCase()]}).filter(e=>e[0]>.045).sort((p,q)=>q[0]-p[0]).slice(0,3).map(e=>e[1]);

/* grooves: digits are how hard, one character per step. push moves a drum early or late, in beats */
const GROOVES=[
 {n:'Straight',t:{0:'9...9...9...9...',2:'....8.......8...',4:'..6...6...6...6.',6:'3.4.3.4.3.4.3.45',3:'............6...'}},
 {n:'Broken',t:{0:'9.....7...9.....',2:'....8..3.3..8...',4:'6.5.6.566.5.6.5.',5:'..............5.',7:'...4......4.....',11:'.......5.......4'}},
 {n:'Half-time',t:{1:'9..........6....',3:'........8.......',4:'6.6.646.6.6.6464',14:'..............5.',10:'...4..5....4..5.',12:'4...............'}},
 {n:'Hand drums',swing:.12,t:{0:'8.......8.......',10:'7..5..6.7..5.46.',8:'....6.......6..5',9:'......5.......5.',6:'4343434343434343',11:'5..5..5...5..5..'}},
 {n:'Drunk swing',swing:.3,push:{2:.055,3:.07,4:-.02,6:.035,0:-.012,7:.05},t:{0:'9..5...7..9....6...9.5....9..7..',2:'....8.......8.3.....8..2....8...',3:'............5...............6..3',4:'6.4.6.446.4.6.4.6.4.6.446.4.644.',6:'.3.3.3.3.3.3.3.3.3.3.3.3.3.3.3.3',7:'..........4...3......4........5.',12:'......3..................4......'}},
 {n:'Breakneck',per:8,t:{0:'9.......5.9.....9..5....9.......9.......5.9...7.9.9.....9.9.9.9.',2:'....8.......8..3....8...8.6.4.3.....8.......8.......8...87654567',4:'6...4...6...4...6...4...6.4.6...6...4...6...4...6.6.4...6.......',5:'......................5...............................5.........',8:'..............7..............5................7.................',11:'...4......4.........4....4.........4......4.........4...........',14:'..............................6...............................5.'}}];
/* ───────── handing everything to the engine as plain numbers. The order must match engine/Engine.h ───────── */
const KIND={click:0,smack:1,air:2,body:3,tail:4,boom:5,p:6,x:7,y:8,flt:9,res:10,echo:11},PTW=['click','smack','air','body','tail','boom','p'],FTW=['bp','bl','at','al','ct','bd','mat','mb','w'];
const flatSound=(s,o=[])=>{for(const k of KEYS)o.push(s[k]);for(const v of s.m)o.push(v);for(const v of s.b)o.push(v);return o};
function flatPad(p,pads){const o=[];[p.c,...p.v].forEach(s=>flatSound(s,o));o.push(p.sc);FTW.forEach(k=>o.push(p.tw[k]||0));o.push(...p.ch,p.path.on?1:0,p.path.by,p.path.pts.length);for(let i=0;i<48;i++){const q=p.path.pts[i]||[.5,.5];o.push(q[0],q[1])}
 o.push(Math.min(12,p.mods.length));for(let i=0;i<12;i++){const m=p.mods[i];m?o.push(m.s,KIND[m.d],m.a):o.push(0,0,0)}o.push(p.choke,p.out,p.mute||pads&&pads.some(q=>q.solo)&&!p.solo?0:1);const n=p.note||NOTE0;o.push(n.gate?1:0,n.rolls,n.rate,n.acc,n.pit,n.lev,n.back,n.len,p.echoT??4,p.aflt||0,p.ares||0,0,0,0,0,0);return o}
const flatOne=(s,ch,flt=0,res=0)=>flatPad({aflt:flt,ares:res,c:s,v:[s,s,s,s],sc:0,tw:{},ch,path:{on:false,by:0,pts:[]},mods:[],choke:0,out:0});
function flatGlob(S){const o=[S.key,S.scale,S.dpad,S.rep?1:0,S.keys,S.bpm,S.bend||2,0],pad24=a=>{while(a.length<24)a.push(0);o.push(...a)};const[a,b,e,d,s,f,t,q,w]=S.src;pad24([a.shape,RATES[a.rate][1]]);pad24([b.shape,RATES[b.rate][1]]);pad24([e.len,Math.min(8,e.pts.length),...e.pts.slice(0,8).flat()]);pad24([d.speed]);pad24([s.v.length,...s.v.slice(0,16)]);pad24([f.pad,f.rel]);pad24([t.by,t.curve,t.max]);pad24([q.curve]);pad24([w.smooth]);return o}
/* the values a DAW can automate: 11 per drum, then 4 for the kit, then filter, resonance and echo per drum */
const flatParams=S=>{const o=[];for(const p of S.pads)o.push(p.pos[0],p.pos[1],...PTW.map(k=>p.tw[k]||0),p.lvl,p.pan);o.push(S.air,S.fin,S.dust,S.duck);for(const p of S.pads)o.push(p.flt||0,p.res||0,p.echo||0);return o};
/* S.own is a groove read from a recording: {n,bpm,len,ev:[[beat,pad,velocity]]}, used when S.groove is -1 */
function flatSeq(S){if(S.groove<0&&S.own)return{len:S.own.len,ev:S.own.ev.slice(0,512).sort((a,b)=>a[0]-b[0])};const g=GROOVES[Math.max(0,S.groove)],per=g.per||4,o=[];let len=0;for(const k in g.t){const t=g.t[k];len=Math.max(len,t.length/per);[...t].forEach((c,j)=>{if(c==='.')return;const odd=j%2&&per===4?(g.swing||0)/4:0;o.push([Math.max(0,j/per+odd+(g.push?.[k]||0)),+k,+c/10])})}o.sort((a,b)=>a[0]-b[0]);return{len,ev:o}}
if(typeof module!=='undefined')module.exports={freshState,flatPad,flatGlob,flatParams,flatSeq,flatOne,flatSound,KITS,GROOVES,ROLES,roleSound,KEYS,midiFile,setTaste,rollPad,drumTags,kitTags,placeOf,EARS,migrate,hintOf,genModes,genBands,PARTS};
