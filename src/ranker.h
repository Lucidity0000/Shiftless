#pragma once
#include "mori.h"
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace mori {
bool credentialContext(View text);
bool factualSlot(View left);
#if MORI_WITH_LLM
// Check the borrowed suffix including the raw reading before queuing it.
bool shouldRank(const Panel&,View text,View right,const Options&);
bool canFinishWord(const Lexicon&,const Panel&,View prefix);
#endif
// One pending job; a busy worker never stalls the input thread.
class Ranker {
    std::mutex mutex_;
    std::condition_variable ready_;
    std::optional<RankRequest> job_;
    std::optional<Ranking> result_;
    bool stop_ = false;
    bool shared_ = false;
    std::atomic<uint64_t> epoch_{0};
    std::atomic_bool pending_{false};
    std::thread worker_;
    void run();
public:
    explicit Ranker(bool shared=false) : shared_(shared) {}
    ~Ranker();
    void submit(RankRequest);
    std::optional<Ranking> poll();
    void clear();
    bool pending() const {return pending_.load();}
    void setShared(bool enabled);
};
} // namespace mori
