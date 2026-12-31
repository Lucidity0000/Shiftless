#pragma once
#include <windows.h>
#include "mori.h"
namespace mori {
inline Lexicon embedded(HMODULE module = nullptr) {
    HRSRC id=FindResourceW(module,MAKEINTRESOURCEW(101),RT_RCDATA);
    if (!id) return {nullptr,0};
    Lexicon lex{LockResource(LoadResource(module,id)),SizeofResource(module,id)};
    if (auto en=FindResourceW(module,MAKEINTRESOURCEW(102),RT_RCDATA))
        lex.attachEnglish(LockResource(LoadResource(module,en)),SizeofResource(module,en));
    if (auto zh=FindResourceW(module,MAKEINTRESOURCEW(103),RT_RCDATA))
        lex.attachZhuyin(LockResource(LoadResource(module,zh)),SizeofResource(module,zh));
    if (auto tc=FindResourceW(module,MAKEINTRESOURCEW(105),RT_RCDATA))
        lex.attachTraditional(LockResource(LoadResource(module,tc)),SizeofResource(module,tc));
    return lex;
}
}
