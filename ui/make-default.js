// Writes the kit a new instance starts with, so the plugin makes sound before its window was ever opened.
const fs=require('fs'),path=require('path');global.S={key:-1,scale:0};const m=require('./model.js'),s=m.freshState(0),q=m.flatSeq(s.groove);
const round=(k,v)=>typeof v==='number'&&!Number.isInteger(v)?+v.toFixed(4):v,j=JSON.parse(JSON.stringify(s,round));
const f=[...j.pads.flatMap(p=>m.flatPad(p,j.pads)),...m.flatGlob(j),...m.flatParams(j),q.ev.length,q.len,...q.ev.flat()];
fs.writeFileSync(path.join(__dirname,'../plugin/default.json'),JSON.stringify(j));fs.writeFileSync(path.join(__dirname,'../plugin/default.bin'),Buffer.from(new Float32Array(f).buffer));console.log('default kit:',f.length,'numbers');
