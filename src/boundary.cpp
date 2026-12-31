#include "boundary.h"
#include "writing.h"
#include <algorithm>

namespace mori::assist {
namespace {
constexpr View stops=L".!?。！？";
constexpr View clauses=L",;:，、；：";
bool eligible(const Session& s,Context c) {
    const auto& o=s.options();
    const auto& a=o.assist;
    return c.allowed() && c.position>c.left.size() && c.selected.empty() && !s.predictionsPaused() &&
        s.panel().generation && s.panel().stamp==c.stamp() && !s.panel().expanded &&
        !s.panel().dismissed && s.panel().intent==Intent::typing &&
        o.mode!=Mode::code && o.mode!=Mode::literal && a.enabled && !a.manual &&
        a.review && (a.correction || a.proofreading) && a.minConfidence<=90;
}
bool low(wchar_t c) {return c>=0xdc00 && c<=0xdfff;}
// A sentence can end in a clock time. Keep the complete target for
// proofreading and the number-preservation check, but assess code syntax
// before a standalone H:MM or HH:MM instead of treating it as an identifier.
bool technicalSentence(View text) {
    if (!technical({text,{},{}})) return false;
    if (!text.empty() && stops.find(text.back())!=View::npos) text.remove_suffix(1);
    const auto space=text.find_last_of(L' ');
    if (space==View::npos || space==0) return true;
    const auto time=text.substr(space+1);
    if (time.size()!=4 && time.size()!=5) return true;
    const auto colon=time.size()-3;
    if (time[colon]!=L':' || time.substr(0,colon).find_first_not_of(L"0123456789")!=View::npos ||
        time.substr(colon+1).find_first_not_of(L"0123456789")!=View::npos || time[colon+1]>L'5' ||
        (colon==2 && time.substr(0,2)>L"23")) return true;
    return technical({text.substr(0,space),{},{}});
}
}

Edit ReviewPreview::replacement(View value) const {
    const View from=job.original;
    if (from.empty() || from==value) return {};
    // Replace only the smallest enclosing range. In particular, preserve
    // all following characters, even across a paragraph break.
    size_t begin=0,tail=0;
    while (begin<from.size() && begin<value.size() && from[begin]==value[begin]) ++begin;
    if (begin<from.size() && low(from[begin]) && begin) --begin;
    while (tail<from.size()-begin && tail<value.size()-begin &&
           from[from.size()-tail-1]==value[value.size()-tail-1]) ++tail;
    if (tail && low(from[from.size()-tail])) --tail;
    auto edit=Edit::replace(from.size()-begin+trailing,Text(value.substr(begin,value.size()-begin-tail)));
    edit.trailing=trailing+tail;
    return edit;
}
void BoundaryReview::clear() {
    if (pending_) engine_.cancel();
    pending_=false;
    job_={};proposal_={};
    end_=stamp_=position_=0;
    left_.clear();right_.clear();
}
bool BoundaryReview::matches(const Session& s,Context c) const {
    if (!end_ || !eligible(s,c) || s.options().assist!=job_.options.assist ||
        s.options().mode!=job_.options.mode || s.options().traditional!=job_.options.traditional ||
        s.options().hongKong!=job_.options.hongKong || c.right!=right_ ||
        c.position<position_ || c.position-end_>c.left.size() ||
        job_.original.size()>c.left.size()-(c.position-end_)) return false;
    for (const auto& change:proposal_.changes)
        if (s.rejected(View(job_.original).substr(change.start,change.length))) return false;
    const auto before=c.left.substr(0,c.left.size()-size_t(c.position-position_));
    // A sliding context may lose its first characters. Only append-only
    // typing is valid and the complete source must still be in range.
    return View(left_).ends_with(before) && before.size()==std::min(left_.size(),
        LeftLimit-size_t(c.position-position_)) && !s.rejected(job_.original);
}
void BoundaryReview::observe(const Session& s,Context context) {
    const auto c=context.bounded();
    if (!eligible(s,c) || c.left.empty()) {if (end_) clear();return;}
    if (end_) {
        if (!matches(s,c)) clear();
        else {
            if (c.stamp()==stamp_) return;
            stamp_=c.stamp();position_=c.position;left_=c.left;
        }
    }
    const auto& a=s.options().assist;
    auto target=c.left;
    auto ch=target.back();
    const bool enter=ch==L'\r' || ch==L'\n';
    const bool space=ch==L' ';
    if (space) {
        if (!a.space || !a.correction) return;
        target.remove_suffix(1);
        if (target.empty() || target.back()==L' ' || stops.find(target.back())!=View::npos ||
            clauses.find(target.back())!=View::npos) return;
        // Keep a completed sentence marked while the next one is typed.
        if (end_ && (visible() || pending_) && stops.find(job_.original.back())!=View::npos) return;
    } else if (enter) {
        if (!a.proofreading) return;
        target.remove_suffix(1);
        if (ch==L'\n' && target.ends_with(L'\r')) target.remove_suffix(1);
    } else if (!a.punctuation || !a.proofreading ||
               (stops.find(ch)==View::npos && clauses.find(ch)==View::npos)) return;
    if (target.empty()) return;
    const auto end=target.size();
    target=target.substr(target.find_last_of(L"\r\n")+1);
    if (target.empty()) return;
    if (!a.paragraph) target=target.substr(target.substr(0,target.size()-1).find_last_of(stops)+1);
    if (target.size()==end && c.position>c.left.size()+1) {
        // Never treat a truncated word as the start of a sentence.
        const auto split=target.find_first_of(stops);
        if (split==View::npos) return;
        target.remove_prefix(split+1);
    }
    while (target.starts_with(L' ')) target.remove_prefix(1);
    if (target.size()<2 || technicalSentence(target) || s.rejected(target) ||
        target.find_first_of(L"@/\\_=\t")!=View::npos) return;
    const auto anchor=c.position-(c.left.size()-end);
    if (end_==anchor && target==job_.original) return;
    Request request;
    request.action=Action::review;request.scope=Scope::selection;request.useModel=false;
    auto job=prepare(s,{{},target,{},c.policy,anchor-target.size()},request);
    if (!job) return;
    clear();
    job_=std::move(job);
    left_=c.left;right_=c.right;position_=c.position;stamp_=c.stamp();end_=anchor;
    try {
        engine_.submit(job_);
        pending_=true;
    } catch (...) {clear();}
}
bool BoundaryReview::poll(const Session& s,Context context) {
    if (!pending_) return false;
    auto c=context.bounded();
    if (!matches(s,c) || c.stamp()!=stamp_) {clear();return false;}
    auto result=engine_.poll();
    if (!result) return false;
    pending_=false;
    for (auto& alt:result->alternatives) {
        if (alt.changes.empty()) continue;
        std::erase_if(alt.changes,[&](const Change& change){
            const auto word=View(job_.original).substr(change.start,change.length);
            return change.style || s.rejected(word) || s.vocabulary().lookup(lower(word));
        });
        if (alt.changes.empty()) continue;
        auto value=combine(job_,alt,std::vector<bool>(alt.changes.size(),true));
        if (value==job_.original) continue;
        alt.text=std::move(value);
        proposal_=std::move(alt);
        return true;
    }
    clear();
    return false;
}
Text BoundaryReview::caption() const {
    if (!visible()) return {};
    const auto& change=proposal_.changes.front();
    auto from=job_.original.substr(change.start,change.length);
    auto out=L"F"+std::to_wstring(job_.options.shortcuts[3]-0x70+1)+L"  ·  "+
        (from.empty() ? Text(L"∅") : from)+L" → "+(change.text.empty() ? L"∅" : change.text);
    if (proposal_.changes.size()>1) out+=L"  +"+std::to_wstring(proposal_.changes.size()-1);
    return out;
}
std::optional<ReviewPreview> BoundaryReview::preview(const Session& s,Context context) const {
    auto c=context.bounded();
    if (!visible() || !matches(s,c) || stamp_!=c.stamp()) return {};
    return ReviewPreview{job_,proposal_,size_t(c.position-end_)};
}
}
