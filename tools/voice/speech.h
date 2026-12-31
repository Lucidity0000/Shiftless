#pragma once
#include "voice_wire.h"
#include <atomic>
#include <memory>
#include <span>
#include <vector>

namespace speech {
namespace wire=mori::voice::wire;
using wire::Error;
constexpr size_t rate=16000, maxSamples=rate*30;
struct Hypothesis {
    std::wstring text, language;
    Error error=Error::none;
    std::vector<wire::Candidate> hints{};
};

// Separate adapters can use their own model formats and decoder state.
// Each call sees one complete mono 16 kHz prefix, never document text.
class Recognizer {
public:
    virtual ~Recognizer()=default;
    virtual const char* backend() const=0;
    virtual Hypothesis decode(std::span<const float> audio,std::atomic_bool* abort)=0;
};
std::unique_ptr<Recognizer> load();

// Only the capture thread appends, and never resizes or overwrites a
// published prefix. Decoder callbacks can run while the mic is closing.
struct Audio {
    std::vector<float> pcm=std::vector<float>(maxSamples);
    std::atomic_size_t count{};
    std::atomic_bool done{}, cancelled{};
    Error error=Error::none;
    ~Audio() {SecureZeroMemory(pcm.data(),pcm.size()*sizeof(float));}
    void append(std::span<const short> samples);
    std::span<const float> prefix() const {return {pcm.data(),count.load()};}
};
Error capture(Audio& audio,wire::Packet& packet);
bool audible(std::span<const float> samples);
} // namespace speech
