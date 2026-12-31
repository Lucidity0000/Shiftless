#define MORI_DESK_RESOURCE
#include "app.h"
namespace mori::play {
bool checkForms(HWND owner,Live& editor);
int App::test() {
    // Drive the same command routes and drawing code as the visible window.
    if(!testing || data.empty() || categories.size()<10) return 10;
    if(!checkForms(window,live())) return 29;
    auto redraw=[&]{
        auto dc=GetDC(window);auto offscreen=CreateCompatibleDC(dc);
        auto b=CreateCompatibleBitmap(dc,fonts.px(w),fonts.px(h));
        auto old=SelectObject(offscreen,b);render(offscreen);
        SelectObject(offscreen,old);DeleteObject(b);DeleteDC(offscreen);ReleaseDC(window,dc);
    };
    auto click=[&](int id) {
        redraw();
        for(auto t:targets) if (t.id==id) {
            auto pt=MAKELPARAM(fonts.px(t.box.x+t.box.w/2),fonts.px(t.box.y+t.box.h/2));
            SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,pt);
            SendMessageW(window,WM_LBUTTONUP,0,pt);return true;
        }
        return false;
    };
    // The hidden controller never opens a helper or a microphone. Keep the
    // actual controls, notifications, session bridge and native undo stack.
    auto receive=[&](voice::Kind kind,View text) {
        if (!speech().receive(live().session_,kind,text,L"en").empty()) return false;
        voiceLayout();
        return true;
    };
    auto key=[&](HWND child,UINT msg,WPARAM vk,LPARAM flags=0) {
        MSG input{};
        input.hwnd=child;input.message=msg;input.wParam=vk;input.lParam=flags;
        return keydown(input);
    };
    auto& v=speech();
    if (v.profile.application()!=L"shiftlessplayground.exe" || !v.profile.aliases().empty() ||
        v.profile.learning || v.profile.shortcutEnabled) return 80;
    live().reset({},{},L"Hello ",L"team",L"!");
    auto editor=live().hwnd();
    v.profile.learning=true;
    if (!click(VoiceStart) || !v.recording() || !receive(voice::Kind::partial,L"partial sample") ||
        !v.status().ends_with(L"partial sample") || live().snapshot().selected!=L"team") return 81;
    if (!click(VoiceStop) || v.recording() || !receive(voice::Kind::final,L"May") ||
        !v.reviewing() || v.transcript()!=L"May" || getText(editor)!=L"Hello team!") return 82;
    SetWindowTextW(v.preview,L"Mae");
    if (!receive(voice::Kind::final,L"duplicate") || !click(VoiceInsert) || v.active() ||
        getText(editor)!=L"Hello Mae!" || live().snapshot().position!=10 ||
        !getText(v.preview).empty() || v.profile.preferences().size()!=1) return 83;
    remember();
    for (const auto& event:states[room].history)
        for (const auto* word:{L"partial sample",L"May",L"Mae",L"duplicate"})
            if (event.action.find(word)!=Text::npos) return 84;
    if (!SendMessageW(editor,EM_UNDO,0,0) || getText(editor)!=L"Hello team!" ||
        !v.profile.preferences().empty() || SendMessageW(editor,EM_CANUNDO,0,0)) return 85;
    if (!click(VoiceStart) || !receive(voice::Kind::partial,L"discard") || !click(VoiceDiscard) ||
        !receive(voice::Kind::final,L"late") || v.active() || !getText(v.preview).empty()) return 86;
    if (!click(VoiceStart) || !receive(voice::Kind::final,L"new")) return 87;
    SendMessageW(editor,EM_SETSEL,0,1);
    SendMessageW(editor,EM_SETSEL,6,10);
    if (v.active() || !getText(v.preview).empty() || getText(editor)!=L"Hello team!") return 88;
    if (!click(VoiceStart) || !receive(voice::Kind::final,L"move")) return 89;
    if (!click(EnvironmentId+int(Chat)) || v.active() || speech().profile.learning) return 90;
    selectRoom(Multilingual);
    if (!speech().profile.learning || getText(editor)!=L"Hello team!") return 91;
    if (!click(VoiceStart)) return 92;
    SendMessageW(editor,WM_CHAR,L'X',1);
    if (v.active() || getText(editor)!=L"Hello X!") return 93;
    if (!click(VoiceStart)) return 94;
    SendMessageW(editor,EM_SETREADONLY,TRUE,0);
    if (v.active() || !receive(voice::Kind::final,L"late") || getText(editor)!=L"Hello X!") return 95;
    for (auto mode:{Mode::literal,Mode::incognito}) {
        live().reset({mode},{},L"sample");
        command(VoiceStart);
        if (v.active() || click(VoiceStart) || click(VoiceSetup) || click(VoiceSpell)) return 96;
    }
    if (!click(Reset) || v.profile.learning) return 97;
    live().reset({},{},L"Hello ",L"May",L"!");
    if (!click(VoiceSpell) || !v.spelling() || !click(VoiceStop) ||
        !receive(voice::Kind::final,L"M A E") || v.transcript()!=L"Mae") return 98;
    if (!key(v.preview,WM_KEYDOWN,VK_RETURN) ||
        !key(editor,WM_KEYDOWN,VK_RETURN,1L<<30) || getText(editor)!=L"Hello Mae!") return 99;
    key(editor,WM_KEYUP,VK_RETURN);
    live().reset({},{},L"");
    if (!v.profile.setAlias(L"shift less",L"Shiftless",Mode::writing,v.profile.application())) return 100;
    v.profile.shortcutEnabled=true;
    voiceCommand(VoiceStart,true);
    if (!v.holding() || !key(editor,WM_KEYUP,v.profile.shortcut) || v.recording() ||
        !receive(voice::Kind::final,L"shift less") || v.transcript()!=L"Shiftless.") return 101;
    SendMessageW(v.preview,EM_SETSEL,0,9);
    if (!v.respell() || !key(editor,WM_KEYDOWN,VK_ESCAPE) ||
        v.transcript()!=L"Shiftless." || !key(v.preview,WM_KEYDOWN,VK_ESCAPE) ||
        v.active() || !getText(editor).empty()) return 102;
    v.profile.insertOnRelease=true;
    if (!click(VoiceStart) || !click(VoiceStop) || !receive(voice::Kind::final,L"looks good")) return 103;
    voiceTick();
    if (v.active() || getText(editor)!=L"Looks good." || !click(Reset) || !v.profile.aliases().empty()) return 104;
    if (!click(Clear) || !click(SampleId) || getText(live().hwnd())!=L"Hello こんにちは、你好！") return 11;
    if (!click(SampleId+1) || !getText(live().hwnd()).ends_with(L"I think 我们可以。")) return 25;
    if (!click(Clear) || !click(ZhuyinInput) || !live().options().zhuyin || !click(SampleId) ||
        getText(live().hwnd())!=L"Hello こんにちは、你好！") return 30;
    if (!click(Clear) || !click(SampleId+1) || getText(live().hwnd())!=L"你好" ||
        !click(ZhuyinInput) || live().options().zhuyin) return 31;
    for (int script=1;script<=2;++script) {
        auto o=live().options();
        setChinese(o,script);
        live().configure(o,live().policy(),states[room].semantic);
        if (!click(Clear) || !click(SampleId+1) ||
            getText(live().hwnd())!=(script==1 ? L"裡面" : L"裏面")) return 35;
    }
    if (!click(Reset) || live().options().traditional || live().options().hongKong) return 36;
    if (!click(Clear) || !click(SampleId)) return 26;
    if (!click(EnvironmentId+int(Lookup)) || !click(ChoiceId) || getText(live().hwnd()).find(L"友達")==Text::npos) return 12;
    if (!click(EnvironmentId) || getText(live().hwnd())!=L"Hello こんにちは、你好！") return 13;
#if MORI_WITH_LLM
    Options automatic;
    automatic.assist.enabled=true;automatic.assist.manual=false;
    for (int tab=0;tab<3;++tab) {
        live().reset(automatic,{},L"Please send",{},L" the file.");
        if (live().panel().ghost.empty()) live().rank();
        if (!click(Inspector+tab) || !click(AcceptGhost) ||
            getText(live().hwnd())!=L"Please send me the file.") return 61+tab;
    }
    for (bool repaint:{false,true}) {
        live().reset(automatic,{},L"Please send",{},L" the file.");
        live().rank();redraw();
        auto row=std::find_if(targets.begin(),targets.end(),[](auto& t){return t.id==AcceptGhost;});
        if (row==targets.end()) return 64;
        auto pt=MAKELPARAM(fonts.px(row->box.x+3),fonts.px(row->box.y+3));
        SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,pt);
        live().reset(automatic,{},L"Thank you",{},L" your time.");
        live().rank();
        if (repaint) redraw();
        SendMessageW(window,WM_LBUTTONUP,0,pt);
        if (getText(live().hwnd())!=L"Thank you your time." || live().panel().ghost!=L" for") return 65;
        if (!click(AcceptGhost) || getText(live().hwnd())!=L"Thank you for your time.") return 66;
    }
    command(Reset);
#endif
    for(int i=1;i<int(RoomCount);++i) {
        selectRoom(i);if (room!=i) return 14;
        for(int j=0;j<3;++j) {command(Inspector+j);redraw();}
    }
    selectRoom(Protection);
    for (int i=1;i<6;++i) {
        setPolicy(i);command(SampleId);command(VoiceStart);
        if (live().snapshot().position || live().panel().visible() || speech().active() ||
            click(VoiceStart) || click(VoiceSetup) || click(VoiceSpell)) return 15;
    }
    if (!click(Nav+int(Library)) || page!=Library || !click(RunAll)) return 16;
    while(!queued.empty()) advanceRun();
    for (const auto& result:results) if(!result || !result->passed) return 17;
    auto summary=compareText(lex,data[0]);
    if(summary.find(L"Hello こんにちは、你好！")==Text::npos || summary.find(L"Passthrough")==Text::npos) return 27;
    if(summary.find(L"Zhuyin input")==Text::npos) return 32;
    Case region{L"Traditional",L"Spelling",L"",L"",L"",L"",L"limian{Space}",L"裏面"};
    setChinese(region.options,2);
    auto regional=compareText(lex,region);
    for (const auto name:chineseNames) if (regional.find(name)==Text::npos) return 33;
    if (regional.find(L"裡面")==Text::npos || regional.find(L"裏面")==Text::npos) return 34;
    for(const auto& sample:data) if (sample.policy.sensitive &&
        compareText(lex,sample).find(sample.keys)!=Text::npos) return 28;
    for (size_t i=0;i<data.size();++i) if (data[i].redacted() &&
        traceText(data[i],*results[i])!=L"Full trace unavailable for this case.") return 74;
    if (!click(PrevTrace) || step+1!=int(results[0]->steps.size())) return 18;
    SetWindowTextW(search,L"Three languages, one line");
    if (filtered.size()!=1 || current!=0) return 19;
    if (!click(OpenLive) || room!=Experiment || getText(live().hwnd())!=data[0].expected) return 20;
    navigate(Library);SetWindowTextW(search,L"Update the context");
    if (filtered.size()!=1 || current<0 || !results[current] || !click(RunOne)) return 75;
    auto detail=traceText(data[current],*results[current]);
    if (detail.find(L"┃[sushi] hashi")==Text::npos || detail.find(L"箸")==Text::npos ||
        detail.find(L"river 橋┃")==Text::npos || !click(OpenLive) ||
        getText(live().hwnd())!=L"river 橋") return 76;
    navigate(Library);SetWindowTextW(search,L"");
    if (!click(Failures) || !filtered.empty() || !click(Failures) || filtered.size()!=data.size()) return 21;
    auto people=std::find(categories.begin(),categories.end(),L"People");
    if (people==categories.end()) return 69;
    const int group=int(people-categories.begin());
    groups.ensure(group,sideRows);
    if (!click(GroupId+group) || filtered.size()!=15 || !click(RunFilter)) return 70;
    while (!queued.empty()) advanceRun();
    for (int i:filtered) if (data[i].group!=L"People" || !results[i] || !results[i]->passed) return 71;
    // Exercise a scrolled group, a four-digit case ID and a query that
    // matches only the initial selection, which is gone after playback.
    const auto limits=std::find(categories.begin(),categories.end(),L"Text limits");
    if (limits==categories.end()) return 72;
    const int limitGroup=int(limits-categories.begin());
    groups.ensure(limitGroup,sideRows);
    if (!click(GroupId+limitGroup) || filtered.empty()) return 72;
    SetWindowTextW(search,L"🇹🇼");
    if (filtered.size()!=1 || data[filtered.front()].selected!=L"🇹🇼" ||
        !click(CaseId+filtered.front()) || !click(RunOne) ||
        !results[current] || !results[current]->passed) return 73;
    SetWindowTextW(search,L"");
    category=0;groups.top=0;filter();
    Case bad{L"Custom",L"Intentional mismatch",L"",L"",L"",L"",L"nihao!",L"unexpected"};
    data.push_back(bad);results.emplace_back();setupGroups();filter();choose(int(data.size())-1);runCurrent();
    if (!click(Failures) || filtered.size()!=1 || !results.back() || results.back()->passed) return 22;
    if (!click(Nav+int(Performance)) || !click(StartBench)) return 23;
    while(job) {Sleep(5);tick();}
    if(report.rows.size()!=9) return 24;
    redraw();
#if MORI_WITH_LLM
    if (!click(Nav+int(Lab)) || page!=Lab || !click(TrialDelay) || !delay || !click(RunTrial)) return 37;
    while (labJob) {Sleep(5);tick();}
    if (!trials.front() || !trials.front()->passed || trials.front()->delayMs!=100 || trials.front()->proposal!=L"箸") return 38;
    if (!click(TrialId+1) || trial!=1 || !click(RunTrials) || !click(RunTrials)) return 39;
    while (labJob) {Sleep(5);tick();}
    delay=0;
    if (!click(RunPeople) || trial!=int(peopleTrialStart()) || !labJob ||
        labJob->first!=trial || labJob->end!=int(trials.size())) return 67;
    while (labJob) {Sleep(5);tick();}
    for (size_t i=peopleTrialStart();i<trials.size();++i)
        if (!trials[i] || !trials[i]->passed) return 68;
    if (!click(Nav+int(Editor)) || page!=Editor || live().options().assist.enabled) return 40;
    if (!click(AssistanceSettings) || !desk.hwnd()) return 41;
    CheckDlgButton(desk.hwnd(),IDC_MASTER,BST_CHECKED);
    SendMessageW(desk.hwnd(),WM_COMMAND,MAKEWPARAM(IDC_MASTER,BN_CLICKED),0);
    if (!live().options().assist.enabled || live().options().shared || live().options().remember) return 42;
    desk.close();
    if (!click(Tool+3) || !desk.hwnd()) return 43;
    SendMessageW(live().hwnd(),EM_REPLACESEL,TRUE,LPARAM(L"Different document"));
    if (desk.hwnd()) return 44;
    if (!click(EnvironmentId+int(Protection)) || live().options().assist.enabled || click(AssistanceSettings)) return 45;
#else
    if (click(Nav+3) || !click(Nav+int(Editor)) || page!=Editor) return 46;
    if (!click(EnvironmentId+int(Lookup)) || !click(Reset) || !click(Tool+2) ||
        !click(ChoiceId) || getText(live().hwnd()).find(L"友達")==Text::npos) return 47;
#endif
    redraw();
    return 0;
}
}
