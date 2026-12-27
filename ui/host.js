/* Where the sound comes from. Inside the plugin that is the native engine; in a browser it is the same engine as
   WebAssembly, running in an audio worklet. The interface only talks to Host and never knows which one it has. */
'use strict';
const HitInfo=a=>{const s={};KEYS.forEach((k,i)=>s[k]=a[8+i]);s.m=a.slice(24,60);s.b=a.slice(60,76);EX.forEach((k,i)=>s[k]=a[76+i]);return{pad:a[0],vel:a[1],X:a[2],Y:a[3],dur:a[4],from:a[5]>=0?[a[5],a[6]]:null,n:a[7],semis:a[88]>500?a[88]-1000:null,flt:a[89]||0,res:a[90]||0,fx:a.slice(91,100),cl:a.slice(100,103),skip:a[103]||0,deep:a[104]?Object.fromEntries(DEEP.map((d,i)=>[d[0],a[105+i]])):null,s}};
const wasmBytes=()=>Uint8Array.from(atob(CK_WASM),c=>c.charCodeAt(0));
const wasmImports={env:{emscripten_notify_memory_growth(){}},wasi_snapshot_preview1:{proc_exit(){},fd_write:()=>0,fd_close:()=>0,fd_seek:()=>0}};
/* one engine instance with a message interface; shared by the worklet and the fallback */
function EngineBox(mod,sr,imports,post){
 const e=new WebAssembly.Instance(mod,imports).exports;e._initialize&&e._initialize();e.ck_init(sr);const F=(p,n)=>new Float32Array(e.memory.buffer,p,n);let since=0;
 return{msg(d){const put=a=>F(e.ck_in(),a.length).set(a);
   switch(d[0]){case'pad':put(d[2]);e.ck_pad(d[1]);break;case'glob':put(d[1]);e.ck_glob();break;case'params':put(d[1]);e.ck_params(d[1].length);break;case'param':e.ck_param(d[1],d[2]);break;case'pats':put(d[1]);e.ck_pats(d[1].length);break;case'keys':e.ck_keys(d[1],d[2]);break;
    case'hit':e.ck_hit(d[1],d[2],d[3]||0);break;case'off':e.ck_off(d[1]);break;case'snip':{const x=d[1];for(let i=0;i<x.length||!i;i+=4000){const c=x.subarray(i,i+4000);put(c);e.ck_snip(x.length,d[2],i,c.length)}break}case'key':e.ck_key(d[1],d[2],d[3],d[4]);break;case'keyoff':e.ck_keyoff(d[1]);break;case'hear':put(d[1]);e.ck_pad(16);e.ck_audition(.9);break}},
  run(L,R){const n=L.length;e.ck_process(n,0,0,0);L.set(F(e.ck_left(),n));R.set(F(e.ck_right(),n));const h=[];while(e.ck_pop())h.push(Array.from(F(e.ck_info(),150)));since+=n;if(h.length||since>sr/30){e.ck_meters();post({h,m:Array.from(F(e.ck_info(),99)),beat:e.ck_beat(),time:e.ck_time(),k:[e.ck_shown(0),e.ck_shown(1)],z:e.ck_salt()});since=0}}}}
const Host=(()=>{
 const J=window.__JUCE__&&window.__JUCE__.backend,H={plugin:!!J,on:{},beat0:0,time0:0,at:performance.now(),bpm:120,running:false,daw:false,held:[0,0],salt:0};let send=()=>{},last={pads:[],glob:'',seq:'',par:null};
 H.beat=()=>H.beat0+(H.running?(performance.now()-H.at)/60000*H.bpm:0);H.time=()=>H.time0+(H.running?(performance.now()-H.at)/1000:0);
 const got=d=>{H.beat0=d.beat;H.time0=d.time;H.at=performance.now();H.running=true;H.meters=d.m;H.salt=d.z;if(d.k&&(d.k[0]!==H.held[0]||d.k[1]!==H.held[1])){H.held=d.k;H.on.held&&H.on.held()}d.h.forEach(a=>H.on.hit&&H.on.hit(HitInfo(a)))};
 /* sends only what changed since last time */
 H.sync=S=>{S.pads.forEach((p,i)=>{const f=flatPad(p,S.pads),j=f.join();if(last.pads[i]!==j){last.pads[i]=j;send(['pad',i,f])}});const g=flatGlob(S),gj=g.join();if(gj!==last.glob){last.glob=gj;send(['glob',g])}
  const q=flatPats(S.seq),qj=q.join();if(qj!==last.seq){last.seq=qj;send(['pats',q])}
  const p=flatParams(S);if(!last.par)send(['params',p]);else p.forEach((v,i)=>{if(Math.abs(v-last.par[i])>1e-5)send(['param',i,v])});last.par=p;if(!H.daw)H.bpm=S.bpm};
 H.hit=(i,v,held)=>send(['hit',i,v,held?1:0]);H.off=i=>send(['off',i]);H.key=(i,s,v,n)=>send(['key',i,s,v,n]);H.keyoff=n=>send(['keyoff',n]);/* the keys of the four octaves that are down in the window, 0 is C3 */
 H.keys=on=>{const m=[0,0];for(const k of on)m[k/24|0]|=1<<k%24;send(['keys',...m])};H.hear=(s,ch,f,q,x)=>send(['hear',flatOne(s,ch,f,q,x)]);const b64=u=>{let t='';for(let i=0;i<u.length;i+=8192)t+=String.fromCharCode(...u.subarray(i,i+8192));return btoa(t)};
 H.snip=(x,sr)=>{if(!J)return send(['snip',Float32Array.from(x),sr]);const q=new Int16Array(x.length);for(let i=0;i<x.length;i++)q[i]=clamp(x[i],-1,1)*32767;send(['snip',b64(new Uint8Array(q.buffer)),sr])};
 /* a hit as audio or a groove as MIDI, dragged out of the window (drag) or just written to disk */
 H.out=(kind,name,data,drag)=>J&&J.emitEvent('ui',['out',kind,name,kind==='midi'?b64(data):data,drag?1:0]);H.samples=(...a)=>J&&J.emitEvent('ui',['samples',...a]);H.save=j=>J&&J.emitEvent('ui',['save',j]);H.space=()=>J&&J.emitEvent('ui',['space']);H.size=z=>J&&J.emitEvent('ui',['size',z]);H.panel=on=>J&&J.emitEvent('ui',['panel',on?1:0]);H.start=()=>{};
 if(J){
  send=d=>J.emitEvent('ui',d);J.addEventListener('eng',got);J.addEventListener('params',l=>{for(const[i,v]of l){if(last.par)last.par[i]=v;H.on.param&&H.on.param(i,v)}});J.addEventListener('host',d=>{H.daw=d.playing;H.bpm=d.bpm;H.on.tempo&&H.on.tempo(d)});J.addEventListener('tape',l=>H.on.tape&&H.on.tape(l.map(HitInfo)));J.addEventListener('note',t=>H.on.note&&H.on.note(t));
  /* the library is a folder of files; every question gets one answer */
  let ask=0;const wait={};J.addEventListener('lib',d=>{const f=wait[d.id];delete wait[d.id];f&&f(d.data)});H.lib=async(op,...a)=>{const d=await new Promise(f=>{wait[++ask]=f;J.emitEvent('ui',['lib',ask,op,...a])});if(op!=='load')return d;try{return JSON.parse(d).data}catch(e){return null}};
  H.boot=cb=>{let done=false;J.addEventListener('state',d=>{if(done&&!d.again)return;done=true;last={pads:[],glob:'',seq:'',par:null};cb(d.json||null,d.params||null,d.panel)});J.emitEvent('ui',['ready'])};
 }else{
  /* in a browser the library lives in this browser's storage */
  const L=()=>{try{return JSON.parse(localStorage.getItem('ciperki-lib'))||{}}catch(e){return{}}},W=l=>{try{localStorage.setItem('ciperki-lib',JSON.stringify(l));return true}catch(e){return false}};let mem={};
  H.lib=async(op,k,n,x,y)=>{const l=Object.assign({kit:{},drum:{},set:{}},L(),mem),put=()=>{if(W(l))mem={};else mem=l;return true};switch(op){
   case'list':return['kit','drum'].flatMap(q=>Object.keys(l[q]).map(m=>({kind:q,name:m,tags:l[q][m].tags,look:l[q][m].look})));case'load':return l[k][n]?.data||null;case'save':l[k][n]=JSON.parse(x);return put();case'delete':delete l[k][n];return put();
   case'rename':if(l[k][x]||!l[k][n])return false;l[k][x]=l[k][n];delete l[k][n];return put();case'get':return l.set[k]??null;case'set':l.set[k]=n;return put();case'start':l.set.start=k?JSON.parse(k):null;return put();case'copy':try{await navigator.clipboard.writeText(k)}catch(e){}l.set.clip=k;return put();
   case'paste':{let t='';try{t=await navigator.clipboard.readText()}catch(e){}return t.startsWith('ciperki')?t:l.set.clip||''}}};
  H.boot=async cb=>{cb((await H.lib('get','start'))||null,null)};let queue=[],box=null;send=d=>{queue.push(d);if(box)flush()};const flush=()=>{for(const d of queue.splice(0))box(d)};
  /* audio can only start from a click or key press */
  H.start=()=>{if(H.ctx){if(H.ctx.state==='suspended')H.ctx.resume();return}const C=H.ctx=new(window.AudioContext||window.webkitAudioContext)({latencyHint:'interactive'}),bytes=wasmBytes();
   const viaScript=()=>{const n=C.createScriptProcessor(1024,0,2),b=EngineBox(new WebAssembly.Module(bytes),C.sampleRate,wasmImports,got);n.onaudioprocess=e=>b.run(e.outputBuffer.getChannelData(0),e.outputBuffer.getChannelData(1));n.connect(C.destination);H.node=n;box=d=>b.msg(d);flush()};
   if(!C.audioWorklet)return viaScript();
   const code=EngineBox.toString()+`;class P extends AudioWorkletProcessor{constructor(o){super();const im={env:{emscripten_notify_memory_growth(){}},wasi_snapshot_preview1:{proc_exit(){},fd_write:()=>0,fd_close:()=>0,fd_seek:()=>0}};this.b=EngineBox(new WebAssembly.Module(o.processorOptions.w),sampleRate,im,d=>this.port.postMessage(d));this.port.onmessage=e=>this.b.msg(e.data)}process(i,o){this.b.run(o[0][0],o[0][1]);return true}}registerProcessor('ciperki',P)`;
   const url=URL.createObjectURL(new Blob([code],{type:'text/javascript'}));C.audioWorklet.addModule(url).catch(()=>C.audioWorklet.addModule('data:text/javascript;base64,'+btoa(code))).then(()=>{const n=new AudioWorkletNode(C,'ciperki',{numberOfInputs:0,outputChannelCount:[2],processorOptions:{w:bytes}});n.port.onmessage=e=>got(e.data);n.onprocessorerror=()=>{if(!H.fell){H.fell=1;n.disconnect();viaScript()}};n.connect(C.destination);H.node=n;box=d=>n.port.postMessage(d);flush()}).catch(viaScript)}}
 /* sample import: runs the matcher in small slices so the interface stays responsive */
 let M=null;const F=(p,n)=>new Float32Array(M.memory.buffer,p,n),tick=()=>new Promise(r=>setTimeout(r));
 const ear=async()=>{if(!M){const{instance}=await WebAssembly.instantiate(wasmBytes(),wasmImports);M=instance.exports;M._initialize&&M._initialize()}};
 /* what one hit of these numbers sounds like (see engine/Hear.h). Call ready first */
 H.ready=ear;H.hears=f=>{F(M.ck_in(),f.length).set(f);return F(M.ck_ear(.85),113)};
 const run=async(step,progress)=>{let q=0;while(q<1){const t=performance.now();while(q<1&&performance.now()-t<14)q=step();progress&&progress(q);await tick()}};
 const read=p=>{const a=Array.from(F(p,80)),s={};KEYS.forEach((k,i)=>s[k]=a[i]);s.m=a.slice(16,52);s.b=a.slice(52,68);EX.forEach((k,i)=>s[k]=a[68+i]);return s};
 const give=(x,most)=>{const n=Math.min(x.length,most),p=M.ck_sample(n);F(p,n).set(x.subarray(0,n))};
 H.match=async(x,sr,progress)=>{await ear();give(x,Math.floor(sr*4));if(!M.ck_match_begin(sr))return null;await run(()=>M.ck_match_step(),progress);return read(M.ck_match_result())};
 /* what is in this recording? x is mono at 48 kHz */
 H.listen=async(x,progress)=>{await ear();give(x,48000*600);M.ck_listen_begin();await run(()=>M.ck_listen_step(),progress);M.ck_listen_info();const[nd,ne,bpm,beats,start,loop,hits]=F(M.ck_info(),7),drums=[];
  for(let i=0;i<nd;i++){M.ck_listen_drum(i);const[cls,conf,count,at,gap,alone,mix,pitch,decay,loud]=F(M.ck_info(),10);const p=M.ck_listen_cut(i,57600),n=F(M.ck_info(),1)[0];drums.push({cls,conf,count,at,gap,alone:!!alone,mix,pitch,decay,loud,cut:F(p,n).slice()})}
  const ev=[],q=F(M.ck_listen_events(),ne*3).slice();for(let i=0;i<ne;i++)ev.push([q[i*3],q[i*3+1],q[i*3+2]]);return{drums,ev,bpm,beats,start,loop:!!loop,hits}};
 H.rebuild=async(i,progress)=>{if(!M.ck_match_drum(i))return null;await run(()=>M.ck_match_step(),progress);return read(M.ck_match_result())};
 H.retake=async(i,k)=>{if(!M.ck_match_take(i,k))return null;await run(()=>M.ck_match_step());return read(M.ck_match_result())};
 /* one sample from a folder: its kind and a first guess at its sound, without the slow comparing */
 H.taste=async(x,hint=-1)=>{await ear();give(x,48000*3);M.ck_listen_begin();while(M.ck_listen_step()<1);M.ck_hear();const a=Array.from(F(M.ck_info(),11)),cls=a.slice(0,9).indexOf(Math.max(...a.slice(0,9)));if(a[10]<1||a[10]>3||a[cls]<.45&&hint<0)return null;M.ck_listen_drum(0);const d=F(M.ck_info(),9);const kind=hint>=0?hint:placeOf(cls,d[7],d[8]);if(!M.ck_match_begin(48000))return null;await tick();return{kind,s:read(M.ck_match_guess())}};
 return H})();
