#pragma once
#include "live.h"
#include "cases.h"
#include "metrics.h"
#include "draw.h"
#include "pad_voice.h"
#if MORI_WITH_LLM
#include "desk.h"
#include "trials.h"
#endif
#include <richedit.h>
#include <windowsx.h>
#include <deque>
#include <thread>
#include <utility>

namespace mori::play {
constexpr int header=65, firstEditor=5000, searchId=5020;
enum Page {
    Editor,Library,Performance,
#if MORI_WITH_LLM
    Lab,
#endif
    PageCount
};
enum Room {Multilingual,Chat,Proof,Code,Lookup,Personal,Protection,Experiment,RoomCount};
struct Sample {View title,raw;};
struct Environment {
    Icon icon; View name, title, description;
    Mode mode; View left, selected, right;
    Sample examples[3];
};
extern const Environment rooms[RoomCount];
constexpr View modeNames[]={L"Writing",L"Chat",L"Code",L"Incognito",L"Passthrough"};
constexpr View chineseNames[]={L"Simplified Chinese",L"Traditional (Taiwan)",L"Traditional (Hong Kong)"};
constexpr int chineseIndex(const Options& o) {return !o.traditional ? 0 : o.hongKong ? 2 : 1;}
constexpr void setChinese(Options& o,int index) {
    o.traditional=index!=0;
    o.hongKong=index==2;
}
constexpr View policyNames[]={L"Text field",L"Game",L"UI-less",L"Sensitive",L"Read only",L"Disabled"};
constexpr Policy guards[]={{},{true},{false,true},{false,false,true},{false,false,false,true},{false,false,false,false,true}};
enum Command {
    Help=1,Reset,Clear,Word,SwitchMode,SwitchGuard,Forget,AcceptGhost,Rank,
    SeeCases,NewCase,CopyCase,OpenLive,RunAll,RunOne,RunFilter,SaveCases,Failures,ClearSearch,
    StartBench,SaveBench,PlayTrace,PrevTrace,NextTrace,StepTrace,SkipEnd,StopBatch,Compare,FullTrace,
#if MORI_WITH_LLM
    AssistanceSettings,Continuation,RunTrial,RunTrials,RunPeople,TrialDelay,TrialBackend,SaveTrials,TrialDetails,TrialId=400,
#endif
    VoiceStart=41,VoiceStop,VoiceDiscard,VoiceInsert,VoiceChoices,VoiceSpell,VoiceSetup,
    Nav=50,EnvironmentId=60,Option=80,ChineseOutput=Option+1,ZhuyinInput=Option+4,SampleId=90,Tool=100,Inspector=110,ChoiceId=120,
    GroupId=200,MetricId=300,CaseId=1000
};
struct Target {int id; Box box;};
struct Activity {Text action; double us;};
struct State {
    win::PadVoice speech;
    bool voiceReady=false,previewComposing=false;
    std::unique_ptr<Live> host;
    bool semantic=true;
    Mode resume=Mode::writing;
    std::deque<Activity> history;
    uint64_t lastGeneration=0;
};
struct Task {
    std::atomic_bool cancel=false, done=false;
    std::atomic_int progress=0;
    Report result;
    std::thread worker;
    explicit Task(const Lexicon& lex):worker([this,&lex]{
        try {result=benchmark(lex,cancel,progress);}
        catch (...) {result.cancelled=true;}
        done=true;
    }) {}
    ~Task(){cancel=true;if(worker.joinable()) worker.join();}
};
Text num(double value,int digits=1);
Text visible(View value);
Text getText(HWND field);
bool makeCase(HWND parent,Case& item);
bool makeWord(HWND parent,Live& live);
Text compareText(const Lexicon&, const Case&);
void compareDialog(HWND owner,const Lexicon&,const Case&);
Text traceText(const Case&,const Result&);
void traceDialog(HWND owner,const Case&,const Result&);
#if MORI_WITH_LLM
void trialDialog(HWND owner,View info);
#endif
bool saveReport(HWND owner,View file,const std::string& utf8);
int guardIndex(Policy);
struct Scroll {
    Box area{}, thumb{};
    int top=0,max=0;
    void clamp(){top=std::clamp(top,0,max);}
    void ensure(int value,int rows){
        if (value<top) top=value;
        if (value>=top+rows) top=value-rows+1;
        clamp();
    }
};
class App {
    Lexicon lex;
    HWND window{},search{};
    Fonts fonts;
    int w=0,h=0,side=0,gap=0,pad=0,rx=0,mx=0,mw=0,iy=0,editorBottom=0,split=0;
    int rowHeight=0,listRows=0,sideRows=0;
    bool initialized=false, testing=false, voiceEnter=false;
    Page page=Editor;
    int room=Multilingual,inspect=0,highlight=0,pressed=0,focusItem=0;
    struct DisplayedPanel {
        int room=-1;
        uint64_t generation=0,stamp=0;
        bool operator==(const DisplayedPanel&) const=default;
    } drawnPanel,pressedPanel;
    std::array<State,RoomCount> states;
    std::vector<Target> targets;
    Scroll rows,groups,options,benchRows;
    Scroll* drag=nullptr;
    int dragOffset=0;
    std::vector<Case> data;
    std::vector<std::optional<Result>> results;
    std::vector<Text> categories;
    std::vector<int> filtered,queued;
    int category=0,current=0,step=0;
    bool onlyFailures=false,playing=false;
    size_t cursor=0;
    std::unique_ptr<Task> job;
    Report report;
    int metric=0;
#if MORI_WITH_LLM
    win::Desk desk;
    Scroll trialRows;
    int trial=0,delay=0,watched=-1;
    bool useModel=false,hasModel=false;
    std::vector<std::optional<TrialResult>> trials{trialCases().size()};
    std::unique_ptr<TrialTask> labJob;
#endif
    Text status;
    int polls=0;
    Box editorRect{},searchRect{};
    Live& live(){return *states[room].host;}
    win::PadVoice& speech(){return states[room].speech;}
    bool voiceAllowed();
    void initVoice(int);
    void resetVoice(int);
    void voiceLayout();
    void voiceCommand(int,bool hold=false);
    bool voiceKey(const MSG&);
    void voiceTick();
    void drawVoice(Canvas&,int);
    static LRESULT CALLBACK voiceProc(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
    void draw(Canvas&);
    void drawEditor(Canvas&);
    void detail(Canvas&);
    void library(Canvas&);
    void performance(Canvas&);
#if MORI_WITH_LLM
    void lab(Canvas&);
    void labCommand(int);
    void labTick();
    void labPainted();
    bool paintingTrial=false;
    void ask(Key);
    void closeDesk(){desk.close();}
#else
    void closeDesk(){}
#endif
    void track(int id,Box b){targets.push_back({id,b});}
    bool hot(int id) const {return id && (id==highlight || id==focusItem);}
    void button(Canvas&,Box,int,View,Icon,bool accent=false,bool plain=false);
    void scrollbar(Canvas&,Scroll&,int count,int size);
    void pill(Canvas&,Box,View,Color fg=teal,Color bg=mint);
    void layout();
    void showChildren();
    void focus();
    void repaint(){InvalidateRect(window,nullptr,FALSE);}
    void render(HDC dc);
    int hit(int x,int y) const;
    void remember();
    void message(Text);
    void initRoom(int);
    void selectRoom(int);
    void navigate(Page);
    void setPolicy(int id);
    void doSample(int);
    void replay(const Case&);
    void command(int);
    void setupGroups();
    void filter(bool preserve=false);
    void choose(int id);
    void startRun(bool all);
    void advanceRun();
    void traceTo(int index);
    void runCurrent();
    void showMenu(int command);
    void startBench();
    void tick();
    bool keydown(const MSG&);
    LRESULT process(UINT,WPARAM,LPARAM);
    bool init();
public:
    App(const Lexicon& l,bool test):lex(l),testing(test),data(cases()),results(data.size()) {}
    static LRESULT CALLBACK proc(HWND,UINT,WPARAM,LPARAM);
    int loop();
    int test();
    friend struct Preview;
};
}
