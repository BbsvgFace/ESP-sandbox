// Optional offline comparison against the original 2856 x 1834, 30 fps Seaglass clip.
// Run from the repo root after the WebAssembly build. Pass the recording path as argv[2].
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { strict as assert } from 'node:assert';

const clip=process.argv[2];
if(!clip) throw Error('Pass the local Seaglass MP4 as an argument.');
const module=new WebAssembly.Module(readFileSync('build/candle.wasm'));
const {memory,frame}=new WebAssembly.Instance(module,{env:{sinf:Math.sin,expf:Math.exp}}).exports;
const [shell,light]=JSON.parse(readFileSync('build/palettes.json','utf8'))
  .find(([name])=>name==='seaglass').slice(1).map(c=>parseInt(c.slice(1),16));
const windows=[
  // Original start and end in frames, corresponding start in the idle loop (ms).
  ['Circle',0,0,384,4800],
  ['Dot',3,528,738,18200],
  ['Cat',1,807,1056,25800],
  ['Acorn',2,1200,1368,34700]
];
const pixels=320*240;
const report=[];
frame(0,0,0,8,0,0,shell,light);
for(const [name,shape,first,end,offset] of windows){
  const raw=execFileSync(process.env.FFMPEG || 'ffmpeg',[
    '-v','error','-i',clip,'-vf',
    'trim=start_frame='+first+':end_frame='+end+',crop=1140:855:756:528,scale=320:240',
    '-vsync','0','-pix_fmt','rgb24','-f','rawvideo','-'
  ],{maxBuffer:(end-first+1)*pixels*3});
  assert.equal(raw.length,(end-first)*pixels*3);
  let shared=0,union=0,dotShared=0,dotUnion=0,count=0;
  for(let n=0;n<end-first;n++){
    const pointer=frame(offset+Math.round(n*1000/30),0,shape,8,0,0,shell,light);
    // Skip the frames used to measure the 100 ms motion keys.
    if(n%3===0) continue;
    count++;
    const rgb=new Uint8Array(memory.buffer,pointer,pixels*2);
    for(let i=0;i<pixels;i++){
      const j=3*(n*pixels+i),r=raw[j],g=raw[j+1],b=raw[j+2];
      const dot=g>90 && g>r*1.35 && g>b*1.05;
      const eye=dot || (r>125 && b>120);
      const v=rgb[2*i]*256+rgb[2*i+1];
      const renderedEye=v!==0, renderedDot=(v>>11)<11 && (v>>5&63)>20;
      shared+=eye && renderedEye;
      union+=eye || renderedEye;
      dotShared+=dot && renderedDot;
      dotUnion+=dot || renderedDot;
    }
  }
  report.push({name,frames:count,eyeIoU:(shared/union).toFixed(3),pupilIoU:(dotShared/dotUnion).toFixed(3)});
}
console.table(report);
