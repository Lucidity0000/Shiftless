#include "../../src/local_prompt.h"
#include "prefix.h"
#include "runtime.h"
#include <fstream>

using namespace mori;
using namespace mori::local;

// Build-time only. No editor, request mapping or user data is available.
int main(int argc,char** argv) {
    if (argc!=3) return 1;
    auto model=loadModel(argv[1]);
    if (!model) return 2;
    const auto vocab=llama_model_get_vocab(model);
    Decoder decoder(model,256,256);
    if (!decoder.get()) return 3;
    std::ofstream file(argv[2],std::ios::binary);
    for (size_t i=0;i<=std::size(commands);++i) {
        const bool choices=i==std::size(commands);
        Text prefix;
        beginPrompt(prefix,choices ? assist::Action::reconsider : assist::Action(i),choices);
        char utf8[2048];
        const int bytes=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,prefix.data(),
            int(prefix.size()),utf8,sizeof(utf8),nullptr,nullptr);
        llama_token ids[256];
        const int n=llama_tokenize(vocab,utf8,bytes,ids,std::size(ids),false,true);
        if (!bytes || n<=0) return 4;
        llama_memory_clear(llama_get_memory(decoder.get()),true);
        if (!decoder.decode(ids,n)) return 5;
        std::vector<uint8_t> state(llama_state_seq_get_size(decoder.get(),0));
        if (state.empty() || state.size()>UINT32_MAX ||
            llama_state_seq_get_data(decoder.get(),state.data(),state.size(),0)!=state.size()) return 6;
        const Header header{uint32_t(n),uint32_t(state.size())};
        file.write(reinterpret_cast<const char*>(&header),sizeof(header));
        file.write(reinterpret_cast<const char*>(ids),sizeof(llama_token)*n);
        file.write(reinterpret_cast<const char*>(state.data()),state.size());
    }
    file.close();
    return file ? 0 : 7;
}
