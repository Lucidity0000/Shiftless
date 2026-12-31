#pragma once
#include "assist.h"
#include <atomic>
#include <functional>

namespace mori::assist {
// The compact transport returns a filtered string, not a probability.
// Keep the same relative score for preview, preflight and final filtering.
inline constexpr unsigned WordScore=85, PhraseScore=80;
struct Ticket {
    const std::atomic<uint64_t>* epoch=nullptr;
    uint64_t id=0;
    bool cancelled() const {return epoch && epoch->load()!=id;}
};
Text generate(const Job&, Result&, Ticket,bool orderOnly=false);
Text finishWord(Text left,Result&,Ticket,Models models={});
Result evaluate(const Job&, Ticket, const std::function<void(const Result&)>& preview={});
std::vector<Change> changes(View source,View output,bool style);
bool safeReplacement(const Job&,View output);
bool permitsContinuation(View before,View insertion,View after,const std::vector<Style>&);
// These checks run on the client. The compact completion model receives
// only the prefix, even when the caret is in the middle of a draft.
bool canInsertBefore(View right,bool afterSpace=false);
bool cjkJoin(View right);
Text wordGap(const Lexicon&,const Preferences&,Context);
Text contextualWord(View left);
struct Continuations {
    View best,other;
    unsigned confidence=0;
};
Continuations afterPunctuation(View left);
std::optional<Language> languageLabel(View label);
Text paragraphEnding(View left);
Text styledEnding(View left,Tone tone);
Tone contextTone(View left,const std::vector<Style>* styles);
bool fitsWordEnding(View word,View suffix,View right);
bool fitFollowing(Text& value,View right,bool automatic);
Text matchingEnding(View prefix,View right);
bool prepareEnding(const Job&,Text& value,bool requireJoin=false);
bool compactCompletion(const Job&);
bool hasEnding(View left);
bool hasSense(View raw);
Text traditionalEnding(View text,bool hongKong,View left);
void contextual(const RankRequest&, Ranking&);
}
