#include "app.h"

namespace mori::play {
void App::startBench(){
    if (job) {job->cancel=true;return;}
#if MORI_WITH_LLM
    if (labJob) {message(L"Wait for the assistance comparison to finish.");return;}
#endif
    if (!queued.empty()) {message(L"Wait for the scenario run to finish.");return;}
    job=std::make_unique<Task>(lex);
    SetTimer(window,1,25,nullptr);
}
void App::performance(Canvas& c) {
    int x=pad+8,y=header+(h<642?9:18);
    int content=w-2*x;
    c.label({x,y,content-270,35},L"Benchmarks",25,ink,650);
    c.label({x,y+36,content-250,22},L"Measure local input latency in microseconds on nine synthetic workloads.",14,sub);
    button(c,{w-x-250,y+6,96,34},!job && !report.rows.empty()?SaveBench:0,L"Export",Icon::save);
    button(c,{w-x-145,y+6,145,34},StartBench,job?L"Stop run":L"Run benchmarks",job?Icon::pause:Icon::play,true);
    int top=iy;
    if (job) {
        int v=job->progress.load();
        c.box({x,top-7,content,4},2,fine);
        c.box({x,top-7,std::max(2,v*content/100),4},2,teal);
    }
    const bool ready=!report.rows.empty();
    if (!ready) {
        Box card{x,top,content,h-top-pad};
        c.box(card,12,white,fine);
        int mid=card.y+card.h/2,center=w/2;
        c.box({center-32,mid-144,64,64},18,light);
        c.icon(Icon::speed,center-18,mid-130,36,teal);
        c.label({x,mid-62,content,33},job?L"Measuring the engine…":L"Test your machine",23,ink,600,DT_CENTER);
        c.label({x,mid-21,content,24},L"Mixed typing, English, romaji, Pinyin, Zhuyin, long documents, rescue, review and INT8 ranking.",15,sub,400,DT_CENTER);
        c.label({x,mid+10,content,24},L"Each run uses fixed samples and leaves your live drafts untouched.",14,sub,400,DT_CENTER);
        if (job) c.label({x,mid+57,content,35},std::to_wstring(job->progress.load())+L"% complete",17,teal,600,DT_CENTER);
        else button(c,{center-82,mid+57,164,39},StartBench,L"Run benchmarks",Icon::play,true);
        return;
    }
    const auto& selected=report.rows[metric];
    int legend=h>700?95:77;
    const int cw=(content-3*gap)/4;
    const Text values[]={num(report.privateKiB/1024.)+L" MiB",num(report.workingKiB/1024.)+L" MiB",
        num(report.packBytes/1048576.,2)+L" MiB",num(report.sessionBytes/1024.)+L" KiB"};
    constexpr View names[]={L"Process private commit",L"Process working set",L"Dictionary & index",L"Session object"};
    for (int i=0;i<4;++i) {
        Box b{x+i*(cw+gap),top,i==3?content-3*(cw+gap):cw,legend};
        c.box(b,10,white,fine);
        c.label({b.x+18,b.y+legend/2-29,b.w-34,22},names[i],13,sub,500);
        c.label({b.x+17,b.y+legend/2-7,b.w-33,36},values[i],23,i==0?teal:ink,650);
    }
    top+=legend+gap;
    int bottom=h-pad;
    Box table{x,top,content,bottom-top};
    c.box(table,11,white,fine);
    const int stride=std::clamp((table.h-123)/int(report.rows.size()),33,53);
    int n=std::max(1,(table.h-121)/stride);
    benchRows.area={x,top+43,content,table.h-121};
    scrollbar(c,benchRows,int(report.rows.size()),n);
    int countX=x+content*28/100,dist=content*11/100;
    int spark=x+content*76/100;
    c.label({x+22,top,175,42},L"Workload",13,muted,600);
    constexpr View heads[]={L"Samples",L"p50",L"p95",L"p99",L"Max"};
    for(int i=0;i<5;++i) c.label({countX+i*dist-dist+4,top,dist-4,42},heads[i],13,muted,600,DT_RIGHT);
    c.label({spark,top,content/5,42},L"p95 by batch",13,muted,600);
    c.rule(x+1,top+42,content-2,fine);
    for(int j=0;j<n && benchRows.top+j<int(report.rows.size());++j) {
        int i=benchRows.top+j,id=MetricId+i;
        const auto& row=report.rows[i];
        Box b{x+7,top+46+j*stride,content-20,stride-2};
        track(id,b);
        if (metric==i || hot(id)) c.box(b,6,i==metric?light:faint);
        c.label({x+22,b.y,dist+38,b.h},row.name,14,i==metric?teal:ink,600);
        Text numbers[]={std::to_wstring(row.samples),num(row.p50,2),num(row.p95,2),num(row.p99,2),num(row.worst,2)};
        for(int k=0;k<5;++k) c.label({countX+dist*k-dist+4,b.y,dist-4,b.h},numbers[k],14,k==3?teal:ink,k==3?600:400,DT_RIGHT,true);
        c.plot({spark,b.y+8,table.end()-spark-31,b.h-16},row.trend,metric==i?teal:0x629989);
    }
    c.rule(x+17,bottom-70,content-34);
    c.label({x+21,bottom-67,content-42,30},selected.name+L"    ·    "+selected.description,14,ink,600);
    c.label({x+21,bottom-39,content-42,29},L"Timings exclude display and Windows key routing. Charts scale separately. Memory includes the whole playground process.",13,muted);
}
} // namespace mori::play
