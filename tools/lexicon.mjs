// Offline pack builder. This is the only part of Shiftless that uses the network.
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
process.chdir(fileURLToPath(new URL('..', import.meta.url)));
mkdirSync('.cache', { recursive: true });
mkdirSync('data', { recursive: true });
const repos = {
  mozc: 'google/mozc/83e3c2bc7dd937cdfaeefc12dffce68a1e4a58bb',
  pinyin: 'chinese-data/pinyin-pro-data/815fe17f80fc7a76aa2b21a842e68229e4b72a4a',
  jieba: 'fxsjy/jieba/67fa2e36e72f69d9134b8a1037b83fbb070b9775',
  cmu: 'cmusphinx/cmudict/74790861f652b15e4ac49015a90074ad62a27690',
};
async function source(repo, name) {
  const path = '.cache/' + repos[repo].split('/').pop() + '-' + name.replaceAll('/', '-');
  if (!existsSync(path)) {
    const url = 'https://raw.githubusercontent.com/' + repos[repo] + '/' + name;
    console.log('Downloading', name);
    const res = await fetch(url, { signal: AbortSignal.timeout(90000) });
    if (!res.ok) throw Error(url + ' ' + res.status);
    writeFileSync(path, Buffer.from(await res.arrayBuffer()));
  }
  return readFileSync(path, 'utf8');
}
const dir = 'src/data/dictionary_oss/';
const notices = [];
for (const repo of Object.keys(repos)) {
  const [owner, project, rev] = repos[repo].split('/');
  notices.push('https://github.com/' + owner + '/' + project + '/tree/' + rev,
               await source(repo, 'LICENSE'));
  if (repo === 'mozc') notices.push(await source(repo, dir + 'README.txt'));
}
writeFileSync('data/NOTICES.txt', notices.join('\n\n'));

// One 256 KiB directory. Keep readings in single bytes and store outputs as
// Windows UTF-16. Hash collisions always require a full reading comparison.
const buckets = Array.from({length: 65536}, () => []);
function record(lang, key, value, weight) {
  const encoded = Buffer.from([...key].map(c => c.charCodeAt(0) - (lang === 1 ? 0x3000 : 0)));
  let hash = lang + 1;
  for (const b of encoded) hash = (hash * 40503 + b) & 65535;
  buckets[hash].push(Buffer.concat([
    Buffer.from([lang, encoded.length, value.length, Math.max(0, Math.min(255, Math.round(weight)))]),
    encoded, Buffer.from(value, 'utf16le')
  ]));
}
const english = new Set();
for (const line of (await source('cmu','cmudict.dict')).split('\n')) {
  const word = line.split(' ',1)[0];
  if (/^[a-z]{1,32}$/.test(word)) english.add(word);
}
for (const word of english) record(0,word,'',0);
console.log('English guards', english.size);

function best(list, lang, cap) {
  const counts = new Map();
  let n = 0;
  for (const [key,value,weight] of list.sort((a,b) => b[2] - a[2])) {
    const count = counts.get(key) || 0;
    if (count >= 8) continue;
    counts.set(key, count + 1);
    record(lang,key,value,weight);
    if (++n === cap) break;
  }
  console.log(lang === 1 ? 'Japanese' : 'Chinese', n, 'outputs for', counts.size, 'readings');
}
function chinese(json) {
  const entries = [];
  for (const [value, [reading, prob]] of Object.entries(JSON.parse(json))) {
    if (!/^[\u3400-\u9fff]{1,8}$/.test(value)) continue;
    const key = reading.normalize('NFD').replaceAll('u\u0308','v').replace(/[\u0300-\u036f\s]/g,'');
    if (!/^[a-z]{1,32}$/.test(key) || !(prob > 0)) continue;
    entries.push([key,value,Math.log10(prob * 1e13) * 32 + (value.length === 1 ? 28 : 0)]);
  }
  best(entries,2,95000);
}
chinese(await source('pinyin','data/complete.json'));

const jp = [];
for (let i = 0; i < 10; ++i) {
  const part = new Map();
  for (const line of (await source('mozc',dir+'dictionary0'+i+'.txt')).split('\n')) {
    const [key,,,cost,value] = line.split('\t');
    if (!/^[\u3041-\u3096ー]{1,18}$/.test(key) || !value || value.length > 16 ||
        !/^[\u3041-\u30ff\u3400-\u9fff々]+$/.test(value) || Number(cost) > 6300) continue;
    const id = key + ' ' + value;
    const prev = part.get(id);
    if (!prev || prev[2] > +cost) part.set(id, [key,value,+cost]);
  }
  for (const [key,value,cost] of part.values()) jp.push([key,value,(6800 - cost)/24]);
}
best(jp,1,105000);
const table = Buffer.alloc(8 + 65537 * 4);
table.write('MORI0001');
let pos = table.length;
for (let i = 0; i < buckets.length; ++i) {
  table.writeUInt32LE(pos,8 + i*4);
  for (const item of buckets[i]) pos += item.length;
}
table.writeUInt32LE(pos,8 + 65536*4);
writeFileSync('data/mori.bin', Buffer.concat([table,...buckets.flat()]));
console.log('Packed bytes',pos);
await import('./english.mjs');
await import('./zhuyin.mjs');
await import('./traditional.mjs');
await import('./chinese.mjs');

