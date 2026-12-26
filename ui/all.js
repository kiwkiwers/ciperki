// The drum model, the rhythms and the patterns together, for scripts that run outside the window
const fs=require('fs'),path=require('path');global.S??={key:-1,scale:0};const module_={exports:{}};
new Function('module',['model.js','rhythms.js','pattern.js'].map(f=>fs.readFileSync(path.join(__dirname,f),'utf8')).join('\n'))(module_);module.exports=module_.exports;
