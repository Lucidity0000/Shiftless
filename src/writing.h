#pragma once
#include "mori.h"
namespace mori {
Text mapChinese(View text,bool traditional,bool hongKong=false,View left={},View right={});
Text regionalChinese(View traditionalText,bool hongKong);
Text mapWidth(View,bool wide);
Panel review(Context,bool traditional,bool hongKong=false);
View agreementSubject(View last, View previous, View earlier);
bool technical(Context);
}
