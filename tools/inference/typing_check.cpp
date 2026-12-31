#include "typing.h"
#include <cstdio>

using namespace mori::typing;
using namespace mori::local;
#define CHECK(x) do {if (!(x)) {std::printf("FAIL line %d: %s\n",__LINE__,#x);return 1;}} while (false)

// Compare a multi-batch prompt with single-token decoding. Check both the
// prompt and the next position to exercise the saved keys and values.
template<class T>
bool checkBatch(const Weights<T>& model,std::vector<int> ids) {
    const auto original=ids;
    ids.insert(ids.end(),original.begin(),original.end());
    if (ids.size()<=Batch || ids.size()>=Capacity) return false;
    auto run=[&](bool batch) {
        Decoder<T> decoder(model);
        std::vector<float> scores;
        if (batch) {
            if (!decoder.decode(ids)) return scores;
        } else for (const int id:ids) if (!decoder.decode({&id,1})) return scores;
        for (int i=0;i<2;++i) {
            for (int id=0;id<T::size;id+=61) scores.push_back(decoder.logit(id));
            if (!i && !decoder.decode({&ids.front(),1})) return std::vector<float>{};
        }
        return scores;
    };
    auto reference=run(false);
    return !reference.empty() && reference==run(true);
}

int main() {
    {
        // Compare the AVX2 packing order and rounding with the scalar path.
        Vector<2048> row{};
        Input<2048> input;
        input.set(row);
        CHECK(std::all_of(std::begin(input.q),std::end(input.q),[](auto b){return b==0;}));
        for (size_t i=0;i<row.size();++i) row[i]=std::sin(float(i)*.37f);
        row[715]=-3.25f;
        input.set(row);
        CHECK(input.scale==3.25f/127);
        for (size_t i=0;i<row.size();++i)
            CHECK(input.q[i]==int8_t(std::nearbyint(row[i]*(1/input.scale))));
    }
    Mapping en(L"typing.bin"),zh(L"mandarin.bin");
    Weights<Vocab> model;
    Weights<MandarinVocab> mandarin;
    CHECK(!model.load(zh.bytes) && !mandarin.load(en.bytes));
    CHECK(!model.load(en.bytes.substr(0,8)) && !mandarin.load(zh.bytes.substr(0,8)));
    CHECK(model.load(en.bytes) && mandarin.load(zh.bytes));
    CHECK(!model.load(en.bytes.substr(0,en.bytes.size()-1)));
    CHECK(model.load(en.bytes));
    for (bool latin:{true,false}) {
        int previous=0,total=0;
        for (auto [begin,end]:model.vocab.output(latin)) {
            CHECK(previous<=begin && begin<end && end<=Vocab::size);
            total+=end-begin;
            previous=end;
        }
        CHECK(total>0 && total<Vocab::size/2);
    }
    bool questions=false;
    model.vocab.startingWith(" ques",[&](int id){questions|=model.vocab.piece(id)==" questions";});
    CHECK(questions);
    CHECK(model.vocab.piece(model.vocab.exact(" hes"))==" hes");
    CHECK(model.vocab.exact("")==-1 && model.vocab.exact(" not-a-real-token")==-1);
    CHECK(loops("We will let you know"," let you know.",true));
    CHECK(!loops("I know that"," the author knows.",true));
    CHECK(loops("请告诉我","请告诉我。",false));
    CHECK(loops("ご確認","お願いしますお願いします。",false));
    CHECK(!loops("どうも","いろいろありがとう。",false));
    CHECK(!loops("谢谢","你的帮助。",false));
    // Token IDs and leading logits from independent, unquantized BF16/FP16
    // forward passes. Allow small logit error from INT8 rows and activations.
    const auto english=model.vocab.encode("After the rain, the sky");
    const auto japanese=model.vocab.encode("今日は朝からずっと雨が降って");
    const auto chinese=mandarin.vocab.encode("如果明天天气好的话我们就");
    CHECK(english==std::vector<int>({2540,291,7304,28730,291,7220}));
    CHECK(japanese==std::vector<int>({46275,30751,55574,56266,31120,29314,30857,56561}));
    CHECK(chinese==std::vector<int>({1048,909,954,3858,1188,1531,551,1343}));
    CHECK(checkBatch(model,english) && checkBatch(model,japanese) && checkBatch(mandarin,chinese));
    for (int id:model.vocab.encode("<s> </s>")) CHECK(id>=8);
    for (int id:mandarin.vocab.encode("<|im_start|>")) CHECK(id>=3);
    {
        Decoder<Vocab> d(model);
        CHECK(!d.reserve(-1) && !d.reserve(0) && !d.reserve(Capacity+1));
        CHECK(d.reserve(int(english.size()+1)));
        CHECK(!d.decode({}));
        const int bad=Vocab::size;
        CHECK(!d.decode({&bad,1}));
        CHECK(d.decode(english));
        CHECK(d.next()==419 && std::abs(d.logit(419)-25.972f)<1.f);
        const auto guess=d.predict(model.vocab.output(true));
        CHECK(guess.id==419 && guess.probability()>.28f && guess.probability()<.35f);
        CHECK(!d.reserve(Capacity));
        const int was=419;
        CHECK(d.decode({&was,1}) && d.next()==3090);
        CHECK(!d.decode({&was,1}));
        int tooMany[Capacity]{};
        CHECK(!d.decode(tooMany));
    }
    {
        Decoder<Vocab> d(model);
        for (const int id:japanese) CHECK(d.decode({&id,1}));
        CHECK(d.next()==78452 && std::abs(d.logit(78452)-11.875f)<1.f);
        CHECK(d.predict(model.vocab.output(false)).id==d.next());
    }
    {
        Decoder<MandarinVocab> d(mandarin);
        CHECK(prefill(mandarin.vocab,d,"如果明天天气好的话我们就",10));
        CHECK(d.next()==451 && std::abs(d.logit(451)-12.761f)<1.f);
    }
    CHECK(!complete(model,"After the rain, the sky ").empty());
    CHECK(!complete(model,"今日は朝からずっと雨が降って").empty());
    CHECK(!complete(mandarin,"如果明天天气好的话我们就").empty());
    CHECK(complete(model,"If you have any ")==" questions");
    CHECK(complete(model,"The meeting is scheduled for ").empty());
    CHECK(complete(model,"After the rain, the sky ")==" was clear.");
    CHECK(complete(mandarin,"祝你生日")=="快乐！");
    CHECK(finishWord(model,"If you have any ques")=="tions");
    CHECK(finishWord(model,"Can I ask you a que")=="stion");
    CHECK(finishWord(model,"Please find the details bel")=="ow");
    CHECK(finishWord(model,"We have a few more que")=="stions");
    CHECK(finishWord(model,"Could we set up a mee")=="ting");
    CHECK(finishWord(model,"Where is the nearest res").empty());
    CHECK(finishWord(model,"I am not a pro").empty());
    CHECK(finishWord(model,"The door is red").empty());
    CHECK(finishWord(model,"I live near the sea").empty());
    CHECK(finishWord(model,"Can I ask you a qu").empty());
    CHECK(finishWord(model,"If you have a quest")=="ion");
    CHECK(finishWord(model,"I'm sorry for the incon")=="venience");
    CHECK(finishWord(model,"Please do not hesi")=="tate");
    CHECK(finishWord(model,"Could we resche")=="dule");
    CHECK(complete(model,"ありがとうございます").empty());
    CHECK(complete(mandarin,"麻烦帮我").empty());
    CHECK(!complete(mandarin,"明天下午我们一起").starts_with("去了"));
    CHECK(finishWord(model,"Today we ").empty() && finishWord(model,"Today we QUEs").empty());
    Packet p{};
    p.version=TypingVersion;
    CHECK(!run(p));
    p.inputBytes=sizeof(p.input)+1;
    CHECK(!run(p));
    constexpr char input[]="We crossed the \0\0橋\0箸";
    std::memcpy(p.input,input,sizeof(input)-1);
    p.inputBytes=sizeof(input)-1;
    CHECK(!run(p));
    p.limit=3;
    CHECK(!run(p));
    p.limit=2;
    CHECK(run(p));
    auto text=Bytes(p.output,p.outputBytes);
    CHECK(text=="橋" || text=="箸");
    constexpr char shared[]="We went to \0\0東京の駅\0東京の店";
    constexpr char swapped[]="We went to \0\0東京の店\0東京の駅";
    const auto a=order(model,{shared,sizeof(shared)-1},2);
    CHECK(!a.empty() && a==order(model,{swapped,sizeof(swapped)-1},2));
    constexpr char duplicate[]="We crossed the \0\0橋\0橋";
    CHECK(order(model,{duplicate,sizeof(duplicate)-1},2).empty());
    p.version=WordVersion;
    CHECK(!run(p));
    p.limit=0;
    CHECK(!run(p)); // embedded NULs
    constexpr char partial[]="We are making good prog";
    std::memcpy(p.input,partial,sizeof(partial)-1);
    p.inputBytes=sizeof(partial)-1;
    CHECK(run(p) && Bytes(p.output,p.outputBytes)=="ress");
    p.version=Version;
    CHECK(!run(p) && !p.outputBytes);
    std::puts("Verified typing model tokenizers, reference logits, generation, ordering and malformed packets.");
}
