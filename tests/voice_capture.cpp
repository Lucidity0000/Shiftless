#include "../tools/voice/speech.h"
#include <mmsystem.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <deque>

namespace test {
using speech::Audio;
using speech::wire::Packet;
using speech::Error;
int checks=0,errors=0;
#define CHECK(expr) do {++checks; if (!(expr)) {++errors; std::printf("capture FAIL %d: %s\n",__LINE__,#expr);}} while(false)

enum class Case {
    release,cancel,denied,revokeOpening,revokeActive,revokeOnStop,alreadyStopped,
    noDevice,prepareFailure,queueFailure,startFailure,requeueFailure,resetFailure,
    disconnected,odd,oversize,stalled,waitFailure,maximum
};
constexpr size_t frame=speech::rate/50,tail=37;

// The driver's FIFO holds the actual WAVEHDR pointers submitted by the helper.
// Wait supplies exactly one packet, except in the explicitly stalled cases.
struct Driver {
    Case scenario;
    Audio audio;
    Packet packet{};
    std::deque<WAVEHDR*> queue;
    ULONGLONG now{};
    unsigned opens{},prepared{},released{},starts{},waits{},frames{},resets{},closes{};
    bool allowed=true,contract=true;
    HANDLE event{};
    explicit Driver(Case s) : scenario(s) {
        if (s==Case::denied) allowed=false;
        if (s==Case::alreadyStopped) packet.stop=1;
    }
    MMRESULT open(HWAVEIN* device,UINT id,const WAVEFORMATEX* fmt,DWORD_PTR callback,DWORD_PTR instance,DWORD flags) {
        ++opens;
        event=reinterpret_cast<HANDLE>(callback);
        contract&=allowed && id==WAVE_MAPPER && event && !instance && flags==CALLBACK_EVENT &&
            fmt->wFormatTag==WAVE_FORMAT_PCM && fmt->nChannels==1 && fmt->nSamplesPerSec==speech::rate &&
            fmt->wBitsPerSample==16 && fmt->nBlockAlign==2 && fmt->nAvgBytesPerSec==speech::rate*2;
        if (scenario==Case::noDevice) return MMSYSERR_NODRIVER;
        *device=reinterpret_cast<HWAVEIN>(this);
        if (scenario==Case::revokeOpening) allowed=false;
        return MMSYSERR_NOERROR;
    }
    MMRESULT prepare(HWAVEIN,WAVEHDR* header,UINT bytes) {
        contract&=bytes==sizeof(WAVEHDR) && header->lpData && header->dwBufferLength==frame*2 &&
            !header->dwFlags;
        if (scenario==Case::prepareFailure && prepared==3) return MMSYSERR_ERROR;
        ++prepared;
        header->dwFlags=WHDR_PREPARED;
        return MMSYSERR_NOERROR;
    }
    MMRESULT add(HWAVEIN,WAVEHDR* header,UINT) {
        contract&=(header->dwFlags&WHDR_PREPARED) && !(header->dwFlags&WHDR_INQUEUE);
        if ((scenario==Case::queueFailure && prepared==4) || (scenario==Case::requeueFailure && starts))
            return MMSYSERR_ERROR;
        header->dwFlags=WHDR_PREPARED|WHDR_INQUEUE;
        header->dwBytesRecorded=0;
        queue.push_back(header);
        return MMSYSERR_NOERROR;
    }
    MMRESULT start(HWAVEIN) {
        contract&=allowed && queue.size()==16 && !starts;
        ++starts;
        return scenario==Case::startFailure ? MMSYSERR_ERROR : MMSYSERR_NOERROR;
    }
    WAVEHDR* supply(size_t samples) {
        if (queue.empty()) {contract=false;return nullptr;}
        auto header=queue.front();
        queue.pop_front();
        header->dwFlags=WHDR_DONE|WHDR_PREPARED;
        header->dwBytesRecorded=DWORD(samples*2);
        if (samples) {
            ++frames;
            auto data=reinterpret_cast<short*>(header->lpData);
            std::fill_n(data,samples,short(1000+frames));
        }
        return header;
    }
    DWORD wait(HANDLE h,DWORD timeout) {
        contract&=starts==1 && h==event && timeout<=20;
        if (++waits>2000 || scenario==Case::waitFailure) return WAIT_FAILED;
        if (scenario==Case::stalled) {now+=timeout;return WAIT_TIMEOUT;}
        now+=20;
        auto* packetHeader=supply(frame);
        if (!packetHeader) return WAIT_FAILED;
        if (scenario==Case::disconnected) packetHeader->dwBytesRecorded=0;
        if (scenario==Case::odd) --packetHeader->dwBytesRecorded;
        if (scenario==Case::oversize) packetHeader->dwBytesRecorded+=2;
        if (scenario==Case::revokeActive && waits==3) allowed=false;
        if (scenario==Case::cancel && waits==3) audio.cancelled=true;
        if (scenario==Case::revokeOnStop) {allowed=false;packet.stop=1;}
        if ((scenario==Case::release || scenario==Case::resetFailure) && waits==19) packet.stop=1;
        return WAIT_OBJECT_0;
    }
    MMRESULT reset(HWAVEIN) {
        ++resets;
        if (scenario==Case::resetFailure && resets==1) return MMSYSERR_ERROR;
        // On release the recorder returns one final, partially filled block,
        // then returns the rest with zero bytes. This crosses the ring wrap.
        if (starts && packet.stop && !queue.empty()) supply(tail);
        while (!queue.empty()) supply(0);
        return MMSYSERR_NOERROR;
    }
    MMRESULT unprepare(HWAVEIN,WAVEHDR* h,UINT) {
        contract&=(h->dwFlags&WHDR_PREPARED) && !(h->dwFlags&WHDR_INQUEUE);
        ++released;
        h->dwFlags=0;
        return MMSYSERR_NOERROR;
    }
    MMRESULT close(HWAVEIN) {
        contract&=queue.empty() && released==prepared && closes==0;
        ++closes;
        return MMSYSERR_NOERROR;
    }
};
Driver* driver=nullptr;
}

// Compile the real production loop against this driver only in this test.
// The binary deliberately does not link winmm or query microphone consent.
namespace mori::voice::wire {
bool testPermission() {return test::driver->allowed;}
}
#define permitted testPermission
#define waveInOpen test::driver->open
#define waveInPrepareHeader test::driver->prepare
#define waveInAddBuffer test::driver->add
#define waveInStart test::driver->start
#define waveInReset test::driver->reset
#define waveInUnprepareHeader test::driver->unprepare
#define waveInClose test::driver->close
#define GetTickCount64() (test::driver->now)
#define WaitForSingleObject test::driver->wait
#include "../tools/voice/capture.cpp"
#undef WaitForSingleObject
#undef GetTickCount64
#undef waveInClose
#undef waveInUnprepareHeader
#undef waveInReset
#undef waveInStart
#undef waveInAddBuffer
#undef waveInPrepareHeader
#undef waveInOpen
#undef permitted

namespace test {
void run(Case scenario,Error expected) {
    Driver d(scenario);
    driver=&d;
    auto status=speech::capture(d.audio,d.packet);
    driver=nullptr;
    if (status!=expected) std::printf("case %d: expected %ld, received %ld\n",int(scenario),long(expected),long(status));
    CHECK(status==expected);
    CHECK(d.contract);
    CHECK(d.prepared==d.released && d.queue.empty());
    CHECK(d.audio.count.load()<=speech::maxSamples);
    if (scenario==Case::denied || scenario==Case::alreadyStopped) {
        CHECK(!d.opens && !d.starts && !d.closes);
        return;
    }
    CHECK(d.opens==1 && d.closes==(scenario==Case::noDevice ? 0u : 1u));
    if (scenario==Case::release) {
        auto data=d.audio.prefix();
        CHECK(data.size()==19*frame+tail);
        bool ordered=true;
        for (size_t i=0;i<data.size();++i) ordered&=data[i]==float(1001+i/frame)/32768.f;
        CHECK(ordered && speech::audible(data));
        CHECK(d.waits==19);
    } else if (scenario==Case::maximum) {
        CHECK(d.audio.count.load()==speech::maxSamples && d.waits==speech::maxSamples/frame);
        CHECK(d.audio.prefix().back()==float(1000+speech::maxSamples/frame)/32768.f);
    } else if (scenario==Case::stalled) {
        CHECK(d.now>1500 && d.now<=1520);
    } else if (scenario==Case::revokeOpening) {
        CHECK(d.starts==0);
    } else if (scenario==Case::revokeActive) {
        CHECK(d.starts==1 && d.waits==5);
    } else if (scenario==Case::cancel) {
        CHECK(d.waits==3 && d.audio.count.load()==2*frame);
    }
}
}

int wmain() {
    using namespace test;
    run(Case::denied,Error::denied);
    run(Case::alreadyStopped,Error::silence);
    run(Case::release,Error::none);
    run(Case::cancel,Error::silence);
    for (auto scenario:{Case::revokeOpening,Case::revokeActive,Case::revokeOnStop}) run(scenario,Error::denied);
    for (auto scenario:{Case::noDevice,Case::prepareFailure,Case::queueFailure,Case::startFailure,
                        Case::requeueFailure,Case::resetFailure,Case::disconnected,Case::odd,
                        Case::oversize,Case::stalled,Case::waitFailure}) run(scenario,Error::capture);
    run(Case::release,Error::none);
    run(Case::maximum,Error::none);
    std::printf("Simulated WinMM capture: %d checks, %d failures\n",checks,errors);
    return errors ? 1 : 0;
}
