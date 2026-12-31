#include "speech.h"
#include <mmsystem.h>
#include <algorithm>
#include <array>

namespace speech {
void Audio::append(std::span<const short> samples) {
    const auto start=count.load();
    const size_t n=std::min(samples.size(),maxSamples-start);
    for (size_t i=0;i<n;++i) pcm[start+i]=samples[i]/32768.f;
    count.store(start+n);
}

// Reject digital silence and isolated clicks before asking a generative
// decoder to transcribe them. This is an energy floor, not a speech detector.
bool audible(std::span<const float> samples) {
    constexpr size_t frame=rate/50;
    unsigned voiced=0;
    while (samples.size()>=frame) {
        float power=0;
        for (float x:samples.first(frame)) power+=x*x;
        if (power>frame*0.00025f*0.00025f && ++voiced>=4) return true;
        samples=samples.subspan(frame);
    }
    return false;
}

namespace {
struct Microphone {
    HANDLE event=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    HWAVEIN device{};
    struct Block {
        WAVEHDR header{};
        short samples[rate/50]{};
    };
    std::array<Block,16> queue{};
    ~Microphone() {
        if (device) {
            waveInReset(device);
            for (auto& b:queue) if (b.header.dwFlags&WHDR_PREPARED)
                waveInUnprepareHeader(device,&b.header,sizeof(b.header));
            waveInClose(device);
        }
        if (event) CloseHandle(event);
        SecureZeroMemory(queue.data(),sizeof(queue));
    }
    bool open() {
        WAVEFORMATEX fmt{WAVE_FORMAT_PCM,1,rate,rate*2,2,16,0};
        if (!event || waveInOpen(&device,WAVE_MAPPER,&fmt,DWORD_PTR(event),0,CALLBACK_EVENT)!=MMSYSERR_NOERROR)
            return false;
        for (auto& b:queue) {
            auto& h=b.header;
            h.lpData=reinterpret_cast<char*>(b.samples);
            h.dwBufferLength=sizeof(b.samples);
            if (waveInPrepareHeader(device,&h,sizeof(h)) || waveInAddBuffer(device,&h,sizeof(h))) return false;
        }
        return true;
    }
};
} // namespace

Error capture(Audio& audio,wire::Packet& packet) {
    if (!wire::permitted()) return Error::denied;
    auto stop=[&] {return wire::signalled(packet.stop) || audio.cancelled.load();};
    if (stop()) return Error::silence;
    Microphone mic;
    if (!mic.open()) return Error::capture;
    if (stop()) return Error::silence;
    if (!wire::permitted()) return Error::denied;
    if (waveInStart(mic.device)) return Error::capture;

    size_t next=0;
    auto last=GetTickCount64(),check=last;
    while (audio.count.load()<maxSamples) {
        const auto now=GetTickCount64();
        if (now-check>=100) {
            if (!wire::permitted()) return Error::denied;
            check=now;
        }
        // A cancelled request has no consumer for the final partial block.
        // An ordinary release must drain the recorder in capture order.
        if (audio.cancelled.load()) return Error::silence;
        const bool finished=wire::signalled(packet.stop);
        // Stop the device on release even during a slow model load or decode.
        // Reset returns the final partially filled buffer in capture order.
        if (finished && waveInReset(mic.device)) return Error::capture;
        for (size_t i=0;i<mic.queue.size();++i) {
            auto& b=mic.queue[next];
            auto& h=b.header;
            if (!(h.dwFlags&WHDR_DONE)) break;
            if (h.dwBytesRecorded>sizeof(b.samples) || h.dwBytesRecorded%2 ||
                (!finished && !h.dwBytesRecorded)) return Error::capture;
            audio.append({b.samples,h.dwBytesRecorded/2});
            if (audio.count.load()==maxSamples) break;
            if (!finished && waveInAddBuffer(mic.device,&h,sizeof(h))) return Error::capture;
            next=(next+1)%mic.queue.size();
            last=now;
        }
        if (finished || audio.count.load()==maxSamples) break;
        if (now-last>1500 || WaitForSingleObject(mic.event,10)==WAIT_FAILED) return Error::capture;
    }
    return wire::permitted() ? Error::none : Error::denied;
}
} // namespace speech
