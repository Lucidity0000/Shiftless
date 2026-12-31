// Developer-only download of public evaluation data. No input path, microphone,
// model output or local file is ever sent. Discard waveforms after each run.
import {spawnSync} from 'node:child_process';
import {existsSync} from 'node:fs';
import {measure,wave,tokens} from './measure-voice.mjs';

function download(url) {
  if (!url.startsWith('https://datasets-server.huggingface.co/') || /["\\\s]/u.test(url)) throw Error();
  const r=spawnSync('curl.exe',['--disable','--fail','--silent','--location','--proto','=https',
    '--max-time','30','--retry','2','--config','-'],{input:'url = "'+url+'"\n',maxBuffer:4194304,windowsHide:true});
  if (r.status!==0) throw Error('Download failed with curl status '+r.status);
  return r.stdout;
}

function* publicClips(report,mixedOnly=false) {
  report.rowIds={};
  for (const [dataset,config] of [['CAiRE/ASCEND','main'],['mispeech/speechocean762','default']]) {
    if (mixedOnly && config!=='main') continue;
    const ids=report.rowIds[dataset]=[];
    const base='https://datasets-server.huggingface.co/';
    const query='?dataset='+dataset+'&config='+config+'&split=test';
    function* rows() {
      if (!mixedOnly) yield* JSON.parse(download(base+'first-rows'+query)).rows;
      else for (let offset=100;offset<700;offset+=100)
        yield* JSON.parse(download(base+'rows'+query+'&offset='+offset+'&length=100')).rows;
    }
    for (const {row_idx:id,row} of rows()) {
      const reference=row.transcription??row.text;
      const mixed=/\p{Script=Han}/u.test(reference) && /[a-z]/i.test(reference);
      if (mixedOnly && !mixed) continue;
      if (config==='default' && (!Number.isInteger(row.age) || row.age<18 || ids.length>=20)) continue;
      if (config==='main' && !mixed && (row.language!=='en' || tokens(reference,'en-clean').length<4)) continue;
      const group=mixed ? 'mixed' : config==='main' ? 'en-conversational' : 'en-clean';
      const clip={group,reference};
      if (mixed) {
        const en=reference.match(/[a-z]+/i)[0],zh=reference.match(/\p{Script=Han}{1,2}/u)[0];
        clip.anchors={en,zh};
      }
      const data=download(row.audio[0].src);
      try {
        const pcm=wave(data);
        ids.push(id);
        yield {clip,pcm};
      } finally {data.fill(0);}
      if (mixedOnly && ids.length===40) break;
    }
  }
}
try {
  const [opt,helper='build/voice/ShiftlessSpeech.exe',model='local']=process.argv.slice(2);
  if (opt!=='--download-public' || !/^[A-Za-z0-9_.+-]{1,80}$/.test(model)) throw Error();
  if (helper==='--compare' || helper==='--mixed') {
    const packs=process.argv.slice(4).map(id=>{
      if (!/^[a-z0-9][a-z0-9_.-]{0,79}$/.test(id) || id.endsWith('.')) throw Error();
      const base=id==='default' ? 'build/voice' : 'build/voice/'+id;
      const path=base+'/ShiftlessSpeech.exe';
      if (!existsSync(path) || !existsSync(base+'/model.gguf') || !existsSync(base+'/vad.gguf')) throw Error();
      return {path,id};
    });
    if (!packs.length) throw Error();
    const meta={}, samples=[];
    try {
      for (const {clip,pcm} of publicClips(meta,helper==='--mixed')) samples.push({clip,pcm:Buffer.from(pcm)});
      if (!samples.length) throw Error();
      for (const {path,id} of packs) {
        const report=measure(path,id,false,helper==='--mixed' ? 'ASCEND mixed holdout' :
          'ASCEND and speechocean762 test subsets',()=>samples);
        console.log(JSON.stringify({...report,...meta}));
        if (report.failed) process.exitCode=1;
      }
    } finally {for (const {pcm} of samples) pcm.fill(0);}
  } else {
    const report=measure(helper,model,false,'ASCEND and speechocean762 test subsets',publicClips);
    console.log(JSON.stringify(report,null,2));
    if (report.failed) process.exitCode=1;
  }
} catch (e) {
  console.error('Public voice benchmark failed. Check --download-public, network and local pack.',
    e.message.startsWith('Download failed with curl status ') ? e.message : '');
  process.exitCode=2;
}
