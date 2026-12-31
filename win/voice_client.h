#pragma once
#include "mori.h"

namespace mori::voice {
enum class Kind { partial, final, error };
struct Hint {
    size_t start,length;
    Text alternative;
    float score;
};
std::vector<Hint> remapHints(View source,View edited,const std::vector<Hint>& hints);
struct Result {
    Kind kind;
    Text text, language;
    std::vector<Hint> hints{};
};
bool permitted();
std::vector<Text> packs(void* module=nullptr);

class Client {
    struct Request;
    std::unique_ptr<Request> active;
public:
    Client();
    ~Client();
    bool start(void* module=nullptr,View pack={});
    void stop();
    void cancel();
    std::optional<Result> poll();
};
} // namespace mori::voice
