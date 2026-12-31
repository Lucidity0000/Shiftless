#include "model_weights.h"
#if MORI_WITH_LLM
#include "words.h"
#endif
#include <algorithm>
#include <cmath>
#include <type_traits>

namespace mori::model {
using namespace weights;
namespace {
template<size_t N>
using Vector=std::array<float,N>;

template<size_t N>
struct Activation {
    std::array<int8_t,N> data;
    float scale;

    explicit Activation(const Vector<N>& x) {
        float peak=1.e-8f;
        for (float value:x) peak=std::max(peak,std::abs(value));
        scale=peak/127;
        for (size_t i=0;i<N;++i)
            data[i]=static_cast<int8_t>(std::round(x[i]/scale));
    }
};
template<size_t Out,size_t In>
Vector<Out> dense(const Matrix<Out,In>& weights,const Activation<In>& x) {
    Vector<Out> y;
    for (size_t i=0;i<Out;++i) {
        const auto& row=weights.rows[i];
        int32_t sum=0;
        for (size_t j=0;j<In;++j) sum+=x.data[j]*row.q[j];
        y[i]=static_cast<float>(sum)*(x.scale*row.scale);
    }
    return y;
}
void addNorm(Vector<width>& y, const Vector<width>& x) {
    float mean=0;
    for (int i=0;i<width;++i) {y[i]+=x[i];mean+=y[i];}
    mean/=width;
    float norm=0;
    for (float& v:y) {v-=mean;norm+=v*v;}
    const float inv=1.f/std::sqrt(norm/width+1.e-5f);
    for (float& v:y) v*=inv;
}
template<size_t N>
void softmax(Vector<N>& x, size_t count) {
    const float max=*std::max_element(x.begin(),x.begin()+count);
    float sum=0;
    for (size_t i=0;i<count;++i) {x[i]=std::exp(x[i]-max);sum+=x[i];}
    for (size_t i=0;i<count;++i) x[i]/=sum;
}
Vector<width> embed(uint16_t token,size_t pos) {
    Vector<width> out;
    const auto& w=tokens.rows[token];
    const auto& p=positions.rows[pos];
    for (int i=0;i<width;++i) out[i]=w.scale*w.q[i]+p.scale*p.q[i];
    return out;
}

// Only the leading query token is consumed downstream. A single transformer
// block therefore needs one Q row, but all non-padding K and V rows.
Vector<width> attention(const Tokens& input,size_t count,const Vector<width>& first) {
    constexpr int stride=width/heads;
    auto q=dense(query,Activation(first));
    std::array<Vector<width>,slots> vs;
    std::array<Vector<slots>,heads> scores;
    for (size_t s=0;s<count;++s) {
        const auto x=Activation(s ? embed(input[s],s) : first);
        const auto k=dense(keys,x);
        vs[s]=dense(values,x);
        for (int h=0;h<heads;++h) {
            float dot=0;
            for (int j=h*stride;j<(h+1)*stride;++j) dot+=q[j]*k[j];
            scores[h][s]=dot/std::sqrt(float(stride));
        }
    }
    Vector<width> out{};
    for (int h=0;h<heads;++h) {
        softmax(scores[h],count);
        for (size_t s=0;s<count;++s)
            for (int j=h*stride;j<(h+1)*stride;++j)
                out[j]+=scores[h][s]*vs[s][j];
    }
    return out;
}

bool latin(wchar_t ch) {return ch>=L'a' && ch<=L'z';}
bool cjk(wchar_t ch) {
    return (ch>=0x3040 && ch<=0x30ff) || (ch>=0x3400 && ch<=0x9fff);
}
Text fold(Text out) {
    for (auto& c:out) if (c>=L'A' && c<=L'Z') c+=32;
    return out;
}
uint16_t lookup(View v) {
    const auto p=std::lower_bound(std::begin(words),std::end(words),v,
        [](const auto& a,View b){return a.token<b;});
    return p!=std::end(words) && p->token==v ? p->id : 0;
}
// Collect context terms from the caret outwards. Unknown input is skipped.
// Latin words need complete boundaries. CJK uses longest matching substrings.
void collect(View v, Tokens& input,size_t& n,bool back) {
    while (!v.empty() && n<slots) {
        const wchar_t c=back ? v.back() : v.front();
        if (c==L'\r' || c==L'\n') break;
        size_t length=1;
        uint16_t term=0;
        if (latin(c)) {
            while (length<v.size() && latin(v[back ? v.size()-1-length : length])) ++length;
            term=lookup(back ? v.substr(v.size()-length) : v.substr(0,length));
        } else if (cjk(c)) {
            for (auto m=std::min<size_t>(6,v.size());m>0;--m) {
                term=lookup(back ? v.substr(v.size()-m) : v.substr(0,m));
                if (term) {length=m;break;}
            }
        }
        if (term) input[n++]=term;
        if (back) v.remove_suffix(length); else v.remove_prefix(length);
    }
}
// Bucket the small fixed tables by the first candidate character or last
// prefix character. Links are one-based so zero ends a chain. Build in
// reverse to preserve rule priority; compare the full text on collisions.
template<size_t N>
struct CharacterIndex {
    static_assert(N<=65535);
    using Link=std::conditional_t<(N<=255),uint8_t,uint16_t>;
    std::array<Link,256> head{};
    std::array<Link,N> next{};
    constexpr explicit CharacterIndex(auto key) {
        for (size_t i=N;i>0;--i) {
            auto& first=head[uint8_t(key(i-1))];
            next[i-1]=first;
            first=Link(i);
        }
    }
};
bool canRank(View choice) {
    if (choice.empty()) return false;
    static constexpr CharacterIndex<std::size(candidates)> index([](size_t i){return candidates[i].value.front();});
    for (auto i=index.head[uint8_t(choice.front())];i;i=index.next[i-1])
        if (candidates[i-1].value==choice) return true;
    return false;
}
bool lineEnd(View right) {
    return right.empty() || right.front()==L'\r' || right.front()==L'\n';
}
constexpr wchar_t asciiLower(wchar_t c) {return (c>=L'A' && c<=L'Z') ? wchar_t(c+32) : c;}
// Match the same rule in the editor's preflight and in the worker. Inspect
// the suffix first so ordinary keystrokes don't need a lowercase text copy.
uint16_t matchEnding(View& text,[[maybe_unused]] bool checkGreetings=false) {
    const bool space=text.ends_with(L' ');
    if (space) text.remove_suffix(1);
    if (text.empty()) return 0;
    const auto last=asciiLower(text.back());
    static constexpr CharacterIndex<std::size(endings)> index([](size_t i){return endings[i].prefix.back();});
    for (auto i=index.head[uint8_t(last)];i;i=index.next[i-1]) {
        const auto& rule=endings[i-1];
        if (rule.prefix.back()!=last || rule.prefix.size()>text.size() ||
            (space && rule.suffix.front()!=L' ')) continue;
        const auto start=text.size()-rule.prefix.size();
        if (start && latin(rule.prefix.front()) &&
            View(L" \t\n\r,;!?，。！？、（(").find(text[start-1])==View::npos) continue;
        if (std::equal(rule.prefix.begin(),rule.prefix.end(),text.begin()+start,
            [](wchar_t a,wchar_t b){return a==asciiLower(b);})) {
#if MORI_WITH_LLM
            if (checkGreetings && !words::greetingFits(text.substr(0,start),rule.prefix)) continue;
#endif
            text=text.substr(0,start);
            return rule.task;
        }
    }
    return 0;
}
#if MORI_WITH_LLM
// Index every safe stopping point once at compile time. The normal
// keystroke path visits only entries sharing its last character.
constexpr auto phrases=[] {
    std::array<Ending,std::size(words::courtesies)+std::size(words::phrases)+std::size(endings)> rows{};
    size_t i=0;
    for (auto r:words::courtesies) rows[i++]={r.key,r.value,0,0};
    for (auto r:words::phrases) rows[i++]={r.key,r.value,0,0};
    for (auto r:endings) rows[i++]=r;
    return rows;
}();
struct Stop {
    uint16_t row,used;
    constexpr wchar_t last() const {
        const auto& p=phrases[row];
        return used ? p.suffix[used-1] : p.prefix.back();
    }
};
constexpr void eachStop(auto add) {
    for (size_t row=0;row<phrases.size();++row) {
        const auto& p=phrases[row];
        // Task openings already go through the context ranker. Inside a
        // Latin word leave completion to the dictionary-backed word model.
        for (size_t i=p.task ? 1 : 0;i<p.suffix.size();++i) {
            if (p.suffix.starts_with(L' ') && p.suffix[i]!=L' ') continue;
            if (p.suffix.substr(i).find_first_not_of(L" .?!、，。！？")==View::npos) continue;
            add(Stop{uint16_t(row),uint16_t(i)});
        }
    }
}
constexpr auto stops=[] {
    constexpr auto count=[] {size_t n=0;eachStop([&](Stop){++n;});return n;}();
    std::array<Stop,count> table{};
    size_t i=0;
    eachStop([&](Stop stop){table[i++]=stop;});
    return table;
}();
struct Match {
    const Ending* row=nullptr;
    size_t used=0;
    View typed() const {return row->suffix.substr(0,used);}
};
Match interrupted(View text) {
    const bool space=text.ends_with(L' ');
    if (space) text.remove_suffix(1);
    if (text.empty()) return {};
    static constexpr CharacterIndex<stops.size()> index([](size_t i){return stops[i].last();});
    const auto last=asciiLower(text.back());
    auto equal=[](wchar_t a,wchar_t b){return a==asciiLower(b);};
    Match best{};
    size_t longest=0;
    for (auto i=index.head[uint8_t(last)];i;i=index.next[i-1]) {
        const auto stop=stops[i-1];
        const auto& p=phrases[stop.row];
        const auto n=p.prefix.size()+stop.used;
        if (n<=longest || stop.last()!=last || n>text.size() || (space && p.suffix[stop.used]!=L' ')) continue;
        const auto start=text.size()-n;
        if (start && latin(p.prefix.front()) && View(L" \t\n\r,;:!?.，。！？、（(").find(text[start-1])==View::npos)
            continue;
        if (std::equal(p.prefix.begin(),p.prefix.end(),text.begin()+start,equal) &&
            std::equal(p.suffix.begin(),p.suffix.begin()+stop.used,text.end()-stop.used,equal) &&
            words::greetingFits(text.substr(0,start),p.prefix)) {
            best={&p,stop.used+size_t(space)};
            longest=n;
        }
    }
    return best;
}
#endif
} // namespace

uint32_t revision() {return weights::revision;}
size_t parameterBytes() {
    return sizeof(tokens)+sizeof(positions)+sizeof(query)+sizeof(keys)+sizeof(values)+
           sizeof(project)+sizeof(up)+sizeof(down)+sizeof(classifier);
}

#if MORI_WITH_LLM
bool canSuggest(View text,View right,const Panel& panel) {
    const bool hasContext=text.size()>panel.raw.size() || !right.empty();
    if (lineEnd(right) && matchEnding(text)) return true;
    if (!hasContext) return false;
    for (const auto& choice:panel.choices) if (canRank(choice.text)) return true;
    return false;
}
bool canResume(View text) {return interrupted(text).row!=nullptr;}
View resumeEnding(View text) {
    const auto match=interrupted(text);
    if (!match.row) return {};
    const auto& row=*match.row;
    if (!row.task) return row.suffix.substr(match.used);
    // Keep the original topic for "website ... please send me the".
    // The model may choose only an ending consistent with the typed part.
    auto compatible=[&](const Ending& r) {return r.task==row.task && r.suffix.starts_with(match.typed());};
    if (std::count_if(std::begin(endings),std::end(endings),compatible)==1) return row.suffix.substr(match.used);
    Tokens ids{row.task};
    size_t n=1;
    collect(fold(Text(text.substr(0,text.size()-row.prefix.size()-match.used))),ids,n,true);
    const auto prediction=infer(ids);
    if (prediction.confidence<700) return {};
    for (const auto& r:endings)
        if (r.label==prediction.label && compatible(r)) return r.suffix.substr(match.used);
    return {};
}
std::vector<View> knownEndings(View text) {
    std::vector<View> result;
    auto left=text;
    auto task=matchEnding(left,true);
    View typed=text.ends_with(L' ') ? L" " : L"";
    if (!task) {
        const auto match=interrupted(text);
        if (!match.row || !match.row->task) return result;
        task=match.row->task;
        typed=match.typed();
    }
    for (const auto& r:endings)
        if (r.task==task && r.suffix.starts_with(typed)) result.push_back(r.suffix.substr(typed.size()));
    return result;
}
#endif

Tokens encode(const RankRequest& job) {
    Tokens ids{};
    const Text text=fold(job.left+job.raw);
    View context=text;
    size_t n=1;
    bool allowEnding=lineEnd(job.right);
#if MORI_WITH_LLM
    const bool automatic=job.assist.enabled && !job.assist.manual;
    const bool contextual=automatic && job.assist.completion;
    if (automatic) allowEnding=contextual && (allowEnding || job.allowContinuation);
#else
    constexpr bool contextual=false;
#endif
    if (allowEnding) {
        ids[0]=matchEnding(context,contextual);
    }
    if (!ids[0]) {
#if MORI_WITH_LLM
        if (automatic && !job.assist.ordering) return {};
#endif
        if (std::none_of(job.choices.begin(),job.choices.end(),canRank)) return {};
        context=View(text).substr(0,job.left.size());
        ids[0]=1;
    }
    collect(context,ids,n,true);
    if (ids[0]==1) {
        const Text right=fold(job.right);
        collect(right,ids,n,false);
        if (n==1) return {};
    }
    return ids;
}

Prediction infer(const Tokens& input) {
    if (!input[0] || input[0]>=tasks) return {};
    size_t count=1;
    while (count<slots && input[count]) {
        if (input[count]<tasks || input[count]>=vocab) return {};
        ++count;
    }
    if (input[0]==1 && count==1) return {};
    auto first=embed(input[0],0);
    auto z=dense(project,Activation(attention(input,count,first)));
    addNorm(z,first);
    auto ff=dense(up,Activation(z));
    for (float& f:ff) f=std::max(0.f,f);
    auto h=dense(down,Activation(ff));
    addNorm(h,z);
    auto probs=dense(classifier,Activation(h));
    softmax(probs,classes);
    const auto best=std::max_element(probs.begin(),probs.end());
    return {static_cast<uint16_t>(best-probs.begin()),static_cast<uint16_t>(std::round(*best*1000.f))};
}
Ranking rank(const RankRequest& job,bool shared) {
    Ranking result{job.generation};
    const auto ids=encode(job);
    if (!ids[0]) return result;
    const auto external=shared ? remote(ids) : std::nullopt;
    const auto prediction=external ? *external : infer(ids);
    if (prediction.confidence<700 || prediction.confidence>1000) return result;
    if (ids[0]==1 && prediction.label<topics) {
        for (const auto& surface:candidates) {
            if (surface.label!=prediction.label) continue;
            for (size_t i=0;i<job.choices.size() && i<MaxChoices;++i)
                if (job.choices[i]==surface.value) result.bonus[i]=60;
        }
    } else if (ids[0]>1) {
        for (const auto& rule:endings) {
            if (rule.task!=ids[0] || rule.label!=prediction.label) continue;
            const View end=job.raw.empty() ? View(job.left) : View(job.raw);
            result.ghost=rule.suffix.substr(end.ends_with(L' ') ? 1 : 0);
#if MORI_WITH_LLM
            result.confidence=prediction.confidence/10;
#endif
            break;
        }
    }
    return result;
}
} // namespace mori::model
