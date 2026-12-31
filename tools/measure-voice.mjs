// Offline audio replay. Never put recordings or reference text on the command line.
import {spawnSync} from 'node:child_process';
import {readFileSync, statSync, lstatSync} from 'node:fs';
import {arch, cpus, release} from 'node:os';
import {dirname, join, resolve} from 'node:path';
import {pathToFileURL} from 'node:url';
import {parseArgs} from 'node:util';

const measures = {'en-clean':'WER', 'en-conversational':'WER', zh:'CER', ja:'CER', mixed:'MER'};
const maxBytes = 30 * 16000 * 2;
const checks = ['names', 'technical', 'numbers', 'negation', 'script'];
class Failure extends Error {}
function requireThat(pass, message) {
  if (!pass) throw new Failure(message);
}

// Keep Han and kana as written. Count supplementary characters once.
export function tokens(text, group) {
  const normalized = text.normalize('NFC').toLowerCase().replaceAll('’', "'");
  return normalized.match(measures[group] === 'CER' ? /[\p{L}\p{N}\p{M}]/gu :
    /[\p{Script=Latin}\p{N}]+(?:'[\p{Script=Latin}\p{N}]+)*|[\p{L}\p{M}]/gu) ?? [];
}

function edits(a, b) {
  const row = Array.from({length:b.length + 1}, (_, i) => i);
  for (let i = 1; i <= a.length; ++i) {
    let previous = row[0];
    row[0] = i;
    for (let j = 1; j <= b.length; ++j) {
      const up = row[j];
      row[j] = Math.min(up + 1, row[j-1] + 1, previous + (a[i-1] !== b[j-1]));
      previous = up;
    }
  }
  return row[b.length];
}

function contains(text, phrase) {
  // A Latin word must match as a whole even when surrounded by unspaced CJK.
  const word = /[\p{Script=Latin}\p{N}_]/u;
  for (let i = text.indexOf(phrase); i >= 0; i = text.indexOf(phrase, i+1)) {
    if (word.test(phrase[0]) && i && word.test(text[i-1])) continue;
    if (word.test(phrase.at(-1)) && word.test(text[i+phrase.length] ?? '')) continue;
    return true;
  }
  return false;
}

// Count failures as deletions instead of suppressing the most difficult clips.
export function score(totals, clip, {text, language, failed}) {
  const {group, reference, anchors = {}, translated = []} = clip;
  const valid = value => typeof value === 'string' && value.trim() && value.length <= 4096;
  const bad = 'Invalid reference, group or annotations.';
  requireThat(typeof group === 'string' && Object.hasOwn(measures, group) && valid(reference) && text.length <= 4096, bad);
  const expected = tokens(reference, group);
  requireThat(expected.length > 0 && anchors && typeof anchors === 'object' && !Array.isArray(anchors), bad);
  const summary = totals[group] ??= {metric:measures[group], clips:0, failed:0, errors:0, units:0, characterEdits:0};
  ++summary.clips;
  if (failed) ++summary.failed;
  summary.units += expected.length;
  summary.errors += edits(expected, tokens(text, group));
  summary.errorPercent = +(100 * summary.errors / summary.units).toFixed(2);
  summary.characterEdits += edits([...reference], [...text]);

  function count(key, pass) {
    const metric = summary[key] ??= {matched:0, checked:0};
    metric.matched += Number(pass);
    ++metric.checked;
  }
  if (group !== 'mixed') count('languageTag', group.slice(0,2) === language);
  for (const key of checks) {
    const values = clip[key] ?? [];
    requireThat(Array.isArray(values), bad);
    for (const term of values) {
      requireThat(valid(term) && contains(reference, term), bad);
      count(key, contains(text, term));
    }
  }
  for (const [lang, term] of Object.entries(anchors)) {
    requireThat(['en','zh','ja'].includes(lang) && valid(term) && contains(reference, term), bad);
    count(lang + 'Anchor', contains(text.toLowerCase(), term.toLowerCase()));
  }
  requireThat(Array.isArray(translated) &&
    translated.every(t => valid(t) && !contains(reference.toLowerCase(), t.toLowerCase())), bad);
  if (translated.length) {
    const flags = summary.translationFlags ??= {flagged:0, checked:0};
    ++flags.checked;
    if (translated.some(t => contains(text.toLowerCase(), t.toLowerCase()))) ++flags.flagged;
  }
}

// Accept uncompressed mono signed 16-bit LE, 16 kHz, with optional RIFF metadata.
export function wave(bytes) {
  const bad = 'Expected a valid mono 16 kHz PCM16 WAV of up to 30 seconds.';
  const id = i => bytes.toString('latin1', i, i+4);
  requireThat(bytes.length >= 44 && id(0) === 'RIFF' && id(8) === 'WAVE' &&
    bytes.readUInt32LE(4) === bytes.length - 8, bad);
  let formatted = false, pcm;
  for (let i = 12; i < bytes.length;) {
    requireThat(i+8 <= bytes.length, bad);
    const tag = id(i), size = bytes.readUInt32LE(i+4);
    i += 8;
    requireThat(i + size + (size & 1) <= bytes.length, bad);
    if (tag === 'fmt ') {
      requireThat(!formatted && size >= 16 && bytes.readUInt16LE(i) === 1 &&
        bytes.readUInt16LE(i+2) === 1 && bytes.readUInt32LE(i+4) === 16000 &&
        bytes.readUInt32LE(i+8) === 32000 && bytes.readUInt16LE(i+12) === 2 &&
        bytes.readUInt16LE(i+14) === 16, bad);
      formatted = true;
    } else if (tag === 'data') {
      requireThat(formatted && !pcm && size && !(size & 1) && size <= maxBytes, bad);
      pcm = bytes.subarray(i, i+size);
    }
    i += size + (size & 1);
  }
  requireThat(pcm, bad);
  return pcm;
}

function localFile(name, limit) {
  const file = resolve(name);
  requireThat(!file.startsWith('\\\\'), 'Expected a local file.');
  const info = statSync(file);
  requireThat(info.isFile() && info.size <= limit, 'Expected a regular file within size limits.');
  return readFileSync(file);
}

function readClip(folder, name) {
  // Keep manifest entries within the local fixture tree, excluding links.
  const bad = 'Expected a relative WAV path below the manifest folder.';
  requireThat(typeof name === 'string' && /\.wav$/i.test(name), bad);
  const parts = name.split(/[\\/]/);
  for (const [i, part] of parts.entries()) {
    requireThat(part && !/[:\x00-\x1f]|[. ]$/.test(part), bad);
    folder = join(folder, part);
    const info = lstatSync(folder);
    requireThat(i + 1 === parts.length ? info.isFile() : info.isDirectory(), bad);
  }
  return localFile(folder, 2097152);
}

export function* requests(data) {
  const list = Array.isArray(data) ? data : data.clips;
  const prefix = data.directory ? data.directory + '/' : '';
  requireThat(Array.isArray(list) && list.length, 'Expected a nonempty manifest array.');
  const singles = new Map(list.filter(c => typeof c.file === 'string').map(c => [c.file, c]));
  for (const clip of list) {
    const files = Array.isArray(clip.file) ? clip.file : [clip.file];
    requireThat(files.length && files.length <= 3 && files.every(f => typeof f === 'string'),
      'Expected one to three WAV files per request.');
    const reference = clip.reference ?? files.map(file => {
      const text = singles.get(file)?.reference;
      requireThat(typeof text === 'string', 'Missing reference.');
      return text;
    }).join(' ');
    yield {clip:{...clip, reference}, files:files.map(file => ({path:prefix + file, samples:singles.get(file)?.samples}))};
  }
}

export function* recordings(manifest) {
  const data = JSON.parse(new TextDecoder('utf8', {fatal:true}).decode(localFile(manifest, 4194304)));
  for (const {clip,files} of requests(data)) {
    const buffers = [];
    try {
      for (const file of files) buffers.push(readClip(dirname(resolve(manifest)), file.path));
      const parts = buffers.map(wave);
      for (const [i, {samples}] of files.entries()) {
        requireThat(samples === undefined || parts[i].length / 2 === samples, 'Unexpected WAV length.');
      }
      requireThat(parts.reduce((n,p) => n + p.length, 0) <= maxBytes, 'Joined clip exceeds 30 seconds.');
      const pcm = parts.length === 1 ? parts[0] : Buffer.concat(parts);
      buffers.push(pcm);
      yield {clip, pcm};
    } finally {
      for (const bytes of buffers) bytes.fill(0);
    }
  }
}

// Each synthetic segment uses its own installed Microsoft Desktop voice.
// Mixed rows exercise switches within a single request and between sentences.
const en = 'en-US', cn = 'zh-CN', tw = 'zh-TW', ja = 'ja-JP';
const smoke = [
  {group:'en-clean', parts:[[en,'The report is ready. Please send me the file.']]},
  {group:'en-clean', parts:[[en,'Please ask Maya to review the Python code.']],
    names:['Maya'], technical:['Python']},
  {group:'en-clean', parts:[[en,'Do not cancel the meeting at five.']], negation:['not'], numbers:['five']},
  {group:'en-conversational', parts:[[en,'Well, I mean, can we meet after lunch?']]},
  {group:'en-conversational', parts:[[en,'How about Tuesday, actually Wednesday, after work?']]},
  {group:'zh', parts:[[cn,'请把会议时间改到明天下午三点。']], script:['会议','时间']},
  {group:'zh', parts:[[tw,'請把開發進度放在資料夾裡面。']], script:['開發','裡面']},
  {group:'zh', parts:[[tw,'他的名字在文件裏面。']], script:['裏面']},
  {group:'ja', parts:[[ja,'明日の会議は午後三時です。']], script:['会議']},
  {group:'ja', parts:[[ja,'田中さんにも伝えてください。']], names:['田中'], script:['伝えて']},
  {group:'mixed', parts:[[tw,'明天的 '],[en,'design review'],[tw,' 改到三點，'],[ja,'田中さんにも伝えて。']],
    anchors:{zh:'明天', en:'design review', ja:'さんにも'}, script:['三點','伝えて'], translated:['設計審查','设计审查']},
  {group:'mixed', parts:[[en,'Please '],[tw,'幫我確認一下 '],[en,'meeting schedule.']],
    anchors:{en:'meeting schedule', zh:'一下'}, script:['幫我'], translated:['會議時間','会议时间']},
  {group:'mixed', parts:[[ja,'この '],[en,'function'],[ja,' は '],[en,'asynchronous'],[ja,' です。']],
    anchors:{ja:'この', en:'function'}, technical:['asynchronous'], translated:['非同期','関数']},
  {group:'mixed', parts:[[tw,'我把開發進度放在「'],[ja,'開発会議'],[tw,'」的 '],[en,'meeting notes'],[tw,' 裡了。']],
    anchors:{zh:'我把', ja:'開発会議', en:'meeting notes'}, script:['開發','開発会議','裡'], translated:['會議記錄','会议记录']},
  {group:'mixed', parts:[[en,'The report is ready. '],[cn,'请再确认一次。'],[ja,'よろしくお願いします。']],
    anchors:{en:'report', zh:'一次', ja:'よろしく'}, translated:['報告','报告']},
];

// No temporary WAVs. Only the built-in public test phrases reach the synthesizer.
const synthesize = `
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Speech
$s = [System.Speech.Synthesis.SpeechSynthesizer]::new()
$format = [System.Speech.AudioFormat.SpeechAudioFormatInfo]::new(16000, 16, 1)
$phrases = [Text.Encoding]::UTF8.GetString([Convert]::FromBase64String([Console]::ReadLine())) | ConvertFrom-Json
foreach ($p in $phrases) {
    $voice = $null
    foreach ($v in $s.GetInstalledVoices()) {
        $info = $v.VoiceInfo
        if (!$v.Enabled -or $info.Culture.Name -ne $p.locale -or $info.Name -notlike 'Microsoft * Desktop') { continue }
        try { $s.SelectVoice($info.Name) } catch { continue }
        $voice = $info.Name
        break
    }
    if (!$voice) { Write-Output 'null'; continue }
    $audio = [IO.MemoryStream]::new()
    $s.SetOutputToAudioStream($audio, $format)
    $s.Speak($p.text)
    $s.SetOutputToNull()
    @{ voice = $voice; data = [Convert]::ToBase64String($audio.ToArray()) } | ConvertTo-Json -Compress
    $audio.Dispose()
}
$s.Dispose()
`;

// Cut long pauses added by TTS at artificial joins. Only touch synthetic clips.
function trim(bytes) {
  let start = 0, end = bytes.length;
  while (start < end && Math.abs(bytes.readInt16LE(start)) < 100) start += 2;
  while (end > start && Math.abs(bytes.readInt16LE(end-2)) < 100) end -= 2;
  requireThat(start < end, 'Silent TTS segment.');
  return bytes.subarray(Math.max(0, start-1600), end+1600);
}

export function* synthetic(metadata) {
  const phrases = smoke.flatMap(clip => clip.parts.map(([locale, text]) => ({locale, text:text.trim()})));
  const ps = join(process.env.SystemRoot, 'System32/WindowsPowerShell/v1.0/powershell.exe');
  const result = spawnSync(ps, ['-NoProfile','-NonInteractive','-EncodedCommand',
    Buffer.from(synthesize, 'utf16le').toString('base64')], {windowsHide:true, timeout:60000, maxBuffer:8388608,
    input:Buffer.from(JSON.stringify(phrases)).toString('base64') + '\n'});
  requireThat(result.status === 0, 'Local Desktop voice synthesis failed.');
  const segments = result.stdout.toString().trim().split(/\r?\n/).map(s => JSON.parse(s));
  requireThat(segments.length === phrases.length, 'Incomplete synthetic speech output.');
  metadata.voices = {};
  metadata.skipped = 0;
  for (const clip of smoke) {
    const parts = segments.splice(0, clip.parts.length);
    if (parts.some(p => !p)) { ++metadata.skipped; continue; }
    parts.forEach((p,i) => { metadata.voices[clip.parts[i][0]] = p.voice; });
    const reference = clip.parts.map(([,text]) => text).join('');
    const pcm = Buffer.concat(parts.map(p => trim(Buffer.from(p.data, 'base64'))));
    requireThat(pcm.length <= maxBytes, 'Synthetic clip too long.');
    try { yield {clip:{...clip, reference}, pcm}; }
    finally { pcm.fill(0); }
  }
}

export function parseResult(data, status) {
  const bad = 'Speech helper failed or returned an invalid result.';
  const lines = data.replace(/\r?\n$/, '').split(/\r?\n/);
  const last = lines.pop().split('\t');
  if (last[0] === 'E' && ['silence','inference'].includes(last[1])) return {failed:true, language:'', text:''};
  requireThat(status === 0 && last[0] === 'F' && last.length === 3 && last[2].trim(), bad);
  const metrics = lines.pop()?.split('\t') ?? [];
  const extra = {};
  if (lines.at(-1)?.startsWith('B\t')) {
    const [,backend,ms,...rest] = lines.pop().split('\t');
    requireThat(!rest.length && /^(cpu|vulkan\d*)$/i.test(backend) && ms?.trim() &&
      Number.isFinite(+ms) && +ms >= 0, bad);
    extra.backend = backend.toLowerCase();
    extra.firstPartialMs = +ms;
  }
  if (lines.at(-1)?.startsWith('H\t')) {
    const match = /^H\t(\d+)\t(\d+)$/.exec(lines.pop());
    requireThat(match && +match[1] <= 32 && +match[2] <= +match[1], bad);
    extra.hints = +match[1]; extra.alternatives = +match[2];
  }
  requireThat(lines.every(l => /^P\t[^\t]*\t[^\t]+$/.test(l)) && metrics.shift() === 'M' &&
    metrics.length === 4 && metrics.every(v => v.trim() && Number.isFinite(+v) && +v >= 0), bad);
  const [loadMs, decodeMs, workingKiB, privateKiB] = metrics.map(Number);
  return {text:last[2], language:last[1], loadMs, decodeMs, workingKiB, privateKiB, ...extra};
}

export function percentiles(samples) {
  if (!samples.length) return null;
  const sorted = samples.slice().sort((a,b) => a-b);
  const mid = (sorted.length - 1)/2;
  return {median:(sorted[Math.floor(mid)] + sorted[Math.ceil(mid)])/2,
    p95:sorted[Math.ceil(sorted.length * 0.95)-1]};
}

// A repeatable leading-silence estimate, independent of the ASR's own VAD.
// Use only the opening seconds so a later, louder talker cannot shift it.
// A hand-labelled onset is reported separately and always takes precedence.
export function energyOnsetMs(pcm) {
  const power = [];
  for (let i=0; i+640<=Math.min(pcm.length,4*32000); i+=640) {
    let total = 0;
    for (let j=i; j<i+640; j+=2) total += pcm.readInt16LE(j)**2;
    power.push(total);
  }
  const floor = Math.max(...power)*0.05**2;
  if (!(floor>0)) return null;
  const first = power.findIndex((v,i) => v>=floor && power[i+1]>=floor);
  return first<0 ? null : first*20;
}

export function partialOffset(pcm, firstMs, onsetMs) {
  if (onsetMs !== undefined) {
    requireThat(Number.isFinite(onsetMs) && onsetMs>=0 && onsetMs<pcm.length/32,
      'Invalid speech onset in manifest.');
  }
  const onset = onsetMs === undefined ? energyOnsetMs(pcm) : onsetMs;
  return onset === null ? null : +(firstMs-onset).toFixed(2);
}

function main() {
  const {values:{synthetic:useSapi, manifest, helper, model, stream}} = parseArgs({options:{
    stream:{type:'boolean',default:false},
    synthetic:{type:'boolean'}, manifest:{type:'string'}, helper:{type:'string', default:'build/voice/ShiftlessSpeech.exe'},
    model:{type:'string', default:'unspecified'},
  }});
  requireThat(!!useSapi !== !!manifest && /^[A-Za-z0-9_.+-]{1,80}$/.test(model),
    'Use --synthetic or --manifest FILE with optional --stream, --helper EXE and --model LABEL.');
  const report = measure(helper,model,stream,useSapi ? 'synthetic' : 'manifest',
    r=>useSapi ? synthetic(r) : recordings(manifest));
  console.log(JSON.stringify(report, null, 2));
  if (report.failed) process.exitCode = 1;
}

export function measure(helper,model,stream,source,corpus) {
  const executable = resolve(helper);
  requireThat(!executable.startsWith('\\\\') && statSync(executable).isFile(), 'Missing local speech helper.');
  const cwd = dirname(executable);
  const report = {source, model, platform:[release(), arch(), cpus()[0]?.model],
    helperBytes:statSync(executable).size, modelBytes:statSync(join(cwd, 'model.gguf'), {throwIfNoEntry:false})?.size ?? null,
    stream, backends:{}, clips:0, failed:0, seconds:0, groups:{}, peakWorkingKiB:0, peakPrivateKiB:0};
  const timings = {loadMs:[], processMs:[]};
  if (stream) {
    timings.firstPartialMs = [];
    timings.finalizeMs = [];
    report.withPartial = 0;
  } else timings.decodeMs = [];
  for (const {clip, pcm} of corpus(report)) {
    const start = performance.now();
    const result = spawnSync(executable, [stream ? '--stream-pcm' : '--pcm'],
      {input:pcm, cwd, timeout:120000, maxBuffer:131072, windowsHide:true});
    const processMs = performance.now() - start;
    requireThat(!result.error, 'Could not run speech helper or it timed out.');
    const row = parseResult(new TextDecoder('utf8',{fatal:true}).decode(result.stdout), result.status);
    score(report.groups, clip, row);
    ++report.clips;
    report.seconds += pcm.length / 32000;
    if (row.failed) { ++report.failed; continue; }
    timings.loadMs.push(row.loadMs);
    const key = row.backend ?? 'unknown';
    report.backends[key] = (report.backends[key] ?? 0) + 1;
    if (row.hints !== undefined) {
      report.hints = (report.hints ?? 0) + row.hints;
      report.alternatives = (report.alternatives ?? 0) + row.alternatives;
    }
    if (stream) {
      requireThat(row.backend, 'Stream timing requires an updated helper.');
      timings.finalizeMs.push(row.decodeMs);
      if (row.firstPartialMs > 0) {
        ++report.withPartial;
        timings.firstPartialMs.push(row.firstPartialMs);
        const offset = partialOffset(pcm,row.firstPartialMs,clip.onsetMs);
        if (offset !== null) {
          const marked = clip.onsetMs !== undefined;
          const key = marked ? 'afterMarkedOnsetMs' : 'afterEnergyOnsetMs';
          (timings[key] ??= []).push(offset);
          const counter = marked ? 'withMarkedOnset' : 'withEnergyOnset';
          report[counter] = (report[counter] ?? 0) + 1;
        }
      }
    } else timings.decodeMs.push(row.decodeMs);
    timings.processMs.push(+processMs.toFixed(2));
    report.peakWorkingKiB = Math.max(report.peakWorkingKiB, row.workingKiB);
    report.peakPrivateKiB = Math.max(report.peakPrivateKiB, row.privateKiB);
  }
  requireThat(report.clips, 'No usable inputs. Check local Desktop voices.');
  report.seconds = +report.seconds.toFixed(3);
  for (const [key, samples] of Object.entries(timings)) report[key] = percentiles(samples);
  return report;
}

if (process.argv[1] && pathToFileURL(process.argv[1]).href === import.meta.url) {
  try { main(); }
  catch (e) {
    // Built-in parse and I/O diagnostics can include local paths or private text.
    console.error(e instanceof Failure ? e.message : 'Voice benchmark failed. Check arguments, files and model setup.');
    process.exitCode = 1;
  }
}
