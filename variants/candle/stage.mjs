// Writes build/palettes.json for the preview tools from the pet's own colour list (desk_pet/brain.h LOOKS).
// The Candle renderer itself lives in desk_pet/candle.h and is built into the pet.
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { join } from 'node:path';
const repo = join(fileURLToPath(new URL('.', import.meta.url)), '../..');
const brain = readFileSync(join(repo, 'desk_pet/brain.h'), 'utf8');
const block = brain.match(/static const LookDef LOOKS\[\] = \{([\s\S]*?)\};/);
if (!block) throw Error('LOOKS not found in desk_pet/brain.h');
const looks = Array.from(block[1].matchAll(/\{"(\w+)",\s*0x(\w+),\s*0x(\w+)\}/g), ([, n, a, b]) => [n, '#' + a, '#' + b]);
const first = looks.findIndex(([n]) => n === 'candle'); // preview lists the Candle palettes first
const ordered = [...looks.slice(first), ...looks.slice(0, first)];
mkdirSync(join(repo, 'build'), { recursive: true });
writeFileSync(join(repo, 'build/palettes.json'), JSON.stringify(ordered));
console.log('Wrote build/palettes.json with ' + ordered.length + ' palettes');
