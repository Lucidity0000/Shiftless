#include "../../src/local_wire.h"
#include "prefix.h"
#include "runtime.h"
#include <cstdlib>
#include <vector>

using namespace mori::local;
namespace {
int run(Packet& p) {
    p.outputBytes=0;
    if (p.version!=Version || !p.limit || p.limit>4096 || !p.inputBytes || p.inputBytes>sizeof(p.input)) return 2;
    auto model=loadModel("qwen.gguf");
    if (!model) return 3;
    auto vocab=llama_model_get_vocab(model);
    std::vector<llama_token> ids(std::min<size_t>(8192,p.inputBytes));
    int n=llama_tokenize(vocab,p.input,int(p.inputBytes),ids.data(),int(ids.size()),false,true);
    if (n<=0) return 4;
    const auto prefix=matchPrefix(prefixes(),{ids.data(),size_t(n)});
    Decoder decoder(model,n-prefix.tokens,n+p.limit);
    if (!decoder.get()) return 5;
    if (prefix.tokens && llama_state_seq_set_data(decoder.get(),prefix.state.data(),
            prefix.state.size(),0)!=prefix.state.size()) return 5;
    if (!decoder.decode(ids.data()+prefix.tokens,n-prefix.tokens)) return 6;
    const int vocabSize=llama_vocab_n_tokens(vocab);
    uint32_t used=0;
    for (uint32_t i=0;i<p.limit;++i) {
        auto id=decoder.greedy(vocabSize);
        if (id==LLAMA_TOKEN_NULL) return 6;
        if (llama_vocab_is_eog(vocab,id)) {
            p.outputBytes=used;
            return 0;
        }
        if (i+1==p.limit) break;
        int bytes=llama_token_to_piece(vocab,id,p.output+used,int(sizeof(p.output)-used),0,false);
        if (bytes<0) return 7;
        used+=bytes;
        if (!decoder.decode(&id,1)) return 6;
    }
    return 8; // Discard truncated responses, even if a prefix looks usable.
}
}
int main(int argc,char** argv) {
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
    if (argc!=2) return 1;
    HANDLE map=reinterpret_cast<HANDLE>(std::strtoull(argv[1],nullptr,10));
    auto p=static_cast<Packet*>(MapViewOfFile(map,FILE_MAP_WRITE,0,0,sizeof(Packet)));
    if (!p) return 1;
    // This helper has one request per process. Releasing the address space
    // also discards the entire KV cache before a different editor can run.
    int result=run(*p);
    UnmapViewOfFile(p);
    CloseHandle(map);
    return result;
}
