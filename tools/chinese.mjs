// Compile the phrase and regional spelling tables used by the offline editor.
// Network access is needed only for missing source files during regeneration.
import {existsSync, mkdirSync, readFileSync, writeFileSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import assert from 'node:assert/strict';

process.chdir(fileURLToPath(new URL('..', import.meta.url)));
mkdirSync('.cache', {recursive:true});
mkdirSync('data', {recursive:true});
const pin='85cd9bb77114a9457f16e9cfddc2cb2cce7d96d9';
const repo='BYVoid/OpenCC';
async function source(file) {
  const cache='.cache/'+pin+'-'+file.replaceAll('/','-');
  if (!existsSync(cache)) {
    const response=await fetch('https://raw.githubusercontent.com/'+repo+'/'+pin+'/'+file,
                               {signal:AbortSignal.timeout(90000)});
    if (!response.ok) throw Error(file+' '+response.status);
    writeFileSync(cache,Buffer.from(await response.arrayBuffer()));
  }
  return readFileSync(cache,'utf8');
}
async function dictionary(name) {
  const entries=new Map();
  const text=await source('data/dictionary/'+name+'.txt');
  for (const line of text.split(/\r?\n/)) {
    if (!line || line.startsWith('#')) continue;
    const [key,values]=line.split('\t');
    // Ambiguous character defaults are superseded by whole-phrase matches.
    const value=values.split(' ')[0];
    assert(key && value && key.length<=24 && value.length<=24);
    entries.set(key,value);
  }
  return entries;
}
function apply(dict,text) {
  let out='';
  for (let i=0;i<text.length;) {
    let end=Math.min(i+24,text.length);
    while (end>i+1 && !dict.has(text.slice(i,end))) --end;
    const part=text.slice(i,end);
    out+=dict.get(part) ?? part;
    i=end;
  }
  return out;
}
const st=new Map([...await dictionary('STCharacters'),...await dictionary('STPhrases')]);
const ts=new Map([...await dictionary('TSCharacters'),...await dictionary('TSPhrases')]);
// 台湾台 (a TV channel) must not swallow the first character of 台风,
// 台灯, or a place name such as 台北 in a continuous reading.
for (const term of ['台风','台灯','台北','台中','台东','台南'])
  st.set('台湾'+term,'臺灣'+st.get(term));
async function region(prefix) {
  const forms=await dictionary(prefix+'Variants');
  // Add regional reverse spellings to the shared Simplified table without
  // overriding a direct TS mapping or changing an existing Simplified word.
  for (const [from,to] of forms) {
    if (to!==from && !ts.has(to) && !st.has(to) && ts.has(from))
      ts.set(to,ts.get(from));
  }
  for (const [key,canonical] of await dictionary(prefix+'VariantsRevPhrases')) {
    if (key!==canonical && !ts.has(key)) ts.set(key,apply(ts,canonical));
  }
  return new Map([...forms,...await dictionary(prefix+'VariantsPhrases')]);
}
const tw=await region('TW'), hk=await region('HK');
// Also accept Traditional input originating in the other region. Preserve
// the standalone 台 character when only region-specific spelling is wanted.
for (const word of ['台灣','台北','台中','台東','台南','台海','台語'])
  tw.set(word,'臺'+word.slice(1));
tw.set('枱','檯');
tw.set('衞','衛');
tw.set('説','說');
hk.set('裡','裏');
hk.set('麪','麵');

const phrases='头发发展皇后以后干部干净面包里面公里台湾台风台灯';
const traditional=apply(st,phrases);
assert.equal(apply(tw,traditional),'頭髮發展皇后以後幹部乾淨麵包裡面公里臺灣颱風檯燈');
assert.equal(apply(hk,traditional),'頭髮發展皇后以後幹部乾淨麵包裏面公里台灣颱風枱燈');
for (const region of [tw,hk]) assert.equal(apply(ts,apply(region,traditional)),phrases);

// Each record contains a table ID, input/output lengths and UTF-16LE text.
// An output length of zero marks a protected identity phrase such as 公里.
const buckets=Array.from({length:16384},()=>[]);
const header=Buffer.alloc(12+4*(buckets.length+1));
header.write('MORICN01');
const tables=[st,ts,tw,hk];
for (const [id,table] of tables.entries()) {
  for (const [key,value] of table) {
    header[8+id]=Math.max(header[8+id],key.length);
    let hash=id+1;
    for (let i=0;i<key.length;++i) hash=(hash*40503+key.charCodeAt(i))&16383;
    const rendered=value===key ? '' : value;
    buckets[hash].push(Buffer.concat([
      Buffer.from([id,key.length,rendered.length]),
      Buffer.from(key+rendered,'utf16le')
    ]));
  }
}
let offset=header.length;
for (const [i,bucket] of buckets.entries()) {
  header.writeUInt32LE(offset,12+4*i);
  for (const entry of bucket) offset+=entry.length;
}
header.writeUInt32LE(offset,header.length-4);
writeFileSync('data/chinese.bin',Buffer.concat([header,...buckets.flat()]));
writeFileSync('data/OPENCC-NOTICE.txt',[
  'Open Chinese Convert (OpenCC) dictionaries',
  'https://github.com/'+repo+'/tree/'+pin,
  'Shiftless compiled STCharacters, TSCharacters, STPhrases, TSPhrases and the TW/HK',
  'variant and phrase tables into chinese.bin. The modified tables use preferred',
  'mappings, combine reverse variants and add regional spelling exceptions.',
  '',await source('AUTHORS'),await source('LICENSE')
].join('\n'));
console.log('Chinese script tables',tables.map(t=>t.size),'bytes',offset);
