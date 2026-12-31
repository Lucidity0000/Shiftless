// Optional, separate from deterministic tests. Use published recordings,
// never the default input device. Do not print the transcript.
import {existsSync, readFileSync} from 'node:fs';
import {dirname, join} from 'node:path';
import {spawnSync} from 'node:child_process';
import {parseResult, wave, requests, score} from '../tools/measure-voice.mjs';

const [helper, host, samples] = process.argv.slice(2);
const file = join(samples, 'fleurs-en.wav');
if (![helper, file, ...['model.gguf','vad.gguf'].map(f => join(dirname(helper), f))].every(f => existsSync(f))) {
  console.log('Install the optional local voice pack and its public test fixture with tools/setup-voice.ps1.');
  process.exit(77);
}
function invoke(exe, flag, input) {
  const result = spawnSync(exe, [flag], {windowsHide:true, input, timeout:90000, maxBuffer:131072});
  if (result.error) throw Error('Voice test process failed.');
  return result;
}
try {
  for (const [input, code] of [[Buffer.alloc(32000), 'silence'], [Buffer.alloc(17),'audio'],
                               [Buffer.alloc(960002),'audio']]) {
    const r = invoke(helper, '--pcm', input);
    if (!r.status || r.stdout.toString().trim() !== 'E\t'+code) throw Error();
  }
  const manifest = JSON.parse(readFileSync(new URL('./voice/fleurs.json',import.meta.url),'utf8'));
  const notice = join(dirname(helper),'NOTICE.txt');
  const englishOnly = existsSync(notice) && readFileSync(notice,'utf8').includes('nvidia/parakeet-tdt-0.6b-v2');
  const pending = new Set(englishOnly ? ['en-clean'] : ['en-clean','zh','ja','mixed']);
  for (const {clip, files} of requests(manifest.clips)) {
    if (!pending.delete(clip.group)) continue;
    const stream = clip.group==='en-clean';
    const pcm = Buffer.concat(files.map(f=>wave(readFileSync(join(samples,f.path)))));
    const output = invoke(helper,stream ? '--stream-pcm' : '--pcm',pcm);
    pcm.fill(0);
    const row = parseResult(output.stdout.toString('utf8'),output.status);
    const summary = {};
    score(summary,clip,row);
    const result = summary[clip.group];
    // Broad smoke checks catch a wrong model, lost language or empty
    // result. Acceptance thresholds belong to the independent benchmark.
    if ((stream && !row.firstPartialMs) || result.errorPercent>40 ||
        (clip.group==='mixed' && (!result.enAnchor.matched || !result.zhAnchor.matched ||
                                  result.translationFlags.flagged))) throw Error();
    const preview = invoke(host,'--preview',Buffer.from(row.text,'utf16le'));
    if (preview.status !== 0) throw Error();
    console.log(clip.group,'public audio passed Pad preview, replacement and undo.');
  }
  if (pending.size) throw Error();
} catch {
  console.error('Check the installed voice pack, streaming result and native preview.');
  process.exitCode = 1;
}
