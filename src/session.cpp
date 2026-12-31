#include "mori.h"
#include "writing.h"
#include "words.h"
#include "ranker.h"
#if MORI_WITH_LLM
#include "assist_internal.h"
#include "proofread.h"
#include "readings.h"
#endif
#include <algorithm>
#include <bit>
#include <ctime>

namespace mori {
namespace {
constexpr auto en = Language::english, ja = Language::japanese, zh = Language::chinese;
View last(View v, size_t count) {
    return v.substr(v.size() - std::min(count,v.size()));
}
bool boundary(wchar_t c) {
    return c && View(L" .,!?;:，、；：。！？").find(c)!=View::npos;
}
bool startsSpacedReading(View token) {
    for (const auto& row:words::spaced)
        if (row.key.starts_with(token) && row.key.size()>token.size() && row.key[token.size()]==L' ') return true;
    return false;
}
wchar_t punctuation(wchar_t ch, Language lang) {
    if (lang==en) return ch;
    switch (ch) {
    case L'.': return L'。';
    case L',': return lang==ja ? L'、' : L'，';
    case L'!': return L'！';
    case L'?': return L'？';
    case L':': return L'：';
    case L';': return L'；';
    default: return ch;
    }
}
bool isAsian(wchar_t c) {
    return (c>=0x3040 && c<=0x30ff) || (c>=0x3400 && c<=0x9fff);
}
bool safeGap(wchar_t c) {
    return c==0 || View(L" \r\n\t.,!?)]}。，！？、）」』】”").find(c)!=View::npos;
}
// Match two complete words, or the last two to four Han/kana characters.
uint64_t phraseId(View left) {
    if (left.empty()) return 0;
    if (isAsian(left.back())) {
        size_t count=0;
        while (count<4 && count<left.size() && isAsian(left[left.size()-1-count])) ++count;
        return count>=2 ? fingerprint(last(left,count)) : 0;
    }
    const auto full=left;
    for (int i=0;i<2;++i) {
        if (!left.ends_with(L' ')) return 0;
        left.remove_suffix(1);
        const auto stop=left.size();
        while (!left.empty() && ((left.back()>=L'a' && left.back()<=L'z') ||
               (left.back()>=L'A' && left.back()<=L'Z'))) left.remove_suffix(1);
        if (left.size()==stop || stop-left.size()>24) return 0;
    }
    if (!left.empty() && View(L" \r\n").find(left.back())==View::npos) return 0;
    return fingerprint(lower(full.substr(left.size())));
}
// Expand the preview once. The accepted value is the one the user saw,
// even if the date or minute changes while the candidate list is open.
void offerSnippet(Panel& panel,const Vocabulary::Entry& entry,bool automatic) {
    Text text;
    size_t caret=Text::npos;
    std::tm local{};
    bool dated=false;
    for (View rest=entry.value;!rest.empty();) {
        if (rest.starts_with(L"{cursor}")) {
            if (caret==Text::npos) caret=text.size();
            rest.remove_prefix(8);
        } else if (rest.starts_with(L"{date}") || rest.starts_with(L"{time}")) {
            if (!dated) {
                const auto now=std::time(nullptr);
                if (localtime_s(&local,&now)) return;
                dated=true;
            }
            wchar_t value[16]{};
            if (!std::wcsftime(value,std::size(value),rest[1]==L'd' ? L"%Y-%m-%d" : L"%H:%M",&local)) return;
            text+=value;
            rest.remove_prefix(6);
        } else {
            text+=rest.front();
            rest.remove_prefix(1);
        }
    }
    if (text.empty() || (text==panel.raw && caret==Text::npos)) return;
    panel.offer(text,entry.language,Source::snippet,280,automatic);
    if (caret!=Text::npos) for (auto& choice:panel.choices)
        if (choice.source==Source::snippet && choice.text==text)
            choice.caret=caret;
}
bool automaticSource(Source source,const Options& o) {
    if (!o.automatic) return false;
    switch (source) {
    case Source::conversion:case Source::kana:return o.conversion;
    case Source::rescue:case Source::grammar:case Source::spelling:return o.spelling;
    default:return true;
    }
}
uint64_t pairId(View key, View output) {
    return fingerprint(key)^std::rotl(fingerprint(output),23);
}
#if MORI_WITH_LLM
uint64_t continuationId(uint64_t stamp,View text) {
    return stamp^std::rotl(fingerprint(text),17)^fingerprint(L"Shiftless completion");
}
bool enabledAt(const Assistance& a,wchar_t ch) {
    return ch==L' ' ? a.space : !boundary(ch) || a.punctuation;
}
uint64_t lineId(Context c) {
    return fingerprint(c.left.substr(c.left.find_last_of(L"\r\n")+1));
}
#endif
// Use the preceding one/two Han or kana characters, or one/two Latin
// words. Cross-line context and punctuation break a chain.
std::array<uint64_t,2> predecessors(View left,View key,View output) {
    std::array<uint64_t,2> features{};
    auto id=pairId(key,output);
    for (auto& value:features) {
        while (left.ends_with(L" ")) left.remove_suffix(1);
        if (left.empty()) break;
        auto end=left.size();
        if (isAsian(left.back())) left.remove_suffix(1);
        else while (!left.empty() && ((left.back()>=L'a' && left.back()<=L'z') ||
                                    (left.back()>=L'A' && left.back()<=L'Z'))) left.remove_suffix(1);
        if (left.size()==end) break;
        View prior(left.data()+left.size(),end-left.size());
        id=std::rotl(id,13)^fingerprint(prior);
        value=id;
    }
    return features;
}
} // namespace
uint64_t fingerprint(View text) {
    uint64_t h=14695981039346656037ull;
    for (auto c:text) h=(h ^ c)*1099511628211ull;
    return h;
}
Context Context::bounded() const {
    return {last(left,LeftLimit), selected, right.substr(0,RightLimit), policy, position};
}
uint64_t Context::stamp() const {
    return fingerprint(left) ^ std::rotl(fingerprint(selected),17) ^
        std::rotl(fingerprint(right),29) ^ std::rotl(position,41);
}
void Preferences::learn(View key, View output) {
    const auto id=pairId(key,output);
    auto& pick=picks_[id%picks_.size()];
    if (pick.pair!=id) pick={id,0};
    if (pick.hits<8) ++pick.hits;
    pick.last=++clock_;
}
int Preferences::boost(View key, View output) const {
    if (!clock_) return 0;
    const auto id=pairId(key,output);
    const auto& pick=picks_[id%picks_.size()];
    if (pick.pair!=id || !pick.hits) return 0;
    return 9*pick.hits+(clock_-pick.last<16 ? 6 : 0);
}
void Preferences::connect(View left,View key,View output) {
    for (auto id:predecessors(left,key,output))
        if (id) recent_[id%recent_.size()]={id,clock_};
}
int Preferences::contextBoost(View left,View key,View output) const {
    if (!clock_ || left.empty()) return 0;
    int bonus=0;
    for (auto id:predecessors(left,key,output)) {
        if (!id) break;
        const auto& entry=recent_[id%recent_.size()];
        if (entry.id==id && clock_-entry.time<16) bonus+=18-int(clock_-entry.time);
    }
    return bonus;
}
void Preferences::reject(View key) {
    rejectId(fingerprint(key));
}
void Preferences::rejectId(uint64_t id) {
    hasRejections_=true;
    rejected_.set(id%rejected_.size());
    rejected_.set((id>>32)%rejected_.size());
}
bool Preferences::rejected(View key) const {
    return hasRejections_ && rejectedId(fingerprint(key));
}
bool Preferences::rejectedId(uint64_t id) const {
    return rejected_[id%rejected_.size()] && rejected_[(id>>32)%rejected_.size()];
}
bool Session::Commit::matches(Context ctx) const {
    if (raw.empty() || !ctx.selected.empty() || position!=ctx.position ||
        !ctx.left.ends_with(suffix) || fingerprint(ctx.right)!=right) return false;
    const auto stem=ctx.left.substr(0,ctx.left.size()-suffix.size());
    return stem.ends_with(output) && fingerprint(last(stem.substr(0,stem.size()-output.size()),16))==left;
}
void Session::blur() {
    lattice_.clear();
    panel_={};
    last_={};
    pair_=false;
    snippetUndo_={};
    phraseStamp_=0;
#if MORI_WITH_LLM
    advance_=0;
    completionUndo_={};
#endif
    ++revision_;
}
void Session::learnPhrase(View prefix,View word) {
    if (word.size()<2 || word.size()>24 || prefix.empty() || !options_.adaptive ||
        !options_.learning() || options_.mode==Mode::code || technical({prefix,{},{}})) return;
#if MORI_WITH_LLM
    if (paused_) return;
#endif
    auto id=phraseId(prefix);
    if (!id || factualSlot(prefix)) return;
    if (prefix.ends_with(L' ')) {
        if (word.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz")!=View::npos ||
            !lex_->english(word) || vocabulary().lookup(word)) return;
    } else if (!std::all_of(word.begin(),word.end(),isAsian)) return;
    // Never serialized. A TSF preflight must not change the live counts.
    auto next=phrases_ ? std::make_shared<std::vector<Phrase>>(*phrases_) :
                         std::make_shared<std::vector<Phrase>>();
    auto prior=std::find_if(next->begin(),next->end(),[&](auto& p){return p.prefix==id && p.word==word;});
    unsigned hits=1;
    if (prior!=next->end()) {
        hits=std::min(8u,prior->hits+1);
        next->erase(prior);
    } else if (next->size()==64) next->erase(next->begin());
    next->push_back({id,Text(word),hits});
    phrases_=std::move(next);
}
void Session::rejectCommit(View prefix) {
    writableHistory().reject(lower(last_.raw));
    // The first post-edit observation may already have learned this pair.
    // Withdraw it only for this prefix, without changing preflight copies.
    if (!last_.learnable || !phrases_ || !last_.suffix.empty()) return;
    const auto id=phraseId(prefix);
    auto it=std::find_if(phrases_->begin(),phrases_->end(),[&](const Phrase& p) {
        return p.prefix==id && p.word==last_.output;
    });
    if (it==phrases_->end()) return;
    auto next=std::make_shared<std::vector<Phrase>>(*phrases_);
    next->erase(next->begin()+(it-phrases_->begin()));
    phrases_=std::move(next);
}
Text Session::predictPhrase(Context ctx) const {
    if (!phrases_ || technical(ctx)) return {};
    auto id=phraseId(ctx.left);
    if (!id || factualSlot(ctx.left)) return {};
    const Phrase* best=nullptr;
    for (const auto& row:*phrases_)
        if (row.prefix==id && row.hits>=2 && (!best || row.hits>=best->hits)) best=&row;
    if (!best || rejected(best->word) || vocabulary().lookup(best->word)) return {};
    return best->word;
}
#if MORI_WITH_LLM
void Session::interruptContinuation() {
    // A paste or an undo can look exactly like one matching keystroke.
    // Preserve last_ so a host Undo can still reject an automatic edit.
    if (!advance_) return;
    advance_=0;
    panel_.ghost.clear();
    panel_.generation=++revision_;
}
void Session::trackContinuation(Context ctx,size_t units) {
    advance_=units;
    // When the bounded window slides, the first units fall out of view.
    // Hash just the part that will be available after the insertion.
    ctx.left=last(ctx.left,LeftLimit-units);
    continuationStamp_=ctx.stamp();
}
Text Session::remainingContinuation(Context ctx) const {
    const auto n=advance_;
    if (!n || panel_.expanded || panel_.dismissed || panel_.ghost.size()<=n ||
        !ctx.selected.empty() || ctx.position<=n || !ctx.left.ends_with(View(panel_.ghost).substr(0,n)) ||
        (panel_.ghost[n]>=0xdc00 && panel_.ghost[n]<=0xdfff)) return {};
    ctx.left.remove_suffix(n);
    ctx.position-=n;
    if (ctx.stamp()!=continuationStamp_) return {};
    return panel_.ghost.substr(n);
}
bool Session::rejectedContinuation(View value) const {
    const auto& memory=history();
    return memory.hasRejections() && !value.empty() &&
        memory.rejectedId(continuationId(panel_.stamp,value));
}
void Session::rememberEnding(uint64_t prefix,Text ending) {
    auto list=accepted_ ? std::make_shared<std::vector<Accepted>>(*accepted_) :
                          std::make_shared<std::vector<Accepted>>();
    auto prior=std::find_if(list->begin(),list->end(),[&](const Accepted& x){return x.prefix==prefix;});
    unsigned count=1;
    if (prior!=list->end()) {
        if (prior->ending==ending) count=std::min(prior->count+1,8u);
        list->erase(prior);
    } else if (list->size()==32) list->erase(list->begin());
    list->push_back({prefix,std::move(ending),count});
    accepted_=std::move(list);
}
Text Session::familiarEnding(Context ctx) const {
    if (!accepted_ || !options_.learning() || !ctx.right.empty() || technical(ctx)) return {};
    const auto id=lineId(ctx);
    for (const auto& e:*accepted_)
        if (e.prefix==id && e.count>=2 && !rejected(e.ending) && !rejected(panel_.raw+e.ending))
            return e.ending;
    return {};
}
Edit Session::acceptContinuation(Context ctx,bool word) {
    auto text=word ? assist::firstWord(panel_.ghost) : panel_.ghost;
    if (text.empty()) return {};
    CompletionUndo undo;
    if (!paused_ && options_.assist.enabled && !options_.assist.manual && options_.assist.completion && ctx.position) {
        // Keep only fingerprints of the two snapshots and of this preview.
        // Undoing "tions" here must not reject "questions" elsewhere.
        auto inserted=Text(ctx.left)+text;
        const Context after{inserted,{},ctx.right,{},ctx.position+text.size()};
        undo={panel_.stamp,after.bounded().stamp(),continuationId(panel_.stamp,panel_.ghost)};
        if (options_.adaptive && options_.learning() && ctx.right.empty() && panel_.assisted && text==panel_.ghost) {
            undo.prefix=lineId(ctx);
            undo.accepted=text;
        }
    }
    if (text.size()<panel_.ghost.size()) trackContinuation(ctx,text.size());
    else blur();
    completionUndo_=undo;
    return Edit::replace(0,std::move(text));
}
#endif
void Session::refresh(Context ctx, Intent intent) {
    const bool typing=intent==Intent::typing;
    // At the next Space the left window loses one unit. Match the
    // overlapping part so learning also works in long paragraphs.
    if (typing && options_.adaptive && options_.learning() && ctx.left.size()==LeftLimit &&
        ctx.selected.empty() && ctx.right.empty() && ctx.position)
        phraseStamp_=Context{ctx.left.substr(1),{},{},{},ctx.position}.stamp();
    else phraseStamp_=0;
    const bool previous=intent==Intent::reparse && last_.matches(ctx);
    const bool code=options_.mode==Mode::code;
    const bool pinyin=!options_.zhuyin;
    auto& memory=history();
    if (intent==Intent::review) {
        panel_=review(ctx,options_.traditional,options_.hongKong);
    } else if (previous) {
        panel_=decode(*lex_,memory,ctx,intent,last_.raw,last_.suffix,options_);
        const auto prefix=ctx.left.substr(0,ctx.left.size()-last_.output.size()-last_.suffix.size());
        if (pinyin || !lex_->zhuyin(panel_,memory,ctx,last_.raw,options_.traditional))
            lattice_.extend(*lex_,Context{prefix,last_.raw,ctx.right},panel_,pinyin);
        if (panel_.choices.empty() || panel_.choices.back().source!=Source::literal) {
            if (panel_.choices.size()>=MaxChoices) panel_.choices.pop_back();
            panel_.offer(last_.raw,en,Source::literal,0);
        }
        if (last_.output.starts_with(L" ") && !last_.raw.starts_with(L" "))
            for (auto& c:panel_.choices) if (c.language==en && c.source!=Source::literal)
                c.text.insert(0,1,L' ');
        panel_.before=last_.output.size()+last_.suffix.size();
    } else if (typing && (code || !ctx.selected.empty())) {
        panel_={};
        panel_.stamp=ctx.stamp();
    } else {
        const bool protectedText=typing && technical(ctx);
        panel_=decode(*lex_,memory,ctx,intent,{},{},options_);
        const bool math=!panel_.choices.empty() && panel_.choices[0].source==Source::symbol;
        const bool mathInCode=typing && math && panel_.before<=ctx.left.size() &&
            technical(Context{ctx.left.substr(0,ctx.left.size()-panel_.before),{},ctx.right});
        if ((protectedText && !math) || mathInCode) {
            panel_={};panel_.stamp=ctx.stamp();
        } else if (typing || intent==Intent::reparse) {
            const auto key=lower(panel_.raw);
            const auto* word=vocabulary().lookup(key);
            if (word && !code) {
                if (typing) {
                    panel_.choices.clear();
                    panel_.ghost.clear();
                    offerSnippet(panel_,*word,true);
                }
            } else if (!protectedText && !math && lattice_.extend(*lex_,ctx,panel_,pinyin)) {
                if (!panel_.choices.empty() && panel_.choices.front().automatic) {
                    auto phrase=lower(panel_.raw);
                    for (View rest=phrase;!rest.empty();) {
                        size_t end=rest.find(L' ');
                        if (memory.rejected(rest.substr(0,end))) panel_.choices.front().automatic=false;
                        if (end==View::npos) break;
                        rest.remove_prefix(end+1);
                    }
                }
            }
        }
        // Tone keys and some finals are digits and punctuation. Check the
        // complete Zhuyin span separately, with its own literal-text guards.
        if (!pinyin && (typing || intent==Intent::reparse))
            lex_->zhuyin(panel_,memory,ctx,{},options_.traditional);
        // An explicit Zhuyin lookup can replace the entire candidate list.
        // Merge the personal entry only after the reading span is settled.
        if (intent==Intent::reparse && !code)
            if (const auto* word=vocabulary().lookup(lower(panel_.raw))) offerSnippet(panel_,*word,false);
        if (typing && options_.mode==Mode::chat && !protectedText && ctx.right.empty()) {
            const auto fold=lower(ctx.left);
            auto phrase=[&](View v) {
                return fold.ends_with(v) && (fold.size()==v.size() ||
                    View(L" \n\r\t").find(fold[fold.size()-v.size()-1])!=View::npos);
            };
            if (phrase(L"on my")) panel_.ghost=L" way!";
            if (phrase(L"be right")) panel_.ghost=L" back";
            if (phrase(L"see you")) panel_.ghost=L" soon!";
            if (fold.ends_with(L"没问题")) panel_.ghost=L"，一会儿见！";
            if (fold.ends_with(L"また")) panel_.ghost=L"ね！";
        }
    }
    if (options_.traditional || intent==Intent::reparse)
        traditionalChoices(panel_,ctx,options_,memory);
#if MORI_WITH_LLM
    if (typing && !paused_) assist::predictReadings(*this,ctx,panel_);
#endif
    if (!panel_.ghost.empty() && (rejected(panel_.raw) || rejected(ctx.left) || rejected(panel_.ghost)))
        panel_.ghost.clear();
    if (!panel_.choices.empty()) {
        const auto key=lower(panel_.raw);
        const bool rejected=memory.rejected(key);
        const auto prefix=ctx.left.substr(0,ctx.left.size()-panel_.before);
        bool changed=false;
        for (size_t i=0;i<panel_.choices.size();++i) {
            auto& c=panel_.choices[i];
            if (i || !typing || rejected || !automaticSource(c.source,options_)) c.automatic=false;
            if (c.source==Source::conversion || c.source==Source::kana || c.source==Source::rescue) {
                const int boost=memory.contextBoost(prefix,key,c.text);
                if (boost) {c.score+=boost;changed=true;}
            }
        }
        if (changed) std::stable_sort(panel_.choices.begin()+int(panel_.choices.front().automatic),
            panel_.choices.end(),[](const Choice& a,const Choice& b) {return a.score>b.score;});
    }
    if (typing && !code && ctx.selected.empty() && ctx.right.empty() && panel_.choices.empty() &&
        options_.adaptive && options_.learning() && !rejected(ctx.left)) {
        auto learned=predictPhrase(ctx);
        if (!learned.empty()) panel_.ghost=std::move(learned);
    }
#if MORI_WITH_LLM
    advance_=0;
    const auto& a=options_.assist;
    if (typing && (paused_ || (a.enabled && !a.manual && (!a.completion ||
        (!ctx.left.empty() && !enabledAt(a,ctx.left.back())))))) panel_.ghost.clear();
    else if (typing && a.enabled && !a.manual && a.completion && !code && ctx.selected.empty()) {
        panel_.midLine=!ctx.right.empty() && ctx.right.front()!=L'\r' && ctx.right.front()!=L'\n';
        if (panel_.ghost.empty() && panel_.choices.empty() && !rejected(ctx.left) &&
            !rejected(panel_.raw) && a.minConfidence<=95) {
            panel_.ghost=ctx.right.empty() ? familiarEnding(ctx) : assist::wordGap(*lex_,memory,ctx);
            panel_.assisted=!panel_.ghost.empty();
        }
        if (panel_.ghost.size()>a.maxLength || a.minConfidence>95) panel_.ghost.clear();
        if (rejectedContinuation(panel_.ghost)) panel_.ghost.clear();
        if (!panel_.ghost.empty() && !styles().empty() &&
            !assist::permitsContinuation(ctx.left,panel_.ghost,ctx.right,styles())) panel_.ghost.clear();
        if (panel_.ghost.empty()) panel_.assisted=false;
        if (ctx.position) {
            panel_.atEnd=ctx.right.empty();
            trackContinuation(ctx,1);
        }
    }
#endif
    panel_.generation=++revision_;
}
const Panel& Session::observe(Context context) {
    if (!context.allowed() || options_.mode==Mode::literal) {blur(); return panel_;}
    const auto ctx=context.bounded();
    const auto stamp=ctx.stamp();
#if MORI_WITH_LLM
    // Confirm the host actually inserted the suggestion before treating
    // a return to the original caret and surrounding text as an undo.
    if (completionUndo_.id) {
        if (stamp==completionUndo_.after) {
            if (!completionUndo_.seen && !completionUndo_.accepted.empty())
                rememberEnding(completionUndo_.prefix,std::move(completionUndo_.accepted));
            completionUndo_.seen=true;
        }
        else {
            if (completionUndo_.seen && stamp==completionUndo_.before) {
                writableHistory().rejectId(completionUndo_.id);
                if (completionUndo_.prefix) accepted_.reset();
            }
            completionUndo_={};
        }
    }
#endif
    if (pair_ && pairStamp_!=stamp) pair_=false;
    if (!snippetUndo_.raw.empty()) {
        if (snippetUndo_.stamp==stamp) snippetUndo_.seen=true;
        else {
            if (snippetUndo_.seen) {
                // RichEdit restores the replaced key as a selection. Other
                // hosts put the caret after it. Compare the same anchor.
                auto restored=stamp;
                if (ctx.selected==snippetUndo_.raw) {
                    const auto left=Text(ctx.left)+snippetUndo_.raw;
                    const auto pos=ctx.position ? ctx.position+ctx.selected.size() : 0;
                    restored=Context{left,{},ctx.right,{},pos}.bounded().stamp();
                }
                if (snippetUndo_.original==restored) writableHistory().reject(lower(snippetUndo_.raw));
            }
            snippetUndo_={};
        }
    }
    if (!last_.matches(ctx)) {
        // A host undo (for example Ctrl+Z) can restore the original without
        // going through press(Backspace). Recognize it only at this anchor.
        if (last_.undoable && (ctx.selected==last_.raw ||
            (ctx.selected.empty() && ctx.left.ends_with(last_.raw)))) {
            const auto n=ctx.selected.empty() ? last_.raw.size() : 0;
            const auto prefix=ctx.left.substr(0,ctx.left.size()-n);
            if (fingerprint(ctx.right)==last_.right && fingerprint(last(prefix,16))==last_.left &&
                (!ctx.position || ctx.position-n==last_.position-last_.output.size()-last_.suffix.size())) {
                rejectCommit(prefix);
                panel_={};
            }
        }
        last_={};
    }
    if (!panel_.generation || panel_.stamp!=stamp) {
#if MORI_WITH_LLM
        const bool assisted=panel_.assisted;
        auto tail=remainingContinuation(ctx);
#endif
        if (options_.adaptive && options_.learning() && options_.mode!=Mode::code &&
            ctx.selected.empty() && ctx.right.empty() && ctx.left.ends_with(L' ') &&
            ctx.position>1 && panel_.generation && panel_.intent==Intent::typing &&
            !panel_.expanded && !panel_.dismissed) {
            auto line=ctx.left.substr(0,ctx.left.size()-1);
            const auto previous=Context{line,{},{},{},ctx.position-1}.stamp();
            if (previous==panel_.stamp || (phraseStamp_ && previous==phraseStamp_)) {
                const auto start=line.find_last_of(L" \r\n")+1;
                learnPhrase(line.substr(0,start),line.substr(start));
            }
        }
        if (!panel_.generation && last_.matches(ctx) && last_.suffix.empty() && last_.language!=en &&
            ctx.right.empty() && last_.learnable)
            learnPhrase(ctx.left.substr(0,ctx.left.size()-last_.output.size()),last_.output);
        refresh(ctx,Intent::typing);
#if MORI_WITH_LLM
        // In a verified join like "hearing |from you", the remainder can
        // end with a space separating the new letters from the next word.
        if (!tail.empty() && advance_ &&
            !technical({ctx.left,{},tail.ends_with(L' ') ? View{} : ctx.right}) &&
            (panel_.choices.empty() || !panel_.choices.front().automatic) &&
            !rejected(panel_.raw) && !rejected(ctx.left) && !rejected(tail) && !rejectedContinuation(tail)) {
            panel_.ghost=std::move(tail);
            panel_.assisted=assisted;
        }
#endif
    }
    return panel_;
}
Edit Session::apply(Context ctx, const Choice& choice, wchar_t ch, bool explicitChoice) {
    const auto key=lower(panel_.raw);
    const auto prefix=ctx.left.substr(0,ctx.left.size()-panel_.before);
    if (options_.learning() && explicitChoice && (choice.source==Source::conversion ||
        choice.source==Source::kana || choice.source==Source::rescue)) {
        preferences_.learn(key,choice.text);
        preferences_.connect(prefix,key,choice.text);
        ++learningRevision_;
    }
    if (choice.source==Source::literal) writableHistory().reject(key);
    Text suffix=panel_.suffix;
    if (ch && !(ch==L' ' && choice.language!=en))
        suffix+=options_.punctuation ? punctuation(ch,choice.language) : ch;
    const bool addGap=options_.spacing && panel_.intent==Intent::typing && !prefix.empty() &&
        !choice.text.empty() && choice.source!=Source::symbol && choice.source!=Source::literal &&
        ((isAsian(prefix.back()) && choice.language==en && script(View(choice.text).substr(0,1))==en) ||
         (isAsian(choice.text.front()) && ((prefix.back()>=L'a' && prefix.back()<=L'z') ||
                                           (prefix.back()>=L'A' && prefix.back()<=L'Z'))));
    Text rendered=addGap ? L" "+choice.text : choice.text;
    const Text output=rendered+suffix;
    Edit change=Edit::replace(panel_.before,output,
        choice.caret<=choice.text.size() ? choice.text.size()-choice.caret+suffix.size() : 0);
    if (!explicitChoice && (change.back || output.size()+16>LeftLimit) && ctx.selected.empty()) {
        const auto n=output.size()-change.back;
        const auto left=Text(prefix)+output.substr(0,n);
        const auto right=output.substr(n)+Text(ctx.right);
        const auto pos=ctx.position ? ctx.position-panel_.before+n : 0;
        snippetUndo_={panel_.raw,n,change.back,Context{left,{},right,{},pos}.bounded().stamp(),ctx.stamp()};
    }
    if (!change.back && ctx.selected.empty() && output.size()+16 <= LeftLimit) {
        const auto pos=ctx.position ? ctx.position-panel_.before+output.size() : 0;
        last_={panel_.raw,rendered,suffix,fingerprint(last(prefix,16)),fingerprint(ctx.right),
               pos,choice.language,!explicitChoice && rendered!=panel_.raw,
               choice.source==Source::conversion || choice.source==Source::kana};
    } else last_={};
    panel_={};
    pair_=false;
    return change;
}
Edit Session::press(Context context, Event e) {
    if (!context.allowed() || options_.mode==Mode::literal) {blur(); return {};}
    const auto ctx=context.bounded();
    // Selection notifications can lag behind the key event. Never turn
    // acceptance of a previous preview into an edit at a different caret.
    bool accepting=(e.key==Key::tab && (!panel_.ghost.empty() || panel_.expanded)) ||
                   (panel_.expanded && e.key==Key::character && e.ch==L' ');
#if MORI_WITH_LLM
    accepting=accepting || (e.key==Key::word && !panel_.ghost.empty());
    if (accepting && !remainingContinuation(ctx).empty()) accepting=false;
#endif
    if (accepting && panel_.stamp!=ctx.stamp()) {
        observe(ctx);
        return {};
    }
    observe(ctx);
    const auto ch=e.key==Key::character ? e.ch : wchar_t(0);
    const wchar_t prev=ctx.left.empty() ? 0 : ctx.left.back();
    const wchar_t next=ctx.right.empty() ? 0 : ctx.right.front();
    if (e.key==Key::backspace) {
        // Host undo can restore a long template. Only replace it ourselves
        // when we can verify every unit on both sides of the caret.
        if (!snippetUndo_.raw.empty() && snippetUndo_.stamp==ctx.stamp() &&
            snippetUndo_.before<=ctx.left.size() && snippetUndo_.after<=ctx.right.size()) {
            writableHistory().reject(lower(snippetUndo_.raw));
            auto edit=Edit::replace(snippetUndo_.before,snippetUndo_.raw);
            edit.after=snippetUndo_.after;
            blur();
            return edit;
        }
        if (last_.undoable && last_.matches(ctx)) {
            rejectCommit(ctx.left.substr(0,ctx.left.size()-last_.output.size()-last_.suffix.size()));
            auto change=Edit::replace(last_.output.size()+last_.suffix.size(),last_.raw);
            blur();
            return change;
        }
        if (pair_ && pairStamp_==ctx.stamp()) {
            blur();
            auto change=Edit::replace(1,{});
            change.after=1;
            return change;
        }
        blur();
        return {};
    }
    if (e.key==Key::cancel) {
        if (!panel_.visible()) {
#if MORI_WITH_LLM
            if (options_.assist.enabled && !options_.assist.manual) panel_.dismissed=true;
#endif
            return {};
        }
        panel_.dismissed=true;
        panel_.expanded=false;
        return Edit::consume();
    }
    if (e.key==Key::reparse || e.key==Key::synonyms || e.key==Key::translate || e.key==Key::review) {
        refresh(ctx,e.key==Key::reparse ? Intent::reparse :
                 e.key==Key::synonyms ? Intent::synonyms :
                 e.key==Key::review ? Intent::review : Intent::translate);
        if (panel_.choices.empty()) {
            refresh(ctx,Intent::typing);
            return {};
        }
        return Edit::consume();
    }
    const bool choices=!panel_.dismissed && !panel_.choices.empty();
    if (e.key==Key::pick || e.key==Key::nextPage || e.key==Key::previousPage) {
        if (!choices || !panel_.expanded) return {};
        if (e.key==Key::pick) {
            if (e.ch<L'1' || e.ch>L'9' || size_t(e.ch-L'1')>=panel_.pageSize()) return {};
            return apply(ctx,panel_.choices[panel_.pageStart()+size_t(e.ch-L'1')],0,true);
        }
        const auto pages=(panel_.choices.size()+PageChoices-1)/PageChoices;
        if (pages<2) return {};
        const auto page=(panel_.cursor/PageChoices+(e.key==Key::nextPage ? 1 : pages-1))%pages;
        panel_.cursor=page*PageChoices;
        return Edit::consume();
    }
    if (e.key==Key::next || e.key==Key::previous) {
        if (!choices) return {};
        const auto size=panel_.choices.size();
        if (panel_.expanded) panel_.cursor=(panel_.cursor+(e.key==Key::next ? 1 : size-1))%size;
        else if (e.key==Key::previous) panel_.cursor=size-1;
        panel_.expanded=true;
        return Edit::consume();
    }
#if MORI_WITH_LLM
    if (e.key==Key::word) {
        // Right keeps its normal navigation behavior anywhere inside a
        // document, even at the end of a line followed by another line.
        if (!ctx.right.empty() || !panel_.canTakeWord()) return {};
        return acceptContinuation(ctx,true);
    }
#endif
    if (e.key==Key::tab && !panel_.expanded && !panel_.dismissed && !panel_.ghost.empty()) {
#if MORI_WITH_LLM
        return acceptContinuation(ctx,false);
#else
        auto edit=Edit::replace(0,panel_.ghost);
        blur();
        return edit;
#endif
    }
    if (choices && panel_.expanded && (e.key==Key::accept || e.key==Key::tab || ch==L' '))
        return apply(ctx,panel_.choices[panel_.cursor],0,true);
    if (e.key!=Key::character || options_.mode==Mode::code) return {};
    // Dachen uses comma, period and semicolon for ㄝ, ㄡ and ㄤ.
    // A tone or a final has already closed the syllable. Otherwise a
    // following final must be allowed through before trying to commit.
    if (options_.zhuyin && !panel_.dismissed && View(L",.;").find(ch)!=View::npos) {
        if (!panel_.phonetic.empty() &&
            View(L"ㄅㄆㄇㄈㄉㄊㄋㄌㄍㄎㄏㄐㄑㄒㄓㄔㄕㄖㄗㄘㄙㄧㄨㄩ").find(panel_.phonetic.back())!=View::npos)
            return {};
        // "w." and "vu," can still become ㄊㄡ and ㄒㄧㄝ. Do not insert
        // an English space before a final when just after a Han character.
        const auto shortKey=View(panel_.raw);
        if ((!choices || !panel_.choices.front().automatic) &&
            ((shortKey.size()==1 && View(L"qazwsxedcrfvtgbyhnujm").find(prev)!=View::npos) ||
             (shortKey.size()==2 && View(L"ujm").find(prev)!=View::npos))) return {};
    }
    if (choices && !panel_.expanded && boundary(ch) && panel_.choices.front().automatic)
        return apply(ctx,panel_.choices.front(),ch,false);
    if (!options_.automatic || (ctx.selected.empty() && technical(ctx))) return {};
#if MORI_WITH_LLM
    // A deterministic word ending is the sole opt-in exception to the
    // preview rule. Never use the result of a late ranking or model job.
    const auto& a=options_.assist;
    if (boundary(ch) && options_.spelling && !paused_ && a.enabled && !a.manual && a.review && a.correction && a.trusted &&
        a.minConfidence<=95 && enabledAt(a,ch) && ctx.selected.empty() && ctx.right.empty() &&
        !panel_.expanded && !panel_.dismissed && panel_.intent==Intent::typing &&
        panel_.before==panel_.raw.size() && !panel_.raw.empty() && ctx.left.ends_with(panel_.raw) &&
        !rejected(panel_.raw) && !rejected(ctx.left) && (!lex_->english(panel_.raw) || panel_.raw==L"ques") &&
        !vocabulary().lookup(panel_.raw) && panel_.phonetic.empty()) {
        auto word=assist::trustedWord(ctx.left.substr(ctx.left.find_last_of(L"\r\n")+1));
        if (word && word->starts_with(panel_.raw) && word->size()>panel_.raw.size() &&
            word->size()-panel_.raw.size()<=a.maxLength &&
            lex_->english(*word) && !rejected(*word) && !rejectedContinuation(View(*word).substr(panel_.raw.size())) &&
            std::none_of(styles().begin(),styles().end(),[&](const Style& s){
                return (s.kind==StyleKind::preserve || s.kind==StyleKind::name) &&
                    lower(ctx.left).find(lower(s.key))!=Text::npos;
            }) && assist::permitsContinuation(ctx.left,View(*word).substr(panel_.raw.size()),{},styles()))
            return apply(ctx,Choice{*word,en,Source::spelling,95,true},ch,false);
    }
#endif
    if (options_.spacing && options_.automatic && !panel_.dismissed && boundary(ch) &&
        panel_.intent==Intent::typing && panel_.before && panel_.before<ctx.left.size() &&
        isAsian(ctx.left[ctx.left.size()-panel_.before-1]) &&
        !(ch==L' ' && !options_.zhuyin && startsSpacedReading(panel_.raw)) &&
        !(panel_.raw.size()<=3 && choices && panel_.choices.front().language!=en) &&
        lex_->english(lower(panel_.raw)) && !history().rejected(lower(panel_.raw))) {
        Choice spaced{panel_.raw,en,Source::spelling,0,true};
        return apply(ctx,spaced,ch,false);
    }

    const auto lang=last_.matches(ctx) ? last_.language : script(ctx.left);
    if (options_.punctuation && ctx.selected.empty() && boundary(ch) && isAsian(prev) && safeGap(next)) {
        const auto mapped=punctuation(ch,lang);
        if (mapped!=ch) {blur(); return Edit::replace(0,Text(1,mapped));}
    }
    if (!options_.pairing) return {};
    const auto opening=View(L"([{\"'<").find(ch);
    const auto closing=View(L")]}\"'>").find(ch);
    if (closing!=View::npos && ctx.selected.empty()) {
        if (next==ch || (ch==L')' && next==L'）') || (ch==L']' && (next==L'】' || next==L'」')) ||
            (ch==L'"' && (next==L'”' || next==L'」'))) {
            blur();
            auto edit=Edit::consume();
            edit.stepOver=true;
            return edit;
        }
    }
    if (opening!=View::npos) {
        if (ctx.selected.empty() && (!safeGap(next) || ch==L'<' || ch==L'\'' ||
            (ch==L'"' && prev && !safeGap(prev) && !isAsian(prev)))) return {};
        wchar_t open=ch, close=L")]}\"'>"[opening];
        const auto around=!options_.punctuation ? en : ctx.selected.empty() ? lang : script(ctx.selected);
        if (around!=en && opening==0) {open=L'（'; close=L'）';}
        if (around!=en && opening==1) {open=around==ja ? L'「' : L'【'; close=around==ja ? L'」' : L'】';}
        if (around!=en && opening==3) {open=around==ja ? L'「' : L'“'; close=around==ja ? L'」' : L'”';}
        Text value=Text(1,open)+Text(ctx.selected)+close;
        const bool empty=ctx.selected.empty();
        blur();
        if (empty) {
            Text l=Text(ctx.left)+open, r=Text(1,close)+Text(ctx.right);
            pair_=true;
            pairStamp_=Context{l,{},r,{},ctx.position ? ctx.position+1 : 0}.bounded().stamp();
        }
        return Edit::replace(0,std::move(value),empty ? 1 : 0);
    }
    return {};
}
std::optional<RankRequest> Session::request(Context context) const {
    if (!context.allowed() || panel_.expanded || panel_.dismissed || !panel_.generation ||
        options_.mode==Mode::literal || options_.mode==Mode::code ||
        !context.selected.empty()) return {};
    const auto ctx=context.bounded();
    if (panel_.before>ctx.left.size()) return {};
    size_t reach=48;
#if MORI_WITH_LLM
    if (paused_) return {};
    if (options_.assist.enabled && !options_.assist.manual && options_.assist.paragraph) reach=LeftLimit;
#endif
    auto prefix=last(ctx.left.substr(0,ctx.left.size()-panel_.before),reach);
    auto right=ctx.right;
#if MORI_WITH_LLM
    const bool assisted=options_.assist.enabled && !options_.assist.manual;
    if (assisted) {
        if (!ctx.left.empty() && !enabledAt(options_.assist,ctx.left.back())) return {};
        if (!panel_.ghost.empty() && (panel_.assisted || advance_)) return {};
        // Only the current line can inform an automatic suggestion. Keep
        // the original, untrimmed snapshot for stale-result validation.
        prefix=prefix.substr(prefix.find_last_of(L"\r\n")+1);
        if (!prefix.empty() && prefix.front()>=0xdc00 && prefix.front()<=0xdfff) prefix.remove_prefix(1);
        right=right.substr(0,right.find_first_of(L"\r\n"));
        if (!right.empty() && right.back()>=0xd800 && right.back()<=0xdbff) {
            if (right.size()==1) return {};
            right.remove_suffix(1);
        }
    }
    const bool comma=assisted && !ctx.left.empty() && boundary(ctx.left.back());
    const bool atBoundary=right.empty() || (assisted && options_.assist.completion &&
        (assist::canInsertBefore(right,ctx.left.ends_with(L' ')) ||
         (panel_.raw.empty() && panel_.choices.empty() && assist::cjkJoin(right))));
    if (assisted && !right.empty() && View(L".,:!?").find(right.front())!=View::npos &&
        !assist::canInsertBefore(right)) return {};
#else
    constexpr bool comma=false;
    const bool atBoundary=right.empty();
#endif
    const bool completion=atBoundary && panel_.ghost.empty() && ctx.left.size()>=2 &&
        (panel_.raw.size()>=2 || ctx.left.back()==L' ' || isAsian(ctx.left.back()) || comma);
    if (!completion && (panel_.choices.size()<2 || (prefix.empty() && right.empty()))) return {};
#if MORI_WITH_LLM
    const bool word=assisted && options_.assist.completion && completion &&
        panel_.before==panel_.raw.size() && canFinishWord(*lex_,panel_,prefix);
    // Check borrowed views before copying strings or waking the ranker.
    // Unusual readings that aren't a literal suffix take the full path.
    if (panel_.before==panel_.raw.size() && ctx.left.ends_with(panel_.raw)) {
        const auto text=last(ctx.left,prefix.size()+panel_.raw.size());
        if (!word && !shouldRank(panel_,text,right,options_)) return {};
    }
#endif
    auto checked=ctx;
#if MORI_WITH_LLM
    // A space to the left of an existing word is an insertion point only
    // for completion. The worker must match the following word exactly.
    if (completion && assisted && ctx.left.ends_with(L' ') && !right.empty()) checked.right={};
#endif
    if (panel_.stamp!=ctx.stamp() || technical(checked) || rejected(panel_.raw) || rejected(ctx.left)) return {};
    RankRequest job{panel_.generation,Text(prefix),Text(right),{},panel_.raw};
#if MORI_WITH_LLM
    if (assisted) {
        job.assist=options_.assist;
        job.models=options_.models;
        job.traditional=options_.traditional;
        job.hongKong=options_.hongKong;
        job.zhuyin=options_.zhuyin;
        job.finishWord=word;
        job.allowContinuation=completion && (word || panel_.choices.empty() ||
            (!right.empty() && !panel_.choices.front().automatic));
        if (completion && options_.assist.completion && !styles().empty()) job.styles=styles_;
        if (!panel_.choices.empty() && panel_.choices.front().automatic)
            job.assist.ordering=false;
    }
#endif
    job.choices.reserve(panel_.choices.size());
    for (const auto& c:panel_.choices) job.choices.push_back(c.text);
    return job;
}
bool Session::rerank(const Ranking& result) {
    if (!panel_.generation || panel_.generation!=result.generation || panel_.expanded ||
        panel_.dismissed) return false;
#if MORI_WITH_LLM
    if (paused_) return false;
    if (result.assisted && (!options_.assist.enabled || options_.assist.manual ||
        options_.mode==Mode::literal || options_.mode==Mode::code)) return false;
    if (result.finishWord && (!result.assisted || !options_.assist.completion || panel_.raw.empty() ||
        result.ghost.empty() || (panel_.raw.size()==3 && result.ghost.size()<2) || result.ghost.size()>16 ||
        result.ghost.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz")!=Text::npos ||
        !lex_->english(panel_.raw+result.ghost) || rejected(panel_.raw+result.ghost))) return false;
#endif
    const bool complete=panel_.ghost.empty() && !result.ghost.empty() && result.ghost.size()<=96 &&
#if MORI_WITH_LLM
        (!options_.assist.enabled || options_.assist.manual || (options_.assist.completion &&
            result.ghost.size()<=options_.assist.maxLength &&
            (!result.confidence || result.confidence>=options_.assist.minConfidence))) &&
        !rejectedContinuation(result.ghost) &&
#endif
        !rejected(result.ghost) &&
        result.ghost.find_first_of(L"\r\n\t")==Text::npos;
    if (complete) {
        bool convert=options_.traditional && script(result.ghost)==zh;
#if MORI_WITH_LLM
        convert=convert && !result.localized;
#endif
        panel_.ghost=convert ? mapChinese(result.ghost,true,options_.hongKong) : result.ghost;
    }
#if MORI_WITH_LLM
    // A discarded ending alone must not mark a live candidate list as
    // assisted or move it to a new generation while the writer clicks.
    if (!complete && std::none_of(result.bonus.begin(),result.bonus.end(),[](int n){return n!=0;}))
        return false;
    if (result.assisted) panel_.assisted=true;
#endif
    if (panel_.choices.empty()) {
        if (complete) panel_.generation=++revision_;
        return complete;
    }
    // A background result may reorder suggestions only. The decision to
    // automatically commit (and its value) is fixed before dispatch.
    const bool pinned=panel_.choices[0].automatic;
    for (size_t i=0;i<panel_.choices.size();++i) {
        panel_.choices[i].score+=result.bonus[i];
        if (!pinned || i) panel_.choices[i].automatic=false;
    }
    std::stable_sort(panel_.choices.begin()+int(pinned),panel_.choices.end(),
        [](const auto& a,const auto& b){return a.score>b.score;});
    panel_.generation=++revision_;
    return true;
}
#if MORI_WITH_LLM
bool Session::hint(uint64_t generation,View preferred,View ghost) {
    const auto& a=options_.assist;
    if (!a.enabled || a.manual || panel_.intent!=Intent::typing || rejected(panel_.raw)) return false;
    Ranking r{generation};
    if (a.ordering && !preferred.empty()) {
        for (size_t i=0;i<panel_.choices.size();++i)
            if (panel_.choices[i].text==preferred) r.bonus[i]=100;
    }
    if (a.completion) r.ghost=ghost;
    r.assisted=true;
    return rerank(r);
}
#endif
} // namespace mori
