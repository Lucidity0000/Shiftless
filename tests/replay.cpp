#include "../tools/buffer.h"
#include "typing_fixtures.h"
#include "resource.h"
#include <cstdio>

using namespace mori;
namespace {
using namespace mori::fixtures;

void print(View text) {
    if (text.empty()) return;
    std::string output(text.size()*4,0);
    const int len=WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),output.data(),int(output.size()),nullptr,nullptr);
    std::fwrite(output.data(),1,len,stdout);
}
template<size_t N>
int score(const Lexicon& lex,const char* group,const Sample (&samples)[N]) {
    size_t hits=0,required=0,missed=0;
    for (const auto& sample:samples) {
        Buffer b(lex);
        b.type(sample.input);
        const auto expected=sample.expected.empty() ? sample.input : sample.expected;
        const auto actual=b.before+b.after;
        if (sample.required) ++required;
        if (actual==expected) {++hits;continue;}
        if (sample.required) ++missed;
        std::printf("%s %s: ",group,sample.required ? "REGRESSION" : "coverage");
        print(sample.input);print(L" -> ");print(actual);
        print(L" (expected ");print(expected);std::puts(")");
    }
    std::printf("%s automatic replay: %zu/%zu exact, %zu/%zu required\n",
                group,hits,N,required-missed,required);
    return int(missed);
}
} // namespace
int wmain() {
    auto lex=embedded();
    if (!lex.ready()) return 2;
    int failed=score(lex,"English",english);
    failed+=score(lex,"Chinese",chinese);
    failed+=score(lex,"Japanese",japanese);
    failed+=score(lex,"Mixed",mixed);
    return failed ? 1 : 0;
}
