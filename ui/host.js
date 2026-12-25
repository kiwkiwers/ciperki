/* Where the sound comes from. Inside the plugin that is the native engine; in a browser it is the same engine as
   WebAssembly, running in an audio worklet. The interface only talks to Host and never knows which one it has. */
'use strict';
const HitInfo=a=>{const s={};KEYS.forEach((k,i)=>s[k]=a[8+i]);s.m=a.slice(24,60);s.b=a.slice(60,76);return{pad:a[0],vel:a[1],X:a[2],Y:a[3],dur:a[4],from:a[5]>=0?[a[5],a[6]]:null,n:a[7],semis:a[76]>500?a[76]-1000:null,s}};
const wasmBytes=()=>Uint8Array.from(atob(CK_WASM),c=>c.charCodeAt(0));
const wasmImports={env:{emscripten_notify_memory_growth(){}},wasi_snapshot_preview1:{proc_exit(){},fd_write:()=>0,fd_close:()=>0,fd_seek:()=>0}};
/* one engine instance with a message interface; shared by the worklet and the fallback */
function EngineBox(mod,sr,imports,post){
 const e=new WebAssembly.Instance(mod,imports).exports;e._initialize&&e._initialize();e.ck_init(sr);const F=(p,n)=>new Float32Array(e.memory.buffer,p,n);let since=0;
 return{msg(d){const put=a=>F(e.ck_in(),a.length).set(a);
   switch(d[0]){case'pad':put(d[2]);e.ck_pad(d[1]);break;case'glob':put(d[1]);e.ck_glob();break;case'params':put(d[1]);e.ck_params(d[1].length);break;case'param':e.ck_param(d[1],d[2]);break;case'seq':put(d[1]);e.ck_seq(d[1].length/3,d[2]);break;case'preview':e.ck_preview(d[1]?1:0);break;
    case'hit':e.ck_hit(d[1],d[2]);break;case'key':e.ck_key(d[1],d[2],d[3],d[4]);break;case'keyoff':e.ck_keyoff(d[1]);break;case'hear':put(d[1]);e.ck_pad(16);e.ck_audition(.9);break}},
  run(L,R){const n=L.length;e.ck_process(n,0,0,0);L.set(F(e.ck_left(),n));R.set(F(e.ck_right(),n));const h=[];while(e.ck_pop())h.push(Array.from(F(e.ck_info(),77)));since+=n;if(h.length||since>sr/30){e.ck_meters();post({h,m:Array.from(F(e.ck_info(),18)),beat:e.ck_beat(),time:e.ck_time()});since=0}}}}
const Host=(()=>{
 const J=window.__JUCE__&&window.__JUCE__.backend,H={plugin:!!J,on:{},beat0:0,time0:0,at:performance.now(),bpm:120,running:false,daw:false};let send=()=>{},last={pads:[],glob:'',seq:'',par:null};
 H.beat=()=>H.beat0+(H.running?(performance.now()-H.at)/60000*H.bpm:0);H.time=()=>H.time0+(H.running?(performance.now()-H.at)/1000:0);
 const got=d=>{H.beat0=d.beat;H.time0=d.time;H.at=performance.now();H.running=true;H.meters=d.m;d.h.forEach(a=>H.on.hit&&H.on.hit(HitInfo(a)))};
 /* sends only what changed since last time */
 H.sync=S=>{S.pads.forEach((p,i)=>{const f=flatPad(p,S.pads),j=f.join();if(last.pads[i]!==j){last.pads[i]=j;send(['pad',i,f])}});const g=flatGlob(S),gj=g.join();if(gj!==last.glob){last.glob=gj;send(['glob',g])}if(last.seq!==S.groove){last.seq=S.groove;const q=flatSeq(S.groove);send(['seq',q.ev.flat(),q.len])}
  const p=flatParams(S);if(!last.par)send(['params',p]);else p.forEach((v,i)=>{if(Math.abs(v-last.par[i])>1e-5)send(['param',i,v])});last.par=p;if(!H.daw)H.bpm=S.bpm};
 H.hit=(i,v)=>send(['hit',i,v]);H.key=(i,s,v,n)=>send(['key',i,s,v,n]);H.keyoff=n=>send(['keyoff',n]);H.preview=on=>send(['preview',on]);H.hear=(s,ch)=>send(['hear',flatOne(s,ch)]);H.save=j=>J&&J.emitEvent('ui',['save',j]);H.space=()=>J&&J.emitEvent('ui',['space']);H.size=z=>J&&J.emitEvent('ui',['size',z]);H.start=()=>{};
 if(J){
  send=d=>J.emitEvent('ui',d);J.addEventListener('eng',got);J.addEventListener('params',l=>{for(const[i,v]of l){if(last.par)last.par[i]=v;H.on.param&&H.on.param(i,v)}});J.addEventListener('host',d=>{H.daw=d.playing;H.bpm=d.bpm;H.on.tempo&&H.on.tempo(d)});
  H.boot=cb=>{let done=false;J.addEventListener('state',d=>{if(done&&!d.again)return;done=true;last={pads:[],glob:'',seq:'',par:null};cb(d.json||null,d.params||null)});J.emitEvent('ui',['ready'])};
 }else{
  H.boot=cb=>cb(null,null);let queue=[],box=null;send=d=>{queue.push(d);if(box)flush()};const flush=()=>{for(const d of queue.splice(0))box(d)};
  /* audio can only start from a click or key press */
  H.start=()=>{if(H.ctx){if(H.ctx.state==='suspended')H.ctx.resume();return}const C=H.ctx=new(window.AudioContext||window.webkitAudioContext)({latencyHint:'interactive'}),bytes=wasmBytes();
   const viaScript=()=>{const n=C.createScriptProcessor(1024,0,2),b=EngineBox(new WebAssembly.Module(bytes),C.sampleRate,wasmImports,got);n.onaudioprocess=e=>b.run(e.outputBuffer.getChannelData(0),e.outputBuffer.getChannelData(1));n.connect(C.destination);H.node=n;box=d=>b.msg(d);flush()};
   if(!C.audioWorklet)return viaScript();
   const code=EngineBox.toString()+`;class P extends AudioWorkletProcessor{constructor(o){super();const im={env:{emscripten_notify_memory_growth(){}},wasi_snapshot_preview1:{proc_exit(){},fd_write:()=>0,fd_close:()=>0,fd_seek:()=>0}};this.b=EngineBox(new WebAssembly.Module(o.processorOptions.w),sampleRate,im,d=>this.port.postMessage(d));this.port.onmessage=e=>this.b.msg(e.data)}process(i,o){this.b.run(o[0][0],o[0][1]);return true}}registerProcessor('ciperki',P)`;
   const url=URL.createObjectURL(new Blob([code],{type:'text/javascript'}));C.audioWorklet.addModule(url).catch(()=>C.audioWorklet.addModule('data:text/javascript;base64,'+btoa(code))).then(()=>{const n=new AudioWorkletNode(C,'ciperki',{numberOfInputs:0,outputChannelCount:[2],processorOptions:{w:bytes}});n.port.onmessage=e=>got(e.data);n.onprocessorerror=()=>{if(!H.fell){H.fell=1;n.disconnect();viaScript()}};n.connect(C.destination);H.node=n;box=d=>n.port.postMessage(d);flush()}).catch(viaScript)}}
 /* sample import: runs the matcher in small slices so the interface stays responsive */
 let M=null;H.match=async(x,sr,progress)=>{if(!M){const{instance}=await WebAssembly.instantiate(wasmBytes(),wasmImports);M=instance.exports;M._initialize&&M._initialize()}const F=(p,n)=>new Float32Array(M.memory.buffer,p,n),n=Math.min(x.length,Math.floor(sr*4));const p=M.ck_sample(n);F(p,n).set(x.subarray(0,n));if(!M.ck_match_begin(sr))return null;let q=0;while(q<1){const t=performance.now();while(q<1&&performance.now()-t<14)q=M.ck_match_step();progress&&progress(q);await new Promise(r=>setTimeout(r))}const a=Array.from(F(M.ck_match_result(),68)),s={};KEYS.forEach((k,i)=>s[k]=a[i]);s.m=a.slice(16,52);s.b=a.slice(52,68);return s};
 return H})();
