// Create an independent, compilable Arduino sketch. Never write to desk_pet.
import { mkdirSync, readFileSync, writeFileSync, copyFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { join } from 'node:path';
const local = fileURLToPath(new URL('.',import.meta.url));
const repo = join(local,'../..');
const source = join(repo,'desk_pet');
const dest = join(repo,'build/candle_pet');
const original = readFileSync(join(source,'face.h'),'utf8');
const cut = original.indexOf('// ---- chat bubbles');
if (cut < 0) throw Error('Review the chat helper boundary in desk_pet/face.h');
mkdirSync(dest,{recursive:true});
for (const name of ['build_opt.h','desk_pet.ino','games.h','link.h','net.h','partitions.csv','tft.h']) {
  copyFileSync(join(source,name),join(dest,name === 'desk_pet.ino'?'candle_pet.ino':name));
}
copyFileSync(join(local,'candle.h'),join(dest,'candle.h'));
copyFileSync(join(local,'glance.h'),join(dest,'glance.h'));
copyFileSync(join(local,'motion.h'),join(dest,'motion.h'));
const adapter=readFileSync(join(local,'adapter.h'),'utf8');
writeFileSync(join(dest,'face.h'),adapter+'\n'+original.slice(cut));
// Append variant looks so indices already stored on the board stay valid.
const extra=JSON.parse(readFileSync(join(local,'colors.json'),'utf8'));
const brain=readFileSync(join(source,'brain.h'),'utf8');
const block=brain.match(/static const LookDef LOOKS\[\] = \{([\s\S]*?)\};/);
if (!block || !brain.includes('store.getUChar("look", 0)')) throw Error('Review saved look handling');
const base=Array.from(block[1].matchAll(/\{"(\w+)",\s*0x(\w+),\s*0x(\w+)\}/g),
  ([,name,a,b])=>[name,'#'+a,'#'+b]);
if (base.length!==8 || extra[0][0]!=='candle') throw Error('Check palette indices');
const more=extra.map(([name,a,b])=>'{"'+name+'", 0x'+a.slice(1)+', 0x'+b.slice(1)+'}');
writeFileSync(join(dest,'brain.h'),brain
  .replace(block[0],block[0].slice(0,-2)+', '+more.join(', ')+'};')
  .replace('uint8_t look = 0,','uint8_t look = '+base.length+',')
  .replace('store.getUChar("look", 0)','store.getUChar("look", '+base.length+')'));
const phone=readFileSync(join(repo,'docs/index.html'),'utf8');
if(!phone.includes('const LOOKS=[')) throw Error('Review phone palette list');
const phoneDir=join(repo,'build/candle_phone');
mkdirSync(phoneDir,{recursive:true});
const colors=JSON.stringify([...extra,...base]);
writeFileSync(join(phoneDir,'index.html'),phone.replace(/const LOOKS=\[.*?\];/,'const LOOKS='+colors+';'));
writeFileSync(join(repo,'build/palettes.json'),colors);
console.log('Staged '+dest);
