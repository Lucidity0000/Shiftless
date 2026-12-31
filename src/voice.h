#pragma once
#include "mori.h"

namespace mori {class ProfileCodec;}
namespace mori::voice {
// Ctrl+Shift+letter, deliberately separate from the typing command keys.
constexpr bool validShortcut(unsigned key) {
    return key=='D' || key=='M' || key=='H' || key=='J' || key=='U';
}
bool validPack(View pack);
// An empty alias scope means all eligible applications or modes. Corrections
// always belong to one application and mode, even when saving is enabled.
struct Alias {
    Text spoken,literal;
    std::optional<Mode> mode;
    Text app;
    bool operator==(const Alias&) const = default;
};
struct Correction {
    Text original,correction;
    unsigned count;
    Mode mode;
    Text app;
    bool operator==(const Correction&) const = default;
};
class Profile {
    friend class mori::ProfileCodec;
    std::vector<Alias> aliases_;
    std::vector<Correction> corrections_;
    std::vector<size_t> undo_;
    Text app_=L"shiftlesspad.exe";
    void record(size_t index);
public:
    bool learning=false,context=true,removeFillers=false,numbers=true,insertOnRelease=false;
    bool shortcutEnabled=false,toggleShortcut=false;
    unsigned shortcut='D';
    Text pack;
    bool setApplication(View basename);
    View application() const {return app_;}
    bool setAlias(View spoken,View literal,std::optional<Mode> mode={},View app={});
    bool removeAlias(View spoken,std::optional<Mode> mode={},View app={});
    void clearAliases() {aliases_.clear();}
    const std::vector<Alias>& aliases() const {return aliases_;}
    // Only call after committing an explicit correction. A caller with a
    // verified undo of that edit can withdraw its count exactly once.
    bool learn(View original,View correction,Mode mode);
    bool learnEdit(View before,View after,Mode mode);
    void undo();
    void resetUndo() {undo_.clear();}
    bool removeCorrection(size_t index);
    void clearCorrections();
    const std::vector<Correction>& preferences() const {return corrections_;}
    std::vector<Text> suggest(View word,Mode mode) const;
    bool sameSettings(const Profile&) const;
};

// A preview only. Never feed this through the keyboard's conversion, snippet
// or learning paths. An empty result means the host must discard the request.
Text format(View transcript, View language, const Context&, const Options&, const Vocabulary&,
            const Profile* profile=nullptr);
Text formatSpelling(View letters, const Context&, const Options&);

// Explicit transformations of a preview selection. Each list includes the
// original as an option. No suggestions means leave the selection alone.
std::vector<Text> identifiers(View words, const Context&, const Profile* profile=nullptr);
std::vector<Text> spellings(View letters);

// These are lexical ambiguities, independent of model confidence. Offsets
// refer only to the supplied draft. Recompute them after each preview edit.
struct Ambiguity {
    size_t start,length;
    std::vector<Text> choices;
};
std::vector<Ambiguity> ambiguities(View draft,const Context&,Mode mode,const Profile* profile=nullptr);
}
