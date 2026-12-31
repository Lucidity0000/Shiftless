#include "app.h"

namespace mori::play {
namespace {
constexpr unsigned delays[]={0,100,500,1500};
Text timing(double us) {return us>0?num(us,1)+L" µs":L"—";}
Text memory(uint64_t kib){return kib?num(kib/1024.,2)+L" MiB":L"—";}
Text expected(const Trial& test,bool model) {
    if (test.action==assist::Action::reply)
        return model ? L"Question including “"+Text(test.required)+L"”" : L"Keep message without a draft";
    if (test.automatic()) {
        if (test.expected.empty()) return L"No insertion";
        if (test.event==BeforeReply::compact) return visible(test.expected)+L" with typing model only";
        return visible(test.expected);
    }
    Text expectation(test.expected);
    if (!test.alternative.empty()) expectation+=L"   /   "+Text(test.alternative);
    if (!test.required.empty()) expectation=L"Keep   "+Text(test.required);
    if (expectation.empty()) return L"Ignore stale suggestions";
    return expectation;
}
Text details(const Trial& test,const TrialResult& row) {
    if (test.redacted()) return L"Protected test. Only the verdict is retained in reports.";
    Text info=Text(test.title)+L"    /    "+Text(taskName(test.action))+L"\r\n"+row.status+L"\r\n";
    auto line=[&](View name,View content){info+=L"\r\n"+Text(name)+L"    "+Text(content);};
    line(L"Assistance off",visible(row.baseline));
    line(L"Permitted text",visible(row.context));line(L"Target",visible(row.target));
    if (!test.instruction.empty()) line(L"Instruction",test.instruction);
    line(L"Expected",expected(test,row.modelRequested));
    line(L"Requirement",test.action==assist::Action::reply ?
        L"Use only the selected message and the instruction. Insert a draft after the message. Keep the signature." :
        test.automatic() ? L"Keep the draft intact until Tab. Leave Right Arrow to the editor." :
        L"Keep both sides of the selection intact.");
    if (test.human) line(L"Human review",L"Verify meaning and tone.");
    info+=L"\r\n";
    for (size_t i=0;i<row.alternatives.size();++i)
        line(L"Option "+std::to_wstring(i+1),row.alternatives[i]);
    line(L"Proposed",visible(row.proposal));
    line(L"Accepted document",visible(row.accepted));
    info+=L"\r\n";
    line(L"Provider",row.generated?L"Local model":row.modelRequested?L"Local rules (fallback)":L"Local rules");
    line(L"Simulated delay",std::to_wstring(row.delayMs)+L" ms");
    line(L"Assistance off check",timing(row.offUs));
    line(L"First result including delay",timing(row.firstUs));
    line(L"First visible proposal",timing(row.paintUs));
    line(L"Repeat without delay",timing(row.repeatUs));
    line(L"Cancellation",timing(row.cancelUs));line(L"Mixed typing p99",timing(row.typingP99));
    line(L"Playground private memory before / active / after",memory(row.beforeKiB)+L" / "+memory(row.activeKiB)+L" / "+memory(row.idleKiB));
    line(L"Model peak private / working set",memory(row.workerKiB)+L" / "+memory(row.workingSetKiB));
    info+=L"\r\n\r\nAn em dash means no measurement. First paint requires the case to stay visible.";
    return info;
}
}
void App::labCommand(int id) {
    const int count=int(trials.size());
    if (id>=TrialId && id<TrialId+count) {
        if (trial!=id-TrialId) watched=-1;
        trial=id-TrialId;
        trialRows.ensure(trial,std::max(1,trialRows.area.h/42));
    } else if (id==RunTrials || id==RunTrial || id==RunPeople) {
        if (labJob) {if (id==RunTrials) labJob->cancel=true;return;}
        if (job || !queued.empty()) {message(L"Finish the current run before comparing assistance.");return;}
        if (id==RunPeople) {
            trial=int(peopleTrialStart());
            trialRows.top=trial;
            trialRows.clamp();
        }
        const int first=id==RunTrials?0:trial;
        const int end=id==RunTrial?trial+1:count;
        for (int i=first;i<end;++i) trials[i].reset();
        watched=trial;
        labJob=std::make_unique<TrialTask>(lex,first,end,delays[delay],useModel);
        SetTimer(window,1,25,nullptr);
    } else if (id==TrialDelay) {
        delay=(delay+1)%int(std::size(delays));
        message(L"Next run adds "+std::to_wstring(delays[delay])+L" ms. Late replies always wait at least 20 ms.");
    } else if (id==TrialBackend) {
        if (!useModel && !assist::available()) {message(L"No local model found. You can still compare the built-in rules.");return;}
        useModel=!useModel;
        message(useModel?L"Next run uses the local model with fallback.":L"Next run uses reproducible local rules.");
    } else if (id==SaveTrials) {
        if (saveReport(window,L"shiftless-assistance.json",exportTrials(trials))) message(L"Saved the assistance report.");
    } else if (id==TrialDetails && trials[trial]) trialDialog(window,details(trialCases()[trial],*trials[trial]));
}
void App::labTick() {
    auto& task=*labJob;
    bool done=task.done;
    const int ready=task.ready;
    const bool update=done || ready>task.consumed ||
        (trial>=task.consumed && trial<task.end && !paintingTrial && task.previews[trial-task.first].ready);
    for (;task.consumed<ready;++task.consumed) {
        const auto i=task.consumed;
        auto& row=task.rows[i-task.first];
        row.paintUs=task.previews[i-task.first].paintUs;
        trials[i]=std::move(row);
    }
    if (done) {
        if (task.cancel && page==Lab) message(L"Stopped. Completed comparisons are available.");
        else if (page==Lab && task.first==int(peopleTrialStart()) && task.end==int(trials.size())) {
            int passed=0;
            for (int i=task.first;i<task.end;++i) if (trials[i] && trials[i]->passed) ++passed;
            message(std::to_wstring(passed)+L" of "+std::to_wstring(task.end-task.first)+L" People trials passed.");
        }
        labJob.reset();
    }
    if (page==Lab && update) repaint();
}
void App::labPainted() {
    if (watched!=trial) return;
    auto record=[](auto& item) {
        item.paintUs=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-item.submitted).count();
    };
    if (trials[trial]) record(*trials[trial]);
    else if (labJob) record(labJob->previews[trial-labJob->first]);
    watched=-1;
    repaint();
}
void App::lab(Canvas& c) {
    const auto catalog=trialCases();
    const auto& test=catalog[trial];
    const auto& record=trials[trial];
    const bool hidden=test.redacted(),busy=bool(labJob);
    const int edge=w-pad,ty=header+(h<633?7:15);
    c.label({pad,ty,233,35},L"LLM trials",25,ink,650);
    int complete=0,passed=0;
    for (auto& row:trials) if (row) {++complete;passed+=row->passed;}
    const Text progress=std::to_wstring(passed)+L" passed   ·   "+std::to_wstring(complete-passed)+L" failed   ·   "+
        std::to_wstring(trials.size()-complete)+L" untested";
    c.label({pad,ty+35,edge-pad,22},progress+L"      Compare assistance on and off in isolated sessions.",14,sub);
    button(c,{edge-588,ty+2,121,33},busy?0:TrialBackend,useModel?L"Local model":L"Local rules",Icon::layers);
    button(c,{edge-457,ty+2,139,33},busy?0:TrialDelay,L"Delay "+std::to_wstring(delays[delay])+L" ms",Icon::clock);
    button(c,{edge-308,ty+2,88,33},busy||!complete?0:SaveTrials,L"Export",Icon::save);
    button(c,{edge-210,ty+2,103,33},busy?0:RunTrial,L"Compare",Icon::flask);
    button(c,{edge-97,ty+2,97,33},RunTrials,busy?L"Stop":L"Run all",busy?Icon::pause:Icon::play,true);
    int width=std::clamp((w-2*pad)/3,266,363);
    Box list{pad,iy,width,h-pad-iy};
    c.box(list,11,white,fine);
    c.label({pad+17,iy+2,width-139,40},L"EXAMPLES",12,muted,600);
    button(c,{list.end()-117,iy+6,108,30},busy?0:RunPeople,L"Run people",Icon::person);
    c.rule(pad+1,iy+42,width-2);
    trialRows.area={pad,iy+48,width,list.h-53};
    int count=std::max(1,trialRows.area.h/42);
    scrollbar(c,trialRows,int(catalog.size()),count);
    for (int j=0;j<count && trialRows.top+j<int(catalog.size());++j) {
        int i=trialRows.top+j,id=TrialId+i;
        Box row{pad+7,iy+48+j*42,width-17,40};
        track(id,row);if (i==trial || hot(id)) c.box(row,7,i==trial?mint:faint);
        bool pending=busy && i==labJob->consumed;
        auto inkColor=i==trial?teal:ink;
        auto badge=trials[i]?(trials[i]->passed?teal:red):pending?orange:muted;
        if (trials[i] || pending) c.icon(pending?Icon::clock:trials[i]->passed?Icon::check:Icon::close,
            row.x+10,row.y+12,16,badge);
        else c.box({row.x+12,row.y+14,12,12},6,white,fine);
        c.label({row.x+33,row.y,row.w-39,40},catalog[i].title,14,inkColor,i==trial?600:500);
    }
    Box panel{list.end()+gap,iy,edge-list.end()-gap,list.h};c.box(panel,11,white,fine);
    const int ix=panel.x+18,inner=panel.w-36;
    bool pending=busy && trial>=labJob->consumed && trial<labJob->end;
    Text label=trial>=int(peopleTrialStart())?L"People   ·   ":L"";
    label+=taskName(test.action);
    c.label({ix,iy+9,inner-135,21},label,13,teal,600);
    c.label({ix,iy+30,inner,34},test.title,20,ink,600);
    if (record) button(c,{panel.end()-126,iy+10,111,30},hidden?0:TrialDetails,L"Full details",Icon::document);
    c.rule(ix,iy+69,inner);
    paintingTrial=false;
    if (hidden) {
        c.icon(Icon::shield,ix,iy+90,30,teal);
        c.label({ix,iy+134,inner,34},L"Inspection disabled",18,ink,600);
        c.label({ix,iy+173,inner,74},L"Protected and private tests export only the case number, verdict and redaction flag.",14,sub,400,DT_WORDBREAK);
        c.label({ix,iy+247,inner,30},record?record->status:pending?L"Checking…":L"Ready to compare",15,record&&!record->passed?red:teal,600);
        return;
    }
    int footer=panel.bottom()-(panel.h>485?134:106);
    int y=iy+75,step=(footer-y-9)/6;
    auto field=[&](View name,View value,Color color=ink) {
        c.label({ix,y,106,step},name,12,sub,600);
        c.label({ix+108,y,inner-108,step},value.empty()?L"—":visible(value),14,color,500);
        y+=step;
    };
    Text proposed=record?record->proposal:Text{};
    if (pending) {
        auto& preview=labJob->previews[trial-labJob->first];
        if (preview.ready) proposed=preview.proposal;
    }
    const bool reply=test.action==assist::Action::reply;
    const Text selected=L"["+Text(test.selection)+L"]";
    field(L"Scope",record?record->context:reply?selected:Text(test.left)+selected+Text(test.right));
    field(L"Target",record?View(record->target):test.selection);
    field(L"Expected",expected(test,record?record->modelRequested:useModel));
    field(L"Assistance off",record?View(record->baseline):View{});
    field(L"Proposal",proposed,teal);
    paintingTrial=!proposed.empty();
    field(L"Accepted",record?View(record->accepted):View{},teal);
    c.rule(ix,footer,inner);
    if (record) {
        const auto& r=*record;
        int stride=(panel.bottom()-footer-8)/4;
        const Text source=r.generated?L"Local model":r.modelRequested?L"Rules fallback":L"Local rules";
        c.label({ix,footer+4,inner,stride},source+L"   ·   "+r.status,14,r.passed?teal:red,600);
        c.label({ix,footer+4+stride,inner,stride},r.cancelUs>0?
            L"Cancel  "+timing(r.cancelUs)+L"      Mixed typing p99  "+timing(r.typingP99):
            L"First result  "+timing(r.firstUs)+L"      Visible  "+timing(r.paintUs)+L"      Repeat  "+timing(r.repeatUs),13,ink,500);
        c.label({ix,footer+4+2*stride,inner,stride},L"Playground before / active / idle    "+memory(r.beforeKiB)+L"  /  "+memory(r.activeKiB)+L"  /  "+memory(r.idleKiB),13,sub);
        c.label({ix,footer+4+3*stride,inner,stride},std::to_wstring(r.alternatives.size())+L" alternatives    ·    "+std::to_wstring(r.delayMs)+L" ms delay    ·    Model peak private  "+memory(r.workerKiB),13,sub);
    } else {
        c.label({ix,footer+11,inner,30},pending?L"Comparing…":L"Select Compare to run this case.",16,teal,600);
        c.label({ix,footer+45,inner,56},reply ? L"Reply intent   "+Text(test.instruction) :
            L"The first suggestion is accepted in a temporary document. Delayed cases test rejection before delivery.",14,sub,400,DT_WORDBREAK);
    }
}
}
