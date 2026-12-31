#include "app.h"
#include "export.h"
#include "resource.h"
#include <commctrl.h>
#include <cstdio>

namespace mori::play {
namespace {
bool panelCommand(int id) {
    return id==AcceptGhost || (id>=ChoiceId && id<ChoiceId+int(MaxChoices));
}
}
void App::button(Canvas& c,Box b,int id,View name,Icon icon,bool accent,bool plain) {
    const bool over=hot(id);
    if (id) track(id,b);
    Color fg=!id ? 0x95A4A1 : accent ? white : over ? teal : plain ? sub : ink;
    if (!plain || over) c.box(b,7,!id ? faint : accent ? (over ? deep : teal) : over ? light : white,
                               (plain || accent) ? none : over ? 0xA4CDBF : fine);
    int x=b.x+(b.w-16-(name.empty()?0:c.width(name,13,600)+7))/2;
    c.icon(icon,std::max(b.x+4,x),b.y+(b.h-16)/2,16,fg);
    if (!name.empty()) c.label({x+23,b.y,b.end()-x-24,b.h},name,13,fg,600);
}
void App::pill(Canvas& c,Box b,View name,Color fg,Color bg) {
    c.box(b,b.h/2,bg);c.label(b.inset(5,0),name,12,fg,600,DT_CENTER);
}
void App::scrollbar(Canvas& c,Scroll& scroll,int count,int size) {
    scroll.max=std::max(0,count-size);scroll.clamp();scroll.thumb={};
    if (!scroll.max) return;
    auto a=scroll.area;
    int height=std::max(22,(a.h-4)*size/count);
    int y=a.y+2+(a.h-4-height)*scroll.top/scroll.max;
    scroll.thumb={a.end()-8,y,5,height};
    c.box(scroll.thumb,3,drag==&scroll ? teal : 0xBCCBC7);
}
void App::draw(Canvas& c) {
    targets.clear();
    c.fill({0,0,w+1,h+1},canvas);
    c.fill({0,0,w+1,header},white);c.rule(0,header-1,w,fine);
    c.box({21,15,35,35},10,teal);
    for(int i=0;i<3;++i) c.box({29+8*i,25+(i==1?-4:2),4,15+(i==1?6:0)},2,i==2?0xA9E4B1:white);
    constexpr View brand=L"Shiftless",subtitle=L"Playground";
    const int brandWidth=c.width(brand,22,700),subtitleWidth=c.width(subtitle,17);
    const int subtitleX=66+brandWidth+7;
    c.label({66,8,brandWidth+2,47},brand,22,ink,700);
    c.label({subtitleX,9,subtitleWidth+2,47},subtitle,17,sub);
    constexpr struct {View name;Icon icon;} tabs[]={
        {L"Live editor",Icon::type},{L"Scenarios",Icon::flask},{L"Benchmarks",Icon::speed},
#if MORI_WITH_LLM
        {L"LLM trials",Icon::layers},
#endif
    };
    static_assert(std::size(tabs)==PageCount);
    int x=subtitleX+subtitleWidth+(w<1070?26:42);
    for(int i=0;i<PageCount;++i){
        int tw=c.width(tabs[i].name,15,600)+28;
        Box b{x-10,3,tw+18,59};
        int id=Nav+i;
        const auto fg=i==page || hot(id) ? teal : sub;
        c.icon(tabs[i].icon,x,23,19,fg);
        c.label({x+27,4,tw,55},tabs[i].name,15,fg,600);
        if (i==page) c.box({x-3,header-4,tw+6,4},2,teal);
        track(id,b);
        x+=tw+(w<1070?25:40);
    }
    if (w-x>144) {
        c.box({w-156,29,8,8},4,0x23A478);
        c.label({w-140,17,81,31},L"On device",13,sub,500);
    }
    button(c,{w-51,16,32,32},Help,L"",Icon::help,false,true);
    if (page==Editor) drawEditor(c);
    else if (page==Library) library(c);
    else if (page==Performance) performance(c);
#if MORI_WITH_LLM
    else lab(c);
#endif
    if (focusItem) for (auto& item:targets) if (item.id==focusItem)
        c.box(item.box.inset(1,1),6,none,blue);
    if (!status.empty()) {
        int width=std::min(w-60,c.width(status,14,500)+44);
        Box notice{(w-width)/2,h-61,width,42};
        c.box(notice,10,ink);c.label(notice.inset(8,0),status,14,white,500,DT_CENTER);
    }
}
void App::render(HDC dc) {
    if (!initialized || w<=1 || h<=1) return;
    RECT r{};if (GetClipBox(dc,&r)==NULLREGION || IsRectEmpty(&r)) return;
    int dx=r.right-r.left,dy=r.bottom-r.top;
    auto buffer=CreateCompatibleDC(dc);auto surface=CreateCompatibleBitmap(dc,dx,dy);
    auto old=SelectObject(buffer,surface);
    SetViewportOrgEx(buffer,-r.left,-r.top,nullptr);
    Canvas c(buffer,fonts);draw(c);
    SetViewportOrgEx(buffer,0,0,nullptr);
    BitBlt(dc,r.left,r.top,dx,dy,buffer,0,0,SRCCOPY);
#if MORI_WITH_LLM
    if (page==Lab && paintingTrial && IsWindowVisible(window) && !IsIconic(window)) labPainted();
#endif
    SelectObject(buffer,old);DeleteObject(surface);DeleteDC(buffer);
}
void App::layout() {
    if (!initialized || IsIconic(window)) return;
    RECT r{}; GetClientRect(window,&r);w=fonts.logical(r.right);h=fonts.logical(r.bottom);
    side=w>=1190 ? 220 : w>=1040 ? 201 : 188;
    pad=w>=1170 ? 26 : 17;gap=w>=1170 ? 20 : 13;
    mx=side+pad;
    rx=w-pad-std::clamp((w-side-2*pad)/3,267,380);
    mw=rx-gap-mx;
    iy=header+(h<633 ? 74:92);
    editorBottom=h-pad-(h<640?167:h<729?188:213);
    editorRect={mx+19,iy+63,mw-38,editorBottom-iy-120};
    split=mx+std::clamp(int((w-mx-pad)*.375),282,430);
    searchRect={mx+36,iy+11,split-mx-73,24};
    rowHeight=h<650?49:57;
    listRows=std::max(1,(h-pad-iy-53)/rowHeight);
    sideRows=std::max(1,(h-header-58)/(h<715?31:35));
    rows.max=std::max(0,int(filtered.size())-listRows);rows.clamp();
    groups.max=std::max(0,int(categories.size())-sideRows);groups.clamp();
    showChildren();repaint();
}
void App::showChildren() {
    if (!initialized) return;
    auto move=[&](HWND child,Box b,bool visible) {
        if (!visible) {ShowWindow(child,SW_HIDE);return;}
        auto r=fonts.rect(b);
        SetWindowPos(child,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE|SWP_SHOWWINDOW);
    };
    for(int i=0;i<RoomCount;++i) if (states[i].host) {
        auto child=states[i].host->hwnd();
        SendMessageW(child,WM_SETFONT,WPARAM(fonts.get(i==Code?17:mw<520?20:23,400,i==Code)),TRUE);
        move(child,editorRect,page==Editor && i==room);
    }
    voiceLayout();
    SendMessageW(search,WM_SETFONT,WPARAM(fonts.get(15)),TRUE);
    move(search,searchRect,page==Library);
}
void App::message(Text s) {
    status=std::move(s);SetTimer(window,9,2800,nullptr);repaint();
}
void App::focus(){
    if (page==Editor) SetFocus(live().hwnd());
    else SetFocus(window);
}
void App::navigate(Page target) {
    speech().cancel();
#if MORI_WITH_LLM
    desk.close();
    if (page!=target) watched=-1;
#endif
    if (page==Editor) live().clearPending();
    page=target;highlight=focusItem=0;playing=false;status.clear();
    if(page==Editor) {polls=6;SetTimer(window,1,25,nullptr);}
    layout();focus();
}
int App::hit(int x,int y) const {
    for (auto i=targets.rbegin();i!=targets.rend();++i) if (i->box.has(x,y)) return i->id;
    return 0;
}
void App::command(int id) {
    if (!id) return;
    status.clear();
    if (page==Editor && id>=VoiceStart && id<=VoiceSetup) {voiceCommand(id);return;}
    if (speech().active()) speech().cancel();
    if (id>=Nav && id<Nav+int(PageCount)) {navigate(Page(id-Nav));return;}
    if (id==Help) {
        MessageBoxW(window,L"Ctrl+1   Live editor     Ctrl+2   Scenarios     Ctrl+3   Benchmarks"
#if MORI_WITH_LLM
          L"     Ctrl+4   LLM trials"
#endif
          L"\r\nF10   Focus controls, then Tab to move and Enter to choose.\r\n\r\n"
          L"Live editor\r\nEach environment has a separate draft and learning session. Click a suggestion or use ↑ / ↓ and Enter. "
          L"Tab accepts a completion. Esc dismisses. Shift+Space inserts a literal space. Backspace restores an automatic edit. "
          L"F2 adds a local word. Ctrl+Shift+F12 toggles passthrough.\r\n"
          L"Voice starts local dictation. Stop to edit, Enter to insert, Esc to cancel. Shift+F2 opens voice settings. "
          L"Ctrl+Shift+F2 starts spelling. F4 selects an uncertain word. Alt+Down opens its choices.\r\n"
#if MORI_WITH_LLM
          L"Ctrl+Shift+F10 opens LLM settings. Ctrl+Shift+F11 pauses or resumes predictions. With assistance on, use F9 to review underlined text, Shift+F6–F9 for regular tools or Ctrl+Shift+Space to continue.\r\n"
#else
          L"F6 reparses a reading. F7 shows synonyms, F8 translates and F9 reviews the text.\r\n"
          L"With choices open, use Page Up or Page Down and press 1 to 9 to choose on this page.\r\n"
#endif
          L"In Session Options, choose Simplified Chinese, Traditional (Taiwan) or Traditional (Hong Kong).\r\n"
          L"Enable Zhuyin input for Taiwan Standard keys. Try su3cl3 (ㄋㄧˇㄏㄠˇ) and Space for 你好. Turn it off for Pinyin.\r\n\r\n"
          L"Scenarios\r\nCtrl+F searches the selected group. F5 runs all cases. Step through a sequence or open it in the replay editor. "
          L"┃ marks the caret, brackets a selection, ␣ a space and ↵ a line break. "
          L"In New case, use Insert action to move the caret or check the document and suggestions along the way. "
          L"JSON exports include ordinary custom cases.\r\n\r\n"
          L"Benchmarks\r\nF5 measures the local engine on synthetic inputs. Times are in microseconds.\r\n\r\n"
#if MORI_WITH_LLM
          L"LLM trials\r\nF5 compares assistance on and off in separate synthetic sessions. Choose a delay to stress late replies.\r\n\r\n"
#endif
          L"All drafts and custom cases are discarded on exit. Use simulated data only.",
          L"Shiftless Playground    /    Shortcuts",MB_OK);
        return;
    }
    if (page==Editor) {
        if (panelCommand(id)) {
            const auto& p=live().panel();
            if (drawnPanel!=DisplayedPanel{room,p.generation,p.stamp} || !p.visible() ||
                (id==AcceptGhost && (p.expanded || p.ghost.empty()))) return;
        }
        closeDesk();
        if (id>=EnvironmentId && id<EnvironmentId+int(RoomCount)) {selectRoom(id-EnvironmentId);return;}
        auto& host=live();auto& state=states[room];
#if MORI_WITH_LLM
        if (id==AssistanceSettings || id==Continuation) {ask(id==Continuation ? Key::tab : Key::cancel);return;}
#endif
        if (id==Clear) {
            if (!host.policy().readOnly) {
                SendMessageW(host.hwnd(),EM_SETSEL,0,-1);
                SendMessageW(host.hwnd(),EM_REPLACESEL,TRUE,LPARAM(L""));
                host.blur();host.refresh();state.history.clear();
            }
        } else if (id==Reset) {
            initRoom(room);message(L"Restored the sample and reset this session.");
        } else if (id==SwitchMode || id==SwitchGuard || id==ChineseOutput) showMenu(id);
        else if (id==Word) {
            if (!host.policy().allows() || host.options().mode==Mode::incognito || host.options().mode==Mode::literal)
                message(L"Personal words are off in this mode.");
            else if (makeWord(window,host)) message(L"Word added for this session.");
        } else if (id==Forget) {host.forget();resetVoice(room);message(L"Cleared this editor’s personal words and preferences.");}
        else if (id>=Option && id<=ZhuyinInput) {
            Options o=host.options();
            if (id==Option) o.automatic=!o.automatic;
            if (id==Option+2) o.spacing=!o.spacing;
            if (id==Option+3) state.semantic=!state.semantic;
            if (id==ZhuyinInput) {
                o.zhuyin=!o.zhuyin;
                message(o.zhuyin ? L"Mandarin input uses Zhuyin (Taiwan Standard)." : L"Mandarin input uses Pinyin.");
            }
            host.configure(o,host.policy(),state.semantic);
        } else if (id>=SampleId && id<SampleId+3) doSample(id-SampleId);
        else if (id>=Tool && id<Tool+4) {
#if MORI_WITH_LLM
            if (host.options().assist.enabled) {ask(Key(int(Key::reparse)+id-Tool));return;}
#endif
            if (!host.key({Key(int(Key::reparse)+id-Tool)})) message(L"No match for the current text or selection.");
        } else if (id==AcceptGhost) host.key({Key::tab});
        else if (id>=Inspector && id<Inspector+3) {inspect=id-Inspector;options.top=0;}
        else if (id>=ChoiceId && id<ChoiceId+int(MaxChoices)) host.pick(id-ChoiceId);
        else if (id==SeeCases) {navigate(Library);return;}
        else if (id==Rank && !host.rank()) message(L"No new context match.");
        focus();
    } else if (page==Library) {
        bool wasPlaying=std::exchange(playing,false);
        if (id>=CaseId && id-CaseId<int(data.size())) choose(id-CaseId);
        else if (id>=GroupId && id-GroupId<int(categories.size())) {
            category=id-GroupId;filter();
        } else if (id==ClearSearch) {SetWindowTextW(search,L"");SetFocus(search);}
        else if (id==Failures) {onlyFailures=!onlyFailures;filter();}
        else if (id==RunOne) runCurrent();
        else if (id==RunAll || id==RunFilter) startRun(id==RunAll);
        else if (id==StopBatch) {queued.clear();filter(true);message(L"Stopped the run. Completed results are available.");}
        else if (id==SaveCases) {
            if (saveReport(window,L"shiftless-scenarios.json",exportCases(data,results))) message(L"Saved the scenario report.");
        } else if (id==OpenLive && current>=0) {replay(data[current]);return;}
        else if (id==Compare && current>=0 && data[current].policy.allows()) compareDialog(window,lex,data[current]);
        else if (id==NewCase || (id==CopyCase && current>=0)) {
            Case item=id==NewCase ? Case{} : data[current];
            item.title=id==NewCase ? L"New case" : item.title+L" (copy)";
            if (id==NewCase) {
                item.options.zhuyin=categories[category]==L"Zhuyin";
                item.options.traditional=categories[category]==L"Traditional";
                item.keys=item.options.traditional ? L"limian{Space}" : item.options.zhuyin ? L"su3cl3!" : L"nihao!";
                item.expected=item.options.traditional ? L"裡面" : L"你好！";
            }
            if (makeCase(window,item)) {
                data.push_back(std::move(item));results.emplace_back();setupGroups();
                onlyFailures=false;category=int(categories.size())-1;groups.top=std::max(0,category+1-sideRows);
                SetWindowTextW(search,L"");filter();choose(int(data.size())-1);runCurrent();
            }
        } else if (current>=0) {
            if (id==PlayTrace) {
                if (wasPlaying) {repaint();return;}
                if (!results[current] || results[current]->steps.empty()) runCurrent();
                const int n=int(results[current]->steps.size());
                if(step==n) traceTo(0);
                playing=n>0;if(playing) SetTimer(window,3,195,nullptr);
            } else if (id==PrevTrace) traceTo(step-1);
            else if (id==NextTrace) traceTo(step+1);
            else if (id==FullTrace && results[current]) traceDialog(window,data[current],*results[current]);
            else if (id==SkipEnd) traceTo(100000);
            else if (id==StepTrace) traceTo(0);
        }
    } else if (page==Performance) {
        if (id==StartBench) startBench();
        if (id==SaveBench && !report.rows.empty() && saveReport(window,L"shiftless-benchmarks.json",exportMetrics(report)))
            message(L"Saved the benchmark report.");
        if (id>=MetricId && id<MetricId+int(report.rows.size())) metric=id-MetricId;
    }
#if MORI_WITH_LLM
    else labCommand(id);
#endif
    repaint();
}
void App::tick() {
    if (polls>0) {
        --polls;
        if (page==Editor && live().poll()) polls=6;
    }
    if (!queued.empty()) advanceRun();
    if (job) {
        if (job->done) {
            if (!job->result.cancelled) {report=std::move(job->result);metric=0;benchRows.top=0;}
            else message(L"Benchmark stopped.");
            job.reset();
        }
        if (page==Performance) repaint();
    }
#if MORI_WITH_LLM
    if (labJob) labTick();
    if (labJob) return;
#endif
    if (!polls && !job && queued.empty()) KillTimer(window,1);
}
bool App::init() {
    fonts.dpi=GetDpiForWindow(window);
    search=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|ES_AUTOHSCROLL|WS_TABSTOP,0,0,1,1,
                            window,HMENU(searchId),nullptr,nullptr);
    if (!search || data.empty() || !lex.ready()) return false;
    SendMessageW(search,EM_SETLIMITTEXT,100,0);
    SendMessageW(search,EM_SETCUEBANNER,TRUE,LPARAM(L"Search cases"));
    setupGroups();filter();
    initRoom(Multilingual);
    if (!states[room].host) return false;
    initialized=true;layout();
    polls=6;SetTimer(window,1,25,nullptr);return true;
}
bool App::keydown(const MSG& m) {
    if (page==Editor && voiceKey(m)) return true;
    if (m.message!=WM_KEYDOWN && !(m.message==WM_SYSKEYDOWN && m.wParam==VK_F10 &&
        !(m.lParam&(1L<<29)))) return false;
    const auto key=m.wParam;
    const bool ctrl=GetKeyState(VK_CONTROL)&0x8000,shift=GetKeyState(VK_SHIFT)&0x8000;
    if (ctrl && key>='1' && key<'1'+PageCount) {navigate(Page(key-'1'));return true;}
    if (ctrl && key=='F' && page==Library) {SetFocus(search);SendMessageW(search,EM_SETSEL,0,-1);return true;}
    if (key==VK_F1) {command(Help);return true;}
#if MORI_WITH_LLM
    if (key==VK_F10 && ctrl && shift && page==Editor) {
        if (!live().allowed()) return false;
        command(AssistanceSettings);return true;
    }
    if (key==VK_F5 && page==Lab) {command(RunTrials);return true;}
#endif
    if (key==VK_F10 && !ctrl) {focusItem=Nav+int(page);SetFocus(window);repaint();return true;}
    if (key==VK_F5 && page!=Editor) {command(page==Library ? RunAll : StartBench);return true;}
    if (m.hwnd==window && !targets.empty()) {
        if (key==VK_ESCAPE) {focusItem=0;focus();repaint();return true;}
        if (key==VK_TAB) {
            auto it=std::find_if(targets.begin(),targets.end(),[&](const auto& t){return t.id==focusItem;});
            auto i=it==targets.end() ? 0 : size_t(it-targets.begin());
            focusItem=targets[(i+(shift?targets.size()-1:1))%targets.size()].id;
            repaint();return true;
        }
        if (focusItem && (key==VK_RETURN || key==VK_SPACE)) {
            int id=std::exchange(focusItem,0);command(id);return true;
        }
    }
    if (page==Library && (key==VK_DOWN || key==VK_UP) && !filtered.empty()) {
        auto it=std::find(filtered.begin(),filtered.end(),current);
        int at=int(it-filtered.begin())+(key==VK_DOWN?1:-1);
        choose(filtered[std::clamp(at,0,int(filtered.size())-1)]);repaint();return true;
    }
#if MORI_WITH_LLM
    if (page==Lab && (key==VK_DOWN || key==VK_UP)) {
        command(TrialId+std::clamp(trial+(key==VK_DOWN?1:-1),0,int(trials.size())-1));return true;
    }
    if (page==Lab && key==VK_RETURN) {command(RunTrial);return true;}
#endif
    if (page==Editor && m.hwnd==live().hwnd()) {
#if MORI_WITH_LLM
        if (desk.hwnd()) desk.close();
        if (live().allowed() && live().options().assist.enabled && !(GetKeyState(VK_MENU)&0x8000)) {
            if (ctrl && shift && key==VK_F11) {
                if (!(m.lParam&(1L<<30))) {
                    auto& host=live();
                    host.clearPending();
                    host.session_.pausePredictions(!host.session_.predictionsPaused());
                    host.refresh();repaint();
                }
                return true;
            }
            if (ctrl && shift && key==VK_SPACE) {command(Continuation);return true;}
            if (!ctrl && key>=VK_F6 && key<=VK_F9) {
                if (shift) return live().key({Key(int(Key::reparse)+key-VK_F6)});
                command(Tool+int(key-VK_F6));return true;
            }
        }
#endif
        if (key==VK_F2 && !ctrl && live().allowed()) {command(Word);return true;}
        if (ctrl && shift && key==VK_F12) {
            if (!(m.lParam&(1L<<30))) {
                auto o=live().options();auto& s=states[room];
                if (o.mode==Mode::literal) o.mode=s.resume;
                else {s.resume=o.mode;o.mode=Mode::literal;}
                live().configure(o,live().policy(),s.semantic);repaint();
            }
            return true;
        }
        const bool handled=live().handleKey(key);
        if (handled && live().panel().expanded) options.top=0;
        return handled;
    }
    return false;
}
LRESULT App::process(UINT msg,WPARAM wp,LPARAM lp) {
    int x=fonts.logical(GET_X_LPARAM(lp)), y=fonts.logical(GET_Y_LPARAM(lp));
    switch (msg) {
    case WM_CREATE:return init()?0:-1;
    case WM_ACTIVATE:if (initialized && LOWORD(wp)==WA_INACTIVE) speech().cancel();break;
    case WM_ACTIVATEAPP:
        if (!wp && initialized) {
            speech().cancel();
            closeDesk();
            if (page==Editor) live().blur();
        } else if (wp && initialized && page==Editor) live().refresh();
        break;
    case WM_SIZE: if(wp!=SIZE_MINIMIZED) layout();else if (initialized) speech().cancel();return 0;
    case WM_GETMINMAXINFO:
        reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize={fonts.px(936),fonts.px(596)};return 0;
    case WM_DPICHANGED:{
        fonts.dpi=HIWORD(wp);fonts.clear();
        auto r=reinterpret_cast<RECT*>(lp);
        SetWindowPos(window,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER);
        layout();return 0;
    }
    case WM_SETFOCUS:if (initialized && page==Editor && !focusItem) SetFocus(live().hwnd());return 0;
    case WM_ERASEBKGND:return TRUE;
    case WM_PAINT:{PAINTSTRUCT p{};auto dc=BeginPaint(window,&p);render(dc);EndPaint(window,&p);return 0;}
    case WM_PRINTCLIENT:render(HDC(wp));return 0;
    case WM_COMMAND:
        if (initialized && HWND(lp)==speech().preview && HIWORD(wp)==EN_CHANGE) {
            speech().edited();repaint();return 0;
        }
        if (LOWORD(wp)==searchId && HIWORD(wp)==EN_CHANGE) {filter();repaint();}
        if (HIWORD(wp)==EN_CHANGE && LOWORD(wp)>=firstEditor && LOWORD(wp)<firstEditor+RoomCount) {
            if (auto& host=states[LOWORD(wp)-firstEditor].host) {
                if (LOWORD(wp)==firstEditor+room && !host->changing_) {speech().cancel();closeDesk();}
                host->refresh();
            }
        }
        return 0;
    case WM_NOTIFY:{
        const auto* hdr=reinterpret_cast<NMHDR*>(lp);
        if (hdr->code==EN_SELCHANGE && hdr->idFrom>=firstEditor && hdr->idFrom<firstEditor+RoomCount)
            if (auto& host=states[hdr->idFrom-firstEditor].host) {
                if (hdr->idFrom==UINT_PTR(firstEditor+room) && !host->changing_) {
                    if (speech().active()) {
                        if (speech().matches(reinterpret_cast<SELCHANGE*>(lp)->chrg)) return 0;
                        speech().cancel();
                    }
                    closeDesk();
                }
                host->refresh();
            }
        return 0;
    }
    case WM_APP+55:
        if (initialized && wp==WPARAM(firstEditor+room) && page==Editor) {
            if (!live().allowed()) closeDesk();
            remember();repaint();
            if (!polls) SetTimer(window,1,25,nullptr);
            polls=6;
        }
        return 0;
    case WM_TIMER:
        if (wp==1) tick();
        if (wp==win::PadVoice::Timer && speech().active()) voiceTick();
        if (wp==3) {
            if (playing && page==Library) {traceTo(step+1);repaint();}
            if (!playing) KillTimer(window,3);
        }
        if (wp==9) {status.clear();KillTimer(window,9);repaint();}
        return 0;
    case WM_LBUTTONDOWN: {
        focusItem=0;pressed=hit(x,y);
        pressedPanel=drawnPanel;
        auto grab=[&](Scroll& s) {
            if(s.max && s.thumb.inset(-4,0).has(x,y)) {
                drag=&s;dragOffset=y-s.thumb.y;pressed=0;SetCapture(window);
            }
        };
        if (page==Library) {grab(rows);grab(groups);}
        if (page==Performance) grab(benchRows);
#if MORI_WITH_LLM
        if (page==Lab) grab(trialRows);
#endif
        if (page==Editor) grab(options);
        if (pressed) SetCapture(window);
        return 0;
    }
    case WM_LBUTTONUP: {
        auto id=pressed;pressed=0;drag=nullptr;
        if (GetCapture()==window) ReleaseCapture();
        // Repainting while the mouse is down may reuse the same button
        // for a new completion or a different ordering of choices.
        if (id && hit(x,y)==id && (!panelCommand(id) || pressedPanel==drawnPanel)) command(id);
        return 0;
    }
    case WM_CAPTURECHANGED:drag=nullptr;pressed=0;return 0;
    case WM_MOUSEMOVE:{
        if (drag) {
            drag->top=(y-drag->area.y-2-dragOffset)*drag->max/std::max(1,drag->area.h-drag->thumb.h-4);
            drag->clamp();repaint();return 0;
        }
        int id=hit(x,y);
        if (id!=highlight) {highlight=id;repaint();}
        if (id) SetCursor(LoadCursorW(nullptr,IDC_HAND));
        TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,window,0};TrackMouseEvent(&t);
        return 0;
    }
    case WM_MOUSELEAVE:highlight=0;repaint();return 0;
    case WM_MOUSEWHEEL:{
        POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(window,&p);
        Scroll& scroll=page==Editor ? options : page==Performance ? benchRows :
#if MORI_WITH_LLM
                       page==Lab ? trialRows :
#endif
                       fonts.logical(p.x)<side ? groups : rows;
        if (scroll.max) {
            scroll.top+=GET_WHEEL_DELTA_WPARAM(wp)<0?2:-2;scroll.clamp();repaint();
        }
        return 0;
    }
    case WM_DESTROY:
        speech().cancel();
        initialized=false;
#if MORI_WITH_LLM
        desk.close();labJob.reset();
#endif
        job.reset();PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(window,msg,wp,lp);
}
LRESULT CALLBACK App::proc(HWND hwnd,UINT msg,WPARAM w,LPARAM l) {
    if (msg==WM_NCCREATE) {
        auto* app=static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
        app->window=hwnd;SetWindowLongPtrW(hwnd,GWLP_USERDATA,LONG_PTR(app));
    }
    auto* app=reinterpret_cast<App*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    return app?app->process(msg,w,l):DefWindowProcW(hwnd,msg,w,l);
}
int App::loop(){
    MSG m{};while(GetMessageW(&m,nullptr,0,0)>0) {
#if MORI_WITH_LLM
        if (desk.owns(m.hwnd)) {
            if (!desk.dialogMessage(m)) {TranslateMessage(&m);DispatchMessageW(&m);}
            continue;
        }
#endif
        if (keydown(m)) continue;
        TranslateMessage(&m);DispatchMessageW(&m);
    }
    return int(m.wParam);
}
} // namespace mori::play

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR args,int show) {
    using namespace mori::play;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&controls);
    Gdiplus::GdiplusStartupInput params;ULONG_PTR token{};
    if (Gdiplus::GdiplusStartup(&token,&params,nullptr)!=Gdiplus::Ok) return 1;
    int result=2;
    {
        WNDCLASSW wc{};wc.hInstance=instance;wc.lpfnWndProc=App::proc;wc.lpszClassName=L"Shiftless.Playground";
        wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
        if (!RegisterClassW(&wc)) return 3;
        bool test=mori::View(args)==L"--self-test";
        App app(mori::embedded(),test);
        RECT area{};SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
        int dpi=GetDpiForSystem();
        int width=std::min<int>(MulDiv(1296,dpi,96),area.right-area.left);
        int height=std::min<int>(MulDiv(828,dpi,96),area.bottom-area.top);
        constexpr auto title=MORI_WITH_LLM ? L"Shiftless Playground · LLM" : L"Shiftless Playground · Classic";
        HWND wnd=CreateWindowExW(0,wc.lpszClassName,title,WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
                       (area.right+area.left-width)/2,(area.bottom+area.top-height)/2,width,height,
                       nullptr,nullptr,instance,&app);
        if (wnd && test) {result=app.test();DestroyWindow(wnd);}
        else if(wnd) {ShowWindow(wnd,show);UpdateWindow(wnd);result=app.loop();}
    }
    Gdiplus::GdiplusShutdown(token);return result;
}
