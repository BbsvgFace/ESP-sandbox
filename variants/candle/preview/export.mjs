// Run from the repo root after stage.mjs and the WebAssembly build.
import { readFileSync, writeFileSync, mkdirSync } from 'node:fs';
import { strict as assert } from 'node:assert';
import { curve, samplePaths, svgDocument, idleKeys, expressionKeys, accentOffsets } from './vector.mjs';

const module=new WebAssembly.Module(readFileSync('build/candle.wasm'));
const create=()=>new WebAssembly.Instance(module,{env:{sinf:Math.sin,expf:Math.exp}}).exports;
const palettes=JSON.parse(readFileSync('build/palettes.json','utf8'));
const shapes=['Circle','Cat','Acorn','Dot'];
const folder='build/svg';
mkdirSync(folder+'/loops',{recursive:true});
mkdirSync(folder+'/poses',{recursive:true});
mkdirSync(folder+'/expressions',{recursive:true});

for(const [shape,label] of shapes.entries()) {
  const keys=idleKeys(create(),shape);
  assert.deepEqual(keys[0].values,keys.at(-1).values);
  assert(keys.every((k,i)=>!i || keys[i-1].time<k.time));
  for(const {values} of keys){
    assert(values.every(Number.isFinite));
    for(const i of [0,24,49,73]) {
      const d=curve(values,i);
      assert.equal(d.match(/C/g).length,4);
      assert.equal(d.match(/-?[\d.]+/g).length,26);
    }
    for(const i of [48,97]) assert(values[i]>=0 && values[i]<=1);
  }
  for(const palette of palettes) {
    const name=palette[0]+'-'+label.toLowerCase();
    const still=svgDocument([keys[0]],palette,label);
    assert(!/<(image|script|canvas|animate)\b/.test(still));
    writeFileSync(folder+'/poses/'+name+'.svg',still);
    if(palette[0]==='candle'||palette[0]==='seaglass'){
      const loop=svgDocument(keys,palette,label);
      assert(!/<(image|script|canvas)\b/.test(loop));
      assert.equal(loop.match(/<animate /g).length,8);
      writeFileSync(folder+'/loops/'+name+'-loop.svg',loop);
    }
  }
  console.log(label,keys.length,'animation keys');
}
const effects=new Map([[1,'Happy'],[7,'Love'],[8,'Sad'],[4,'Asleep'],[10,'Thinking']]);
for(let mood=0;mood<11;mood++) {
  const instance=create();
  for(let t=0;t<=5000;t+=50) {
    const values=samplePaths(instance,t,mood,0);
    assert(values.length===202 && values.every(Number.isFinite));
    if(t===900) assert.equal(accentOffsets.some(i=>values[i+25]>.1),effects.has(mood));
    for(const base of accentOffsets) assert(values[base+25]>=0 && values[base+25]<=1);
    if(mood===1||mood===4) assert(values[48]===0 && values[97]===0);
  }
}
const gallery=[
  '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 960 552" width="1440" height="828">',
  '<title>Candle · Animated expressions</title><rect width="960" height="552" fill="black"/>'
];
for(const [index,[mood,title]] of [...effects].entries()) {
  const keys=expressionKeys(create(),0,mood);
  const loop=svgDocument(keys,palettes[0],'Circle · '+title,4.8);
  assert(loop.includes('id="accent-') && !loop.includes('NaN'));
  const plain=svgDocument(expressionKeys(create(),0,mood,false),palettes[0],'Circle',4.8);
  assert(!plain.includes('id="accent-'));
  writeFileSync(folder+'/expressions/'+title.toLowerCase()+'.svg',loop);
  const group=loop.slice(loop.indexOf('<defs>'),loop.lastIndexOf('</svg>'))
    .replaceAll('id="','id="'+title+'-').replaceAll('url(#','url(#'+title+'-');
  const x=index<3?index*320:160+(index-3)*320,y=index<3?0:265;
  gallery.push('<g transform="translate('+x+' '+y+')">'+group+
    '<text x="160" y="241" text-anchor="middle" fill="#c7bcb5" font-family="system-ui,sans-serif" font-size="15">'+title+'</text></g>');
}
writeFileSync(folder+'/Expressions.svg',gallery.join('\n')+'\n</svg>');
console.log('Wrote editable paths and script-free animated SVGs to '+folder);
