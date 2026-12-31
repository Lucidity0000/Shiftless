#pragma once
#include "mori.h"
#include <windows.h>

namespace mori::win {
bool manageWords(HWND owner,Session& session);
bool chooseShortcuts(HWND owner,Options& options);
Text commandName(Key command,const Options& options);
bool testManagement(HWND owner,const Lexicon& lex);
}
