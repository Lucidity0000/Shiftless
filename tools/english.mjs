// Reuse CMUdict strings in mori.bin. All postings are 24-bit record offsets.
import {readFileSync,writeFileSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
process.chdir(fileURLToPath(new URL('..',import.meta.url)));
const pack=readFileSync('data/mori.bin');
if (pack.toString('ascii',0,8)!=='MORI0001'|| pack.length>0xffffff) throw Error('Unexpected dictionary');
const bins=1<<17, postings=Array.from({length:bins},()=>[]);
const root={edges:new Map(),value:0};
let count=0;
for (let p=pack.readUInt32LE(8);p<pack.length;p+=4+pack[p+1]+2*pack[p+2]) {
  if (pack[p]) continue;
  const key=pack.toString('ascii',p+4,p+4+pack[p+1]);
  let nd=root;
  for (const ch of key) {
    if (!nd.edges.has(ch)) nd.edges.set(ch,{edges:new Map(),value:0});
    nd=nd.edges.get(ch);
  }
  nd.value=p;
  if (key.length<3 || key.length>21) continue;
  for (let i=0;i<key.length;i++) {
    if (i && key[i]===key[i-1]) continue;
    const del=key.slice(0,i)+key.slice(i+1);
    let h=2166136261;
    for (const ch of del) h=Math.imul(h^ch.charCodeAt(0),16777619);
    postings[h&(bins-1)].push(p);
    count++;
  }
}
const index=Buffer.alloc(0xffffff);
index.write('MORIENG1');
index.writeUInt32LE(pack.length,8);
let end=12+4*(bins+1);
for(let i=0;i<bins;++i) {
  index.writeUInt32LE(end,12+i*4);
  for(const p of postings[i]) {index.writeUIntLE(p,end,3);end+=3;}
}
index.writeUInt32LE(end,12+bins*4);
const trie=end;
// Compress maximal paths without branch points or intervening words.
function writeNode(node) {
  const pos=end;
  index[end++]=node.edges.size;
  index.writeUIntLE(node.value,end,3);end+=3;
  const children=[];
  for(let [label,next] of [...node.edges].sort(([a],[b])=>a<b?-1:1)) {
    while(!next.value && next.edges.size===1) {
      const [suffix,sub]=next.edges.entries().next().value;
      label+=suffix;
      next=sub;
    }
    index[end++]=label.length;
    index.write(label,end,'ascii');end+=label.length;
    children.push([end,next]);end+=3;
  }
  for(const [at,next] of children) index.writeUIntLE(writeNode(next),at,3);
  return pos;
}
writeNode(root);
writeFileSync('data/english.bin',index.subarray(0,end));
console.log(count,'deletion postings,',end-trie,'trie bytes,',end,'total');
