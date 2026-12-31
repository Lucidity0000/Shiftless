#pragma once
#include <array>
#include <cstdint>
#include <string_view>

namespace mori {
class Lexicon;
struct Context;
struct Panel;
enum class Language : uint8_t;

// Each column contains only backpointers and references to immutable words.
// No path owns or copies output strings; only the finalists are rendered.
class Lattice {
public:
    static constexpr size_t Width=8, Limit=48;
    bool extend(const Lexicon&,Context,Panel&,bool pinyin=true);
    void clear();
private:
    struct Step {
        uint32_t ref; // string table index, or byte offset into the embedded lexicon
        int16_t score;
        uint8_t start,parent,length;
        Language lang;
        uint8_t tag,kind;
    };
    struct Column {
        std::array<Step,Width> steps;
        uint8_t count;
    };
    std::array<Column,Limit+1> graph_{};
    std::array<wchar_t,Limit> reading_{};
    size_t used_=0;
    const Lexicon* owner_=nullptr;
    uint8_t prior_=0;
    bool pinyin_=true;
    void advance(const Lexicon&,std::wstring_view,size_t);
};
} // namespace mori
