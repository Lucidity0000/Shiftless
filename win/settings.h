#pragma once
#include "mori.h"
namespace mori::win {
#if MORI_WITH_LLM
inline constexpr wchar_t profileName[]=L"profile.dat";
#else
inline constexpr wchar_t profileName[]=L"classic.dat";
#endif
// New files use Shiftless. A pre-rename file remains in place until replaced.
Text settingsPath(const wchar_t* name);
// File access is confined to activation, explicit settings actions and shutdown.
class Settings {
    Text file_;
    std::vector<uint8_t> snapshot_;
    bool ready_=false;
    uint64_t savedRevision_=0;
public:
    void load(Session&,Mode) noexcept;
    bool save(const Session&,bool explicitChange=false) noexcept;
    bool healthy() const {return ready_;}
};
}
