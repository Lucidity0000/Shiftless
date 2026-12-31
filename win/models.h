#pragma once
#include <windows.h>
#include "mori.h"

namespace mori::win {
bool chooseModels(HWND owner,Options& options);
bool testModels(HWND owner);
}
