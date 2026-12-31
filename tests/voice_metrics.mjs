// Deterministic scorer and protocol tests. No helper, model, audio device or TTS.
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {energyOnsetMs, partialOffset, parseResult, percentiles, requests, score, tokens, wave} from '../tools/measure-voice.mjs';

assert.deepEqual(tokens('We’ll  re-check, please!', 'en-clean'), ["we'll",'re','check','please']);
assert.deepEqual(tokens('このAPIは𠀀。', 'mixed'), ['こ','の','api','は','𠀀']);
assert.deepEqual(tokens('このAPIは𠀀。', 'ja'), ['こ','の','a','p','i','は','𠀀']);
assert.deepEqual(tokens('打开，開きます！', 'mixed'), ['打','开','開','き','ま','す']);

const totals = {};
score(totals, {group:'en-clean', reference:'A B C D'}, {text:'a b c d', language:'en'});
score(totals, {group:'en-clean', reference:'May', names:['May']}, {text:'Maybe', language:''});
assert.deepEqual(totals['en-clean'], {
  metric:'WER', clips:2, failed:0, errors:1, units:5, errorPercent:20, characterEdits:6,
  languageTag:{matched:1, checked:2}, names:{matched:0, checked:1},
});
score(totals, {group:'en-conversational', reference:'Please go'}, {text:'Please do go', language:'en'});
assert.equal(totals['en-conversational'].errorPercent, 50);
score(totals, {group:'zh', reference:'裏面', script:['裏面']}, {text:'裡面', language:'zh'});
assert.equal(totals.zh.errorPercent, 50);
assert.equal(totals.zh.script.matched, 0);
score(totals, {group:'ja', reference:'開発会議。'}, parseResult('E\tsilence\n',1));
assert.equal(totals.ja.errorPercent, 100);
assert.equal(totals.ja.failed, 1);
assert.equal(totals.ja.characterEdits, 5);
const mixed = {group:'mixed', reference:'開發 API 会議', anchors:{en:'API', zh:'開發', ja:'会議'},
  translated:['接口','介面'], script:['開發','会議'], technical:['API']};
score(totals, mixed, {text:'開發api会議', language:'ja'});
score(totals, mixed, {text:'開發接口会议', language:'zh'});
assert.equal(totals.mixed.units, 10);
assert.equal(totals.mixed.errors, 3);
assert.equal(totals.mixed.errorPercent, 30);
assert.deepEqual(totals.mixed.translationFlags, {flagged:1, checked:2});
assert.deepEqual(totals.mixed.enAnchor, {matched:1, checked:2});
assert.deepEqual(totals.mixed.zhAnchor, {matched:2, checked:2});
assert.deepEqual(totals.mixed.jaAnchor, {matched:1, checked:2});
assert.deepEqual(totals.mixed.technical, {matched:0, checked:2});
assert.deepEqual(totals.mixed.script, {matched:3, checked:4});
assert.doesNotMatch(JSON.stringify(totals), /Maybe|Please|開発|API|会議|接口|開發/);
for (const bad of [{group:'__proto__'}, {reference:'!'}, {script:['absent']},
    {anchors:{fr:'API'}}, {translated:['api']}]) {
  assert.throws(() => score({}, {...mixed,...bad}, {text:'', language:''}), /Invalid reference/);
}

assert.deepEqual(percentiles([]), null);
const pulse=Buffer.alloc(5*32000);
assert.equal(energyOnsetMs(pulse),null);
pulse.fill(1,640,1280);
assert.equal(energyOnsetMs(pulse),null);
pulse.fill(1,32000,32000+1280);
pulse.fill(120,4*32000);
assert.equal(energyOnsetMs(pulse),1000);
assert.equal(energyOnsetMs(pulse.subarray(32000,32000+1280)),0);
assert.equal(partialOffset(pulse,1234.51),234.51);
assert.equal(partialOffset(pulse,1234.51,0),1234.51);
assert.equal(partialOffset(pulse,1234.51,1250),-15.49);
assert.equal(partialOffset(Buffer.alloc(1280),10),null);
for (const onset of [-1,5000,NaN,'0',null]) {
  assert.throws(()=>partialOffset(pulse,100,onset),/Invalid speech onset/);
}
assert.deepEqual(percentiles([40,20,10,30]), {median:25, p95:40});
assert.deepEqual(percentiles(Array.from({length:21},(_,i)=>21-i)), {median:11, p95:20});
const stats = 'M\t17.5\t8\t512\t1024\r\n';
assert.equal(parseResult('H\t3\t2\n'+stats+'F\ten\thello',0).alternatives,2);
assert.throws(()=>parseResult('H\t1\t2\n'+stats+'F\ten\thello',0));
assert.equal(parseResult('B\tcpu\t310.5\n'+stats+'F\ten\thello',0).firstPartialMs,310.5);
assert.equal(parseResult('B\tvulkan\t0\n'+stats+'F\ten\thello',0).backend,'vulkan');
assert.throws(() => parseResult('B\tcpu\t-5\n'+stats+'F\ten\thello',0));
assert.deepEqual(parseResult('P\tja\tこの\r\n' + stats + 'F\tja\tこの本\r\n',0),
  {loadMs:17.5, decodeMs:8, workingKiB:512, privateKiB:1024, text:'この本', language:'ja'});
for (const malformed of ['E\tpack', 'F\ten\tprivate', stats + 'F\t\t', stats + 'F\t\tx\nF\t\tx',
    stats.replace('512','NaN') + 'F\tzh\tprivate']) {
  assert.throws(() => parseResult(malformed,0), e => !e.message.includes('private'));
}

// PCM16 with one padded auxiliary chunk ahead of the data.
const wav = Buffer.from('524946463200000057415645666d74201000000001000100803e0000007d000002001000' +
  '4a554e4b01000000ab0064617461040000000080ff7f','hex');
assert.equal(wave(wav).toString('hex'), '0080ff7f');
for (const at of [0,4,8,12,16,20,22,24,28,32,34,40,46,50]) {
  const malformed = Buffer.from(wav);
  malformed[at] ^= 2;
  assert.throws(() => wave(malformed), /PCM16/);
}
assert.throws(() => wave(wav.subarray(0,-1)), /PCM16/);

// Gold text and audio lengths can be checked without fetching any data.
const fixtures = JSON.parse(readFileSync(new URL('./voice/fleurs.json', import.meta.url), 'utf8'));
const referenceOnly = {};
let seconds = 0;
for (const {clip, files} of requests(fixtures)) {
  const samples = files.reduce((sum,file) => sum + file.samples, 0);
  assert.ok(samples > 0 && samples <= 30 * 16000);
  seconds += samples / 16000;
  score(referenceOnly, clip, {text:clip.reference, language:clip.group.slice(0,2)});
}
assert.equal(seconds.toFixed(2), '144.32');
assert.deepEqual(Object.values(referenceOnly).map(g => [g.clips,g.units,g.errors]),
  [[1,19,0], [2,47,0], [3,182,0], [3,174,0]]);
assert.throws(() => [...requests([{file:['a.wav','b.wav']}])], /Missing reference/);
console.log('Voice metric, WAV and protocol tests passed.');
