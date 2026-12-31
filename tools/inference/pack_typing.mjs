// Offline conversion of the pinned LLM-jp-3-150m BF16 and MiniMind2-Small
// FP16 models. The helper maps the result directly, without repacking weights.
import {openSync,closeSync,readFileSync,readSync,writeSync,fstatSync} from 'node:fs';
import {endianness} from 'node:os';

const [weights,tokenizer,output,option]=process.argv.slice(2);
const zh=option==='--zh';
if (process.argv.length!==(zh ? 6 : 5) || endianness()!=='LE')
  throw Error('Usage on little-endian hosts: node pack_typing.mjs weights.safetensors tokenizer.json typing.bin [--zh]');

function vocabulary() {
  const {model,normalizer,added_tokens}=JSON.parse(readFileSync(tokenizer,'utf8'));
  const vocab=model.vocab, count=vocab.length, first=264;
  const rules=normalizer.normalizers;
  if (model.type!=='Unigram' || !model.byte_fallback || model.unk_id!==0 ||
      count!==99574 || added_tokens.length!==8 || normalizer.type!=='Sequence' ||
      rules.length!==2 || rules[0].pattern.Regex!=='(?<!\\n)^' || rules[1].pattern.Regex!==' ' ||
      !rules.every(r=>r.type==='Replace' && r.content==='▁'))
    throw Error('Unexpected LLM-jp tokenizer');

  // Score and text offset by ID, then a sorted index of ordinary pieces.
  // Neither byte fallback IDs nor special IDs may match literal text.
  const pieces=vocab.map(([word,score],id)=>{
    if (!word || word.includes(' ') || !Number.isFinite(score) || score>0 || score< -127.5)
      throw Error('Invalid vocabulary entry');
    if (id<8) {
      const token=added_tokens[id];
      if (token.id!==id || token.content!==word || !token.special) throw Error('Unexpected special token');
      return Buffer.alloc(0);
    }
    if (id<first) {
      const byte=id-8;
      if (word!=='<0x'+byte.toString(16).toUpperCase().padStart(2,'0')+'>') throw Error('Unexpected byte token');
      return Buffer.from([byte]);
    }
    return Buffer.from(word.replaceAll('▁',' '));
  });
  const index=Array.from({length:count-first},(_,i)=>i+first);
  index.sort((a,b)=>Buffer.compare(pieces[a],pieces[b]));
  const data=Buffer.alloc(16+8*count+4*index.length+pieces.reduce((n,p)=>n+p.length,0));
  data.write('MORIVC01');
  data.writeUInt32LE(count,8);
  let offset=16+8*count;
  for (const [i,id] of index.entries()) {
    if (i && pieces[id].equals(pieces[index[i-1]])) throw Error('Duplicate vocabulary entry');
    data.writeUInt32LE(id,offset);
    offset+=4;
  }
  for (let id=0;id<count;++id) {
    data.writeUInt32LE(offset,16+8*id);
    data.writeFloatLE(vocab[id][1],20+8*id);
    offset+=pieces[id].copy(data,offset);
  }
  // Quick corruption check on the mapped vocabulary, independent of setup's
  // source file verification. All sections of this pinned model are aligned.
  if (offset!==data.length) throw Error('Bad vocabulary size');
  return data;
}

function mandarinVocabulary() {
  const {model,normalizer,pre_tokenizer:pre,added_tokens}=JSON.parse(readFileSync(tokenizer,'utf8'));
  const {vocab,merges}=model, count=6400;
  if (model.type!=='BPE' || normalizer || pre.type!=='ByteLevel' || pre.add_prefix_space ||
      !pre.use_regex || Object.keys(vocab).length!==count || merges.length!==count-259 ||
      added_tokens.length!==3 || !added_tokens.every((t,i)=>t.id===i && t.special && vocab[t.content]===i))
    throw Error('Unexpected MiniMind tokenizer');
  // Invert the GPT-2 byte alphabet. Store raw bytes, including UTF-8
  // fragments, so neither the tokenizer nor the output loop needs recoding.
  const alphabet=new Map(), byteIds=[];
  let extra=256;
  for (let b=0;b<256;++b) {
    const letter=String.fromCharCode((b>=33 && b<=126) || (b>=161 && b<=172) || b>=174 ? b : extra++);
    alphabet.set(letter,b);
    const id=vocab[letter];
    if (!(id>=3 && id<259)) throw Error('Missing byte');
    byteIds.push(id);
  }
  const pieces=Array(count);
  for (const [word,id] of Object.entries(vocab)) {
    if (pieces[id] || id<0 || id>=count) throw Error('Invalid BPE ID');
    pieces[id]=id<3 ? Buffer.alloc(0) : Buffer.from(Array.from(word,c=>alphabet.get(c)));
  }
  // Each successive merge produces ID 259 + rank. Sort the pair keys for
  // direct binary search in the mapping. No hash table is built at startup.
  const pairs=merges.map(([a,b],rank)=>{
    const id=259+rank;
    if (vocab[a+b]!==id || !(vocab[a]>=3 && vocab[a]<id && vocab[b]>=3 && vocab[b]<id))
      throw Error('Invalid BPE merge');
    return [vocab[a]*count+vocab[b],id];
  }).sort((a,b)=>a[0]-b[0]);
  // ByteLevel groups runs of letters, numbers, whitespace or punctuation.
  // Compile Unicode category transitions once instead of shipping a regex engine.
  const ranges=[];
  let prev=-1;
  for (let cp=0;cp<=0x10ffff;++cp) {
    const c=String.fromCodePoint(cp);
    const kind=/\p{L}/u.test(c) ? 1 : /\p{N}/u.test(c) ? 2 : /\p{White_Space}/u.test(c) ? 3 : 0;
    if (kind!==prev) ranges.push(cp*4+kind);
    prev=kind;
  }
  let pos=20+4*(count+1);
  const data=Buffer.alloc(pos+512+6*pairs.length+4*ranges.length+pieces.reduce((n,p)=>n+p.length,0));
  data.write('MORIVZ01');
  data.writeUInt32LE(count,8);
  data.writeUInt32LE(ranges.length,16);
  for (const id of byteIds) pos=data.writeUInt16LE(id,pos);
  for (const [key,id] of pairs) {
    pos=data.writeUInt32LE(key,pos);
    pos=data.writeUInt16LE(id,pos);
  }
  for (const range of ranges) pos=data.writeUInt32LE(range,pos);
  for (let i=0;i<count;++i) {
    data.writeUInt32LE(pos,20+4*i);
    pos+=pieces[i].copy(data,pos);
  }
  data.writeUInt32LE(pos,20+4*count);
  return data;
}

const input=openSync(weights,'r');
function readAt(buffer,offset) {
  for (let pos=0;pos<buffer.length;) {
    const n=readSync(input,buffer,pos,buffer.length-pos,offset+pos);
    if (!n) throw Error('Truncated weights');
    pos+=n;
  }
  return buffer;
}
const headerSize=Number(readAt(Buffer.alloc(8),0).readBigUInt64LE());
if (!headerSize || headerSize>1024*1024) throw Error('Invalid safetensors header');
const header=JSON.parse(readAt(Buffer.alloc(headerSize),8).toString('utf8'));
const tensors=[];
function tensor(key,rows,columns=1) {
  const t=header[key+'.weight'];
  if (t?.dtype!==(zh ? 'F16' : 'BF16') || t.shape.length!==(columns===1 ? 1 : 2) ||
      t.shape[0]!==rows || (columns!==1 && t.shape[1]!==columns))
    throw Error('Incorrect tensor '+key);
  const [begin,end]=t.data_offsets;
  if (!Number.isSafeInteger(begin) || begin<0 || end!==begin+2*rows*columns)
    throw Error('Invalid tensor offset '+key);
  tensors.push({begin,end,rows,columns});
}
const hidden=zh ? 1408 : 2048;
tensor('model.embed_tokens',zh ? 6400 : 99584,512);
for (let layer=0;layer<(zh ? 8 : 12);++layer) {
  const prefix='model.layers.'+layer+'.';
  tensor(prefix+'input_layernorm',512);
  // Keep the original Hugging Face split-half RoPE row order.
  for (const proj of ['q','k','v','o'])
    tensor(prefix+'self_attn.'+proj+'_proj',zh && 'kv'.includes(proj) ? 128 : 512,512);
  tensor(prefix+'post_attention_layernorm',512);
  tensor(prefix+'mlp.gate_proj',hidden,512);
  tensor(prefix+'mlp.up_proj',hidden,512);
  tensor(prefix+'mlp.down_proj',512,hidden);
}
tensor('model.norm',512);
if (!zh) tensor('lm_head',99584,512);
let length=0;
for (const t of [...tensors].sort((a,b)=>a.begin-b.begin)) {
  if (t.begin!==length) throw Error('Overlapping or missing tensors');
  length=t.end;
}
if (length+headerSize+8!==fstatSync(input).size) throw Error('Incorrect safetensors file size');
const vocab=zh ? mandarinVocabulary() : vocabulary();
if (vocab.length%4) throw Error('Bad vocabulary size');
let sum=2166136261;
for (let i=16;i<vocab.length;i+=4) sum=Math.imul(sum^vocab.readUInt32LE(i),16777619);
vocab.writeUInt32LE(sum>>>0,12);

// Convert in blocks. Only scales and a bounded number of rows are resident.
const floats=new Float32Array(65536);
const bits=new Uint32Array(floats.buffer);
for (let i=0;i<bits.length;++i) {
  if (!zh) bits[i]=i<<16;
  else {
    const exp=(i>>10)&31, mantissa=i&1023;
    floats[i]=(i&32768 ? -1 : 1)*(exp ? (1024+mantissa)*2**(exp-25) : mantissa*2**-24);
  }
}
const block=new Uint16Array(512*2048);
const packed=new Int8Array(block.length);
const out=openSync(output,'w');
function writeAt(data,offset) {
  for (let pos=0;pos<data.byteLength;) {
    const n=writeSync(out,data,pos,data.byteLength-pos,offset+pos);
    if (!n) throw Error('Could not write typing model');
    pos+=n;
  }
}
let offset=8;
writeAt(Buffer.from(zh ? 'MORITZ01' : 'MORITP01'),0);
for (const {rows,columns,begin} of tensors) {
  const scales=new Float32Array(rows);
  for (let row=0;row<rows;row+=512) {
    const n=Math.min(512,rows-row);
    readAt(Buffer.from(block.buffer,0,n*columns*2),8+headerSize+begin+row*columns*2);
    for (let i=0;i<n;++i) {
      const start=i*columns, end=start+columns;
      let peak=0;
      // The absolute 16-bit patterns have the same order as magnitudes.
      for (let j=start;j<end;++j) peak=Math.max(peak,block[j]&0x7fff);
      if (peak>=(zh ? 0x7c00 : 0x7f80)) throw Error('Nonfinite weight');
      if (columns===1) {
        scales[row+i]=floats[block[i]]; // Norm gains stay FP32.
        continue;
      }
      const scale=peak ? Math.fround(floats[peak]/127) : 1;
      scales[row+i]=scale;
      for (let j=start;j<end;++j)
        packed[j]=Math.max(-127,Math.min(127,Math.round(floats[block[j]]/scale)));
    }
    if (columns!==1) writeAt(packed.subarray(0,n*columns),offset+scales.byteLength+row*columns);
  }
  writeAt(scales,offset);
  offset+=scales.byteLength+(columns===1 ? 0 : rows*columns);
}
writeAt(vocab,offset);
closeSync(out);
closeSync(input);
console.log(zh ? 'MiniMind' : 'LLM-jp',offset,'weight bytes including header,',vocab.length,'vocabulary bytes');
