// Writes the kit a new instance starts with, so the plugin makes sound before its window was ever opened.
const fs=require('fs'),path=require('path'),m=require('./all.js'),s=m.freshState(0);s.seq=m.newSeq();
const round=(k,v)=>typeof v==='number'&&!Number.isInteger(v)?+v.toFixed(4):v,j=JSON.parse(JSON.stringify(s,round));
const f=[...j.pads.flatMap(p=>m.flatPad(p,j.pads)),...m.flatGlob(j),...m.flatParams(j),-4,...m.flatPats(j.seq)];
fs.writeFileSync(path.join(__dirname,'../plugin/default.json'),JSON.stringify(j));fs.writeFileSync(path.join(__dirname,'../plugin/default.bin'),Buffer.from(new Float32Array(f).buffer));console.log('default kit:',f.length,'numbers');
