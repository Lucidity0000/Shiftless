#include "mori.h"
#include <algorithm>

namespace mori {
const Preferences& Session::history() const {
    static const Preferences empty{};
    if (options_.mode!=Mode::incognito) return preferences_;
    return privatePreferences_ ? *privatePreferences_ : empty;
}
Preferences& Session::writableHistory() {
    if (options_.mode!=Mode::incognito) return preferences_;
    if (!privatePreferences_) privatePreferences_=std::make_shared<Preferences>();
    else if (privatePreferences_.use_count()>1) privatePreferences_=std::make_shared<Preferences>(*privatePreferences_);
    return *privatePreferences_;
}
void Session::configure(Options o) {
    blur();
    if (options_.mode!=o.mode || options_.adaptive!=o.adaptive || options_.traditional!=o.traditional ||
        options_.hongKong!=o.hongKong || options_.zhuyin!=o.zhuyin || !o.learning()) phrases_.reset();
#if MORI_WITH_LLM
    if (!o.assist.enabled) paused_=false;
    if (options_.mode!=o.mode || options_.traditional!=o.traditional ||
        options_.hongKong!=o.hongKong || options_.assist!=o.assist || options_.models!=o.models ||
        options_.adaptive!=o.adaptive) {
        accepted_.reset();
        writingHabits={};
    }
#endif
    if (options_.mode!=o.mode) privatePreferences_={};
    if (o.mode==Mode::incognito) o.shared=o.remember=false;
    options_=o;
}
const Vocabulary::Entry* Vocabulary::lookup(View key) const {
    auto it=std::lower_bound(words.begin(),words.end(),key,[](const Entry& w,View k){return w.key<k;});
    return it!=words.end() && it->key==key ? &*it : nullptr;
}
const Vocabulary& Session::vocabulary() const {
    static const Vocabulary empty;
    return vocabulary_ && options_.mode!=Mode::incognito ? *vocabulary_ : empty;
}
bool Session::addWord(View key,View output,Language lang) {
    if (options_.mode==Mode::incognito || options_.mode==Mode::literal ||
        key.empty() || key.size()>ReadingLimit || output.empty() || output.size()>120 ||
        key.find_first_not_of(L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz'")!=View::npos ||
        key.front()==L'\'' || key.back()==L'\'' || lang>Language::chinese) return false;
    bool high=false;
    for (auto c:output) {
        if (c<32 || c==0xfffc || (c>=0xdc00 && c<=0xdfff)!=high) return false;
        high=c>=0xd800 && c<=0xdbff;
    }
    if (high) return false;
    auto next=std::make_shared<Vocabulary>(vocabulary());
    const auto normalized=lower(key);
    auto it=std::lower_bound(next->words.begin(),next->words.end(),normalized,
                            [](const Vocabulary::Entry& w,View k){return w.key<k;});
    if (it!=next->words.end() && it->key==normalized) *it={normalized,Text(output),lang};
    else {
        if (next->words.size()>=256) return false;
        next->words.insert(it,{normalized,Text(output),lang});
    }
    vocabulary_=std::move(next);
    ++learningRevision_;
    blur();
    return true;
}
bool Session::removeWord(View key) {
    if (options_.mode==Mode::literal) return false;
    auto& v=vocabulary();
    auto entry=v.lookup(lower(key));
    if (!entry) return false;
    auto next=std::make_shared<Vocabulary>(v);
    next->words.erase(next->words.begin()+(entry-v.words.data()));
    vocabulary_=std::move(next);
    ++learningRevision_;
    blur();
    return true;
}
void Session::reset() {
    blur();
    preferences_={};
    privatePreferences_.reset();
    vocabulary_.reset();
    phrases_.reset();
#if MORI_WITH_LLM
    styles_.reset();
    writingHabits={};
    accepted_.reset();
    paused_=false;
#endif
    ++learningRevision_;
}
#if MORI_WITH_LLM
const std::vector<Style>& Session::styles() const {
    static const std::vector<Style> empty;
    return styles_ && options_.mode!=Mode::incognito && options_.mode!=Mode::literal ? *styles_ : empty;
}
bool Session::setStyle(Style entry,size_t index) {
    auto valid=[](View value) {
        if (value.size()>120) return false;
        bool high=false;
        for (auto c:value) {
            if (c<32 || c==0xfffc || (c>=0xdc00 && c<=0xdfff)!=high) return false;
            high=c>=0xd800 && c<=0xdbff;
        }
        return !high;
    };
    if (options_.mode==Mode::incognito || options_.mode==Mode::literal ||
        entry.kind>StyleKind::avoid || entry.language>Language::chinese ||
        entry.key.empty() || !valid(entry.key) || !valid(entry.value) || !valid(entry.app) ||
        entry.app.find_first_of(L"\\/:*?\"<>|")!=Text::npos ||
        (entry.value.empty() && (entry.kind==StyleKind::translate || entry.kind==StyleKind::variant))) return false;
    auto next=std::make_shared<std::vector<Style>>(styles());
    if (index==View::npos) {
        if (next->size()>=128) return false;
        next->push_back(std::move(entry));
    } else if (index<next->size()) (*next)[index]=std::move(entry);
    else return false;
    styles_=std::move(next);
    accepted_.reset();
    ++learningRevision_;
    blur();
    return true;
}
bool Session::removeStyle(size_t index) {
    if (index>=styles().size()) return false;
    auto next=std::make_shared<std::vector<Style>>(styles());
    next->erase(next->begin()+index);
    styles_=std::move(next);
    accepted_.reset();
    ++learningRevision_;
    blur();
    return true;
}
#endif
void Session::reject(View text) {
    if (!text.empty() && options_.mode!=Mode::literal) {
        writableHistory().reject(lower(text));
        blur();
    }
}
bool Session::rejected(View text) const {
    return !text.empty() && history().hasRejections() && history().rejected(lower(text));
}
void Session::forgetWords() {reset();}
} // namespace mori
