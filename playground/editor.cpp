#include "app.h"

namespace mori::play {
const Environment rooms[]={
    {Icon::globe,L"Mixed languages",L"Mixed languages",L"Combine English, Japanese romaji and Chinese Pinyin in one document.",
     Mode::writing,L"Hello こんにちは、你好！\r今日はいい天気ですね。\r我们今天去北京。\rsushi hashi",L"",L"",
     {{L"Three languages",L"Hello konnichiwa,nihao!"},{L"Spaced Pinyin",L"I think women keyi."},{L"Japanese particles",L"watashi wa gakusei desu."}}},
    {Icon::chat,L"Chat",L"Chat & completions",L"Try quick replies. Press Tab to accept a gray continuation.",
     Mode::chat,L"Can you send the report?\rThe report is ready. Please send",L"",L"",
     {{L"Quick response",L"on my"},{L"Change the context",L"For the website, please send"},{L"Japanese greeting",L"お疲れ様"}}},
    {Icon::document,L"Proofreading",L"Proofreading",L"Check the line or select a passage and press F9. Choose a rewrite to apply it.",
     Mode::writing,L"she go to a office in order to work",L"",L"",
     {{L"Undo a correction",L"teh{Space}{Backspace}{Space}teh."},{L"Article & agreement",L"they is at a office{F9}"},{L"Chinese grammar",L"他们跑的很快{F9}"}}},
    {Icon::code,L"Code & symbols",L"Code & symbols",L"Code mode leaves text literal. Switch to Writing to expand math commands.",
     Mode::code,L"const greeting = 'nihao';\rconst url = 'https://example.com/teh';\r\r",L"",L"",
     {{L"Technical tokens",L"git checkout my_teh"},{L"Math notation",L"x^2 + y^2 = z^2 "},{L"Greek symbols",L"\\alpha \\pi \\neq "}}},
    {Icon::book,L"Word lookup",L"Lookup & rescue",L"Select a word or place the caret after it. Try F6, F7 or F8.",
     Mode::writing,L"Look up a ",L"friend",L" in another language.",
     {{L"Synonyms",L"fast{F7}"},{L"Recover a layout",L"руддщ{F6}"},{L"Translate a reading",L"電腦{F8}"}}},
    {Icon::person,L"Personalization",L"Personalization",L"Use F2 to add a shortcut. Choose a reading and try it again to test learning.",
     Mode::writing,L"hashi",L"",L"",
     {{L"Choose chopsticks",L"hashi{Pick:箸}"},{L"Check the next ranking",L"hashi"},{L"Add an expansion",L"{Word:myname=山田}myname!"}}},
    {Icon::shield,L"Safety checks",L"Safety checks",L"Simulate an app or field gate. Use made-up text only. No real passwords.",
     Mode::writing,L"nihao teh (",L"",L"",
     {{L"Phonetic input",L"nihao "},{L"Spelling",L"teh "},{L"Delimiters",L"(test)"}}},
    {Icon::layers,L"Replay editor",L"Replay editor",L"Open a scenario here to try its result in a real RichEdit field.",
     Mode::writing,L"",L"",L"",
     {{L"Auto pairing",L"(hello)"},{L"Japanese rescue",L"くいりりら{F6}"},{L"Phrase completion",L"thank you{Tab}"}}}
};
static Sample sampleFor(int room,int index,const Options& options) {
    if (room==Multilingual && index==1 && options.traditional)
        return {L"Regional spelling",options.zhuyin ? L"ㄌㄧˇㄇㄧㄢˋ{Space}" : L"limian{Space}"};
    if (options.zhuyin) {
        if (room==Multilingual && index==0) return {L"Three languages",L"Hello konnichiwa,su3cl3!"};
        if ((room==Multilingual && index==1) || (room==Protection && index==0))
            return {L"Zhuyin keys",L"su3cl3{Space}"};
    }
    return rooms[room].examples[index];
}
void App::initRoom(int i) {
    auto& state=states[i];auto& preset=rooms[i];
    if (!state.host) {
        auto ptr=std::make_unique<Live>(lex);
        if (!ptr->create(window,firstEditor+i)) return;
        SendMessageW(ptr->hwnd(),EM_SETBKGNDCOLOR,0,rgb(white));
        state.host=std::move(ptr);
        initVoice(i);
    }
    resetVoice(i);
    state.history.clear();state.lastGeneration=0;state.resume=preset.mode;
    auto policy=i==Protection ? guards[1] : Policy{};
    if (!state.semantic) state.host->configure({preset.mode},policy,true);
    state.semantic=true;
    state.host->reset({preset.mode},policy,preset.left,preset.selected,preset.right);
    if (i==Lookup) state.host->key({Key::translate});
    if (i==Proof) state.host->key({Key::review});
}
void App::selectRoom(int i) {
    speech().cancel();
    closeDesk();
    live().clearPending();
    if (!states[i].host) initRoom(i);
    if (!states[i].host) {message(L"Could not create the editor.");return;}
    room=i;inspect=0;options.top=0;navigate(Editor);
}
#if MORI_WITH_LLM
void App::ask(Key key) {
    auto& host=live();
    if (!host.allowed()) {message(L"Assistance is paused for this field.");return;}
    auto snapshot=std::make_shared<WindowText>();
    if (key!=Key::cancel && !win::Desk::snapshot(host.hwnd(),*snapshot)) {
        message(L"Select up to 4,096 UTF-16 units for assistance.");return;
    }
    auto marker=key==Key::review ? host.review_.preview(host.session_,snapshot->view()) : std::nullopt;
    host.clearPending();
    auto apply=[this,id=room,snapshot](const Edit& edit) {
        if (page!=Editor || id!=room || !live().allowed() || !live().options().assist.enabled) return;
        auto& host=live();
        host.changing_=true;
        const bool applied=win::Desk::replace(host.hwnd(),*snapshot,edit);
        host.changing_=false;
        host.blur();host.refresh();focus();
        if (!applied) message(L"The document changed. Request a new preview.");
    };
    auto settings=[this,id=room] {
        if (page!=Editor || id!=room) return;
        auto& host=live();
        if (host.options().assist.enabled) hasModel=assist::available() || assist::typingAvailable();
        host.clearPending();host.refresh();repaint();
    };
    auto expand=[this,id=room,snapshot](WindowText& out) {
        if (id!=room || page!=Editor || !live().allowed() || !win::Desk::expanded(live().hwnd(),out)) return false;
        *snapshot=out;
        return true;
    };
    if (!desk.open(window,host.session_,*snapshot,key,std::move(apply),settings,expand,{},std::move(marker)))
        message(L"Could not open assistance. Shift+F6–F9 opens the regular tools.");
}
#endif
void App::remember() {
    auto& state=states[room];auto& host=live();
    if (!host.policy().allows() || host.options().mode==Mode::literal ||
        host.options().mode==Mode::incognito) {state.history.clear();return;}
    if (state.lastGeneration!=host.panel().generation || state.history.empty() || state.history.front().action!=host.lastAction()) {
        state.lastGeneration=host.panel().generation;
        state.history.push_front({host.lastAction(),host.lastMicros()});
        if (state.history.size()>64) state.history.pop_back();
        options.top=0;
    }
}
void App::setPolicy(int index) {
    speech().cancel();
    auto& s=states[room];s.history.clear();
    // A blocked test never inherits text from a previously inspected field.
    live().reset(live().options(),guards[index],live().options().zhuyin ? L"su3cl3 teh (" : L"nihao teh (");
    inspect=1;
}
void App::showMenu(int command) {
    HMENU popup=CreatePopupMenu();if (!popup) return;
    auto o=live().options();
    const auto entries=[&](const auto& names,int current) {
        for(int i=0;i<int(std::size(names));++i)
            AppendMenuW(popup,MF_STRING|(i==current?MF_CHECKED:0),i+1,names[i].data());
        return current;
    };
    const int currentMode=command==SwitchGuard ? entries(policyNames,guardIndex(live().policy())) :
        command==ChineseOutput ? entries(chineseNames,chineseIndex(o)) : entries(modeNames,int(o.mode));
    POINT p{fonts.px(mx+12),fonts.px(iy+44)};
    for (const auto& t:targets) if (t.id==command) {
        p={fonts.px(t.box.x),fonts.px(t.box.bottom()+2)};
        break;
    }
    ClientToScreen(window,&p);
    int id=TrackPopupMenu(popup,TPM_RETURNCMD|TPM_NONOTIFY,p.x,p.y,0,window,nullptr);
    DestroyMenu(popup);
    if (!id || id-1==currentMode) return;
    if (command==SwitchGuard) setPolicy(id-1);
    else if (command==ChineseOutput) {
        setChinese(o,id-1);
        live().configure(o,live().policy(),states[room].semantic);
        message(Text(chineseNames[id-1])+L" selected for Chinese output.");
    } else {
        if (o.mode!=Mode::literal) states[room].resume=o.mode;
        o.mode=Mode(id-1);states[room].history.clear();
        live().configure(o,live().policy(),states[room].semantic);
    }
}
void App::doSample(int i) {
    auto& host=live();
    if (host.policy().readOnly) {message(L"This simulated field is read only.");return;}
    auto edit=host.hwnd();
    CHARRANGE tail{LONG_MAX,LONG_MAX};SendMessageW(edit,EM_EXSETSEL,0,LPARAM(&tail));
    if (!host.policy().allows() || host.options().mode==Mode::literal || GetWindowTextLengthW(edit))
        host.type(L'\r');
    for (const auto& a:actions(sampleFor(room,i,host.options()).raw)) if (!host.play(a)) {
        message(L"This step is unavailable in the current mode.");break;
    }
    inspect=0;options.top=0;
    if (room==Code && i>0 && host.options().mode==Mode::code) message(L"Switch Code to Writing to expand this notation.");
}
void App::replay(const Case& item) {
    selectRoom(Experiment);
    if (room!=Experiment) return;
    auto& s=states[room];
    s.history.clear();s.semantic=false;s.resume=Mode::writing;
    resetVoice(room);
    live().configure({Mode::literal},{},false);
    live().reset(item.options,item.policy,item.left,item.selected,item.right);
    size_t index=0;
    for (const auto& a:actions(item.keys)) {
        ++index;
        if (live().play(a)) continue;
        message(L"Replay stopped at step "+std::to_wstring(index)+
                (item.policy.sensitive ? Text{} : L" · "+a.label+(a.checkpoint()?L" failed":L" unavailable")));
        return;
    }
    if (item.policy.allows() && item.options.mode!=Mode::literal && item.options.mode!=Mode::incognito) {
        auto actual=getText(live().hwnd());
        std::erase(actual,L'\r');
        message(actual==item.expected?L"Live replay matches the expected text.":L"Live result differs from the reference. Inspect the editor.");
    } else message(L"Replayed the simulated field. Output inspection is off.");
}
void App::drawEditor(Canvas& c) {
    auto& host=live();auto& state=states[room];
    const auto& env=rooms[room];const auto o=host.options();const auto policy=host.policy();
    bool gate=!policy.allows() || o.mode==Mode::literal;
    const auto& p=host.panel();
    drawnPanel={room,p.generation,p.stamp};
    int sy=header+13;
    c.fill({0,header,side,h-header+1},white);c.fill({side,header,1,h-header+1},fine);
    const int rh=std::clamp((h-header-224)/RoomCount,31,43);
    c.label({21,sy,side-32,22},L"ENVIRONMENTS",11,muted,650);sy+=28;
    for(int i=0;i<RoomCount;++i,sy+=rh) {
        Box b{11,sy,side-22,rh-3};int id=EnvironmentId+i;
        track(id,b);
        if (i==room || hot(id)) c.box(b,7,i==room?mint:faint);
        auto fg=i==room ? teal : sub;
        c.icon(rooms[i].icon,b.x+10,b.y+(b.h-18)/2,18,fg);
        c.label({b.x+37,b.y,b.w-39,b.h},rooms[i].name,side<200?13:14,fg,i==room?600:400);
    }
    sy+=h>660?18:6;
    c.rule(19,sy,side-38);sy+=10;
    c.label({21,sy,side-32,22},L"SESSION OPTIONS",11,muted,650);sy+=24;
    const View names[]={L"Automatic edits",chineseNames[chineseIndex(o)],L"CJK spacing",L"Semantic ranking",L"Zhuyin input"};
    bool values[]={o.automatic,false,o.spacing,state.semantic,o.zhuyin};
    const int sh=std::clamp((h-sy-10)/int(std::size(names)),26,38);
    for(int i=0;i<int(std::size(names));++i,sy+=sh) {
        auto id=Option+i; Box b{12,sy,side-24,sh-1};track(id,b);
        if (id==ChineseOutput) {
            c.box(b.inset(0,2),6,hot(id)?mint:faint);
            c.label({21,b.y,b.w-32,b.h},names[i],side<200?12:13,ink,500);
            c.icon(Icon::down,b.end()-24,b.y+(b.h-16)/2,16,teal);
            continue;
        }
        if (hot(id)) c.box(b,6,faint);
        c.label({21,b.y,b.w-42,b.h},names[i],side<200?12:13,sub,500);
        int xx=side-48,yy=b.y+(b.h-16)/2;
        c.box({xx,yy,29,16},8,values[i]?teal:0xA6B4B4);
        c.box({xx+(values[i]?15:2),yy+2,12,12},6,white);
    }
    int titleY=header+(h<633?7:15);
    constexpr int actionWidth=MORI_WITH_LLM ? 333 : 204;
    c.label({mx,titleY,w-pad-mx-actionWidth,35},env.title,25,ink,650);
    c.label({mx,titleY+35,w-pad-mx,22},room==Multilingual && o.zhuyin ?
        L"Mix English, Japanese and Zhuyin. Type su3cl3 (ㄋㄧˇㄏㄠˇ) and press Space for 你好." : env.description,14,sub);
#if MORI_WITH_LLM
    const auto assistState=gate || host.session_.predictionsPaused() ? L"LLM paused" : !o.assist.enabled ? L"LLM off" : !hasModel?L"Rules only":
        o.assist.manual || o.mode==Mode::code ? L"LLM manual" : L"LLM active";
    button(c,{w-pad-325,titleY+1,120,32},gate?0:AssistanceSettings,assistState,Icon::sliders,o.assist.enabled&&!gate);
#endif
    button(c,{w-pad-196,titleY+1,111,32},Reset,L"Reset sample",Icon::refresh,false,true);
    button(c,{w-pad-77,titleY+1,77,32},policy.readOnly?0:Clear,L"Clear",Icon::trash);
    Box card{mx,iy,mw,editorBottom-iy};
    c.box(card,12,white,fine);
    auto modeButton=[&](int x,int id,View name){
        int width=c.width(name,13,600)+43;
        Box b{x,iy+10,width,29};track(id,b);c.box(b,6,hot(id)?mint:faint);
        c.label({x+11,b.y,width-30,b.h},name,13,ink,600);
        c.icon(Icon::down,b.end()-24,b.y+7,15,sub);return b.end()+8;
    };
    int next=modeButton(mx+12,SwitchMode,modeNames[int(o.mode)]);
    if (room==Protection || !policy.allows()) next=modeButton(next,SwitchGuard,policyNames[guardIndex(policy)]);
    if (room==Personal) {
        bool active=o.mode!=Mode::incognito && !gate;
        button(c,{next,iy+10,94,29},active?Word:0,L"Add word",Icon::plus,false,true);
        button(c,{next+96,iy+10,78,29},active?Forget:0,L"Forget",Icon::trash,false,true);
        next+=175;
    }
#if MORI_WITH_LLM
    if (o.assist.enabled && !gate && mx+mw-next>102) {
        button(c,{card.end()-101,iy+10,90,29},Continuation,L"Continue",Icon::next,false,true);
    } else
#endif
    if (mx+mw-next>140) {
        Text tag=gate?L"Bypassed":o.mode==Mode::incognito?L"Private":L"Live input";
        int x=card.end()-c.width(tag,12,600)-20;
        c.box({x-14,iy+21,7,7},4,gate?orange:0x24A477);
        c.label({x,iy+9,card.end()-x-6,30},tag,12,gate?orange:teal,600);
    }
    c.rule(mx+1,iy+48,mw-2);
    int bottom=card.bottom();
    c.rule(mx+15,bottom-48,mw-30);
    constexpr View toolNames[]={L"Reparse",L"Synonyms",L"Translate",L"Review"};
    for(int i=0;i<4;++i) {
        int col=(mw-20)/4;int id=Tool+i;
        Box b{mx+10+i*col,bottom-41,col-2,34};
        if (!gate) track(id,b);
        if (hot(id) && !gate) c.box(b,6,light);
        c.box({b.x+4,b.y+6,25,22},4,faint,fine);
        c.label({b.x+4,b.y+6,25,22},L"F"+std::to_wstring(i+6),11,gate?muted:sub,600,DT_CENTER);
        c.label({b.x+34,b.y,b.w-35,b.h},toolNames[i],col<105?12:13,gate?muted:hot(id)?teal:sub,500);
    }
    const int qy=bottom+10;
    if (speech().active()) drawVoice(c,qy);
    else {
        c.label({mx,qy,mw-346,33},mw<470 ? L"Samples" : L"Try a sequence",16,ink,600);
        const bool enabled=voiceAllowed();
        button(c,{mx+mw-333,qy,83,32},enabled?VoiceStart:0,L"Voice",Icon::mic);
        button(c,{mx+mw-245,qy,77,32},enabled?VoiceSpell:0,L"Spell",Icon::type);
        button(c,{mx+mw-163,qy,33,32},enabled?VoiceSetup:0,L"",Icon::sliders);
        button(c,{mx+mw-123,qy,123,33},SeeCases,L"All scenarios",Icon::flask,false,true);
        int sampleHeight=(h-pad-qy-37)/3;
        c.box({mx,qy+37,mw,3*sampleHeight},11,white,fine);
        for(int i=0;i<3;++i) {
            const int id=SampleId+i;
            Box b{mx+1,qy+38+i*sampleHeight,mw-2,sampleHeight-2};
            if (i) c.rule(mx+16,b.y-1,mw-32);
            if (hot(id)) c.box(b.inset(2,1),7,light);
            track(id,b);
            auto sample=sampleFor(room,i,o);int x=b.x+14,y=b.y+b.h/2;
            c.box({x,y-12,24,24},7,hot(id)?teal:light);
            c.icon(Icon::play,x+5,y-7,14,hot(id)?white:teal);
            int sw=std::min(183,b.w*38/100);
            c.label({x+35,b.y,sw-38,b.h},sample.title,13,ink,600);
            c.label({x+sw+3,b.y,b.w-sw-27,b.h},visible(sample.raw),13,sub,400,0,true);
        }
    }
    // Inspector. The host already removed the bounded context for denied fields.
    const int iw=w-rx-pad, ix=rx+17, inner=iw-34;
    Box inspector{rx,iy,iw,h-pad-iy};
    c.box(inspector,12,white,fine);
    c.icon(Icon::sliders,ix,iy+17,18,teal);c.label({ix+27,iy+7,inner-100,37},L"Inspector",17,ink,600);
    if (!gate) button(c,{rx+iw-97,iy+11,86,28},Rank,L"Rerank",Icon::refresh,false,true);
    View tabs[]={L"Candidates",L"Context",L"Events"};
    c.rule(rx+1,iy+90,iw-2);
    for(int i=0;i<3;++i) {
        int x=rx+10+(i?int((iw-20)*.42)+(i-1)*int((iw-20)*.31):0);
        int length=int((iw-20)*(i?.30:.42));
        Box b{x,iy+51,length,39};
        track(Inspector+i,b);
        c.label(b,tabs[i],13,inspect==i||hot(Inspector+i)?teal:sub,600,DT_CENTER);
        if (inspect==i) c.box({b.x+6,b.bottom()-2,b.w-12,3},1,teal);
    }
    int y=iy+105;int panelEnd=inspector.bottom()-84;
    // The editor never paints over existing text. Keep an insertion
    // preview visible even when the inspector shows Context or Events.
    bool showCompletion=inspect==0;
    View completion=L"TAB   ·   COMPLETION";
#if MORI_WITH_LLM
    if (!gate && host.review_.visible()) {
        Box b{ix,y,inner,36};track(Tool+3,b);c.box(b,7,hot(Tool+3)?mint:light);
        c.label({ix+10,y+1,inner-20,34},host.review_.caption(),14,teal,600);y+=44;
    }
    if (p.canTakeWord()) completion=p.assisted ? L"ASSISTED   ·   → WORD   ·   TAB ALL" : L"→ WORD   ·   TAB ALL";
    else if (p.midLine) {showCompletion=true;completion=L"TAB   ·   INSERT AT CARET";}
    else if (p.assisted) completion=L"TAB   ·   ASSISTED COMPLETION";
#endif
    if (!gate && showCompletion && p.visible() && !p.expanded && !p.ghost.empty()) {
        const auto text=win::completionText(p);
        const bool wrap=c.width(text,15,500)>inner-22;
        Box b{ix,y,inner,wrap ? 74 : 52};track(AcceptGhost,b);c.box(b,7,hot(AcceptGhost)?mint:light);
        c.label({ix+10,y+2,inner-20,21},completion,11,teal,600);
        c.label({ix+10,y+22,inner-20,b.h-26},text,15,ink,500,wrap ? DT_WORDBREAK : 0);y+=b.h+10;
    }
    options.area={rx,y,iw,panelEnd-y};options.max=0;
    if (gate || (inspect==2 && o.mode==Mode::incognito)) {
        c.icon(Icon::shield,ix,y+9,25,teal);
        c.label({ix,y+45,inner,27},gate?L"Inspection paused":L"History off",17,ink,600);
        c.label({ix,y+82,inner,104},gate? L"The editor handles input directly. Shiftless skips text reads, scoring and learning." :
                L"Incognito mode disables learning and the event list.",14,sub,400,DT_WORDBREAK);
    } else if (inspect==0) {
        const bool showReading=!p.dismissed && !p.phonetic.empty();
        if (showReading) {
            c.label({ix,y,inner,28},p.phonetic,18,teal,600);
            y+=32;
        }
        if (!p.visible() || (p.choices.empty() && p.ghost.empty())) {
            c.label({ix,y,inner,30},L"No active suggestions",15,ink,600);
            c.label({ix,y+42,inner,100},o.mode==Mode::code ? L"Select a reading and press F6 to request alternatives." :
                o.zhuyin ? L"Type su3cl3 for 你好 on the Taiwan Standard layout. Use ↑ and ↓ to browse, then Enter to choose." :
                L"Type hashi to explore Japanese readings. Use ↑ and ↓ to browse, then Enter to choose.",
                14,sub,400,DT_WORDBREAK);
        } else {
            if (!p.choices.empty()) {
                Text reading=L"“"+p.raw+L"”";
                if (p.expanded && p.choices.size()>PageChoices)
                    reading=L"Pg "+std::to_wstring(p.pageStart()/PageChoices+1)+L"/"+
                        std::to_wstring((p.choices.size()+PageChoices-1)/PageChoices)+L"   "+reading;
#if MORI_WITH_LLM
                if (p.assisted) reading+=L"  ·  Assisted";
#endif
                c.label({ix,y,inner-58,25},reading,15,ink,600);
                c.label({ix+inner-58,y,58,25},L"Score",12,muted,500,DT_RIGHT);
                y+=31;
                bool wrap=p.choices.size()<=4 && std::any_of(p.choices.begin(),p.choices.end(),
                    [&](const Choice& choice){return c.width(choice.text,17,600)>inner-70;});
                const int stride=std::clamp((panelEnd-y)/std::min<int>(int(p.choices.size()),7),wrap?62:32,wrap?91:49);
                int count=std::max(1,(panelEnd-y)/stride);
                options.area={rx,y,iw,panelEnd-y};
                scrollbar(c,options,int(p.choices.size()),count);
                if (p.expanded && options.top==0 && int(p.cursor)>=count) {
                    options.top=int(p.pageStart());
                    options.ensure(int(p.cursor),count);
                }
                int maxScore=std::max(1,p.choices[0].score);
                for (int j=0;j<count && options.top+j<int(p.choices.size());++j) {
                    int index=options.top+j,id=ChoiceId+index;auto& choice=p.choices[index];
                    bool chosen=int(p.cursor)==index;
                    Box b{ix-6,y+stride*j,inner+12,stride-3};track(id,b);
                    if (chosen || hot(id)) c.box(b,7,chosen?mint:faint);
                    int bh=b.h/2,bx=b.x+8;
                    if (p.expanded && size_t(index)>=p.pageStart() && size_t(index)<p.pageStart()+p.pageSize()) {
                        c.label({bx,b.y,19,b.h},std::to_wstring(index%PageChoices+1),13,teal,600);
                        bx+=19;b.w-=19;b.x+=19;
                    }
                    Text lang=Text(mori::label(choice.source,choice.language));
                    int len=c.width(choice.text,17,600);
                    bool roomForLabel=len+139<b.w;
                    if (wrap && len>b.w-80)
                        c.label({bx+1,b.y+5,b.w-68,b.h-9},choice.text,14,chosen?teal:ink,600,DT_WORDBREAK);
                    else c.label({bx+1,b.y,roomForLabel?len+4:b.w-78,b.h},choice.text,17,chosen?teal:ink,600);
                    if(roomForLabel) c.label({bx+len+11,b.y,b.w-len-84,b.h},lang,12,sub);
                    c.label({b.end()-52,b.y,43,b.h},std::to_wstring(choice.score),13,chosen?teal:sub,600,DT_RIGHT,true);
                    if (b.h>=39) {
                        int sx=b.end()-50;
                        c.box({sx,b.y+bh+12,40,3},1,0xD9E4E1);
                        c.box({sx,b.y+bh+12,std::clamp(choice.score*40/maxScore,2,40),3},1,chosen?teal:0x83A6A0);
                    }
                }
            }
        }
    } else if (inspect==1) {
        auto snapshot=host.snapshot();
        const View entries[]={snapshot.left,snapshot.selected,snapshot.right};
        constexpr View headers[]={L"BEFORE CARET",L"SELECTION",L"AFTER CARET"};
        int row=(panelEnd-y)/3;
        for(int i=0;i<3;++i,y+=row) {
            c.label({ix,y,inner,19},headers[i],11,muted,600);
            c.label({ix,y+23,inner,row-28},visible(entries[i]),14,entries[i].empty()?muted:ink,400,DT_WORDBREAK);
        }
    } else {
        int n=std::max(1,(panelEnd-y)/33);
        scrollbar(c,options,int(state.history.size()),n);
        for(int i=0;i<n && i+options.top<int(state.history.size());++i) {
            auto& a=state.history[i+options.top];
            c.label({ix,y,inner-67,32},a.action,13,ink,500);
            c.label({ix+inner-70,y,70,32},num(a.us)+L" µs",12,sub,400,DT_RIGHT,true);
            c.rule(ix,y+32,inner);y+=33;
        }
    }
    c.rule(ix,panelEnd+5,inner);
    c.label({ix,panelEnd+11,inner,26},host.lastAction(),14,gate?sub:teal,600);
    if (!gate) {
        c.icon(Icon::clock,ix,panelEnd+45,15,muted);
        c.label({ix+22,panelEnd+38,inner-22,27},L"Last operation",13,muted);
        c.label({ix,panelEnd+38,inner,27},num(host.lastMicros())+L" µs",13,sub,500,DT_RIGHT,true);
    }
}
} // namespace mori::play
