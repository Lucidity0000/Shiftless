// Build both reading indexes from the original Traditional Chinese words.
// A Pinyin hit references the same word bytes as a tone-aware Zhuyin hit.
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import assert from 'node:assert/strict';

process.chdir(fileURLToPath(new URL('..', import.meta.url)));
mkdirSync('.cache', {recursive:true});
mkdirSync('data', {recursive:true});
const rev = 'be42b296b2c1b1b88af8d5cc16592ea4b02a35c7';
async function source(name) {
  const path = '.cache/' + rev + '-' + name.replaceAll('/', '-');
  if (!existsSync(path)) {
    const url = 'https://raw.githubusercontent.com/openvanilla/McBopomofo/' + rev + '/' + name;
    const response = await fetch(url, {signal:AbortSignal.timeout(90000)});
    if (!response.ok) throw Error(url + ' ' + response.status);
    writeFileSync(path,Buffer.from(await response.arrayBuffer()));
  }
  return readFileSync(path, 'utf8');
}
const [lic,base,mappings,counts] = await Promise.all(
  ['LICENSE.txt','Source/Data/BPMFBase.txt','Source/Data/BPMFMappings.txt','Source/Data/phrase.occ'].map(source));
writeFileSync('data/MCBOPOMOFO-NOTICE.txt',
  'Traditional Mandarin entries and frequency counts adapted from McBopomofo\n' +
  'https://github.com/openvanilla/McBopomofo/tree/' + rev + '/Source/Data\n' +
  'BPMFBase.txt, BPMFMappings.txt, phrase.occ\n\n' + lic);

const lines = s => s.trim().split(/\r?\n/).map(l=>l.trim().split(/\s+/));
const freq = new Map(lines(counts).map(([term,n])=>[term,Number(n)]));
const bpmf = 'ㄅㄆㄇㄈㄉㄊㄋㄌㄍㄎㄏㄐㄑㄒㄓㄔㄕㄖㄗㄘㄙㄧㄨㄩㄚㄛㄜㄝㄞㄟㄠㄡㄢㄣㄤㄥㄦ';
const keys = '1qaz2wsxedcrfv5tgbyhnujm8ik,9ol.0p;/-';
const bases=lines(base);
const unmarked = b => b.replace(/[ˊˇˋ˙]/g,'');
const roman = new Map();
for (const [,b,py] of bases) {
  if (b && py) roman.set(unmarked(b),py.replace(/[1-5]$/,''));
}
const syllables = new Map();
function syllable(b) {
  if (syllables.has(b)) return syllables.get(b);
  const plain=unmarked(b), py=roman.get(plain);
  if (!py || !/^[a-z]+$/.test(py) || !plain || plain.length>3 ||
      [...plain].some(c=>!bpmf.includes(c))) return null;
  const k=[...plain].map(c=>keys[bpmf.indexOf(c)]).join('');
  const tone='ˊˇˋ˙'.indexOf(b.at(-1))+2;
  const item={py,keys:k,meta:k.length*16+tone};
  syllables.set(b,item);
  return item;
}

// Keep common distinctions discoverable even on crowded single syllables.
const prefer = new Map();
for (const group of ['發法髮罰','後后','幹乾干','里裡裏','面麵','臺台檯颱','中種重鐘鍾','媽麻馬罵嗎','是','我','你','好','國','文','愛']) {
  [...group].forEach((c,i)=>prefer.set(c,249-i));
}
const common=new Set(('你好 謝謝 電腦 中文 中國 注音 臺灣 台灣 我愛你 你們 我們 你是 今天 頭髮 發展 皇后 以後 乾淨 幹部 麵包 裡面 公里 '+
  '理髮 髮型 乾杯 乾燥 干涉 干擾 頭髮 發現 出發 颱風 檯燈 麵條 麵粉 乾麵 後面 面對 乾洗 內部 樹幹 幹活 鐘錶').split(' '));
const seen=new Set(), words=[];
function add(word,reading) {
  if (!/^[\u3400-\u9fff]{1,8}$/.test(word) || word.length!==reading.length) return;
  const parts=reading.map(syllable);
  if (parts.some(p=>!p)) return;
  const py=parts.map(p=>p.py).join('');
  if (py.length>32) return;
  const key=parts.map(p=>p.keys).join('');
  const meta=Buffer.from(parts.map(p=>p.meta));
  const id=word+' '+key+' '+meta.toString('hex');
  if (seen.has(id)) return;
  seen.add(id);
  const frequency=freq.get(word)||0;
  const weight=prefer.get(word) ?? (common.has(word) ? 252 :
    Math.min(237,Math.round(35+Math.log10(1+frequency)*42)));
  words.push({word,py,key,meta,weight});
}
// Keep region-specific characters but suppress rare alternate glyphs and
// Simplified aliases that can otherwise crowd the first page for a syllable.
for (const [word,b,,,set] of bases) if (b && (set==='big5' || prefer.has(word))) add(word,[b]);
for (const [word,...b] of lines(mappings)) {
  add(word,b);
  // Mainland Mandarin also uses fà in compounds where Taiwan uses fǎ.
  if (word.includes('髮') && b[word.indexOf('髮')]==='ㄈㄚˇ')
    add(word,b.map((v,i)=>word[i]==='髮' ? 'ㄈㄚˋ' : v));
}
for (const [word,...b] of lines('頭髮 ㄊㄡˊ ㄈㄚ˙\n你好嗎 ㄋㄧˇ ㄏㄠˇ ㄇㄚ˙\n洗髮 ㄒㄧˇ ㄈㄚˇ\n裏面 ㄌㄧˇ ㄇㄧㄢˋ')) add(word,b);
words.sort((a,b)=>b.weight-a.weight);
assert(words.length>130000);
const buckets = () => Array.from({length:16384},()=>[]);
function hash(key) {
  let h=0;
  for (const c of key) h=(h*40503+c.charCodeAt(0))&16383;
  return h;
}
function pack(magic,bins,extra=0) {
  const header=Buffer.alloc(8+extra+4*(bins.length+1));
  header.write(magic);
  let size=header.length;
  for (const [i,bin] of bins.entries()) {
    header.writeUInt32LE(size,8+extra+4*i);
    for (const record of bin) size+=record.length;
  }
  header.writeUInt32LE(size,header.length-4);
  return Buffer.concat([header,...bins.flat()]);
}
const byKey=buckets(), byPinyin=new Map();
let multi=0;
for (const row of words) {
  if (row.word.length>1 && ++multi>112000) continue;
  const {key,word,weight,py,meta}=row;
  row.data=Buffer.concat([Buffer.from([key.length,word.length,weight]),Buffer.from(key),meta,Buffer.from(word,'utf16le')]);
  byKey[hash(key)].push(row);
  if (!byPinyin.has(py)) byPinyin.set(py,[]);
  const hits=byPinyin.get(py);
  if (hits.length<12 && !hits.some(x=>x.word===word)) hits.push(row);
}
let offset=8+4*(byKey.length+1);
for (const bin of byKey) for (const row of bin) {
  row.offset=offset;
  offset+=row.data.length;
}
const zh=pack('MORIBPM1',byKey.map(bin=>bin.map(row=>row.data)));
assert.equal(zh.length,offset);
const index=buckets();
for (const [py,rows] of byPinyin) {
  const refs=Buffer.alloc(4*rows.length);
  rows.forEach((row,i)=>refs.writeUInt32LE(row.offset,4*i));
  index[hash(py)].push(Buffer.concat([Buffer.from([py.length,rows.length]),Buffer.from(py),refs]));
}
for (const [word,py] of Object.entries({頭髮:'toufa',皇后:'huanghou',幹部:'ganbu',乾淨:'ganjing',
    麵包:'mianbao',裡面:'limian',公里:'gongli',颱風:'taifeng',檯燈:'taideng',髮:'fa',幹:'gan',干:'gan',乾:'gan'}))
  assert(byPinyin.get(py)?.some(r=>r.word===word),word+' '+py);
const py=pack('MORITC01',index,4);
py.writeUInt32LE(py.length,8);
writeFileSync('data/traditional.bin',Buffer.concat([py,zh]));
console.log('Traditional',byKey.reduce((n,b)=>n+b.length,0),'entries,',byPinyin.size,'Pinyin keys,',py.length+zh.length,'bytes');
