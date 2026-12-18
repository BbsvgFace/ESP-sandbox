import {readFileSync,writeFileSync} from 'node:fs';
const html=new URL('../preview.html', import.meta.url);
const wasm=readFileSync('build/candle.wasm');
if(!WebAssembly.validate(wasm)) throw Error('Invalid build/candle.wasm');
const stream=/(<script id="module" type="application\/octet-stream">)[^<]*/;
const src=readFileSync(html,'utf8');
if(!stream.test(src)) throw Error('Missing module element');
const colors=readFileSync('build/palettes.json','utf8');
writeFileSync(html,src.replace(stream,(_,tag)=>tag+wasm.toString('base64'))
  .replace(/const palettes=.*?;/,'const palettes='+colors+';'));
