#include "speech.h"
#include <psapi.h>
#include <fcntl.h>
#include <io.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <thread>

namespace speech {
namespace {
using Clock=std::chrono::steady_clock;
double elapsed(Clock::time_point start) {
    return std::chrono::duration<double,std::milli>(Clock::now()-start).count();
}
std::string utf8(const std::wstring& s) {
    std::string out(4*s.size(),'\0');
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),int(s.size()),
                              out.data(),int(out.size()),nullptr,nullptr);
    out.resize(n);
    return out;
}
int fail(const char* code) {
    std::printf("E\t%s\n",code);
    return 1;
}

// Replay uses the same scheduling and abort path as microphone capture.
// Never mistake a transient hypothesis for a confirmed final result.
Hypothesis recognize(Audio& audio, Recognizer& model, auto partial) {
    size_t next=rate/5;
    while (!audio.done) {
        const auto prefix=audio.prefix();
        if (prefix.size()<next) {Sleep(8);continue;}
        next=prefix.size()+rate/10;
        if (!audible(prefix)) continue;
        auto part=model.decode(prefix,&audio.done);
        if (!audio.done && part.error==Error::none) {
            partial(part);
            next=prefix.size()+rate*3/4;
        }
    }
    if (audio.error!=Error::none) return {{},{},audio.error};
    if (!audible(audio.prefix())) return {{},{},Error::silence};
    return model.decode(audio.prefix(),nullptr);
}

// Explicit diagnostic only. Acquire the same device and release path used
// by Pad, never load a recognition model and disclose only the sample count.
int testInput() {
    Audio audio;
    wire::Packet packet{};
    std::jthread release([&]{
        const auto deadline=GetTickCount64()+3000;
        while (!audio.done && audio.count.load()<rate && GetTickCount64()<deadline) Sleep(5);
        InterlockedExchange(&packet.stop,1);
    });
    const auto error=capture(audio,packet);
    audio.done=true;
    if (error!=Error::none || !audio.count.load())
        return fail(error==Error::denied ? "permission" : "input");
    std::printf("Microphone opened and stopped. %llu samples discarded.\n",
                static_cast<unsigned long long>(audio.count.load()));
    return 0;
}

// Explicit developer mode only. Input and result use pipes, with no filenames,
// prompts, audio or transcription in process arguments, diagnostics or logs.
int benchmark(bool stream) {
    _setmode(_fileno(stdin),_O_BINARY);
    Audio audio;
    std::vector<short> samples(maxSamples+1);
    size_t bytes=std::fread(samples.data(),1,samples.size()*2,stdin);
    if (std::ferror(stdin) || !bytes || bytes%2 || bytes>maxSamples*2) return fail("audio");
    const auto start=Clock::now();
    Clock::time_point stop;
    std::jthread feed;
    if (stream) {
        feed=std::jthread([&](std::stop_token token) {
            for (size_t i=0;i<bytes/2 && !token.stop_requested();i+=rate/50) {
                size_t n=std::min(rate/50,bytes/2-i);
                std::this_thread::sleep_until(start+std::chrono::microseconds((i+n)*1000000/rate));
                audio.append({samples.data()+i,n});
            }
            stop=Clock::now();
            audio.done=true;
        });
    } else {
        audio.append({samples.data(),bytes/2});
        audio.done=true;
    }
    auto model=load();
    if (!model) return fail("pack");
    double loadMs=elapsed(start);
    double first=0;
    if (!stream) stop=Clock::now();
    auto result=recognize(audio,*model,[&](const Hypothesis&) {
        if (!first) first=elapsed(start);
    });
    double decodeMs=elapsed(stop);
    SecureZeroMemory(samples.data(),samples.size()*2);
    if (result.error!=Error::none) return fail(result.error==Error::silence ? "silence" : "inference");
    PROCESS_MEMORY_COUNTERS counters{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(),&counters,sizeof(counters))) return fail("metrics");
    const auto alternatives=std::count_if(result.hints.begin(),result.hints.end(),[](const auto& h){return h.units>0;});
    std::printf("H\t%u\t%u\n",unsigned(result.hints.size()),unsigned(alternatives));
    std::printf("B\t%s\t%.2f\n",model->backend(),first);
    std::printf("M\t%.2f\t%.2f\t%llu\t%llu\nF\t%s\t%s\n",loadMs,decodeMs,
                static_cast<unsigned long long>(counters.PeakWorkingSetSize/1024),
                static_cast<unsigned long long>(counters.PeakPagefileUsage/1024),
                utf8(result.language).c_str(),utf8(result.text).c_str());
    return 0;
}

void dictate(wire::Packet& packet) {
    Audio audio;
    std::jthread mic([&](std::stop_token){
        audio.error=capture(audio,packet);
        audio.done=true;
    });
    auto model=load();
    if (!model) {
        audio.cancelled=true;
        wire::publish(packet,true,{},{},Error::pack);
        return;
    }
    auto result=recognize(audio,*model,[&](const Hypothesis& part){
        wire::publish(packet,false,part.text,part.language);
    });
    wire::publish(packet,true,result.text,result.language,result.error,result.hints);
}

int live(const wchar_t* value) {
    wchar_t* end=nullptr;
    auto number=std::wcstoull(value,&end,10);
    if (!number || *end) return 2;
    auto mapping=reinterpret_cast<HANDLE>(number);
    auto packet=static_cast<wire::Packet*>(MapViewOfFile(mapping,FILE_MAP_WRITE,0,0,sizeof(wire::Packet)));
    if (!packet || packet->protocol!=wire::version) return 2;
    dictate(*packet);
    UnmapViewOfFile(packet);
    CloseHandle(mapping);
    return 0;
}
} // namespace
} // namespace speech

int wmain(int argc,wchar_t** argv) {
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
    if (argc==2 && std::wstring_view(argv[1])==L"--test-microphone") return speech::testInput();
    wchar_t path[2048];
    DWORD n=GetModuleFileNameW(nullptr,path,DWORD(std::size(path)));
    if (!n || n>=std::size(path)) return 2;
    auto slash=std::wcsrchr(path,L'\\');
    if (!slash) return 2;
    *slash=0;
    if (!SetCurrentDirectoryW(path)) return 2;
    for (auto file:{L"model.gguf",L"vad.gguf"}) {
        auto attr=GetFileAttributesW(file);
        if (attr==INVALID_FILE_ATTRIBUTES || attr&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)) return 2;
    }
    if (argc==2 && std::wstring_view(argv[1])==L"--pcm") return speech::benchmark(false);
    if (argc==2 && std::wstring_view(argv[1])==L"--stream-pcm") return speech::benchmark(true);
    if (argc==3 && std::wstring_view(argv[1])==L"--capture") return speech::live(argv[2]);
    return 2;
}
