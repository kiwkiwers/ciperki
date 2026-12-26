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
 {k:'air',n:'Texture',c:'#9fd2ee',i:'Texture: everything that is noise, such as snare wires, sand or breath.'},
 {k:'body',n:'Body',c:'#9cd9bd',i:'Body: the part that rings.'},
 {k:'tail',n:'Tail',c:'#cfb0ea',i:'Tail: how long the object rings. Low feels like a hand on the drum.'},
 {k:'boom',n:'Boom',c:'#a5b0fa',i:'Boom: how much low end sits under the hit.'}];
const PC=Object.fromEntries(PARTS.map(p=>[p.k,p]));
const DST=[...PARTS,{k:'p',n:'Pitch',c:PC.body.c},{k:'x',n:'Left and right',c:'#fff'},{k:'y',n:'Up and down',c:'#fff'},{k:'flt',n:'Filter',c:'#fff'},{k:'res',n:'Resonance',c:'#fff'},{k:'echo',n:'Echo',c:'#fff'},{k:'width',n:'Width',c:'#fff'},{k:'att',n:'Attack',c:'#fff'},{k:'sus',n:'Sustain',c:'#fff'},{k:'ring',n:'Ring',c:'#fff'},{k:'drive',n:'Drive',c:'#fff'},{k:'crush',n:'Crush',c:'#fff'},{k:'squash',n:'Squash',c:'#fff'},{k:'open',n:'Open',c:'#fff'},{k:'space',n:'Space',c:'#fff'}];
/* everything that belongs to one part, for keeping a part while the rest is rolled */
const PARTKEYS={click:['click','ct'],smack:['smack','sl'],air:['air','at','al','mb','b','tx','tx2','tb','tc','mv'],body:['p','body','mat','m','bk','bk2','bb','bc','sh'],tail:['tail','w','hb'],boom:['boom','bp','bl','bd']};

/* ───────── sound model: every hit is numbers from 0 to 1 plus 12 resonances ───────── */
const KEYS=['p','boom','bp','bl','bd','body','mat','tail','click','ct','smack','air','at','al','mb','w'];
/* what the noise and the ringing part are made of. tx tx2 tb: two textures and how much of the second, tc: its character;
   bk bk2 bb bc: the same for the body; hb: how much a hard hit bends it; sh: shimmer; mv: how particles move; sl: smack length */
const EX=['tx','tc','tx2','tb','bk','bc','bk2','bb','hb','sh','mv','sl'],EX0=()=>Object.fromEntries(EX.map(k=>[k,0]));
const TEX=[{n:'Hiss',c:'Flutter',i:'Hiss: plain noise, as in drum machines.'},{n:'Wires',c:'Looseness',i:'Wires: snare wires thrown about by the drumhead.'},{n:'Dust',c:'Density',i:'Dust: thousands of tiny grains, from ticks to sand.'},{n:'Glass',c:'Density',i:'Glass: splinters and shards.'},{n:'Bubbles',c:'Density',i:'Bubbles: drips, splashes and bloops.'},{n:'Breath',c:'Gusts',i:'Breath: air that gusts and darkens.'},{n:'Foil',c:'Ring',i:'Foil: noise rung through a small object, from paper to tin.'},{n:'Digital',c:'Crunch',i:'Digital: a noise chip that slows down as it fades.'},{n:'Beads',c:'Fill',i:'Beads: a shaker, from a few seeds to fine sand.'}];
const BOD=[{n:'Drum',m:'Material',i:'Drum: skin, wood or metal, up to gongs that shimmer.'},{n:'Impossible',m:'Dimensions',i:'Impossible: drums in four or more dimensions, and drums with a fractal skin.'},{n:'FM',m:'Ratio',i:'FM: one tone shaking another.'},{n:'Feedback',m:'Scatter',i:'Feedback: moving echoes that feed each other through distortion.'}];
const TX={hiss:0,wires:1,dust:2,glass:3,bubbles:4,breath:5,foil:6,digital:7,beads:8},BK={drum:0,impossible:1,fm:2,loop:3};
const F0=v=>45*2**(v*5.5),FB=v=>32*2**(v*2),TB=v=>.06*2**(v*4.3),TT=v=>.03*2**(v*6),FA=v=>500*2**(v*4.6),TA=v=>.012*2**(v*6.6);
const iF0=f=>Math.log2(f/45)/5.5,iFB=f=>Math.log2(f/32)/2,iTB=t=>Math.log2(t/.06)/4.3,iTT=t=>Math.log2(t/.03)/6,iFA=f=>Math.log2(f/500)/4.6,iTA=t=>Math.log2(t/.012)/6.6;
const RAT=[[1,1.594,2.136,2.296,2.653,2.918,3.156,3.501,3.6,3.652,4.06,4.154],[1,2.756,3.9,5.404,6.6,8.933,10.1,11.7,13.3,14.6,16,17.5],[1,1.34,1.83,2.41,2.92,3.47,4.15,4.86,5.6,6.5,7.6,8.9]];
const genModes=mat=>{const a=mat<.5?0:1,t=mat<.5?mat*2:mat*2-1,m=[];for(let i=0;i<12;i++)m.push(lerp(Math.log2(RAT[a][i]),Math.log2(RAT[a+1][i]),t),(i+1)**-(1.5-mat*1.1),1/(1+i*(.6-.5*mat)));return m};
/* the overtones of a ball in more and more dimensions, and past that of a net with a fractal shape (the Sierpinski gasket) */
const IMP=(()=>{const top=l=>{const t=l.sort((a,b)=>b[1]-a[1]).slice(0,12).sort((a,b)=>a[0]-b[0]);while(t.length<12)t.push([t[t.length-1][0]+.3,.01]);return t},ball=D=>{const z=(v,n)=>{const b=(n+v/2-.25)*Math.PI;return b-(4*v*v-1)/(8*b)},b=z(D/2-1,1),l=[];for(let i=0;i<6;i++)for(let n=1;n<4;n++)l.push([Math.log2(z(i+D/2-1,n)/b),(i+n)**-.7*(1+.35*hash01(i*3.1+n))]);return top(l)},net=()=>{const inv=x=>(5-Math.sqrt(25-4*Math.min(6,x)))/2;let q=[2,5,3,6];const l=[];let k=1;for(let g=0;g<4;g++){q.forEach(v=>l.push(v*k));q=q.flatMap(v=>[inv(v),5-inv(v)]).slice(0,9);k*=5}const lo=Math.min(...l);return top([...new Set(l.map(v=>+(Math.log2(v/lo)/2).toFixed(3)))].map((v,i)=>[v,2**(-v*.35)*(.55+.6*hash01(i*2.3))]))};return[...[3,4,5,6.5,9].map(ball),net()]})();
function hash01(n){const x=Math.sin(n*127.1+11.7)*43758.5453;return x-Math.floor(x)}
const impModes=mat=>{const x=clamp(mat)*(IMP.length-1),i=Math.min(IMP.length-2,Math.floor(x)),t=x-i,m=[];for(let k=0;k<12;k++)m.push(lerp(IMP[i][k][0],IMP[i+1][k][0],t),lerp(IMP[i][k][1],IMP[i+1][k][1],t),1/(1+k*.22));return m};
const modesOf=s=>s.bk===BK.impossible?impModes(s.mat):genModes(s.mat);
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
const roleSound=r=>{const s={};KEYS.forEach((k,i)=>s[k]=r[i+1]);Object.assign(s,EX0());s.m=genModes(s.mat);s.b=genBands(s.at);return s};
const copyS=s=>({...s,m:s.m.slice(),b:s.b.slice()});
function mixS(list,w){const o={};for(const k of KEYS){let v=0;for(let i=0;i<list.length;i++)v+=list[i][k]*w[i];o[k]=v}const m=o.m=new Array(36);for(let j=0;j<36;j++){let v=0;for(let i=0;i<list.length;i++)v+=list[i].m[j]*w[i];m[j]=v}const b=o.b=new Array(16);for(let j=0;j<16;j++){let v=0;for(let i=0;i<list.length;i++)v+=list[i].b[j]*w[i];b[j]=v}return mixKinds(o,list,w)}
const top2=q=>{let i=0;q.forEach((v,k)=>{if(v>q[i])i=k});let j=i?0:1;q.forEach((v,k)=>{if(k!==i&&v>q[j])j=k});const r=q[j]/(q[i]+q[j]+1e-9);return[i,j,r<.05?0:r]};
function mixKinds(o,list,w){const t=new Array(8).fill(0),b=new Array(4).fill(0);for(const k of EX)o[k]=0;list.forEach((s,i)=>{for(const k of EX)o[k]+=(s[k]||0)*w[i];t[s.tx|0]+=w[i]*(1-(s.tb||0));t[s.tx2|0]+=w[i]*(s.tb||0);b[s.bk|0]+=w[i]*(1-(s.bb||0));b[s.bk2|0]+=w[i]*(s.bb||0)});[o.tx,o.tx2,o.tb]=top2(t);[o.bk,o.bk2,o.bb]=top2(b);return o}
const POS=[[.5,.5],[0,0],[1,0],[0,1],[1,1]];                    // original, then the four corners
function weights(x,y){let t=0;const w=POS.map(([a,b])=>{const v=((x-a)**2+(y-b)**2+2e-4)**-1.35;t+=v;return v});return w.map(v=>v/t)}
const TW=['click','smack','boom','body','air','tail','bp','bl','p','at','al','ct','bd','mb','w','tc','bc'];
function soundAt(pad,x,y,anch){const s=mixS(anch||anchors(pad),weights(clamp(x),clamp(y)));for(const k of TW)if(pad.tw[k])s[k]=clamp(s[k]+pad.tw[k]);
 if(pad.tw.w&&pad.gen>2)s.hb=clamp(s.hb+pad.tw.w);if(pad.tw.at)s.b=unitB(shiftBands(s.b,pad.tw.at*4.6));if(pad.tw.mat){const raw=s.mat+(pad.gen>2?s.sh/2.5:0)+pad.tw.mat;s.mat=clamp(raw);if(pad.gen>2&&(s.sh>0||raw>1))s.sh=clamp((raw-1)*2.5);const g=modesOf(s),d=Math.min(1,Math.abs(pad.tw.mat)*1.7);for(let i=0;i<36;i++)s.m[i]=lerp(s.m[i],g[i],d)}return tuned(s)}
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

const shapeGain=(p,s,t)=>{const at=p.att||0,su=p.sus||0;if(!at&&!su)return 1;const dom=Math.max(s.body>.1?TT(s.tail)*s.body:0,s.air>.1?TA(s.al)*s.air:0,s.boom>.1?TB(s.bl)*s.boom*.6:0),len=clamp(dom*.2,.005,.03),x=t/len;return 2**((at*(at>0?11:20)*Math.exp(-x*x*.7)+su*(su>0?14:26)*(1-Math.exp(-t/(.03+len*2)))-3*Math.max(0,at)-5*Math.max(0,su))/6.0206)};

/* ───────── ingredients: which texture and body suit a drum when it leans organic, electronic or experimental ───────── */
const ING=[['breath','hiss','digital','drum','fm','loop'],['breath','hiss','bubbles','drum','fm','loop'],['wires','hiss','glass','drum','fm','loop'],['foil','hiss','digital','drum','fm','loop'],
 ['foil','hiss','digital','drum','fm','loop'],['foil','hiss','glass','drum','fm','loop'],['beads','hiss','digital','drum','fm','impossible'],['dust','hiss','glass','drum','fm','impossible'],
 ['breath','hiss','bubbles','drum','fm','loop'],['breath','hiss','bubbles','drum','fm','loop'],['breath','digital','bubbles','drum','fm','impossible'],['dust','digital','glass','drum','fm','impossible'],
 ['foil','digital','glass','drum','fm','impossible'],['foil','hiss','glass','drum','fm','loop'],['breath','digital','digital','drum','fm','loop'],['glass','digital','bubbles','impossible','fm','impossible']];
/* the balance bar mixes them: the strongest side leads and the second one blends in */
function ingredients(kind,ch){const I=ING[kind]||ING[0],o=[0,1,2].sort((a,b)=>ch[b]-ch[a]),m=ch[o[1]]/(ch[o[0]]+ch[o[1]]+1e-9),b=m<.2?0:(m-.2)/.6,t=o.map(i=>TX[I[i]]),q=o.map(i=>BK[I[i+3]]);return{tx:t[0],tx2:t[1],tb:t[0]===t[1]?0:b,bk:q[0],bk2:q[1],bb:q[0]===q[1]?0:b}}
/* puts ingredients into a sound; its overtones follow when the body becomes, or stops being, an impossible one */
const TCH=[.5,.35,.65,.5,.4,.5,.55,.5,.6];
function dressSound(s,g){const was=s.bk===BK.impossible;Object.assign(s,g);if(g.bk!==undefined&&was!==(s.bk===BK.impossible))s.m=modesOf(s);return s}
/* every body has a setting of its own (material, dimensions, ratio, scatter), every texture its character. This is where they start for this kind of drum: as the kits use them */
let starts=null;
function startOf(kind,w,i){if(!starts){starts={};for(const l of[R_.skin,R_.clean,R_.broken,R_.half,R_.dusty,R_.breakn])l.forEach((q,j)=>{const[s]=recipe(ROLES[j],q);starts[j+'bk'+s.bk]??=[s.mat,s.bc,s.sh];starts[j+'tx'+s.tx]??=s.tc})}
 const low=kind<2||kind===8||kind===9;return starts[kind+w+i]??(w==='tx'?TCH[i]:i===BK.fm?[low?.14:.72+kind*.37%.25,.55,0]:i===BK.loop?[low?.2:.6,.5,0]:[.2+kind*.37%.7,.35,0])}
/* swaps ingredients and brings those settings along. What you had set for the old one is remembered, for when you go back */
function swap(p,g,all){renew(p);const c=p.c,k=kindOf(p),M=p.memo??={},was={...c},o={},b=g.bk!==undefined&&(g.bk|0)!==(c.bk|0),t=g.tx!==undefined&&(g.tx|0)!==(c.tx|0);let fresh=false;
 if(b){M['bk'+was.bk]=[c.mat,c.bc,c.sh];if(g.bk===BK.impossible)M.m=c.m.slice();fresh=!M['bk'+g.bk];const q=M['bk'+g.bk]||startOf(k,'bk',g.bk);[o.mat,o.bc,o.sh]=q}if(t){M['tx'+was.tx]=c.tc;o.tc=M['tx'+g.tx]??startOf(k,'tx',g.tx)}
 [c,...p.v].forEach(s=>{const q={};if(g.tx!==undefined&&(all||s===c||s.tx===was.tx)){Object.assign(q,{tx:g.tx,tx2:g.tx2??g.tx,tb:g.tb||0});if('tc'in o)q.tc=clamp(o.tc+(s===c?0:(s.tc-was.tc)*.6))}
  if(g.bk!==undefined&&(all||s===c||s.bk===was.bk)){Object.assign(q,{bk:g.bk,bk2:g.bk2??g.bk,bb:g.bb||0});if('mat'in o){const d=s===c?0:.6;q.mat=clamp(o.mat+(s.mat-was.mat)*d);q.bc=clamp(o.bc+(s.bc-was.bc)*d);q.sh=o.sh?clamp(o.sh+((s.sh||0)-(was.sh||0))*d,.05):0}}
  dressSound(s,q);if(b&&'mat'in q&&fresh&&g.bk===BK.drum)s.m=modesOf(s)});
 if(b&&was.bk===BK.impossible&&M.m)c.m=M.m.slice()}
function dress(p){const g=ingredients(kindOf(p),p.ch);swap(p,{...(p.pick?.tx?{}:{tx:g.tx,tx2:g.tx2,tb:g.tb}),...(p.pick?.bk?{}:{bk:g.bk,bk2:g.bk2,bb:g.bb})})}
/* a drum from an earlier version starts to use what is new the moment its ingredients are touched */
function renew(p){if(p.gen>3)return;if(p.gen===3){p.gen=4;return}p.gen=4;[p.c,...p.v].forEach(s=>{if(!s.tc)s.tc=TCH[s.tx|0];if(!s.hb)s.hb=.25;if(!s.sl)s.sl=.55;if(!s.bc)s.bc=.35})}
/* chosen by hand: the whole map gets it, and the balance bar leaves it alone */
function choose(p,what,k){renew(p);(p.pick??={})[what]=true;swap(p,{[what]:k},true);if(what==='bk'&&p.c.body<.3)[p.c,...p.v].forEach(s=>s.body=Math.max(s.body,.55));if(what==='tx'&&p.c.air<.2)[p.c,...p.v].forEach(s=>s.air=Math.max(s.air,.45))}

/* ───────── variations: guided mutation, scored so weak ones never reach you ───────── */
const SPREAD={p:.3,boom:.6,bp:.3,bl:.5,bd:.6,body:.7,mat:1,tail:.65,click:.9,ct:.9,smack:.8,air:.8,at:.45,al:.6,mb:.3,w:.6};
const EXSP={tc:.9,bc:.8,hb:.55,sl:.8};
const BRIGHT={at:.17,p:.07,click:.12,ct:.12,boom:-.13},LONG={tail:.17,al:.16,bl:.15};
function variant(c,dx,dy,wild,r,kind=0,ch=[1,0,0]){
 const a=.09+.5*wild,s={};
 for(const k of KEYS)s[k]=clamp(c[k]+gauss(r)*a*SPREAD[k]+(BRIGHT[k]||0)*dy+(LONG[k]||0)*dx);
 if(c.mb<.1&&!(wild>.55&&r()<.2))s.mb=c.mb;if(wild<.45)s.w=Math.min(s.w,c.w+.08);
 if(c.boom<.1&&wild<.6)s.boom=c.boom;
 /* the ingredients: each corner may be made of something else, and the wilder the roll the more often */
 for(const k of EX)s[k]=c[k]||0;for(const k in EXSP)s[k]=clamp(s[k]+gauss(r)*a*EXSP[k],k==='sl'&&c.sl>0?.05:0);s.mv=r();if(c.sh>0)s.sh=clamp(c.sh+gauss(r)*a*.8,.05);
 const I=ING[kind]||ING[0],side=()=>{let q=r()*(1+wild);for(let i=0;i<3;i++)if((q-=ch[i]+wild/3)<0)return i;return 2};
 if(c.gen!==0){if(r()<.2+.55*wild){s.tx=wild>.75&&r()<.35?r()*TEX.length|0:TX[I[side()]];s.tb=0;if(s.tx!==c.tx)s.tc=clamp(startOf(kind,'tx',s.tx)+gauss(r)*a*.8);if(s.air>.02&&s.air<.25&&r()<wild)s.air+=.2*r()}if(r()<.12+.5*wild){s.bk=wild>.75&&r()<.35?r()*4|0:BK[I[side()+3]];s.bb=0;if(s.bk!==c.bk){const q=startOf(kind,'bk',s.bk);s.mat=clamp(q[0]+gauss(r)*a*.8);s.bc=clamp(q[1]+gauss(r)*a*.8);s.sh=q[2];if(s.body>.05&&s.body<.45)s.body+=.3*r()}}}
 const g=modesOf(s),d=s.bk===BK.impossible||c.bk===BK.impossible?(s.bk===c.bk?Math.min(1,Math.abs(s.mat-c.mat)*3):1):Math.min(1,Math.abs(s.mat-c.mat)*1.7);
 s.m=c.m.map((v,i)=>{const n=lerp(v,g[i],d);return i%3===0&&i?Math.max(0,n+gauss(r)*a*.22):i%3===1?clamp(n*(1+gauss(r)*a)):clamp(n,.02,1)});
 const tl=gauss(r)*a*.5,td=gauss(r)*a*.35;s.b=unitB(shiftBands(c.b,(s.at-c.at)*4.6).map((v,i)=>i<8?v*2**(tl*(i-4)):clamp(v*2**(td*(i-12)),.1,2.5)));
 return s}
const LOOK={boom:1,body:.7,mat:1,tail:.8,click:.5,smack:.6,air:1,at:.6,al:.6,p:.8,mb:.8,w:.9};
const dist=(a,b)=>{let d=0;for(const k in LOOK)d+=LOOK[k]*(a[k]-b[k])**2;if((a.tx|0)!==(b.tx|0))d+=.22*Math.min(a.air,b.air);if((a.bk|0)!==(b.bk|0))d+=.3*Math.min(a.body,b.body);return Math.sqrt(d)};
function score(s,c,wild,ref){
 const lvl=s.boom*1.1+s.body+s.smack*.6+s.air*.7+s.click*.3,harsh=Math.max(0,s.air*s.at+s.mat*s.body*s.p-.95);
 return -Math.max(0,ref*.8-lvl)*3-harsh*2-Math.abs(dist(s,c)-(.5+.95*wild))}
const WORDS=[['boom','Boomier','Thinner',1],['mat',0,0,1.1],['w','Warped','Cleaner',1.3],['mb','Flammed','Single',1],['air','Airier','Drier',1],['click','Clickier','Blunter',.8],['smack','Punchier','Gentler',.8],['tail','Ringing','Muted',.8],['p','Higher','Deeper',1.2],['body','Fuller','Hollow',.8]];
const TXW=['Hissing','Wired','Dusty','Glassy','Wet','Breathy','Tinny','Digital','Rattling'],BKW=['Natural','Unreal','Tonal','Flanged'];
function nameIt(s,c,used){
 const k=(s.bk|0)!==(c.bk|0)&&s.body>.3?BKW[s.bk|0]:(s.tx|0)!==(c.tx|0)&&s.air>.25?TXW[s.tx|0]:0;if(k&&!used.includes(k))return k;
 const l=WORDS.map(([k,u,d,g])=>{const v=s[k]-c[k];return[Math.abs(v)*g,k==='mat'?(s.mat<.28?'Skin-like':s.mat<.68?'Wooden':'Metallic'):v>0?u:d]}).sort((a,b)=>b[0]-a[0]);
 return(l.find(e=>!used.includes(e[1]))||l[0])[1]}
/* sounds learned from the user's own samples, by kind of drum: {n, by:{kind:[sound…]}}. Rolls lean toward them by TASTE.lean */
let TASTE=null;const setTaste=t=>{TASTE=t};
const kindOf=p=>{if(p.kind>=0)return p.kind;let b=0,bd=9e9;ROLES.forEach((R,i)=>{const d=dist(p.c,roleSound(R));if(d<bd){bd=d;b=i}});return p.kind=b};
const KIN={1:[0],5:[13,4],6:[4],7:[11],9:[8,10],10:[9,8],11:[7],13:[5],15:[12],14:[]};           // where to look when nothing of that kind was learned
const learnedFor=k=>{if(!TASTE)return[];for(const q of[k,...(KIN[k]||[])])if(TASTE.by[q]?.length)return TASTE.by[q];return[]};
/* one idea for a corner. Whatever is held or was chosen by hand stays */
function idea(pad,i,wild,r,own){const c=pad.c,kind=kindOf(pad);let s=variant(c,i%2?1:-1,i<2?1:-1,wild,r,kind,pad.ch);if(pad.pick?.tx&&wild<.5)Object.assign(s,{tx:c.tx,tx2:c.tx2,tb:c.tb});if(pad.pick?.bk&&wild<.5&&s.bk!==c.bk)dressSound(s,{bk:c.bk,bk2:c.bk2,bb:c.bb});if(own.length&&r()<.35+.65*TASTE.lean){const t=TASTE.lean*(.25+.5*r())*(.6+.4*wild);s=mixS([s,own[r()*own.length|0]],[1-t,t]);s.b=unitB(s.b)}
 for(const k in pad.hold||{})if(pad.hold[k])for(const q of PARTKEYS[k])s[q]=q==='m'||q==='b'?c[q].slice():c[q];return s}
const ownFor=pad=>TASTE&&TASTE.lean>0?learnedFor(kindOf(pad)):[];
/* the quick way: judged by its numbers, without listening. Kits are born with it */
function rollPad(pad,wild,r=Math.random){
 const own=ownFor(pad);
 renew(pad);const c=pad.c,ref=c.boom*1.1+c.body+c.smack*.6+c.air*.7+c.click*.3,kept=[];
 for(let i=0;i<4;i++){
  if(pad.lock[i]){kept.push(pad.v[i]);continue}
  let best,bs=-1e9;
  for(let n=0;n<10;n++){const s=idea(pad,i,wild,r,own),q=score(s,c,wild,ref)+.5*Math.min(1,...kept.map(k=>dist(k,s)));if(q>bs){bs=q;best=s}}
  pad.v[i]=best;kept.push(best)}
 renamePad(pad)}
/* near Wild a roll also dresses the drum in effects, unless they were set by hand */
const FXK=['ring','drive','crush','squash'];
function rollFx(p,wild,r=Math.random){if(p.fxBy==='hand'||wild<.66)return;FXK.forEach(k=>p[k]=0);p.fxBy='roll';const n=r()<.25?0:r()<.7?1:2,u=(wild-.5)*1.6;for(let i=0;i<n;i++){const k=FXK[r()*4|0];p[k]=clamp(.12+u*(.15+.75*r()));if(k==='drive')p.drvK=r()*5|0;if(k==='crush')p.crK=r()<.5?1:0;if(k==='ring'){p.ringP=[-1,-.5,0,.32,.585,1,1.46,2][r()*8|0];p.ring*=.8}}}
/* ───────── Roll listens: every idea is played quietly inside and judged by how it sounds. hear() gives the numbers of engine/Hear.h ───────── */
const HL=0,HB=1,HT=2,HLOW=3,HA=4,HN=5,HH=6,HP=8;
/* how different two hits sound, in dB. Quiet parts count less */
const apart=(a,b)=>{let s=0,w=0;for(let i=HP;i<a.length;i++){const m=Math.max(a[i],b[i])+60;if(m<=0)continue;s+=Math.abs(a[i]-b[i])*m;w+=m}return w?s/w:0};
/* a sound the way this drum would play it, with its effects */
const flatEar=(p,s)=>flatOne(s,p.ch,p.flt,p.res,{a:FYK.map(k=>p[k]||0),ringP:p.ringP,drvK:p.drvK,crK:p.crK,fltK:p.fltK,gen:4,deep:p.deep});
const AIM=wild=>5.5+9.5*wild;
function heardAlone(f,C,i,wild){const dx=i%2?1:-1,dy=i<2?1:-1,aim=AIM(wild),d=apart(f,C);
 return-Math.max(0,C[HL]-3-f[HL])*.45-Math.max(0,f[HL]-C[HL]-4)*.2-Math.max(0,-30-f[HL])*.3-Math.max(0,f[HH]-Math.max(C[HH]+4,-6))*.18-Math.max(0,d-aim*1.8)/aim-Math.max(0,.2-dy*(f[HB]-C[HB]))*.7-Math.max(0,.2-dx*(f[HT]-C[HT]))*.45}
/* a generator, so the window can do it a little at a time. Gives back what the drum should become */
function*listenRoll(pad,wild,hear,r=Math.random){
 const w={...pad,c:copy1(pad.c),v:pad.v.map(copy1),n:pad.n.slice(),own:pad.own.map((o,i)=>pad.lock[i]?o:0)};renew(w);rollFx(w,wild,r);
 const own=ownFor(w),ear=s=>Float32Array.from(hear(flatEar(w,s))),C=ear(w.c),aim=AIM(wild);yield;
 const L=[];for(let i=0;i<4;i++){L.push([]);if(w.lock[i]){L[i].push({s:w.v[i],f:ear(w.v[i]),q:0});yield;continue}for(let n=0;n<10;n++){const s=idea(w,i,wild,r,own),f=ear(s);L[i].push({s,f,q:heardAlone(f,C,i,wild)+.9*Math.min(1,apart(f,C)/aim)});yield}}
 const pick=L.map(l=>l.reduce((a,b)=>b.q>a.q?b:a));for(let turn=0;turn<3;turn++){let moved=false;for(let i=0;i<4;i++){let b=pick[i],bs=-1e9;for(const o of L[i]){let m=1;for(let j=0;j<4;j++)if(j!==i)m=Math.min(m,apart(o.f,pick[j].f)/aim);const q=o.q+1.6*m;if(q>bs+1e-6){bs=q;b=o}}if(b!==pick[i]){pick[i]=b;moved=true}}if(!moved)break}
 w.v=pick.map(o=>o.s);const used=w.n.filter((n,i)=>n&&(w.lock[i]||w.own[i]));pick.forEach((o,i)=>{if(w.lock[i]&&w.n[i]||w.own[i])return;w.n[i]=heardName(o,{s:w.c,f:C},used);used.push(w.n[i])});
 const o={c:w.c,v:w.v,n:w.n,own:w.own,gen:w.gen,fxBy:w.fxBy,drvK:w.drvK,crK:w.crK,ringP:w.ringP};for(const k of FXK)o[k]=w[k];return o}
/* the same for a single thing: one part, one value or one effect. Everything else about the drum stays, in the middle and in every corner that is not kept */
const ONLY={mat:['mat','m','sh'],at:['at','b']};
function rollOneFx(p,k,wild,r){const u=()=>clamp(.1+(.25+.55*wild)*r()**.8),o={};
 if(k==='ring'){o.ring=u()*.9;o.ringP=[-1,-.415,0,.3219,.585,1,1.4634,2][r()*8|0]}else if(k==='drive'){o.drive=u();o.drvK=r()*5|0}else if(k==='crush'){o.crush=u();o.crK=r()<.5?1:0}else if(k==='squash')o.squash=u();
 else if(k==='flt'){o.fltK=r()<.2+.3*wild?1:0;o.flt=o.fltK?-(.25+.45*r()):(r()<.65?-1:1)*(.08+(.2+.4*wild)*r());if(o.fltK){o.open=.3+.6*r();o.res=.2+.6*r()}}else if(k==='res'||k==='open')o[k]=clamp(r()*(.5+.5*wild));
 else if(k==='echo'){o.echo=.1+(.2+.4*wild)*r();o.echoT=r()*8|0}else if(k==='room')o.room=.12+(.25+.45*wild)*r();else if(k==='spring')o.spring=.18+(.3+.4*wild)*r();else if(k==='att'||k==='sus')o[k]=clamp((r()<.5?-1:1)*(.15+(.25+.6*wild)*r()),-1,1);
 /* and what is behind it, the wilder the more */
 const D=DEEPF(k).filter(d=>!/Mix|Low$|Cut|Wide|Slope/.test(d[0]));if(D.length){const q={...p,deep:{...p.deep}};for(const d of D)delete q.deep[d[0]];for(const d of D)if(r()<.25+.6*wild)setDeep(q,d[0],clamp(d[3]+gauss(r)*(.08+.3*wild)));o.deep=q.deep}
 return o}
function*listenOnly(pad,what,wild,hear,r=Math.random){
 const w={...pad,c:copy1(pad.c),v:pad.v.map(copy1),n:pad.n.slice(),tw:{...pad.tw},ch:pad.ch};renew(w);const ear=(p,s)=>Float32Array.from(hear(flatEar(p,s))),was=ear(w,w.c),aim=3+6*wild;yield;
 const fine=f=>-Math.max(0,was[HL]-3-f[HL])*.45-Math.max(0,f[HL]-was[HL]-5)*.2-Math.max(0,-30-f[HL])*.3-Math.max(0,f[HH]-Math.max(was[HH]+4,-6))*.18;
 if(FYK.includes(what)||what in{flt:1,res:1,echo:1,room:1,spring:1}){let b,bs=-1e9;for(let n=0;n<(what==='echo'||what==='room'||what==='spring'?1:10);n++){const o=rollOneFx(w,what,wild,r),f=ear({...w,...o},w.c),q=fine(f)+Math.min(1,apart(f,was)/aim)-Math.max(0,apart(f,was)-aim*2.2)/aim;if(q>bs){bs=q;b=o}yield}if(FXK.includes(what))b.fxBy='hand';return b}
 const keys=PARTKEYS[what]||ONLY[what]||[what],own=ownFor(w),put=(s,o)=>{const q=copy1(s);for(const k of keys)q[k]=k==='m'||k==='b'?o[k].slice():o[k];return q};for(const k of keys)delete w.tw[k];
 let c=w.c,bs=-1e9,C=was;const far=.4+.6*wild; // one thing alone may move further
 for(let n=0;n<16;n++){const s=put(w.c,variant(w.c,0,0,far,r,kindOf(w),w.ch)),f=ear(w,s),d=apart(f,was),q=fine(f)+1.4*Math.min(1,d/aim)-Math.max(0,d-aim*2)/aim;if(q>bs){bs=q;c=s;C=f}yield}
 const kept=[C];w.c=c;const used=w.n.filter((n,i)=>w.lock[i]||w.own[i]);
 for(let i=0;i<4;i++){if(w.lock[i]){kept.push(ear(w,w.v[i]));yield;continue}let b=w.v[i],bf=null;bs=-1e9;for(let n=0;n<6;n++){const s=put(w.v[i],idea({...w,hold:{}},i,far,r,own)),f=ear(w,s),q=fine(f)+1.2*Math.min(1,...kept.map(g=>apart(f,g)/aim));if(q>bs){bs=q;b=s;bf=f}yield}w.v[i]=b;kept.push(bf);if(!w.own[i]){w.n[i]=heardName({s:b,f:bf},{s:c,f:C},used);used.push(w.n[i])}}
 return{c:w.c,v:w.v,n:w.n,tw:w.tw,gen:w.gen}}
const copy1=s=>({...s,m:s.m.slice(),b:s.b.slice()});
/* named after what stands out to the ear, then after what it is made of. The sides of the map already say brighter and longer, so those words come last */
function heardName(o,c,used){const{s,f}=o,C=c.f,a=c.s,tone=1-Math.min(1,Math.max(f[HN],C[HN])*1.4),pd=(s.boom>s.body?1.35*(s.bp-a.bp):5.5*(s.p-a.p))*12;
 const l=[[Math.abs(f[HB]-C[HB])/1.7,f[HB]>C[HB]?'Brighter':'Darker'],[Math.abs(f[HT]-C[HT])/2.2,f[HT]>C[HT]?'Longer':'Shorter'],[Math.min(3,Math.abs(Math.max(-24,f[HLOW])-Math.max(-24,C[HLOW]))/4.5),f[HLOW]>C[HLOW]?'Boomier':'Thinner'],[Math.min(3,Math.abs(f[HA]-C[HA])/5),f[HA]>C[HA]?'Sharper':'Softer'],[Math.abs(f[HN]-C[HN])/.14,f[HN]>C[HN]?'Noisier':'Purer'],[Math.min(3,Math.abs(pd)/4)*tone,pd>0?'Higher':'Deeper'],[f[HH]>-5&&f[HH]>C[HH]+5?1.5:0,'Biting'],
  [s.w-a.w>.15?(s.w-a.w)*4*tone:0,'Warped'],[s.mb-a.mb>.2?(s.mb-a.mb)*4:0,'Flammed'],[Math.abs(s.mat-a.mat)*4.2*tone*(s.body>.3?1:.3),s.mat<.28?'Skin-like':s.mat<.68?'Wooden':'Metallic'],
  [(s.tx|0)!==(a.tx|0)&&s.air>.25?1.1+f[HN]:0,TXW[s.tx|0]],[(s.bk|0)!==(a.bk|0)&&s.body>.3?1.2+tone:0,BKW[s.bk|0]]].sort((x,y)=>y[0]-x[0]);
 return(l.find(e=>!used.includes(e[1]))||l[0])[1]}
const renamePad=pad=>{const used=[];pad.v.forEach((s,i)=>{if(pad.lock[i]&&pad.n[i]||pad.own[i])used.push(pad.n[i])});pad.v.forEach((s,i)=>{if(pad.lock[i]&&pad.n[i]||pad.own[i])return;pad.n[i]=nameIt(s,pad.c,used);used.push(pad.n[i])})};
/* what one note does: gate cuts the drum when the note ends, rolls is 0 (off), -1 (while held) or how many */
const NOTE0={gate:false,rolls:0,rate:3,acc:0,pit:0,lev:0,back:0,len:0};
const newPad=(name,c,ch)=>({name,c,v:[],n:['','','',''],lock:[false,false,false,false],own:[0,0,0,0],pos:[.5,.5],sc:.05,path:{on:false,by:2,pts:[]},tw:{},ch,mods:[],mute:false,solo:false,choke:0,out:0,lvl:.8,pan:.5,flt:0,res:0,echo:0,echoT:4,note:{...NOTE0},keep:false,hold:{},kind:-1,gen:4,pick:{},width:.5,att:0,sus:0,ring:0,drive:0,crush:0,squash:0,open:0,space:.5,room:0,spring:0,deep:{},ringP:.585,drvK:0,crK:0,fltK:0,fxBy:''});
const FYK=['width','att','sus','ring','drive','crush','squash','open','space'],DRVN=['Tube','Huge','Creature','Fracture','Tape'],CRN=['Bits','Codec'],FLTN=['Clean','Donut'];


/* ───────── deep settings: what is behind each effect. [key, effect, name, where it changes nothing, how it reads, what it does]. The order must match engine/Fx.h ───────── */
const c2=v=>v*2-1,sg=(v,u='%')=>Math.abs(v)<.01?'As is':(v>0?'+':'−')+Math.round(Math.abs(v)*100)+u,pc=v=>Math.round(v*100)+'%',secs=t=>t<1?Math.round(t*1000)+' ms':t.toFixed(1)+' s',tim=v=>sg(c2(v)),hzz=f=>f>=1000?(f/1000).toFixed(1)+' kHz':Math.round(f)+' Hz';
const DEEP=[['rgDrop','ring','Drop',.5,v=>Math.abs(v-.5)<.005?'Steady':(v>.5?'Falls ':'Climbs ')+(Math.abs(v-.5)*8).toFixed(1)+' oct','Drop: right starts the ring tone high and lets it fall, left starts it low.'],['rgEdge','ring','Edge',.5,v=>v<.35?'Sine':v>.75?'Square':v>.6?'Hard':'Round','Edge: from a soft sine to a hard square.'],['rgLow','ring','Keep lows',0,pc,'Keep lows: the low end goes around the effect untouched.'],
 ['dvPush','drive','Push',.5,v=>Math.abs(v-.5)<.01?'Even':v<.5?'Lows '+Math.round((.5-v)*200)+'%':'Highs '+Math.round((v-.5)*200)+'%','Push: which end of the sound is driven harder.'],['dvTone','drive','Tone',.5,v=>Math.abs(v-.5)<.01?'Even':v<.5?'Darker '+Math.round((.5-v)*200)+'%':'Brighter '+Math.round((v-.5)*200)+'%','Tone: darker or brighter after the drive.'],['dvLow','drive','Keep lows',0,pc,'Keep lows: the low end goes around the effect untouched.'],['dvMix','drive','Mix',1,pc,'Mix: how much of the clean drum is left.'],
 ['crA','crush','Rate',.5,tim,'Rate: how often the old sampler listens.'],['crB','crush','Bits',.5,tim,'Bits: how finely it measures.'],['crC','crush','Smoothing',.5,tim,'Smoothing: left is raw and glassy, right is muffled.'],['crLow','crush','Keep lows',0,pc,'Keep lows: the low end goes around the effect untouched.'],['crMix','crush','Mix',1,pc,'Mix: how much of the clean drum is left.'],
 ['sqAtt','squash','Attack',.5,tim,'Attack: right lets more of the hit through before it clamps down.'],['sqRel','squash','Release',1,v=>v>.995?'Holds':secs(.006*2**(8*v)),'Release: how soon it lets go. Short is louder and breathes, long holds on.'],['sqLow','squash','Keep lows',0,pc,'Keep lows: the low end goes around the effect untouched.'],['sqMix','squash','Mix',1,pc,'Mix: how much of the clean drum is left.'],
 ['flFol','flt','Opens',.5,v=>Math.abs(v-.5)<.005?'Still':(v>.5?'Up ':'Down ')+(Math.abs(v-.5)*12).toFixed(1)+' oct','Opens: every hit moves the filter up or down for a moment.'],['flTime','flt','Time',.5,v=>secs(.03*2**(v*5)),'Time: how long that movement takes.'],['flSlope','flt','Slope',1,v=>v<.5?'Gentle':'Steep','Slope: gentle is 12 dB per octave, steep is 24.'],
 ['ecRep','echo','Repeats',.5,tim,'Repeats: how many come back, without making them louder.'],['ecTone','echo','Tone',.5,v=>hzz(Math.min(21000,5200*2**((v-.5)*6))),'Tone: each repeat loses what is above this.'],['ecCut','echo','Low cut',.5,v=>hzz(130*2**((v-.5)*8)),'Low cut: each repeat loses what is below this.'],['ecWide','echo','Width',1,pc,'Width: from one place to bouncing left and right.'],['ecWan','echo','Wander',0,pc,'Wander: an old tape that cannot keep its speed.'],['ecShift','echo','Shift',.5,v=>sg((v-.5)*.7),'Shift: pulls the echo off the grid.'],
 ['rmSize','room','Size',.35,v=>v<.15?'Box':v<.32?'Closet':v<.5?'Room':v<.68?'Studio':v<.85?'Hall':'Cathedral','Size: how far away the walls are.'],['rmDec','room','Decay',.35,v=>secs(.15*2**(6.4*v)),'Decay: how long it rings.'],['rmPre','room','Delay',0,v=>secs(v*v*.2),'Delay: a gap between the drum and its room, so the hit stays clear.'],['rmTone','room','Tone',.55,v=>hzz(1100*2**(3.8*v)),'Tone: soft walls swallow the highs, hard walls keep them.'],['rmCut','room','Low cut',.4,v=>hzz(18*2**(5.4*v)),'Low cut: keeps the low end out of the room.'],['rmWide','room','Width',.8,pc,'Width: from mono to all around you.'],['rmMove','room','Movement',.15,pc,'Movement: the walls sway. A little hides ringing, a lot sounds seasick.'],
 ['sgDec','spring','Decay',.45,v=>secs(.5*2**(4.32*v)),'Decay: how long the springs keep bouncing.'],['sgTen','spring','Tension',.35,v=>v<.2?'Slack':v<.45?'Loose':v<.7?'Tight':'Taut','Tension: slack springs go boing, taut ones go tss.'],['sgLen','spring','Length',.6,pc,'Length: longer springs bounce more slowly. Turn it while they ring.'],['sgDrip','spring','Drip',.6,pc,'Drip: how much every bounce chirps and splashes.'],['sgTone','spring','Tone',.5,v=>hzz(1500*2**(2.4*v)),'Tone: how bright the springs are.'],['sgDrv','spring','Drive',.25,pc,'Drive: hits the springs harder, until they rattle.'],['sgWide','spring','Width',.7,pc,'Width: how far apart the springs hang.'],['sgCount','spring','Springs',.5,v=>1+Math.round(v*2)+'','Springs: one bounces plainly, three blur into each other.']];
const DEEPF=fx=>DEEP.filter(d=>d[1]===fx),deepAt=(p,k)=>p.deep?.[k]??DEEP.find(d=>d[0]===k)[3],setDeep=(p,k,v)=>{const d=DEEP.find(q=>q[0]===k);p.deep={...p.deep};if(Math.abs(v-d[3])<.002)delete p.deep[k];else p.deep[k]=+clamp(v).toFixed(4)};

/* ───────── kits ─────────
   One line per drum: what differs from its plain recipe in ROLES. Names of ingredients go in as words, effects belong to the drum */
const R_={
 half:['boom.9 bp.4 bl.42 bd.6 body.4 tail.22 air.14 at.35 al.18 tx=breath hb.45','bp.2 bl.78 body.3 bk=fm mat.14 bc.2 tx=breath','air.74 body.6 tx=wires tc.35 hb.35 ct.6','tx=hiss tc.6 tx2=foil tb.35 air.85 al.46','tx=foil tc.35 tx2=digital tb.25 al.2 air.75','tx=foil tc.85 tx2=hiss tb.3 al.68','tx=dust tc.8 air.75','bk=impossible mat.2 p.7 tail.14 tx=glass tc.35 air.18',
  'hb.6 bd.35 tail.56 tx=breath air.14 at.35','hb.55 bd.35 tail.5 tx=breath air.12 at.4','hb.6 tail.42 tx=breath air.12','bk=impossible mat.45 p.72 tail.2 tx=dust tc.3 air.08','bk=fm mat.72 bc.36 p.62 tail.74 tx=foil air.05','p.42 mat1 sh.55 body.62 tail.82 tx=foil tc.85 air.5 al.8','bk=loop mat.3 bc.62 p.36 body.8 w.45 boom.35 tail.34 tx=digital tc.6','bk=impossible mat.85 p.86 tail.55 tx=glass tc.5 air.5 at.8 al.6'],
 skin:['boom.55 bp.58 bl.22 bd.15 p.2 body.75 mat.04 tail.26 click.35 ct.2 smack.4 air.16 at.3 al.22 tx=breath tc.4 hb.55','boom.75 bp.3 bl.5 bd.2 p.1 body.75 mat.03 tail.52 ct.15 click.25 air.12 at.25 al.35 tx=breath hb.7','p.3 body.72 tail.4 air.62 al.6 at.52 ct.32 click.35 smack.4 tx=wires tc.62 hb.55','air.8 at.48 al.3 mb.8 body.25 p.55 tail.1 smack.5 tx=foil tc.2','body.22 p.8 tail.16 air.75 al.18 tx=foil tc.5 ct.8','body.4 p.7 mat1 sh.25 tail.58 air.6 al.62 tx=foil tc.95','air.8 at.72 al.36 mb.3 tx=dust tc.52','p.64 mat.5 body.92 tail.12 click.7 air.14 tx=dust tc.3',
  'p.15 body.92 boom.35 tail.62 ct.3 hb.75 air.1 at.3 tx=breath','p.26 body.92 boom.2 tail.55 ct.35 hb.7 air.1 at.35 tx=breath','p.44 body.96 tail.36 ct.25 smack.28 hb.65 air.1 tx=breath','p.7 mat.5 body.96 tail.15 ct.55 tx=dust tc.2 air.06','p.66 mat.88 body.9 tail.5 tx=foil air.05','p.4 mat1 sh.7 body.74 tail.86 air.46 al.8 tx=foil tc1','p.22 body.7 boom.4 bd.3 w.3 tail.34 air.5 at.42 al.5 tx=bubbles tc.12','p.84 mat.7 body.65 tail.42 air.55 at.78 al.5 tx=glass tc.35'],
 clean:['boom1 bp.28 bl.74 bd.82 body.22 bk=fm mat.14 bc.4 tail.14 click.3 smack.35 air.04 tx=hiss tc.1','boom1 bl.9 bd.6 bp.18 body.2 bk=fm mat.14 bc.1 click.12 smack.2 air.02 tx=hiss','bk=fm mat.28 bc.3 p.5 body.55 tail.14 air.85 at.74 al.3 tx=hiss tc.12 sl.15 smack.5 boom0 click.35','tx=hiss tc.15 at.36 al.5 mb1 air.9 body.1 smack.5','tx=hiss tc.05 al.18 air.8 body0','tx=hiss tc.05 al.62 air.8 body0','tx=digital tc.25 at.85 al.24 mb0 air.75','bk=fm mat.55 bc.25 p.72 tail.1 body.9 air.05 tx=hiss smack.2',
  'bk=fm mat.14 bc.16 bd.5 p.17 tail.52 body.9 boom.2 air.04 tx=hiss smack.2','bk=fm mat.14 bc.16 bd.5 p.28 tail.46 body.9 boom.1 air.04 tx=hiss smack.2','bk=fm mat.28 bc.22 bd.3 p.42 tail.3 body.9 boom0 tx=digital air.05 smack.2','bk=fm mat.43 bc.15 p.78 tail.1 body.95 tx=digital air.04 smack.1','bk=fm mat.78 bc.42 p.6 tail.72 body.9 tx=digital air.02','bk=fm mat1 bc.85 p.7 tail.66 body.5 tx=hiss tx2=digital tb.35 tc.3 air.75 al.84','bk=fm mat.14 bc.72 bd1 p.55 tail.26 body.9 boom.2 w0 tx=digital air.1','bk=fm mat.9 bc.3 p.85 tail.55 body.9 w0 tx=digital air.05'],
 broken:['bk=loop mat.15 bc.8 body.85 p.13 tail.3 w.25 boom.6 bl.32 tx=digital tc.8 air.15 at.4','bk=loop mat.04 bc.5 p.08 tail.55 body.85 boom.6 bl.6 w.45 tx=bubbles tc.2 air.15 at.35','bk=loop mat.7 bc.7 p.22 tail.34 body.85 tx=glass tc.9 air.62 at.5 al.62 smack.7 ct.9 w.25','tx=digital tc.8 tx2=foil tb.4 mb.8 at.5 al.36 air.85','tx=digital tc.62 at.92 al.14 air.8','bk=loop mat1 bc.4 body.6 p.7 tail.5 tx=glass tc.85 at.9 al.6 air.6','tx=bubbles tc.9 at.8 al.36 air.85 mb.3','bk=impossible mat.9 body.92 p.6 tail.16 tx=glass tc.2 air.15',
  'bk=loop mat.35 bc.35 p.15 tail.46 body.85 w.2 boom.3 tx=bubbles air.1','bk=loop mat.35 bc.35 p.27 tail.42 body.85 w.2 boom.15 tx=bubbles air.1','bk=impossible mat.7 p.4 body.92 tail.32 hb.85 w.25 tx=bubbles air.12','bk=loop mat.6 p.7 tail.1 bc.2 body.92 w.15 tx=glass tc.2 air.08','bk=impossible mat.95 p.58 tail.76 body.92 w.2 tx=glass tc.3 air.08','p.36 mat1 sh1 body.82 tail.9 bk2=loop bb.3 bc.5 tx=glass tc.8 air.45 al.8','bk=loop w.85 bc.9 mat.4 p.45 tail.36 body.9 boom.2 tx=digital tc.8 air.25','bk=impossible mat.6 p.92 tail.5 body.6 tx=glass tc.75 air.8 al.7 at.82'],
 dusty:['boom.95 bp.34 bl.46 bd.2 p.14 body.3 mat.1 tail.2 ct.05 click.1 smack.5 air.2 at.3 al.25 tx=breath tc.6 hb.55 drive.32 drvK4','boom1 bp.16 bl.8 bd.3 ct.1 click.1 smack.3 body.3 p.1 tail.4 tx=dust tc.4 air.1 at.3 hb.4 drive.25 drvK4','p.26 body.55 tail.24 ct.2 click.2 smack.75 air.7 at.4 al.5 tx=wires tc.7 tx2=dust tb.4 hb.45 crush.14','tx=dust tc.95 tx2=foil tb.35 at.44 al.44 mb.75 air.85 smack.6','tx=dust tc1 at.78 al.18 air.8 ct.6','tx=breath tc.65 at.8 al.6 air.8','tx=dust tc.62 at.7 al.42 mb.36 air.8','p.6 mat.5 body.9 tail.15 ct.45 tx=dust tc.45 air.15 hb.3',
  'p.13 body.86 boom.5 tail.58 ct.22 hb.8 tx=breath air.14 at.3','p.24 body.86 boom.3 tail.52 ct.26 hb.75 tx=breath air.12 at.32','p.4 body.94 tail.38 ct.2 hb.6 tx=dust tc.5 air.14','p.68 mat.46 body.94 tail.2 ct.4 tx=dust tc.3 air.08','bk=fm mat.43 bc.24 p.52 tail.72 body.85 w.12 crush.16 tx=dust tc.2 air.05','p.44 mat1 sh.3 body.5 tail.78 tx=foil tc.9 tx2=breath tb.4 air.6 al.8 at.75','tx=bubbles tc.3 air.8 at.5 al.52 bk=fm bk2=loop bb.3 mat.14 w.6 bc.4 p.3 body.6','tx=bubbles tc.65 air.75 at.78 al.6 bk=impossible mat.5 body.6 p.86 tail.45'],
 breakn:['boom.55 bp.62 bl.14 bd.55 p.24 body.78 mat.05 tail.1 ct.9 click.8 smack.72 air.18 at.55 al.1 tx=foil tc.3 hb.9 sl.4 squash.34','bk=loop mat.1 bc.7 p.1 body.5 tail.34 boom.9 bl.5 bd.5 tx=digital air.06 drive.3 drvK2','p.52 body.8 tail.15 ct.85 click.75 smack.85 air.85 at.82 al.26 tx=wires tc.2 hb.8 sl.42 squash.38','tx=foil tc.4 tx2=glass tb.4 mb.7 at.62 al.26 air.85 click.6 smack.8 sl.3','tx=foil tc.45 at.95 al.12 air.85 ct.9 click.7','p.76 mat1 sh.45 body.45 tail.46 tx=foil tc.95 al.5 air.7 at.92','tx=dust tc.72 at.84 al.2 mb.4 air.85','p.7 mat.56 body.95 tail.09 ct.9 click.9 tx=glass tc.4 air.2 al.12',
  'p.17 body.95 boom.3 tail.36 ct.7 click.6 hb.95 tx=foil tc.2 air.12 squash.2','p.3 body.95 boom.1 tail.3 ct.72 click.6 hb.9 tx=foil tc.2 air.12 squash.2','p.46 body.96 tail.22 ct.6 click.6 hb.8 tx=dust tc.3 air.12','bk=impossible mat.35 p.8 tail.09 ct.9 body.95 tx=glass tc.3 air.1','p.72 mat1 sh.35 body.9 tail.52 ct.8 tx=foil air.08','p.5 mat1 sh.85 body.75 tail.68 ct.8 tx=foil tc.9 air.6 al.64 at.92','bk=loop mat.55 bc1 w.6 p.4 tail.26 body.95 boom.15 tx=digital tc.9 air.3','tx=glass tc1 air.9 at.86 al.5 bk=impossible mat.8 p.95 tail.36 body.55']};
const KITS=[
 {n:'Half and half',ch:[.36,.44,.2],wild:.6,r:R_.half,g:0,bg:'#3b3d4b'},
 {n:'Skin and wood',ch:[.9,.05,.05],wild:.45,r:R_.skin,g:3,air:.36,fin:.35,bg:'#554a40'},
 {n:'Clean circuits',ch:[.04,.92,.04],wild:.5,r:R_.clean,g:0,air:.18,fin:.5,duck:.2,bg:'#28444f'},
 {n:'Broken furniture',ch:[.12,.06,.82],wild:.85,r:R_.broken,g:1,air:.3,spring:.5,bg:'#4d394c'},
 {n:'Dusty swing',ch:[.6,.3,.1],wild:.55,r:R_.dusty,g:4,air:.32,spring:.7,fin:.62,dust:.36,duck:.45,bpm:88,bg:'#5a4a3a'},
 {n:'Breakneck',ch:[.62,.1,.28],wild:.7,r:R_.breakn,g:5,air:.2,fin:.7,dust:.08,bpm:176,bg:'#463238'}];
/* "boom.9 tx=foil drvK4" → sound numbers, and what belongs to the drum itself */
function recipe(R,line){const s=roleSound(R),p={};s.hb=.2;s.sl=.5;s.bc=.35;s.tx=0;s.tc=.4;for(const w of line.split(' ')){const m=w.match(/^([a-z]+(?:2|K)?)(=)?([a-z]+|[\d.]+)$/),k=m[1],v=m[2]?(k[0]==='t'?TX[m[3]]:BK[m[3]]):+m[3];if(k in s)s[k]=v;else p[k]=v}if(!/ tc|^tc/.test(line))s.tc=TCH[s.tx];s.m=modesOf(s);s.b=genBands(s.at);return[s,p]}
/* the kits' corners, chosen by ear: a seed and four names per drum. Written by make-corners.js */
const CORNERS=[[[15,"Noisier,Tonal,Deeper,Purer"],[77,"Metallic,Brighter,Noisier,Purer"],[115,"Thinner,Noisier,Hissing,Boomier"],[179,"Thinner,Tinny,Boomier,Purer"],[218,"Hissing,Boomier,Flanged,Purer"],[261,"Deeper,Boomier,Tonal,Darker"],[347,"Sharper,Purer,Boomier,Darker"],[369,"Metallic,Higher,Deeper,Boomier"],[407,"Flanged,Metallic,Tonal,Noisier"],[487,"Metallic,Thinner,Deeper,Tonal"],[514,"Metallic,Noisier,Boomier,Deeper"],[568,"Higher,Skin-like,Metallic,Deeper"],[634,"Natural,Higher,Skin-like,Unreal"],[654,"Hissing,Noisier,Purer,Boomier"],[728,"Noisier,Brighter,Deeper,Tonal"],[772,"Skin-like,Higher,Tonal,Deeper"]],[[1017,"Noisier,Hissing,Wooden,Deeper"],[1065,"Noisier,Longer,Shorter,Metallic"],[1123,"Thinner,Higher,Wooden,Deeper"],[1169,"Higher,Noisier,Boomier,Purer"],[1215,"Higher,Longer,Warped,Deeper"],[1298,"Purer,Glassy,Darker,Flanged"],[1346,"Sharper,Purer,Unreal,Boomier"],[1385,"Metallic,Hissing,Deeper,Skin-like"],[1409,"Metallic,Higher,Deeper,Purer"],[1490,"Thinner,Metallic,Wooden,Deeper"],[1517,"Higher,Wooden,Boomier,Deeper"],[1568,"Higher,Metallic,Deeper,Tonal"],[1621,"Higher,Wooden,Skin-like,Deeper"],[1664,"Noisier,Purer,Boomier,Tonal"],[1706,"Thinner,Flanged,Breathy,Metallic"],[1754,"Unreal,Higher,Boomier,Skin-like"]],[[2002,"Noisier,Higher,Metallic,Wooden"],[2090,"Higher,Noisier,Natural,Skin-like"],[2102,"Purer,Longer,Flanged,Darker"],[2165,"Purer,Flanged,Darker,Sharper"],[2213,"Sharper,Higher,Deeper,Purer"],[2277,"Noisier,Longer,Sharper,Deeper"],[2303,"Purer,Thinner,Sharper,Softer"],[2366,"Skin-like,Natural,Deeper,Warped"],[2419,"Wooden,Warped,Thinner,Noisier"],[2457,"Thinner,Wooden,Metallic,Deeper"],[2531,"Natural,Warped,Boomier,Metallic"],[2562,"Natural,Unreal,Metallic,Deeper"],[2638,"Natural,Skin-like,Wooden,Higher"],[2651,"Thinner,Noisier,Shorter,Purer"],[2728,"Thinner,Higher,Metallic,Boomier"],[2780,"Wet,Skin-like,Wooden,Longer"]],[[3008,"Metallic,Tonal,Unreal,Noisier"],[3053,"Tonal,Higher,Metallic,Natural"],[3109,"Noisier,Brighter,Unreal,Warped"],[3161,"Noisier,Flanged,Boomier,Darker"],[3243,"Purer,Biting,Boomier,Darker"],[3271,"Skin-like,Deeper,Boomier,Darker"],[3303,"Noisier,Higher,Boomier,Deeper"],[3358,"Skin-like,Higher,Boomier,Deeper"],[3416,"Thinner,Natural,Noisier,Skin-like"],[3485,"Thinner,Noisier,Deeper,Metallic"],[3504,"Higher,Noisier,Tonal,Deeper"],[3558,"Higher,Natural,Boomier,Darker"],[3644,"Skin-like,Higher,Boomier,Deeper"],[3674,"Purer,Thinner,Flanged,Boomier"],[3721,"Thinner,Boomier,Glassy,Noisier"],[3753,"Noisier,Tonal,Boomier,Darker"]],[[4006,"Noisier,Higher,Hissing,Tonal"],[4089,"Breathy,Noisier,Warped,Tonal"],[4141,"Thinner,Flanged,Tonal,Purer"],[4193,"Noisier,Hissing,Deeper,Tonal"],[4203,"Hissing,Softer,Purer,Darker"],[4269,"Purer,Tinny,Deeper,Boomier"],[4343,"Flammed,Noisier,Purer,Unreal"],[4389,"Tonal,Metallic,Deeper,Unreal"],[4446,"Noisier,Hissing,Tonal,Purer"],[4479,"Noisier,Thinner,Metallic,Deeper"],[4501,"Tonal,Higher,Boomier,Metallic"],[4558,"Higher,Unreal,Metallic,Boomier"],[4622,"Metallic,Higher,Unreal,Boomier"],[4694,"Noisier,Purer,Deeper,Boomier"],[4709,"Thinner,Noisier,Wooden,Natural"],[4794,"Skin-like,Noisier,Deeper,Metallic"]],[[5035,"Deeper,Thinner,Metallic,Tonal"],[5065,"Metallic,Tonal,Noisier,Deeper"],[5133,"Thinner,Flanged,Metallic,Warped"],[5170,"Boomier,Hissing,Darker,Noisier"],[5201,"Higher,Softer,Boomier,Deeper"],[5298,"Sharper,Purer,Darker,Boomier"],[5309,"Purer,Boomier,Sharper,Longer"],[5369,"Noisier,Warped,Skin-like,Boomier"],[5416,"Warped,Metallic,Deeper,Tonal"],[5467,"Thinner,Metallic,Flanged,Deeper"],[5528,"Metallic,Higher,Boomier,Tonal"],[5564,"Boomier,Natural,Darker,Deeper"],[5605,"Purer,Noisier,Boomier,Tonal"],[5670,"Skin-like,Boomier,Darker,Purer"],[5701,"Higher,Tonal,Boomier,Deeper"],[5782,"Skin-like,Longer,Boomier,Darker"]]];
function makeKit(i){
 const K=KITS[i],r=rng(71+i*13),pads=ROLES.map((R,j)=>{
  const[s,own]=recipe(R,K.r[j]),ch=K.ch.map(v=>Math.max(.01,v+(r()-.5)*.24)),t=ch[0]+ch[1]+ch[2],p=newPad(R[0],s,ch.map(v=>v/t));
  p.pan=[.5,.5,.5,.52,.6,.62,.36,.42,.36,.62,.66,.33,.68,.4,.5,.3][j];p.lvl=[.92,.9,.85,.78,.6,.58,.5,.65,.8,.78,.72,.62,.55,.6,.65,.52][j];p.width=[.4,.2,.5,.6,.5,.7,.7,.5,.5,.5,.5,.5,.6,.85,.6,.85][j];p.space=[.35,.15,.5,.55,.4,.5,.5,.6,.5,.5,.55,.6,.6,.5,.6,.65][j];
  Object.assign(p,own);if(j===4||j===5)p.choke=1;p.kind=j;
  const q=CORNERS[i]?.[j];rollPad(p,K.wild,q?rng(q[0]):r);if(q)p.n=q[1].split(',');return p});
 pads[2].pos=[.62,.4];pads[2].sc=.09;pads[4].sc=.1;
 pads[2].mods=[{s:4,d:'tail',a:.4}];pads[4].mods=[{s:4,d:'tail',a:.35},{s:3,d:'air',a:.25}];pads[0].mods=[{s:6,d:'smack',a:.25}];pads[14].mods=[{s:0,d:'p',a:.3}];
 pads.forEach(p=>p.mods.push({s:7,d:'x',a:.6}));                 // press harder after the hit and it slides toward its longer side
 if(i===4){pads[7].echo=.3;pads[7].echoT=5}if(i===5){pads[15].echo=.24;pads[15].echoT=4}if(i===3){pads[15].note.back=2;pads[15].note.len=2;pads[14].echo=.35;pads[14].echoT=3}
 return pads}
const SRC2=()=>[{k:'press',n:'Pressure',curve:.5},{k:'wheel',n:'Mod wheel',smooth:.15}];
const freshState=k=>{const K=KITS[k];return{v:6,name:'',seq:newSeq(),shared:false,spring:K.spring??0,own:null,bend:2,kit:k,pads:makeKit(k),bpm:K.bpm||112,air:K.air??.28,fin:K.fin??.45,dust:K.dust??0,duck:K.duck??0,dpad:0,rep:false,keys:-1,danger:.5,sel:2,key:-1,scale:0,src:[
 {k:'lfo',n:'LFO 1',shape:0,rate:3},{k:'lfo',n:'LFO 2',shape:4,rate:4},{k:'env',n:'Envelope',pts:[[0,0],[.12,1],[.45,.3],[1,0]],len:.5},{k:'drift',n:'Drift',speed:.35},
 {k:'steps',n:'Steps',v:[.1,.2,1,.1,.3,.2,.8,.35]},{k:'follow',n:'Follow',pad:0,rel:.4},{k:'touch',n:'Touch',by:0,curve:.5,max:.6},...SRC2()]}};
/* projects saved by earlier versions */
const migrate=s=>{if(!s||s.pads?.length!==16||!s.src)return null;
 if(s.v===1){s.key??=-1;s.scale??=0;const o=s.src,all=s.pads.flatMap(p=>p.mods),steps=all.some(m=>m.s===4),count=all.some(m=>m.s===7),gap=all.filter(m=>m.s===6).length;
  s.pads.forEach(p=>{p.path??={on:false,by:2,pts:[]};p.mods=p.mods.filter(m=>!(m.s===8&&m.d==='click')).map(m=>({...m,s:m.s===7?4:m.s===8?6:m.s}))});
  if(count&&!steps&&o[7]?.every)o[4].v=Array.from({length:o[7].every},(_,i)=>i===o[7].every-1?1:.05);
  s.src=[...o.slice(0,6),{k:'touch',n:'Touch',by:gap?1:0,curve:.5,max:o[6]?.max??.6}];s.dust=0;s.duck=0;s.dpad=0;s.rep=false;s.keys=-1;s.v=2}
 if(s.v===2){if(s.src.length!==7)return null;s.pads.forEach(p=>[p.c,...p.v].forEach(q=>q.b??=genBands(q.at)));s.src.push(...SRC2());s.bend=2;s.own=null;s.name='';s.pads.forEach((p,i)=>{p.flt=p.res=p.echo=0;p.echoT=4;p.note={...NOTE0};p.keep=false;p.hold={};p.kind=i});s.v=3}
 if(s.v===3){if(s.src.length!==9)return null;s.spring=0;s.pads.forEach(upPad);s.v=4}
 if(s.v===4){if(!s.seq){const q=newSeq(),o=s.groove<0&&s.own?fromEvents(s.own):fromGroove(GROOVES[clamp(s.groove|0,0,GROOVES.length-1)]),i=q.list.findIndex(p=>p.n===o.n);if(i>0)q.list[i]=q.list[0];q.list[0]=o;q.sel=q.lane=0;s.seq=q}delete s.groove;s.v=5}
 /* the shared room of older projects stays as it was; from now on every drum has its own */
 if(s.v===5){s.pads.forEach(upPad);s.shared=true;s.v=6}
 return s.v===6&&s.src.length===9&&s.seq?.list?.length===4?s:null};
/* a drum saved before version 4 gets everything new at the setting that changes nothing, so it sounds as it did */
function upPad(p){if(!p.deep){p.deep={};p.room=p.spring=0}if(p.gen!==undefined)return p;[p.c,...p.v].forEach(q=>Object.assign(q,EX0()));return Object.assign(p,{gen:0,pick:{},width:.5,att:0,sus:0,ring:0,drive:0,crush:0,squash:0,open:0,space:p.out>0?0:.5,ringP:.585,drvK:0,crK:0,fltK:0,fxBy:''})}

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
const KIND={click:0,smack:1,air:2,body:3,tail:4,boom:5,p:6,x:7,y:8,flt:9,res:10,echo:11,width:12,att:13,sus:14,ring:15,drive:16,crush:17,squash:18,open:19,space:20,room:21,spring:22},PTW=['click','smack','air','body','tail','boom','p'],FTW=['bp','bl','at','al','ct','bd','mat','mb','w','tc','bc'];
const flatSound=(s,o=[])=>{for(const k of KEYS)o.push(s[k]);for(const v of s.m)o.push(v);for(const v of s.b)o.push(v);for(const k of EX)o.push(s[k]||0);return o};
/* an impossible body has its own overtones for every setting of its dimensions, so those are worked out here */
const impAt=(s,d)=>{if(s.bk!==BK.impossible||!d)return s;const g=impModes(s.mat+d),t=Math.min(1,Math.abs(d)*3);return{...s,m:s.m.map((v,i)=>lerp(v,g[i],t))}};
/* how much a hand or a stick changes the drum from hit to hit, by kind */
const HAND=[0,0,.12,0,.12,.12,.25,.2,.45,.45,.9,.4,.3,.2,0,0];
function flatPad(p,pads){const o=[];[p.c,...p.v].forEach(s=>flatSound(impAt(s,p.tw.mat||0),o));o.push(p.sc);FTW.forEach(k=>o.push(p.tw[k]||0));o.push(...p.ch,p.path.on?1:0,p.path.by,p.path.pts.length);for(let i=0;i<48;i++){const q=p.path.pts[i]||[.5,.5];o.push(q[0],q[1])}
 o.push(Math.min(12,p.mods.length));for(let i=0;i<12;i++){const m=p.mods[i];m?o.push(m.s,KIND[m.d],m.a):o.push(0,0,0)}o.push(p.choke,p.out,p.mute||pads&&pads.some(q=>q.solo)&&!p.solo?0:1);const n=p.note||NOTE0;o.push(n.gate?1:0,n.rolls,n.rate,n.acc,n.pit,n.lev,n.back,n.len,p.echoT??4,p.aflt||0,p.ares||0,...(p.afx||[.5,0,0,0,0,0,0,0,.5]),p.ringP??.585,p.drvK||0,p.crK||0,p.fltK||0,p.gen??4,p.hum??((p.gen??4)>3?HAND[kindOf(p)]||0:0),...DEEP.map(d=>p.deep?.[d[0]]??d[3]));return o}
/* one sound on its own, with the effects it was played with. fx: {a: amounts, ringP, drvK, crK, fltK, gen} */
const flatOne=(s,ch,flt=0,res=0,fx={})=>flatPad({aflt:flt,ares:res,afx:fx.a,ringP:fx.ringP,drvK:fx.drvK,crK:fx.crK,fltK:fx.fltK,gen:fx.gen,deep:fx.deep,hum:0,c:s,v:[s,s,s,s],sc:0,tw:{},ch,path:{on:false,by:0,pts:[]},mods:[],choke:0,out:0});
function flatGlob(S){const o=[S.key,S.scale,S.dpad,S.rep?1:0,S.keys,S.bpm,S.bend||2,S.shared?0:1],pad24=a=>{while(a.length<24)a.push(0);o.push(...a)};const[a,b,e,d,s,f,t,q,w]=S.src;pad24([a.shape,RATES[a.rate][1]]);pad24([b.shape,RATES[b.rate][1]]);pad24([e.len,Math.min(8,e.pts.length),...e.pts.slice(0,8).flat()]);pad24([d.speed]);pad24([s.v.length,...s.v.slice(0,16)]);pad24([f.pad,f.rel]);pad24([t.by,t.curve,t.max]);pad24([q.curve]);pad24([w.smooth]);return o}
/* the values a DAW can automate: 11 per drum, then 4 for the kit, then filter, resonance and echo per drum */
const flatParams=S=>{const o=[];for(const p of S.pads)o.push(p.pos[0],p.pos[1],...PTW.map(k=>p.tw[k]||0),p.lvl,p.pan);o.push(S.air,S.fin,S.dust,S.duck);for(const p of S.pads)o.push(p.flt||0,p.res||0,p.echo||0);o.push(S.spring||0);for(const p of S.pads)o.push(...FYK.map(k=>p[k]||0));for(const k of['room','spring'])for(const p of S.pads)o.push(p[k]||0);return o};
if(typeof module!=='undefined')Object.assign(module.exports,{freshState,EX,TEX,BOD,TX,BK,FYK,ING,ingredients,dress,startOf,swap,choose,renew,rollFx,mixS,upPad,impModes,makeKit,recipe,soundAt,flatPad,flatGlob,flatParams,flatOne,flatSound,KITS,GROOVES,ROLES,roleSound,KEYS,midiFile,setTaste,rollPad,listenRoll,listenOnly,heardAlone,heardName,apart,AIM,CORNERS,rng,flatEar,DEEP,DEEPF,deepAt,setDeep,drumTags,kitTags,placeOf,EARS,migrate,hintOf,genModes,genBands,PARTS,HAND,renew,kindOf});
