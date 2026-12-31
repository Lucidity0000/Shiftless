#include "voice_client.h"
#include "pad_voice.h"
#include "../tools/voice/speech.h"
#include <fcntl.h>
#include <io.h>
#include <array>
#include <cstdio>

using namespace mori;
using namespace mori::voice;
namespace {
int failures=0;
#define CHECK(x) do { if (!(x)) { ++failures; std::printf("Voice transport check failed at %d\n",__LINE__); } } while(false)

// The child is a copy of this test, isolated under voice-fixture/. It has
// no recognizer. No test path calls capture() or needs a microphone.
int child(const wchar_t* value) {
    HANDLE mapping=reinterpret_cast<HANDLE>(std::wcstoull(value,nullptr,10));
    auto p=static_cast<wire::Packet*>(MapViewOfFile(mapping,FILE_MAP_WRITE,0,0,sizeof(wire::Packet)));
    if (!p || p->protocol!=wire::version) return 2;
    wire::publish(*p,false,L"first",L"en");
    const auto until=GetTickCount64()+5000;
    while (!wire::signalled(p->stop) && GetTickCount64()<until) Sleep(1);
    if (!wire::signalled(p->stop)) return 3;
    wire::Candidate candidate{3,8,4,0.54f,L"form"};
    wire::publish(*p,true,L"この function は asynchronous です。",L"ja",wire::Error::none,{&candidate,1});
    wire::publish(*p,true,L"duplicate",L"en");
    UnmapViewOfFile(p);
    CloseHandle(mapping);
    return 0;
}

auto receive(Client& client) {
    const auto until=GetTickCount64()+5000;
    std::optional<Result> r;
    do {
        r=client.poll();
        if (!r) Sleep(2);
    } while (!r && GetTickCount64()<until);
    return r;
}

int preview() {
    _setmode(_fileno(stdin),_O_BINARY);
    Text text(wire::maxUnits+1,0);
    text.resize(std::fread(text.data(),sizeof(wchar_t),text.size(),stdin));
    if (text.empty() || text.size()>wire::maxUnits || !LoadLibraryW(L"Msftedit.dll")) return 1;
    HWND parent=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,500,200,nullptr,nullptr,nullptr,nullptr);
    HWND editor=CreateWindowW(MSFTEDIT_CLASS,L"old",WS_CHILD|ES_MULTILINE,0,0,400,100,parent,nullptr,nullptr,nullptr);
    if (!parent || !editor) return 2;
    Lexicon lex(nullptr,0);
    Session session(lex);
    win::PadVoice pad;
    pad.init(parent,editor,true);
    // Exercise Select All, including its implicit final paragraph mark.
    SendMessageW(editor,EM_SETSEL,0,-1);
    if (!pad.start(false,false).empty()) return 3;
    pad.stop();
    auto read=[&](HWND hwnd) {
        Text out(wire::maxUnits+1,0);
        out.resize(GetWindowTextW(hwnd,out.data(),int(out.size())));
        return out;
    };
    if (!pad.receive(session,Kind::final,text).empty() || !pad.reviewing() || read(editor)!=L"old") return 4;
    const auto pending=read(pad.preview);
    if (pending.empty() || !pad.commit() || read(editor)!=pending || pad.commit()) return 5;
    if (!SendMessageW(editor,EM_UNDO,0,0) || read(editor)!=L"old") return 6;
    DestroyWindow(parent);
    return 0;
}
} // namespace

int wmain(int argc,wchar_t** argv) {
    if (argc==2 && View(argv[1])==L"--preview") return preview();
    if (argc==3 && (View(argv[1])==L"--capture" || View(argv[1])==L"--fixture")) return child(argv[2]);
    const std::vector<Hint> hints{{0,4,L"Meet",.55f},{8,5,L"write",.51f}};
    const auto shifted=remapHints(L"Meat is right.",L"Meeting is right.",hints);
    CHECK(shifted.size()==1 && shifted[0].start==11 && shifted[0].alternative==L"write");
    CHECK(remapHints(L"Meat is right.",L"Meats is righty.",hints).empty());
    CHECK(remapHints(L"Meat is right.",L"",hints).empty());
    CHECK(remapHints(L"Meat is right.",L"Meat is right.",hints).size()==2);
    CHECK(remapHints(L"Meat",L"Meat",{{size_t(-1),3,L"",.7f}}).empty());
    CHECK(!packs().empty());
    Client unsafe;
    CHECK(!unsafe.start(nullptr,L"..\\voice") && !unsafe.start(nullptr,L"D:\\pack") && !unsafe.start(nullptr,L".."));
    speech::Audio clip;
    std::array<short,1600> samples{};
    samples[0]=32767;
    clip.append(samples);
    CHECK(!speech::audible(clip.prefix()));
    samples.fill(-32);
    clip.append(samples);
    CHECK(speech::audible(clip.prefix()));
    CHECK(clip.prefix().back()==-32/32768.f);
    for (int i=0;i<400;++i) clip.append(samples);
    CHECK(clip.prefix().size()==speech::maxSamples);

    wire::Packet packet{};
    wire::publish(packet,false,L"first",L"en");
    wire::publish(packet,false,L"later",L"zh");
    CHECK(wire::signalled(packet.partialReady) && View(packet.partial.text,packet.partial.units)==L"first");
    InterlockedExchange(&packet.partialReady,0);
    InterlockedExchange(&packet.stop,1);
    wire::publish(packet,false,L"stale",L"ja");
    CHECK(!wire::signalled(packet.partialReady));
    wire::publish(packet,true,Text(wire::maxUnits+1,L'a'),L"en");
    CHECK(wire::signalled(packet.finalReady) && packet.final.error==wire::Error::inference && !packet.final.units);

    Client client;
    CHECK(!client.poll());
    if (!permitted()) {
        CHECK(!client.start());
        std::puts("Windows microphone privacy gate denied launch.");
        return failures!=0;
    }
    for (int i=0;i<3;++i) {
        if (!client.start()) {std::puts("Fixture launch failed");return 1;}
        auto partial=receive(client);
        CHECK(partial && partial->kind==Kind::partial && partial->text==L"first");
        if (!i) {
            client.stop();
            client.cancel();
            CHECK(!client.poll());
        } else if (i==2) {
            // start() above also discarded the preceding unfinished request.
            client.stop();
            client.stop();
            auto last=receive(client);
            CHECK(last && last->kind==Kind::final && last->language==L"ja" &&
                  last->text==L"この function は asynchronous です。");
            CHECK(last && last->hints.size()==1 && last->hints.front().alternative==L"form" &&
                  last->hints.front().start==3 && last->hints.front().length==8);
            CHECK(!client.poll());
        }
    }
    return failures!=0;
}
