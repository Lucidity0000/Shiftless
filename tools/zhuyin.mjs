// Build the optional Zhuyin dictionary from the same pinned Mandarin source
// as lexicon.mjs. The checked-in binary keeps normal builds fully offline.
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import assert from 'node:assert/strict';

process.chdir(fileURLToPath(new URL('..', import.meta.url)));
const rev = '815fe17f80fc7a76aa2b21a842e68229e4b72a4a';
const path = '.cache/' + rev + '-data-complete.json';
if (!existsSync(path)) {
  mkdirSync('.cache', { recursive: true });
  const url = 'https://raw.githubusercontent.com/chinese-data/pinyin-pro-data/' + rev + '/data/complete.json';
  const response = await fetch(url, { signal: AbortSignal.timeout(90000) });
  if (!response.ok) throw Error(url + ' ' + response.status);
  writeFileSync(path, Buffer.from(await response.arrayBuffer()));
}
const source = JSON.parse(readFileSync(path, 'utf8'));

// Taiwan Standard (DaChen). Keep syllable boundaries and tones separately
// so a user may omit the tone of any one syllable without losing the rest.
const initials = {
  b:'1', p:'q', m:'a', f:'z', d:'2', t:'w', n:'s', l:'x', g:'e', k:'d', h:'c',
  j:'r', q:'f', x:'v', zh:'5', ch:'t', sh:'g', r:'b', z:'y', c:'h', s:'n'
};
const finals = {
  a:'8', o:'i', e:'k', ai:'9', ei:'o', ao:'l', ou:'.', an:'0', en:'p', ang:';', eng:'/', er:'-',
  i:'u', ia:'u8', io:'ui', ie:'u,', iao:'ul', iu:'u.', ian:'u0', in:'up', iang:'u;', ing:'u/',
  u:'j', ua:'j8', uo:'ji', uai:'j9', ui:'jo', uan:'j0', un:'jp', uang:'j;', ong:'j/',
  v:'m', ve:'m,', van:'m0', vn:'mp', iong:'m/'
};
const zeroInitial = {
  yi:'i', ya:'ia', yo:'io', ye:'ie', yao:'iao', you:'iu', yan:'ian', yin:'in', yang:'iang', ying:'ing',
  wu:'u', wa:'ua', wo:'uo', wai:'uai', wei:'ui', wan:'uan', wen:'un', wang:'uang', weng:'ong',
  yu:'v', yue:'ve', yuan:'van', yun:'vn', yong:'iong'
};
const syllables = new Map();
function syllable(pinyin) {
  if (syllables.has(pinyin)) return syllables.get(pinyin);
  const reading = pinyin.normalize('NFD').replace('u\u0308', 'v');
  const marks = '\u0304\u0301\u030c\u0300';
  const mark = [...reading].find(c => marks.includes(c));
  const tone = mark ? marks.indexOf(mark) + 1 : 5;
  const plain = mark ? reading.replace(mark, '') : reading;
  // Rare standalone nasal interjections have no Standard keyboard spelling.
  if (plain === 'ng' || plain === 'm') return null;
  const onset = plain.match(/^(zh|ch|sh|[bpmfdtnlgkhjqxrzcs])/)?.[0] ?? '';
  let final = zeroInitial[plain] ?? plain.slice(onset.length);
  if (/^[jqx]$/.test(onset)) final = final.replace(/^u/, 'v');
  const apical = /^(zh|ch|sh|r|z|c|s)i$/.test(plain);
  if (!apical && !finals[final]) throw Error('Unknown final in ' + pinyin);
  const keys = (initials[onset] ?? '') + (apical ? '' : finals[final]);
  const entry = { keys, meta: (keys.length << 4) | tone };
  syllables.set(pinyin, entry);
  return entry;
}

for (const [reading, keys, tone] of [
  ['nǐ','su',3], ['hǎo','cl',3], ['zhōng','5j/',1], ['rì','b',4], ['xué','vm,',2],
  ['lǜ','xm',4], ['yuè','m,',4], ['wǒ','ji',3], ['shì','g',4], ['jiè','ru,',4],
  ['shǒu','g.',3], ['yīng','u/',1], ['liú','xu.',2], ['wén','jp',2], ['ma','a8',5]
]) assert.deepEqual(syllable(reading), { keys, meta: (keys.length << 4) | tone });

const table = readFileSync('src/words.h', 'utf8').match(/constexpr Row chinese\[\] = \{([^]*?)\n\};/)[1];
const featured = new Set([
  ...table.match(/[\u3400-\u9fff]+/g),
  '注音', '注音符号', '注音输入法', '台北', '台中', '台南', '高雄', '台湾人', '繁体', '简体',
  '中华民国', '台北市', '台湾大学', '国语', '你好台湾', '你是', '很高兴认识你'
]);
const singles = new Map([
  ['妈',249], ['麻',248], ['马',247], ['骂',246], ['吗',245],
  ...[...'你好我是中人国台爱学女绿书水在吃请'].map(c => [c,249])
]);
// The main lexicon gives one reading per entry. Retain alternate tones for
// common polyphones and for words often spoken with a neutral syllable.
const variants = {
  '头发':['tóu fǎ','tóu fà'], '理发':'lǐ fǎ', '发型':'fǎ xíng', '毛发':'máo fǎ',
  '短发':'duǎn fǎ', '长发':'cháng fǎ', '洗发':'xǐ fǎ', '染发':'rǎn fǎ', '美发':'měi fǎ',
  '行':'háng', '长':'zhǎng', '乐':'yuè', '好':'hào', '谁':'shéi', '中':'zhòng',
  '重':'chóng', '还':'huán', '得':['de','děi'], '地':'de', '了':'liǎo', '觉':'jiào', '咯':'lo',
  '谢谢':'xiè xiè', '谢谢你':'xiè xie nǐ', '朋友':'péng yǒu', '认识你':'rèn shi nǐ',
  '喜欢':'xǐ huān', '我喜欢':'wǒ xǐ huan', '我喜欢你':'wǒ xǐ huan nǐ',
  '你是谁':'nǐ shì shéi',
  '饺子':'jiǎo zǐ', '对不起':'duì bù qǐ', '没关系':'méi guān xì', '不客气':'bú kè qì'
};
const entries = [];
for (const [word, [reading, probability]] of Object.entries(source)) {
  if (!(probability > 0) || !/^[\u3400-\u9fff]{1,8}$/.test(word)) continue;
  if (featured.has(word) || singles.has(word)) continue;
  const weight = Math.log10(probability * 1e13) * 32 + (word.length === 1 ? 28 : 0);
  entries.push({ word, reading, weight: Math.min(weight, 239) });
}
entries.sort((a,b) => b.weight - a.weight);
let phrases = 0;
const chosen = entries.filter(({ word }) => word.length === 1 || ++phrases <= 95000);
const primaryReading = word => source[word]?.[0] ?? [...word].map(c => source[c][0]).join(' ');
for (const word of new Set([...featured, ...singles.keys()])) {
  chosen.push({ word, reading: primaryReading(word), weight: singles.get(word) ?? 255 });
}
for (const [word, readings] of Object.entries(variants)) {
  for (const reading of [readings].flat()) {
    if (primaryReading(word) !== reading)
      chosen.push({ word, reading, weight: word.length === 1 ? 164 : 254 });
  }
}
chosen.sort((a,b) => b.weight - a.weight);

// Bucket records hold three sizes/weights, a plain ASCII key, one byte of
// syllable length and tone per Han character, then the UTF-16LE output.
const buckets = Array.from({length: 16384}, () => []);
let count = 0;
for (const { word, reading, weight } of chosen) {
  const parts = reading.split(' ').map(syllable);
  if (parts.includes(null)) continue;
  assert.equal(parts.length, word.length, word);
  const key = Buffer.from(parts.map(p => p.keys).join(''), 'ascii');
  let h = 0;
  for (const c of key) h = (h * 40503 + c) & 16383;
  buckets[h].push(Buffer.concat([
    Buffer.from([key.length, word.length, Math.max(0, Math.round(weight))]), key,
    Buffer.from(parts.map(p => p.meta)), Buffer.from(word, 'utf16le')
  ]));
  ++count;
}
const index = Buffer.alloc(8 + 4 * (buckets.length + 1));
index.write('MORIBPM1');
let pos = index.length;
for (const [i, bucket] of buckets.entries()) {
  index.writeUInt32LE(pos, 8 + 4 * i);
  for (const item of bucket) pos += item.length;
}
index.writeUInt32LE(pos, index.length - 4);
mkdirSync('data', { recursive: true });
writeFileSync('data/zhuyin.bin', Buffer.concat([index, ...buckets.flat()]));
console.log('Zhuyin entries', count, 'bytes', pos);
