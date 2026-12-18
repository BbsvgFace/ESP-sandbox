import { readFileSync, writeFileSync } from 'node:fs';
import { strict as assert } from 'node:assert';
const wasm=readFileSync('build/candle.wasm');
function create() {
  const {memory,frame}=new WebAssembly.Instance(new WebAssembly.Module(wasm),
    {env:{sinf:Math.sin,expf:Math.exp}}).exports;
  return (...args)=> {
    const offset=frame(...args);
    return new Uint16Array(memory.buffer,offset,320*240);
  };
}
function measure(pixels) {
  let lit=0, cream=0, x=0, y=0, minX=320, maxX=0, minY=240, maxY=0;
  for (let i=0;i<pixels.length;i++) {
    if (!pixels[i]) continue;
    const u=i%320, v=i/320|0;
    minX=Math.min(minX,u); maxX=Math.max(maxX,u);
    minY=Math.min(minY,v); maxY=Math.max(maxY,v);
    lit++;
    if ((pixels[i]&255)>=224) { cream++; x+=u; y+=v; }
  }
  return {lit,cream,minX,maxX,minY,maxY,x:x/cream,y:y/cream};
}
const still=(m=0,s=0,f=0,x=0,y=0)=>measure(create()(0,m,s,f,x,y));
const normal=still();
assert(normal.lit>20000 && normal.cream>5500);
assert.equal(still(4).cream,0);
assert.equal(still(1).cream,0);
assert(still(0,0,1).maxX<107);
assert(still(0,0,4,1,0).x-still(0,0,4,-1,0).x>35);
assert(still(0,0,4,0,1).y-still(0,0,4,0,-1).y>39);
const blink=create();
blink(0);
assert.equal(measure(blink(3750)).cream,0);
assert(measure(blink(4100)).cream>5000);
// At 4.2 s into the second recording the lids stay shut for several frames.
for(const t of [8930,9000,9060,14070,14240,22330,26450,31080,37420]) {
  assert.equal(measure(blink(t)).cream,0,'closed at '+t);
}
assert(measure(blink(38100)).cream>3500);
const tracking=create();
tracking(0,0,0,16,0,0);
assert.equal(measure(tracking(9000,0,0,16,.6,0)).cream,0);
assert(measure(tracking(9000,0,0,4,.6,0)).cream>3500);
for(const x of [-1,0,1]) for(const y of [-1,0,1]) {
  const r=still(0,0,16,x,y);
  assert(r.minX>0 && r.maxX<319 && r.minY>0 && r.maxY<239 && r.cream>3500);
}
const palettes=JSON.parse(readFileSync('build/palettes.json','utf8'));
const rgb565=v=>{const c=((v>>8)&0xf800)|((v>>5)&0x7e0)|((v>>3)&31);return (c>>8)|((c&255)<<8)};
for(const [name,a,b] of palettes){
  const shell=parseInt(a.slice(1),16), light=parseInt(b.slice(1),16);
  for(let s=0;s<4;s++) {
    const pixels=create()(0,0,s,8,0,0,shell,light);
    assert(pixels.includes(rgb565(shell)) && pixels.includes(rgb565(light)),name+' '+s);
  }
}
console.log('Verified '+palettes.length+' color pairs in all four shapes.');
for(let mood=0;mood<11;mood++){
  const expected=[1,4,7,8,10].includes(mood);
  for(const flags of [0,1,4]) {
    const on=create(),off=create();
    for(const t of [0,900,1610]) {
      const a=on(t,mood,0,flags,0,0), b=off(t,mood,0,flags|32,0,0);
      const differs=a.some((color,i)=>color!==b[i]);
      if(t!==1610)assert.equal(differs,expected && flags===0 && t===900);
    }
    assert.deepEqual(on(1700,0,0,0,0,0),off(1700,0,0,0,0,0));
  }
}
console.log('Checked mood accents, effects off, chat, game cues and return to idle.');
for(let s=0;s<4;s++){
  const idle=create();
  for(let ms=0;ms<=41000;ms+=40){
    const r=measure(idle(ms,0,s,0,0,0));
    assert(r.lit>200 && r.minX>0 && r.maxX<319 && r.minY>0 && r.maxY<239,
      JSON.stringify({s,ms,...r}));
  }
}
console.log('All shapes stay inside the TFT through the full idle loop.');
const regular=create(),wrapped=create();
for(let t=0;t<=5000;t+=33) {
  assert.deepEqual(regular(t,0,0,0,0,0),wrapped((0xffffff00+t)>>>0,0,0,0,0,0));
}
const animate=create();
for(let i=0;i<2400;i++) {
  const m=(i/50|0)%11, s=i/550|0;
  const rect=measure(animate(i*21,m,s%4,i%450<85?3:0,0,0));
  assert(rect.lit>30 && rect.minX>0 && rect.maxX<319 && rect.minY>0 && rect.maxY<239,
    JSON.stringify({i,...rect}));
}
console.log('Passed: 11 moods, 4 pupil shapes, chat, gaze, blink, clock wrap and bounds.',normal);
if(process.argv.includes('--sheet')) {
  const w=320*3,h=240*4;
  const bmp=Buffer.alloc(54+w*h*3);
  bmp.write('BM'); bmp.writeUInt32LE(bmp.length,2); bmp.writeUInt32LE(54,10);
  bmp.writeUInt32LE(40,14); bmp.writeUInt32LE(w,18); bmp.writeInt32LE(-h,22);
  bmp.writeUInt16LE(1,26); bmp.writeUInt16LE(24,28);
  for(let m=0;m<12;m++) {
    const show=create();
    show(0,m%11,0,m==11?1:0,0,0);
    const p=show(930,m%11,0,m==11?1:0,0,0);
    for(let i=0;i<p.length;i++) {
      const v=p[i]>>8|(p[i]&255)<<8;
      const j=54+3*((240*(m/3|0)+(i/320|0))*w+320*(m%3)+i%320);
      bmp[j]=(v&31)*255/31; bmp[j+1]=((v>>5)&63)*255/63; bmp[j+2]=(v>>11)*255/31;
    }
  }
  writeFileSync('build/sheet.bmp',bmp);
}
