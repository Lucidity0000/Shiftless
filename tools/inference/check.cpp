#include "../../src/local_prompt.h"
#include "prefix.h"
#include "runtime.h"
#include <cstdio>

using namespace mori;
using namespace mori::local;
using Tokens=std::vector<llama_token>;
#define CHECK(x) do {if (!(x)) {std::printf("FAIL line %d: %s\n",__LINE__,#x);return 1;}} while (false)

namespace {
Tokens tokenize(const llama_vocab* vocab,View text) {
    std::string bytes(text.size()*3,0);
    const int size=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text.data(),
        int(text.size()),bytes.data(),int(bytes.size()),nullptr,nullptr);
    Tokens ids(size);
    int n=llama_tokenize(vocab,bytes.data(),size,ids.data(),size,false,true);
    if (n<=0) return {};
    ids.resize(n);
    return ids;
}
Tokens sample(llama_model* model,Tokens& prompt,Prefix prefix) {
    const auto vocab=llama_model_get_vocab(model);
    const int suffix=int(prompt.size())-prefix.tokens;
    Decoder decoder(model,suffix,int(prompt.size())+256);
    if (!decoder.get()) return {};
    if (prefix.tokens && llama_state_seq_set_data(decoder.get(),prefix.state.data(),
            prefix.state.size(),0)!=prefix.state.size()) return {};
    if (!decoder.decode(prompt.data()+prefix.tokens,suffix)) return {};
    Tokens result;
    for (int i=0;i<8;++i) {
        auto id=decoder.greedy(llama_vocab_n_tokens(vocab));
        if (id==LLAMA_TOKEN_NULL) return {};
        result.push_back(id);
        if (llama_vocab_is_eog(vocab,id)) break;
        if (!decoder.decode(&id,1)) return {};
    }
    return result;
}
}
int main(int argc,char** argv) {
    CHECK(argc==2);
    auto module=LoadLibraryExW(L".\\ShiftlessInference.exe",nullptr,LOAD_LIBRARY_AS_DATAFILE);
    CHECK(module);
    const auto data=prefixes(module);
    CHECK(!data.empty());
    auto model=loadModel(argv[1]);
    CHECK(model);
    const auto vocab=llama_model_get_vocab(model);
    // Pinned reference tokenization and byte-piece decoding, including EOG.
    const Tokens expected{44823,38780,29412,114860,126646,71215,1773,151645};
    CHECK(tokenize(vocab,L"ドアを閉めてください。<|im_end|>")==expected);
    CHECK(llama_vocab_is_eog(vocab,expected.back()));
    std::string bytes;
    for (auto id:expected) {
        char piece[128];
        const int n=llama_token_to_piece(vocab,id,piece,sizeof(piece),0,false);
        CHECK(n>=0);
        bytes.append(piece,n);
    }
    CHECK(bytes=="ドアを閉めてください。");

    for (size_t i=0;i<=std::size(commands);++i) {
        const bool choices=i==std::size(commands);
        const auto action=choices ? assist::Action::reconsider : assist::Action(i);
        Text prompt;
        beginPrompt(prompt,action,choices);
        const auto fixed=tokenize(vocab,prompt);
        CHECK(!fixed.empty() && !matchPrefix(data,fixed).tokens);
        if (choices) prompt+=L" \"橋\" \"箸\"";
        if (action==assist::Action::translate)
            prompt+=L" Output language: Japanese. Use natural idiomatic phrasing. Tone: neutral";
        else prompt+=L" For Chinese use Simplified Chinese and Pinyin.";
        prompt+=L"<|im_end|>\n<|im_start|>user\nTarget: \"";
        if (action==assist::Action::review)
            for (int k=0;k<40;++k) prompt+=L"The list of items is ready. ";
        prompt+=L"Please close the door.\"<|im_end|>\n<|im_start|>assistant\n";
        auto ids=tokenize(vocab,prompt);
        const auto prefix=matchPrefix(data,ids);
        CHECK(prefix.tokens==int(fixed.size()));
        CHECK(!matchPrefix(data.first(sizeof(Header)),ids).tokens);
        if (action==assist::Action::translate || action==assist::Action::review) {
            if (action==assist::Action::review) CHECK(ids.size()-prefix.tokens>256);
            const auto full=sample(model,ids,{});
            CHECK(!full.empty() && sample(model,ids,prefix)==full);
        }
        ++ids.front();
        CHECK(!matchPrefix(data,ids).tokens);
    }
    std::puts("Verified Qwen tokenization, all fixed prefixes, short and multi-batch generation.");
    llama_model_free(model);
    FreeLibrary(module);
    return 0;
}
