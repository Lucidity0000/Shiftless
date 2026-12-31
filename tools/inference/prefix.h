#pragma once
#include "llama.h"
#include <windows.h>
#include <cstring>
#include <span>

namespace mori::local {
// Repeated records inside one read-only resource. Compare the actual
// tokenization, including ChatML markers, before restoring a sequence.
struct Header {
    uint32_t tokens;
    uint32_t bytes;
};
struct Prefix {
    int tokens=0;
    std::span<const uint8_t> state;
};
inline std::span<const uint8_t> prefixes(HMODULE module=nullptr) {
    const auto resource=FindResourceW(module,MAKEINTRESOURCEW(1),MAKEINTRESOURCEW(10)); // RCDATA
    if (!resource) return {};
    const auto data=static_cast<const uint8_t*>(LockResource(LoadResource(module,resource)));
    if (!data) return {};
    return {data,SizeofResource(module,resource)};
}
inline Prefix matchPrefix(std::span<const uint8_t> data,std::span<const llama_token> prompt) {
    while (data.size()>=sizeof(Header)) {
        Header header;
        std::memcpy(&header,data.data(),sizeof(header));
        data=data.subspan(sizeof(header));
        const size_t size=sizeof(llama_token)*size_t(header.tokens);
        if (!header.tokens || !header.bytes || size>data.size() || header.bytes>data.size()-size) return {};
        // At least one prompt token has to remain to compute the next logits.
        if (header.tokens<prompt.size() && !std::memcmp(data.data(),prompt.data(),size))
            return {int(header.tokens),data.subspan(size,header.bytes)};
        data=data.subspan(size+header.bytes);
    }
    return {};
}
}
