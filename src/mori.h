#pragma once
#include <array>
#include <bitset>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include <memory>
#include "lattice.h"

namespace mori {
using View = std::wstring_view;
using Text = std::wstring;
constexpr size_t LeftLimit = 96, RightLimit = 24, SelectionLimit = 256, ReadingLimit = 48;
constexpr size_t PageChoices = 9, MaxChoices = PageChoices*3;

// Virtual keys F1..F24. Keep F2 (personal word) and F10 (menu) free.
constexpr bool validShortcuts(const std::array<unsigned,4>& keys) {
    for (size_t i=0;i<keys.size();++i) {
        if (keys[i]<0x70 || keys[i]>0x87 || keys[i]==0x71 || keys[i]==0x79) return false;
        for (size_t j=0;j<i;++j) if (keys[i]==keys[j]) return false;
    }
    return true;
}
#if MORI_WITH_LLM
enum class Backend : uint8_t { automatic, compact, qwen, rules };
struct Models {
    Backend backend=Backend::automatic;
    unsigned cpuPercent=100, maxTokens=4096;
    bool compact() const {return backend==Backend::automatic || backend==Backend::compact;}
    bool qwen() const {return backend==Backend::automatic || backend==Backend::qwen;}
    bool valid() const {
        return backend<=Backend::rules && cpuPercent>=1 && cpuPercent<=100 && maxTokens>=64 && maxTokens<=4096;
    }
    bool operator==(const Models&) const = default;
};
#endif

enum class Language : uint8_t { english, japanese, chinese };
enum class Source : uint8_t {
    literal, spelling, grammar, conversion, kana, rescue, synonym, translation, symbol, snippet
};
enum class Mode : uint8_t { writing, chat, code, incognito, literal };
struct Assistance {
    bool enabled=false, manual=true, ordering=true, completion=true;
    bool review=true, rewrite=true, translation=true, pauseLearning=false;
    bool proofreading=true, correction=true, space=true, punctuation=true;
    // Automatic dictionary edits and wider context each require opt-in.
    bool trusted=false, paragraph=false;
    unsigned minConfidence=80, maxLength=96;
    bool operator==(const Assistance&) const = default;
};
enum class StyleKind : uint8_t { name, preserve, translate, formality, variant, avoid };
struct Style {
    StyleKind kind{};
    Text key, value, app;
    Language language=Language::english;
    bool pinned=false;
};
struct Options {
    Mode mode=Mode::writing;
    bool traditional=false, spacing=true, remember=false, shared=false, automatic=true, zhuyin=false;
    bool hongKong=false;
#if MORI_WITH_LLM
    Assistance assist{};
    Models models{};
#endif
    bool conversion=true, spelling=true, punctuation=true, pairing=true, adaptive=true;
    std::array<unsigned,4> shortcuts{0x75,0x76,0x77,0x78};
    bool learning() const {
#if MORI_WITH_LLM
        if (assist.pauseLearning) return false;
#endif
        return mode!=Mode::incognito && mode!=Mode::literal;
    }
};
enum class Intent : uint8_t { typing, reparse, synonyms, translate, review };
enum class Key : uint8_t {
    character, backspace, next, previous, nextPage, previousPage, pick, accept, tab, cancel,
#if MORI_WITH_LLM
    word,
#endif
    reparse, synonyms, translate, review
};
struct Event {
    Key key;
    wchar_t ch = 0;
};
// Hosts check these conditions BEFORE obtaining any text. A second check
// in Session prevents a denied context from consuming even an editing key.
struct Policy {
    bool game = false, uiLess = false, sensitive = false, readOnly = false, disabled = false;
    bool allows() const { return !(game || uiLess || sensitive || readOnly || disabled); }
};
struct Context {
    View left, selected, right;
    Policy policy{};
    // Position or host bookmark when available, in addition to surrounding text.
    uint64_t position = 0;
    bool allowed() const { return policy.allows() && selected.size() <= SelectionLimit; }
    Context bounded() const;
    uint64_t stamp() const;
};

// By default an edit replaces [caret - before, end of selection + after). The cursor rests
// 'back' units from the inserted end. All offsets are UTF-16 code units.
struct Edit {
    bool handled = false;
    bool write = false;
    size_t before = 0;
    Text text;
    size_t back = 0;
    bool stepOver = false;
    size_t after = 0;
#if MORI_WITH_LLM
    // Desk completions and replies must preserve the selected rich text.
    bool appendToSelection = false;
    // Unchanged units between an earlier correction and the current caret.
    size_t trailing = 0;
    static Edit insertAfterSelection(Text value) {
        auto edit=replace(0,std::move(value));
        edit.appendToSelection=true;
        return edit;
    }
#endif
    static Edit consume() { return {true, false, 0, {}}; }
    static Edit replace(size_t n, Text value, size_t back = 0) {
        return {true, true, n, std::move(value), back};
    }
};
struct Choice {
    Text text;
    Language language;
    Source source;
    int score;
    bool automatic;
    bool nativeTraditional=false;
    size_t caret=View::npos;
};
struct Panel {
    std::vector<Choice> choices;
    Text raw, suffix, ghost, phonetic;
    size_t before = 0, cursor = 0;
    uint64_t stamp = 0, generation = 0;
    bool expanded = false, dismissed = false;
    Intent intent = Intent::typing;
#if MORI_WITH_LLM
    bool assisted=false,atEnd=false,midLine=false;
    bool canTakeWord() const {return atEnd && !expanded && !dismissed && !ghost.empty();}
#endif
    void offer(Text text, Language lang, Source src, int score, bool automatic = false, bool nativeTraditional=false);
    bool visible() const { return !dismissed && (!choices.empty() || !ghost.empty() || !phonetic.empty()); }
    size_t pageStart() const {return cursor/PageChoices*PageChoices;}
    size_t pageSize() const {
        if (pageStart()>=choices.size()) return 0;
        auto n=choices.size()-pageStart();
        return n<PageChoices ? n : PageChoices;
    }
};
struct Ranking {
    uint64_t generation;
    std::array<int, MaxChoices> bonus{};
    Text ghost{};
#if MORI_WITH_LLM
    bool assisted=false;
    uint64_t workerKiB=0, workingSetKiB=0;
    bool finishWord=false,localized=false;
    unsigned confidence=0;
#endif
};
struct RankRequest {
    uint64_t generation;
    Text left, right;
    std::vector<Text> choices;
    Text raw{};
#if MORI_WITH_LLM
    Assistance assist{};
    bool traditional=false, hongKong=false, zhuyin=false;
    bool allowContinuation=false,finishWord=false;
    std::shared_ptr<const std::vector<Style>> styles{};
    Models models{};
#endif
};
Ranking semanticRank(const RankRequest& request);
View label(Source source, Language lang);
Language script(View text);
Text lower(View text);
uint64_t fingerprint(View text);
Text hiragana(View reading);
Text katakana(View hira);

class Preferences;
class Lexicon {
    friend class Lattice;
public:
    Lexicon(const void* bytes, size_t length);
    bool ready() const { return bytes_ != nullptr; }
    size_t size() const { return size_; }
    bool english(View key) const;
#if MORI_WITH_LLM
    bool canExtendEnglish(View prefix) const;
    std::vector<Text> englishEndings(View prefix) const;
#endif
    void convert(Panel& menu, View reading, Language context, bool literalKnown, Options options={}) const;
    void attachTraditional(const void* bytes, size_t length);
    void attachZhuyin(const void* bytes, size_t length);
    bool zhuyin(Panel&, const Preferences&, Context, View previous={}, bool traditional=false) const;
    void attachEnglish(const void* bytes, size_t length);
    void suggestEnglish(Panel&,View key) const;
    size_t indexSize() const {return indexSize_;}
private:
    const uint8_t* index_ = nullptr;
    size_t indexSize_=0;
    const uint8_t* zhuyin_=nullptr;
    size_t zhuyinSize_=0;
    const uint8_t* traditionalPy_=nullptr;
    const uint8_t* traditionalZh_=nullptr;
    size_t traditionalSize_=0;
    const uint8_t* bytes_ = nullptr;
    size_t size_ = 0;
    struct Match {
        const uint8_t* data = nullptr;
        uint8_t length = 0, weight = 0;
        Text text() const;
    };
    size_t find(Language lang, View key, Match* matches, size_t capacity) const;
    size_t traditionalFind(View key, Match* matches, size_t capacity) const;
    void paths(Panel& menu, Language language, View key, Language context, bool guarded, bool traditional=false) const;
};

// Personal preferences are kept in memory unless saving is explicitly enabled.
// The rejection filter never evicts a rejected spelling during a session.
class Preferences {
    struct Pick { uint64_t pair = 0; uint32_t last=0; uint8_t hits = 0; };
    uint32_t clock_=0;
    bool hasRejections_=false;
    std::array<Pick,128> picks_{};
    // Session-only predecessor features. Never serialized by ProfileCodec.
    struct Recent {uint64_t id=0;uint32_t time=0;};
    std::array<Recent,32> recent_{};
    std::bitset<8192> rejected_;
    void rejectId(uint64_t);
    bool rejectedId(uint64_t) const;
    friend class Session;
public:
    friend class ProfileCodec;
    void learn(View key, View output);
    int boost(View key, View output) const;
    void connect(View left, View key, View output);
    int contextBoost(View left, View key, View output) const;
    void reject(View key);
    bool rejected(View key) const;
    bool hasRejections() const {return hasRejections_;}
};

struct Vocabulary {
    struct Entry { Text key, value; Language language=Language::english; };
    std::vector<Entry> words;
    const Entry* lookup(View key) const;
};

Panel decode(const Lexicon&, const Preferences&, Context, Intent, View previous = {}, View suffix = {}, Options options={});
void traditionalChoices(Panel&,Context,Options,const Preferences&);
class Session {
    friend class ProfileCodec;
    const Lexicon* lex_;
    Lattice lattice_;
    Options options_;
    Preferences preferences_;
    // Most sessions never reject a word in private mode. Keep the
    // incognito history out of the by-value TSF preflight snapshot.
    std::shared_ptr<Preferences> privatePreferences_;
    std::shared_ptr<const Vocabulary> vocabulary_;
    struct Phrase {
        uint64_t prefix;
        Text word;
        unsigned hits;
    };
    std::shared_ptr<const std::vector<Phrase>> phrases_;
    uint64_t phraseStamp_=0;
    void learnPhrase(View prefix,View word);
    void rejectCommit(View prefix);
    Text predictPhrase(Context) const;
#if MORI_WITH_LLM
    std::shared_ptr<const std::vector<Style>> styles_;
    // The only continuation that may survive an edit is the untyped tail
    // of a visible preview, anchored to the exact preceding snapshot.
    uint64_t continuationStamp_=0;
    size_t advance_=0;
    void trackContinuation(Context,size_t units);
    Text remainingContinuation(Context) const;
    struct CompletionUndo {
        uint64_t before=0,after=0,id=0;
        bool seen=false;
        uint64_t prefix=0;
        Text accepted{};
    } completionUndo_;
    struct Accepted {
        uint64_t prefix;
        Text ending;
        unsigned count;
    };
    // Session-only cache. Preflight snapshots never mutate the live list.
    std::shared_ptr<const std::vector<Accepted>> accepted_;
    bool paused_=false;
    void rememberEnding(uint64_t,Text);
    Text familiarEnding(Context) const;
    Edit acceptContinuation(Context,bool word);
    bool rejectedContinuation(View) const;
#endif
    Preferences& writableHistory();
    Panel panel_;
    struct Commit {
        Text raw, output, suffix;
        uint64_t left = 0, right = 0, position = 0;
        Language language = Language::english;
        bool undoable = false;
        bool learnable = false;
        bool matches(Context ctx) const;
    } last_;
    uint64_t revision_ = 0;
    uint64_t learningRevision_ = 0;
    bool pair_ = false;
    uint64_t pairStamp_ = 0;
    struct SnippetUndo {
        Text raw;
        size_t before=0,after=0;
        uint64_t stamp=0,original=0;
        bool seen=false;
    } snippetUndo_;
    void refresh(Context ctx, Intent intent);
    Edit apply(Context ctx, const Choice&, wchar_t boundary, bool explicitChoice);
public:
    explicit Session(const Lexicon& lex) : lex_(&lex) {}
    Session(Lexicon&&) = delete;
    void configure(Options options);
    const Options& options() const {return options_;}
    uint64_t learningRevision() const {return learningRevision_;}
    bool addWord(View key,View output,Language language=Language::english);
    const Vocabulary& vocabulary() const;
    bool removeWord(View key);
#if MORI_WITH_LLM
    std::array<uint8_t,4> writingHabits{};
    const std::vector<Style>& styles() const;
    bool setStyle(Style entry, size_t index=View::npos);
    bool removeStyle(size_t index);
    bool hint(uint64_t generation, View preferred, View ghost);
    void interruptContinuation();
    bool predictionsPaused() const {return paused_;}
    void pausePredictions(bool paused) {paused_=paused;blur();}
#endif
    void reject(View text);
    bool rejected(View text) const;
    const Preferences& history() const;
    const Lexicon& lexicon() const {return *lex_;}
    void forgetWords();
    const Panel& panel() const { return panel_; }
    const Panel& observe(Context ctx);
    Edit press(Context ctx, Event event);
    std::optional<RankRequest> request(Context ctx) const;
    bool rerank(const Ranking&);
    void blur();
    void reset();
};
} // namespace mori
