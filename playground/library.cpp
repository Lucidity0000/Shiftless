#include "app.h"

#include <chrono>
namespace mori::play {
namespace {
Text marked(View document,Span selection) {
    Text text(document);
    if (selection.length) {
        text.insert(selection.start+selection.length,L"]");
        text.insert(selection.start,L"[");
    }
    text.insert(selection.start,L"┃");
    return visible(text);
}
}
Text traceText(const Case& item,const Result& result) {
    if (item.redacted()) return L"Full trace unavailable for this case.";
    Text info=item.title+L"    /    "+visible(result.detail)+L"\r\n";
    info+=L"\r\nStart         "+marked(item.left+item.selected+item.right,{item.left.size(),item.selected.size()});
    info+=L"\r\nInput         "+visible(item.keys);
    info+=L"\r\nExpected    "+visible(item.expected);
    info+=L"\r\nActual        "+visible(result.actual);
    size_t index=0;
    for (auto& s:result.steps) {
        info+=L"\r\n\r\n"+std::to_wstring(++index)+L"    "+s.key+L"    ·    "+s.action;
        if (s.selection) {
            info+=L"    ·    "+std::to_wstring(s.selection->start);
            if (s.selection->length) info+=L" + "+std::to_wstring(s.selection->length)+L" selected";
        }
        info+=L"    ·    "+num(s.us)+L" µs\r\n";
        info+=s.selection ? marked(s.text,*s.selection) : L"Snapshot limit reached";
        if (!s.preview.empty()) info+=L"\r\nSuggestions    "+s.preview;
    }
    return info;
}
void App::setupGroups(){
    categories={L"All cases"};
    for (auto& s:data) if (std::find(categories.begin(),categories.end(),s.group)==categories.end())
        categories.push_back(s.group);
}
void App::filter(bool preserve){
    playing=false;
    auto query=lower(getText(search));
    filtered.clear();
    for(int i=0;i<int(data.size());++i) {
        auto& s=data[i];
        if (category && s.group!=categories[category]) continue;
        if (onlyFailures && (!results[i] || results[i]->passed)) continue;
        if (!query.empty()) {
            Text searchable=s.title+L" "+s.hint+L" "+s.group;
            if (!s.policy.sensitive)
                searchable+=L" "+s.keys+L" "+s.expected+L" "+s.left+L" "+s.selected+L" "+s.right;
            if (lower(searchable).find(query)==Text::npos) continue;
        }
        filtered.push_back(i);
    }
    if (!preserve) rows.top=0;
    rows.max=std::max(0,int(filtered.size())-listRows);rows.clamp();
    if (!preserve || std::find(filtered.begin(),filtered.end(),current)==filtered.end())
        choose(filtered.empty()?-1:filtered.front());
    repaint();
}
void App::choose(int i){
    playing=false;
    if (current>=0 && current!=i && results[current]) std::vector<Step>().swap(results[current]->steps);
    current=i;step=0;
    if (current<0) return;
    auto it=std::find(filtered.begin(),filtered.end(),current);
    if (listRows && it!=filtered.end()) rows.ensure(int(it-filtered.begin()),listRows);
    if (results[current]) {
        if (results[current]->steps.empty()) results[current]=run(lex,data[current],true);
        step=int(results[current]->steps.size());
    }
}
void App::traceTo(int i){
    if(current<0 || !results[current]) return;
    int count=int(results[current]->steps.size());
    step=std::clamp(i,0,count);if(step>=count) playing=false;
}
void App::runCurrent() {
    if(current<0) return;
    results[current]=run(lex,data[current],true);
    traceTo(100000);repaint();
}
void App::startRun(bool all){
    if (!queued.empty()) return;
    cursor=0;
    if (all) for(int i=0;i<int(data.size());++i) queued.push_back(i);
    else queued=filtered;
    for(int i:queued) results[i].reset();
    if (current>=0 && results[current]==std::nullopt) step=0;
    if (!queued.empty()) {SetTimer(window,1,25,nullptr);advanceRun();}
}
void App::advanceRun(){
    const auto start=std::chrono::steady_clock::now();
    while (cursor<queued.size()) {
        int i=queued[cursor++];
        results[i]=run(lex,data[i],i==current);
        if (i==current) step=int(results[i]->steps.size());
        if (std::chrono::steady_clock::now()-start>std::chrono::milliseconds(5)) break;
    }
    if (cursor==queued.size()) {
        size_t passes=0;
        for(int i:queued) if (results[i] && results[i]->passed) ++passes;
        if (page==Library) message(std::to_wstring(passes)+L" of "+std::to_wstring(queued.size())+L" cases passed.");
        queued.clear();filter(true);
    }
    if(page==Library) repaint();
}
void App::library(Canvas& c) {
    const bool busy=!queued.empty();
    size_t pass=0,fail=0;
    for(auto& result:results) if(result) (result->passed ? pass:fail)++;
    c.fill({0,header,side,h-header+1},white);c.fill({side,header,1,h-header},fine);
    c.label({21,header+13,side-32,23},L"TEST GROUPS",11,muted,650);
    int stride=h<715?31:35;groups.area={0,header+42,side,sideRows*stride};
    scrollbar(c,groups,int(categories.size()),sideRows);
    for(int k=0;k<sideRows && k+groups.top<int(categories.size());++k) {
        int i=k+groups.top,id=GroupId+i;
        size_t count=0;bool complete=true;
        for(size_t j=0;j<data.size();++j) if (!i || data[j].group==categories[i]) {
            ++count;if (!results[j] || !results[j]->passed) complete=false;
        }
        Box b{11,groups.area.y+stride*k,side-24,stride-2};track(id,b);
        if(i==category || hot(id)) c.box(b,6,i==category?mint:faint);
        c.label({21,b.y,b.w-46,b.h},categories[i],side>195?14:13,i==category?teal:sub,i==category?600:400);
        int cw=count<100?20:31;
        if (complete) c.icon(Icon::check,b.end()-cw-23,b.y+(b.h-13)/2,13,teal);
        c.label({b.end()-cw-9,b.y,cw,b.h},std::to_wstring(count),12,i==category?teal:muted,600,DT_RIGHT);
    }
    int ty=header+(h<633?7:15);
    c.label({mx,ty,235,35},L"Scenarios",25,ink,650);
    Text caption=std::to_wstring(pass)+L" passed     "+std::to_wstring(fail)+L" failed     "+
        std::to_wstring(data.size()-pass-fail)+L" untested";
    if (busy) caption=L"Running  "+std::to_wstring(cursor)+L" / "+std::to_wstring(queued.size());
    c.label({mx,ty+35,w-mx-350,22},caption,14,fail?red:sub);
    int bx=w-pad;
    button(c,{bx-103,ty+4,103,34},busy ? StopBatch : RunAll,busy ? L"Stop" : L"Run all",busy?Icon::pause:Icon::play,true);
    button(c,{bx-228,ty+4,115,34},busy?0:NewCase,L"New case",Icon::plus);
    button(c,{bx-338,ty+4,100,34},!busy && pass+fail?SaveCases:0,L"Export",Icon::save);
    Box list{mx,iy,split-mx,h-pad-iy};
    c.box(list,11,white,fine);
    c.icon(Icon::search,mx+12,iy+16,16,muted);
    if (GetWindowTextLengthW(search)) button(c,{split-34,iy+9,26,28},ClearSearch,L"",Icon::close,false,true);
    c.rule(mx+1,iy+46,list.w-2);
    Box foot{mx+1,list.bottom()-46,list.w-2,45};
    c.rule(mx+1,foot.y,foot.w);
    Box filterBox{mx+10,foot.y+8,109,29};track(Failures,filterBox);
    c.box(filterBox,6,onlyFailures?paleRed:hot(Failures)?faint:white);
    c.box({filterBox.x+6,filterBox.y+8,14,14},3,onlyFailures?red:white,onlyFailures?red:0x9DB1AD);
    if (onlyFailures) c.icon(Icon::check,filterBox.x+7,filterBox.y+9,12,white);
    c.label({filterBox.x+26,filterBox.y,82,29},L"Failed only",13,onlyFailures?red:sub,500);
    button(c,{split-139,foot.y+7,128,31},busy || filtered.empty()?0:RunFilter,
        L"Run "+std::to_wstring(filtered.size())+L" cases",Icon::play,false,true);
    rows.area={mx,iy+48,list.w,foot.y-iy-50};
    listRows=std::max(1,rows.area.h/rowHeight);
    scrollbar(c,rows,int(filtered.size()),listRows);
    if (filtered.empty()) c.label({mx+15,iy+64,list.w-30,90},onlyFailures?L"No failed cases in this view.":L"No matching cases.",14,muted,500,DT_WORDBREAK);
    for(int k=0;k<listRows && k+rows.top<int(filtered.size());++k) {
        int i=filtered[k+rows.top];auto& item=data[i];int id=CaseId+i;
        Box b{mx+7,rows.area.y+k*rowHeight+2,list.w-17,rowHeight-3};track(id,b);
        if (current==i || hot(id)) c.box(b,7,current==i?light:faint);
        int x=b.x+17,y=b.y+b.h/2;
        if (results[i]) {
            bool ok=results[i]->passed;
            c.box({x-8,y-8,16,16},8,ok?teal:red);
            c.icon(ok?Icon::check:Icon::close,x-6,y-6,12,white);
        } else c.box({x-6,y-6,13,13},7,white,0xA9BBB7);
        c.label({x+18,y-21,b.w-49,22},item.title,14,i==current?teal:ink,600);
        c.label({x+18,y+1,b.w-49,19},item.group,12,muted);
        if(i==current) c.icon(Icon::chevron,b.end()-17,y-7,14,teal);
    }
    if (current>=0) detail(c);
    else {
        int x=split+gap;Box b{x,iy,w-pad-x,h-pad-iy};
        c.box(b,11,white,fine);c.icon(Icon::flask,x+b.w/2-18,iy+b.h/2-62,36,teal);
        c.label({x,iy+b.h/2-8,b.w,26},L"Choose a case to inspect",17,ink,600,DT_CENTER);
    }
}
void App::detail(Canvas& c){
    auto& item=data[current];
    const auto& result=results[current];bool busy=!queued.empty();
    const bool small=h<680;
    int x=split+gap,y=iy;Box b{x,y,w-pad-x,h-pad-y};
    c.box(b,11,white,fine);
    int margin=b.w<470?13:21,ix=x+margin,inner=b.w-2*margin;
    int ty=y+(small?9:15);
    Text profile=item.policy.allows() ? Text(modeNames[int(item.options.mode)]) : Text(policyNames[guardIndex(item.policy)]);
    if (item.options.zhuyin && item.group!=L"Zhuyin") profile+=L"  ·  Zhuyin";
    if (item.options.traditional) profile+=item.options.hongKong ? L"  ·  繁體 HK" : L"  ·  繁體 TW";
    if (!item.options.automatic) profile+=L"  ·  Manual";
    c.label({ix,ty,inner-177,22},item.group+L"   /   "+profile,13,teal,600);
    if (item.policy.allows()) button(c,{ix+inner-(result?172:92),ty-3,93,28},Compare,L"Compare",Icon::layers,false,true);
    if (result) pill(c,{ix+inner-69,ty,69,23},result->passed?L"Passed":L"Failed",result->passed?teal:red,result->passed?mint:paleRed);
    c.label({ix,ty+23,inner,31},item.title,19,ink,600);
    c.label({ix,ty+56,inner,small?34:43},item.hint,small?12:13,sub,400,DT_WORDBREAK);
    ty+=small?92:106;
    int lineH=std::clamp((b.h-(small?264:303))/4,25,52);
    auto field=[&](View title,View value,Color fg=ink) {
        c.label({ix,ty,78,lineH},title,12,muted,600);
        c.label({ix+80,ty,inner-80,lineH},value,14,fg,400,0,true);
        ty+=lineH;
    };
    const auto hidden=item.policy.sensitive;
    auto initial=hidden ? Text(L"Hidden") :
        marked(item.left+item.selected+item.right,{item.left.size(),item.selected.size()});
    field(L"Start",initial);
    field(L"Input",hidden?L"Hidden":visible(item.keys));
    field(L"Expected",hidden?L"Hidden":visible(item.expected));
    field(L"Actual",!result ? L"Run to compare" : hidden ? L"Hidden":visible(result->actual),
           !result ? muted : result->passed?teal:red);
    if (result && !result->passed) c.label({ix,ty,inner,22},result->detail,12,red,600);
    ty+=small?7:18;
    if (result && !result->passed && small) ty+=11;
    int fy=b.bottom()-(small?49:61);
    c.rule(ix,ty,inner);
    ty+=small?5:13;
    int count=result?int(result->steps.size()):0;
    if (count && !item.redacted()) button(c,{ix,ty,103,28},FullTrace,L"Full trace",Icon::document,false,true);
    else c.label({ix,ty,105,28},L"Step trace",14,ink,600);
    if (count) {
        Text fraction=std::to_wstring(step)+L" / "+std::to_wstring(count);
        c.label({ix+105,ty,inner-246,28},fraction,12,muted,600,DT_RIGHT);
        const int left=ix+inner-135;
        button(c,{left,ty,30,27},step?PrevTrace:0,L"",Icon::left);
        button(c,{left+35,ty,64,27},PlayTrace,playing?L"Pause":L"Play",playing?Icon::pause:Icon::play);
        button(c,{left+104,ty,30,27},step<count?NextTrace:0,L"",Icon::chevron);
        ty+=35;
        c.box({ix,ty,inner,4},2,fine);
        if (step) c.box({ix,ty,std::max(2,inner*step/count),4},2,teal);
        ty+=8;
        const Step* s=step ? &result->steps[step-1] : nullptr;
        Text event=s?s->key+L"   ·   "+s->action:L"Initial document";
        if (s && !s->preview.empty()) event+=L"   ·   "+s->preview;
        c.label({ix,ty,inner-84,22},event,13,teal,600);
        if (s) c.label({ix+inner-82,ty,82,22},num(s->us)+L" µs",12,sub,400,DT_RIGHT,true);
        ty+=24;
        if(fy-ty>18) {
            const auto snapshot=!s || hidden ? initial :
                s->selection ? marked(s->text,*s->selection) : Text(L"Snapshot limit reached");
            c.label({ix,ty,inner,fy-ty-3},snapshot,15,ink,400,DT_WORDBREAK);
        }
    } else {
        c.label({ix,ty+31,inner,fy-ty-37},L"Run this case to step through each key and its resulting text.",14,sub,400,DT_WORDBREAK);
    }
    c.rule(x+1,fy,b.w-2);
    int cy=fy+(small?8:13);
    button(c,{ix,cy,inner<389?66:91,32},busy||!item.policy.allows()?0:CopyCase,inner<389?L"Copy":L"Duplicate",Icon::plus,false,true);
    button(c,{ix+inner-232,cy,123,32},OpenLive,L"Open in editor",Icon::type);
    button(c,{ix+inner-100,cy,100,32},busy?0:RunOne,L"Run case",Icon::play,true);
}
} // namespace mori::play
