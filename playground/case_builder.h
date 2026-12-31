#pragma once
#include "cases.h"

namespace mori::play {
struct CaseBuilder {
    std::vector<Case>& all;
    View group;

    Case& add(View title,View hint,View keys,View expected,View left={},View selected={},View right={}) {
        all.push_back({Text(group),Text(title),Text(hint),Text(left),Text(selected),Text(right),Text(keys),Text(expected)});
        return all.back();
    }
};
} // namespace mori::play
