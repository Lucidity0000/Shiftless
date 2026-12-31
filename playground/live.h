#pragma once
#include "host.h"
#include "ranker.h"
#include "cases.h"
#if MORI_WITH_LLM
#include "boundary.h"
#endif
#include <memory>

namespace mori::play {
using win::WindowText;

// One independent session per editor. The parent routes EN_CHANGE and
// EN_SELCHANGE to refresh(), keydown to handleKey(), and a timer to poll().
// On change, WM_APP+55 carries the child ID and HWND. No text is posted.
class Live {
    friend class App;
public:
    explicit Live(const Lexicon&);
    ~Live();
    Live(const Live&)=delete;
    Live& operator=(const Live&)=delete;
    bool create(HWND parent, int id);
    HWND hwnd() const {return edit_;}
    void reset(Options,Policy,View left={},View selection={},View right={});
    void configure(Options,Policy,bool semantic);
    void refresh();
    bool key(Event);
    bool handleKey(WPARAM vk);
    bool pick(size_t index);
    bool addWord(View key,View value);
    void forget();
    const Panel& panel() const {return session_.panel();}
    WindowText snapshot() const;
    Options options() const {return session_.options();}
    Policy policy() const {return policy_;}
    double lastMicros() const {return micros_;}
    Text lastAction() const {return action_;}
    // True while a background job needs another timer tick.
    bool poll();

    // Script helpers include the editor's default action when Shiftless declines.
    bool play(const Action&);
    Text replayPreview() const {return replay_.active ? replay_.preview : preview(panel());}
    void type(wchar_t ch);
    void erase();
    bool rank();
    void blur();
private:
    Session session_;
    VoiceReplay replay_;
#if MORI_WITH_LLM
    assist::BoundaryReview review_;
#endif
    Policy policy_{};
    std::unique_ptr<Ranker> ranker_;
    HWND edit_{},parent_{};
    HMODULE richEdit_{};
    WNDPROC original_{};
    int id_{};
    bool ole_=false;
    bool semantic_=true, changing_=false, replaying_=false, composing_=false;
    double micros_=0;
    Text action_=L"Ready";
    uint64_t submitted_=0,ranked_=0;
    bool allowed() const;
    void notify();
    void interest(const WindowText&);
    void clearPending();
    void paintGhost(HDC) const;
    bool apply(const WindowText&,const Edit&);
    bool acceptRank(const Ranking&);
    static LRESULT CALLBACK proc(HWND,UINT,WPARAM,LPARAM);
};
} // namespace mori::play
