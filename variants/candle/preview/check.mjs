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
assert.equal(measure(blink(5900)).cream,0);
assert(measure(blink(6150)).cream>6000);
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
    const p=create()(0,m%11,0,m==11?1:0,0,0);
    for(let i=0;i<p.length;i++) {
      const v=p[i]>>8|(p[i]&255)<<8;
      const j=54+3*((240*(m/3|0)+(i/320|0))*w+320*(m%3)+i%320);
      bmp[j]=(v&31)*255/31; bmp[j+1]=((v>>5)&63)*255/63; bmp[j+2]=(v>>11)*255/31;
    }
  }
  writeFileSync('build/sheet.bmp',bmp);
}
