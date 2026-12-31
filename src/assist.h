#pragma once
#include "mori.h"

namespace mori::assist {
constexpr size_t PassageLimit=4096;
enum class Action : uint8_t {
    reconsider, english, japanese, chinese, replace, translate, explain,
    review, rewrite, symbol, math, typography, complete, reply
};
enum class Scope : uint8_t { nearby, selection, sentence, paragraph };
enum class Tone : uint8_t { neutral, casual, polite, formal, concise, professional, friendly, natural };
struct Request {
    Action action=Action::review;
    Scope scope=Scope::nearby;
    Language target=Language::english;
    Tone tone=Tone::neutral;
    Text instruction; // writer's instruction, or reply intent
    bool literal=false;
    unsigned version=0;
    bool useModel=true; // false for reproducible offline rule tests
};
struct Job {
    Request request;
    Options options;
    Text left, original, right; // permitted context only
    size_t before=0, after=0; // additional units to replace on either side of selection
    uint64_t stamp=0, generation=0;
    std::vector<Style> styles;
    std::vector<Text> keep;
    std::vector<Text> technicalTerms; // exact product names, code identifiers and versions
    // Dictionary suffixes for an explicit partial-word request. The worker
    // holds neither a session nor a pointer into the editor's dictionary.
    std::vector<Text> wordEndings;
    bool incompleteWord=false;
    // Only an insertion validated against both sides can fill a gap in a word.
    Text wordInsertion;
    bool constrainedWord=false;
    Panel readings;
    Text error;
    explicit operator bool() const { return error.empty(); }
};
struct Change {
    size_t start, length; // coordinates in Job::original
    Text text, note;
    bool style=false;
};
struct Alternative {
    Text text, note; // full replacement or continuation to insert
    std::vector<Change> changes;
    unsigned confidence=0; // Relative completion score (1–100), 0 if unscored.
    Tone tone=Tone::neutral; // Set only for a wording choice the user can accept.
};
struct Result {
    std::vector<Alternative> alternatives;
    Text message; // explanation, status or no-change reason
    bool generated=false;
    uint64_t workerKiB=0, workingSetKiB=0;
    bool interim=false;
};
// Call only after checking host eligibility. Context may include up to
// PassageLimit units each side for explicit sentence/paragraph expansion.
Job prepare(const Session&, Context, Request);
// Only counts of accepted styles live in the session. No passage is kept.
Tone preferredTone(const Session&);
Tone initialTone(const Session&,Action,Language);
void learnTone(Session&,Tone);
Language continuationLanguage(View left);
Result suggest(const Job&); // synchronous, for tests and tools only
Text combine(const Job&, const Alternative&, const std::vector<bool>& selected);
Text firstWord(View continuation);
Text firstPhrase(View continuation);
enum class Portion { full, word, phrase };
Text portion(const Job&,View continuation,Portion);
bool available(); // local generative model is installed
bool typingAvailable(); // compact continuation and candidate models
bool allowed(Options,Action);
class Engine {
    struct State;
    std::unique_ptr<State> state_;
public:
    Engine();
    ~Engine();
    void submit(Job, unsigned delayMs=0, bool earlyPreview=false); // newest request wins
    void cancel();
    std::optional<Result> poll();
};
} // namespace mori::assist
