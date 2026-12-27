// loads the engine and the drum model for tests
const fs=require('fs'),path=require('path');const model=require('../../ui/all.js');
exports.model=model;
exports.load=async()=>{const src=fs.readFileSync(path.join(__dirname,'../../ui/engine.js'),'utf8'),b=Buffer.from(src.match(/CK_WASM="([^"]+)"/)[1],'base64');const{instance}=await WebAssembly.instantiate(b,{env:{emscripten_notify_memory_growth(){}},wasi_snapshot_preview1:{proc_exit(){},fd_write(){return 0},fd_close(){return 0},fd_seek(){return 0}}});const e=instance.exports;e._initialize?.();
 const F=(p,n)=>new Float32Array(e.memory.buffer,p,n),put=a=>F(e.ck_in(),a.length).set(a);
 const api={e,F,put,init(sr=48000){e.ck_init(sr);api.sr=sr},pad(i,f){put(f);e.ck_pad(i)},state(s){s.pads.forEach((p,i)=>api.pad(i,model.flatPad(p,s.pads)));put(model.flatGlob(s));e.ck_glob();put(model.flatParams(s));e.ck_params(421);if(s.seq)api.pats(s.seq)},pats(q){const f=model.flatPats(q);put(f);e.ck_pats(f.length)},keys(...k){let a=0,b=0;for(const i of k)i<24?a|=1<<i:b|=1<<i-24;e.ck_keys(a,b)},
  run(sec,opt={}){const n=Math.round(sec*api.sr),L=new Float32Array(n),R=new Float32Array(n),B=opt.block||256;let ppq=opt.ppq||0;for(let i=0;i<n;i+=B){const m=Math.min(B,n-i);opt.at?.(i/api.sr,m);e.ck_process(m,opt.playing?1:0,ppq,opt.bpm||120);ppq+=m/api.sr*(opt.bpm||120)/60;L.set(F(e.ck_left(),m),i);R.set(F(e.ck_right(),m),i)}return[L,R]},
  hits(){const o=[];while(e.ck_pop())o.push(Array.from(F(e.ck_info(),103)));return o},
  one(s,ch,vel=.9,sec=2,sr=48000,fx,flt=0,res=0){put(model.flatOne(s,ch,flt,res,fx));const n=Math.round(sec*sr),p=e.ck_render(sr,n,vel);return F(p,n).slice()}};return api};
// ───────── measurements ─────────
exports.stats=(x,sr)=>{let pk=0,bad=0,sum=0,best=0,W=Math.floor(sr*.04),env=[];for(let i=0;i<x.length;i++){const v=x[i];if(!Number.isFinite(v))bad++;pk=Math.max(pk,Math.abs(v));sum+=v*v;if(i>=W)sum-=x[i-W]**2;best=Math.max(best,sum);if(i%64===0)env.push(sum)}
 let j=env.indexOf(Math.max(...env));const m=env[j];let t20=j;while(t20<env.length&&env[t20]>m*.01)t20++;
 const N=16384,re=new Float64Array(N),im=new Float64Array(N);for(let i=0;i<N&&i<x.length;i++)re[i]=x[i]*(.5+.5*Math.cos(Math.PI*i/N));fft(re,im);let c=0,t=0,b=[0,0,0,0,0];for(let i=1;i<N/2;i++){const p=re[i]**2+im[i]**2,f=i*sr/N;c+=Math.log2(f)*p;t+=p;b[f<120?0:f<500?1:f<2000?2:f<7000?3:4]+=p}
 return{pk,bad,rms:Math.sqrt(best/W),t20:(t20-j)*64/sr,cen:2**(c/t),bands:b.map(v=>Math.round(10*Math.log10(v/t+1e-9)))}};
function fft(re,im){const n=re.length;for(let i=1,j=0;i<n;i++){let b=n>>1;for(;j&b;b>>=1)j^=b;j^=b;if(i<j){[re[i],re[j]]=[re[j],re[i]];[im[i],im[j]]=[im[j],im[i]]}}for(let l=2;l<=n;l<<=1){const w=-2*Math.PI/l,c=Math.cos(w),s=Math.sin(w);for(let i=0;i<n;i+=l){let a=1,b=0;for(let k=0;k<l/2;k++){const p=i+k,q=p+l/2,x=re[q]*a-im[q]*b,y=re[q]*b+im[q]*a;re[q]=re[p]-x;im[q]=im[p]-y;re[p]+=x;im[p]+=y;const t=a*c-b*s;b=a*s+b*c;a=t}}}}exports.fft=fft;
