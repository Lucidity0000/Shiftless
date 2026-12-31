#pragma once
#include "case_builder.h"

namespace mori::play {
inline void appendMandarinCases(std::vector<Case>& all) {
    CaseBuilder b{all,L"Pinyin"};

    // Exercise the two input methods and both Zhuyin representations independently.
    // Keep the physical keys, tones and target spellings explicit in the fixtures.
    struct Reading { View pinyin, keys, symbols, simplified, taiwan; bool manualKeys=false; };
    constexpr Reading words[]={
        {L"ninhao",L"sup6cl3",L"ㄋㄧㄣˊㄏㄠˇ",L"您好",L"您好",true},
        {L"dajiahao",L"284ru8cl3",L"ㄉㄚˋㄐㄧㄚㄏㄠˇ",L"大家好",L"大家好"},
        {L"zaoshanghao",L"yl3g;4cl3",L"ㄗㄠˇㄕㄤˋㄏㄠˇ",L"早上好",L"早上好"},
        {L"wanshanghao",L"j03g;4cl3",L"ㄨㄢˇㄕㄤˋㄏㄠˇ",L"晚上好",L"晚上好"},
        {L"wanan",L"j030",L"ㄨㄢˇㄢ",L"晚安",L"晚安"},
        {L"xiexie",L"vu,4vu,4",L"ㄒㄧㄝˋㄒㄧㄝˋ",L"谢谢",L"謝謝"},
        {L"xiexieni",L"vu,4vu,4su3",L"ㄒㄧㄝˋㄒㄧㄝˋㄋㄧˇ",L"谢谢你",L"謝謝你"},
        {L"bukeqi",L"1j4dk4fu4",L"ㄅㄨˋㄎㄜˋㄑㄧˋ",L"不客气",L"不客氣"},
        {L"duibuqi",L"2jo41j4fu3",L"ㄉㄨㄟˋㄅㄨˋㄑㄧˇ",L"对不起",L"對不起"},
        {L"meiguanxi",L"ao6ej0vu4",L"ㄇㄟˊㄍㄨㄢㄒㄧˋ",L"没关系",L"沒關係"},
        {L"zaijian",L"y94ru04",L"ㄗㄞˋㄐㄧㄢˋ",L"再见",L"再見"},
        {L"qingwen",L"fu/3jp4",L"ㄑㄧㄥˇㄨㄣˋ",L"请问",L"請問"},
        {L"shengrikuaile",L"g/b4dj94xk4",L"ㄕㄥㄖˋㄎㄨㄞˋㄌㄜˋ",L"生日快乐",L"生日快樂"},
        {L"xinniankuaile",L"vupsu06dj94xk4",L"ㄒㄧㄣㄋㄧㄢˊㄎㄨㄞˋㄌㄜˋ",L"新年快乐",L"新年快樂"},
        {L"jiayou",L"ru8u.6",L"ㄐㄧㄚㄧㄡˊ",L"加油",L"加油"},
        {L"woaini",L"ji394su3",L"ㄨㄛˇㄞˋㄋㄧˇ",L"我爱你",L"我愛你"},
        {L"woxihuan",L"ji3vu3cj0",L"ㄨㄛˇㄒㄧˇㄏㄨㄢ",L"我喜欢",L"我喜歡"},
        {L"woxihuanni",L"ji3vu3cj0su3",L"ㄨㄛˇㄒㄧˇㄏㄨㄢㄋㄧˇ",L"我喜欢你",L"我喜歡你"},
        {L"zhongwen",L"5j/jp6",L"ㄓㄨㄥㄨㄣˊ",L"中文",L"中文"},
        {L"zhongguo",L"5j/eji6",L"ㄓㄨㄥㄍㄨㄛˊ",L"中国",L"中國"},
        {L"zhongguoren",L"5j/eji6bp6",L"ㄓㄨㄥㄍㄨㄛˊㄖㄣˊ",L"中国人",L"中國人"},
        {L"hanyu",L"c04m3",L"ㄏㄢˋㄩˇ",L"汉语",L"漢語"},
        {L"yingyu",L"u/m3",L"ㄧㄥㄩˇ",L"英语",L"英語"},
        {L"riyu",L"b4m3",L"ㄖˋㄩˇ",L"日语",L"日語"},
        {L"guoyu",L"eji6m3",L"ㄍㄨㄛˊㄩˇ",L"国语",L"國語"},
        {L"pinyin",L"qupup",L"ㄆㄧㄣㄧㄣ",L"拼音",L"拼音"},
        {L"zhuyin",L"5j4up",L"ㄓㄨˋㄧㄣ",L"注音",L"注音"},
        {L"hanzi",L"c04y4",L"ㄏㄢˋㄗˋ",L"汉字",L"漢字"},
        {L"fanti",L"z06wu3",L"ㄈㄢˊㄊㄧˇ",L"繁体",L"繁體"},
        {L"jianti",L"ru03wu3",L"ㄐㄧㄢˇㄊㄧˇ",L"简体",L"簡體"},
        {L"shurufa",L"gjbj4z83",L"ㄕㄨㄖㄨˋㄈㄚˇ",L"输入法",L"輸入法"},
        {L"zhuyinfuhao",L"5j4upzj6cl4",L"ㄓㄨˋㄧㄣㄈㄨˊㄏㄠˋ",L"注音符号",L"注音符號"},
        {L"shijie",L"g4ru,4",L"ㄕˋㄐㄧㄝˋ",L"世界",L"世界"},
        {L"riben",L"b41p3",L"ㄖˋㄅㄣˇ",L"日本",L"日本"},
        {L"dongjing",L"2j/ru/",L"ㄉㄨㄥㄐㄧㄥ",L"东京",L"東京"},
        {L"beijing",L"1o3ru/",L"ㄅㄟˇㄐㄧㄥ",L"北京",L"北京"},
        {L"shanghai",L"g;4c93",L"ㄕㄤˋㄏㄞˇ",L"上海",L"上海"},
        {L"shenzhen",L"gp5p4",L"ㄕㄣㄓㄣˋ",L"深圳",L"深圳"},
        {L"guangzhou",L"ej;35.",L"ㄍㄨㄤˇㄓㄡ",L"广州",L"廣州"},
        {L"xianggang",L"vu;e;3",L"ㄒㄧㄤㄍㄤˇ",L"香港",L"香港"},
        {L"taiwan",L"w96j0",L"ㄊㄞˊㄨㄢ",L"台湾",L"臺灣"},
        {L"taibei",L"w961o3",L"ㄊㄞˊㄅㄟˇ",L"台北",L"臺北"},
        {L"taizhong",L"w965j/",L"ㄊㄞˊㄓㄨㄥ",L"台中",L"臺中"},
        {L"tainan",L"w96s06",L"ㄊㄞˊㄋㄢˊ",L"台南",L"臺南"},
        {L"gaoxiong",L"elvm/6",L"ㄍㄠㄒㄩㄥˊ",L"高雄",L"高雄"},
        {L"taiwandaxue",L"w96j0284vm,6",L"ㄊㄞˊㄨㄢㄉㄚˋㄒㄩㄝˊ",L"台湾大学",L"臺灣大學"},
        {L"xuesheng",L"vm,6g/",L"ㄒㄩㄝˊㄕㄥ",L"学生",L"學生"},
        {L"laoshi",L"xl3g",L"ㄌㄠˇㄕˉ",L"老师",L"老師"},
        {L"xuexiao",L"vm,6vul4",L"ㄒㄩㄝˊㄒㄧㄠˋ",L"学校",L"學校"},
        {L"xuexi",L"vm,6vu6",L"ㄒㄩㄝˊㄒㄧˊ",L"学习",L"學習"},
        {L"gongzuo",L"ej/yji4",L"ㄍㄨㄥㄗㄨㄛˋ",L"工作",L"工作"},
        {L"pengyou",L"q/6u.3",L"ㄆㄥˊㄧㄡˇ",L"朋友",L"朋友"},
        {L"jintian",L"rupwu0",L"ㄐㄧㄣㄊㄧㄢ",L"今天",L"今天"},
        {L"mingtian",L"au/6wu0",L"ㄇㄧㄥˊㄊㄧㄢ",L"明天",L"明天"},
        {L"zuotian",L"yji6wu0",L"ㄗㄨㄛˊㄊㄧㄢ",L"昨天",L"昨天"},
        {L"tianqi",L"wu0fu4",L"ㄊㄧㄢㄑㄧˋ",L"天气",L"天氣"},
        {L"henhao",L"cp3cl3",L"ㄏㄣˇㄏㄠˇ",L"很好",L"很好"},
        {L"henhaochi",L"cp3cl3t",L"ㄏㄣˇㄏㄠˇㄔˉ",L"很好吃",L"很好吃"},
        {L"keyi",L"dk3u3",L"ㄎㄜˇㄧˇ",L"可以",L"可以"},
        {L"meiyou",L"ao6u.3",L"ㄇㄟˊㄧㄡˇ",L"没有",L"沒有"},
        {L"shijian",L"g6ru0",L"ㄕˊㄐㄧㄢ",L"时间",L"時間"},
        {L"xianzai",L"vu04y94",L"ㄒㄧㄢˋㄗㄞˋ",L"现在",L"現在"},
        {L"shouji",L"g.3ru",L"ㄕㄡˇㄐㄧˉ",L"手机",L"手機"},
        {L"diannao",L"2u04sl3",L"ㄉㄧㄢˋㄋㄠˇ",L"电脑",L"電腦"},
        {L"jiaozi",L"rul3y7",L"ㄐㄧㄠˇㄗ˙",L"饺子",L"餃子"},
        {L"kuaile",L"dj94xk4",L"ㄎㄨㄞˋㄌㄜˋ",L"快乐",L"快樂"},
        {L"toufa",L"w.6z83",L"ㄊㄡˊㄈㄚˇ",L"头发",L"頭髮"},
        {L"fazhan",L"z8503",L"ㄈㄚㄓㄢˇ",L"发展",L"發展"},
        {L"huanghou",L"cj;6c.4",L"ㄏㄨㄤˊㄏㄡˋ",L"皇后",L"皇后"},
        {L"yihou",L"u3c.4",L"ㄧˇㄏㄡˋ",L"以后",L"以後"},
        {L"ganbu",L"e041j4",L"ㄍㄢˋㄅㄨˋ",L"干部",L"幹部"},
        {L"ganjing",L"e0ru/4",L"ㄍㄢㄐㄧㄥˋ",L"干净",L"乾淨"},
        {L"ganshe",L"e0gk4",L"ㄍㄢㄕㄜˋ",L"干涉",L"干涉"},
        {L"ganbei",L"e01o",L"ㄍㄢㄅㄟ",L"干杯",L"乾杯",true},
        {L"mianbao",L"au041l",L"ㄇㄧㄢˋㄅㄠ",L"面包",L"麵包"},
        {L"miantiao",L"au04wul6",L"ㄇㄧㄢˋㄊㄧㄠˊ",L"面条",L"麵條"},
        {L"mianfen",L"au04zp3",L"ㄇㄧㄢˋㄈㄣˇ",L"面粉",L"麵粉"},
        {L"houmian",L"c.4au04",L"ㄏㄡˋㄇㄧㄢˋ",L"后面",L"後面"},
        {L"miandui",L"au042jo4",L"ㄇㄧㄢˋㄉㄨㄟˋ",L"面对",L"面對"},
        {L"limian",L"xu3au04",L"ㄌㄧˇㄇㄧㄢˋ",L"里面",L"裡面"},
        {L"gongli",L"ej/xu3",L"ㄍㄨㄥㄌㄧˇ",L"公里",L"公里"},
        {L"taifeng",L"w96z/",L"ㄊㄞˊㄈㄥ",L"台风",L"颱風"},
        {L"taideng",L"w962/",L"ㄊㄞˊㄉㄥ",L"台灯",L"檯燈"},
        {L"lifa",L"xu3z83",L"ㄌㄧˇㄈㄚˇ",L"理发",L"理髮"},
        {L"faxing",L"z83vu/6",L"ㄈㄚˇㄒㄧㄥˊ",L"发型",L"髮型"},
        {L"chufa",L"tjz8",L"ㄔㄨㄈㄚ",L"出发",L"出發"},
        {L"faxian",L"z8vu04",L"ㄈㄚㄒㄧㄢˋ",L"发现",L"發現"},
        {L"shugan",L"gj4e04",L"ㄕㄨˋㄍㄢˋ",L"树干",L"樹幹"},
        {L"ganzao",L"e0yl4",L"ㄍㄢㄗㄠˋ",L"干燥",L"乾燥"},
        {L"ganrao",L"e0bl3",L"ㄍㄢㄖㄠˇ",L"干扰",L"干擾"}
    };
    const auto pick=[](View value) {return L"{F6}{Pick:"+Text(value)+L"}";};
    for (const auto& word:words) {
        b.add(L"Select "+Text(word.pinyin)+L" → "+Text(word.taiwan),
              L"Choose the Traditional reading with F6 inside a quoted Pinyin passage.",
              pick(word.taiwan),L"「"+Text(word.taiwan)+L"」",L"「",word.pinyin,L"」").options.traditional=true;
    }
    b.group=L"Zhuyin";
    for (const auto& word:words) {
        b.add(Text(word.keys)+L" → "+Text(word.simplified),
              L"Type "+Text(word.symbols)+L" on the Taiwan Standard keyboard."+
                  (word.manualKeys ? L" Resolve the ambiguous keys with F6." : L" Space commits the reading."),
              Text(word.keys)+(word.manualKeys ? pick(word.simplified) : L"{Space}"),word.simplified).options.zhuyin=true;
    }
    b.group=L"Bopomofo";
    for (const auto& word:words) {
        b.add(Text(word.symbols)+L" → "+Text(word.taiwan),
              L"Type the phonetic symbols directly. Check the Traditional spelling and full-width stop.",
              Text(word.symbols)+L".",Text(word.taiwan)+L"。").options={.traditional=true,.zhuyin=true};
    }

    // Both directions matter. Simplifying collapses distinctions that a
    // subsequent conversion must recover from the phrase, even within one span.
    b.group=L"Traditional";
    struct Spelling { View simplified, taiwan, hongKong{}; };
    constexpr Spelling passages[]={
        {L"洗发水和护发素",L"洗髮水和護髮素"},
        {L"理发店开业了",L"理髮店開業了"},
        {L"长发变短发",L"長髮變短髮"},
        {L"发现一根白发",L"發現一根白髮"},
        {L"染发后出发",L"染髮後出發"},
        {L"公布发行日期",L"公佈發行日期"},
        {L"皇后后来去了哪里",L"皇后後來去了哪裡",L"皇后後來去了哪裏"},
        {L"王后和后代",L"王后和後代"},
        {L"后天以后",L"後天以後"},
        {L"太后身后的花园",L"太后身後的花園"},
        {L"清洁树干",L"清潔樹幹"},
        {L"干杯之后",L"乾杯之後"},
        {L"勤劳能干",L"勤勞能幹"},
        {L"干燥的空气",L"乾燥的空氣"},
        {L"干净的干洗店",L"乾淨的乾洗店"},
        {L"干部正在干活",L"幹部正在幹活"},
        {L"不要干涉别人的事",L"不要干涉別人的事"},
        {L"受到干扰的信号",L"受到干擾的信號"},
        {L"牛肉面和面包",L"牛肉麵和麵包"},
        {L"面对面交流",L"面對面交流"},
        {L"门口对面的面馆",L"門口對面的麵館"},
        {L"桌面上的面粉",L"桌面上的麵粉"},
        {L"一碗热汤面",L"一碗熱湯麵"},
        {L"表面积和体积",L"表面積和體積"},
        {L"公里数和里程表",L"公里數和里程錶"},
        {L"钟表和闹钟",L"鐘錶和鬧鐘"},
        {L"一见钟情",L"一見鍾情"},
        {L"三分钟后见",L"三分鐘後見"},
        {L"电子手表",L"電子手錶"},
        {L"复制这份文件",L"複製這份文件"},
        {L"复杂的数学题",L"複雜的數學題"},
        {L"恢复出厂设置",L"恢復出廠設置"},
        {L"重复播放音乐",L"重複播放音樂"},
        {L"修复损坏的图片",L"修復損壞的圖片"},
        {L"计算机系统",L"計算機系統"},
        {L"人际关系",L"人際關係"},
        {L"控制制造成本",L"控制製造成本"},
        {L"制作动画",L"製作動畫"},
        {L"一只小猫",L"一隻小貓"},
        {L"只有两只鸟",L"只有兩隻鳥"},
        {L"松树下很轻松",L"松樹下很輕鬆"},
        {L"历史博物馆",L"歷史博物館"},
        {L"日历上的节日",L"日曆上的節日"},
        {L"农历新年",L"農曆新年"},
        {L"经历了一场雨",L"經歷了一場雨"},
        {L"剩余时间",L"剩餘時間"},
        {L"白云和蓝天",L"白雲和藍天"},
        {L"准备好了吗",L"準備好了嗎"},
        {L"申请已获批准",L"申請已獲批准"},
        {L"征求大家的意见",L"徵求大家的意見"},
        {L"长征的故事",L"長征的故事"},
        {L"关于这本书",L"關於這本書"},
        {L"示范动作",L"示範動作"},
        {L"尽力而为",L"盡力而為"},
        {L"北斗七星与星座",L"北斗七星與星座"},
        {L"战斗结束",L"戰鬥結束"},
        {L"获得冠军",L"獲得冠軍"},
        {L"收获的季节",L"收穫的季節"},
        {L"冲洗照片",L"沖洗照片"},
        {L"冲刺终点",L"衝刺終點"},
        {L"宿舍的设备",L"宿舍的設備"},
        {L"舍不得离开",L"捨不得離開"},
        {L"游泳运动员",L"游泳運動員"},
        {L"参观旅游景点",L"參觀旅遊景點"},
        {L"后台音乐",L"後臺音樂",L"後台音樂"},
        {L"台湾台风预报",L"臺灣颱風預報",L"台灣颱風預報"},
        {L"台湾台灯设计",L"臺灣檯燈設計",L"台灣枱燈設計"},
        {L"台湾台北车站",L"臺灣臺北車站",L"台灣台北車站"},
        {L"台湾台中高铁站",L"臺灣臺中高鐵站",L"台灣台中高鐵站"},
        {L"台湾台东机场",L"臺灣臺東機場",L"台灣台東機場"},
        {L"台湾台南美术馆",L"臺灣臺南美術館",L"台灣台南美術館"},
        {L"台语广播",L"臺語廣播",L"台語廣播"},
        {L"学校里有图书馆",L"學校裡有圖書館",L"學校裏有圖書館"},
        {L"家里的电脑",L"家裡的電腦",L"家裏的電腦"},
        {L"这里离车站两公里",L"這裡離車站兩公里",L"這裏離車站兩公里"},
        {L"门里面的台灯",L"門裡面的檯燈",L"門裏面的枱燈"},
        {L"温度计",L"溫度計",L"温度計"},
        {L"湿度与气温",L"溼度與氣溫",L"濕度與氣温"},
        {L"用户手册",L"用戶手冊",L"用户手冊"},
        {L"卫星导航",L"衛星導航",L"衞星導航"},
        {L"说明书",L"說明書",L"説明書"},
        {L"阅读计划",L"閱讀計劃",L"閲讀計劃"},
        {L"启用键盘",L"啟用鍵盤",L"啓用鍵盤"},
        {L"兑换货币",L"兌換貨幣",L"兑換貨幣"},
        {L"税务机关",L"稅務機關",L"税務機關"},
        {L"葱油饼",L"蔥油餅",L"葱油餅"},
        {L"简短的叙述",L"簡短的敘述",L"簡短的敍述"},
        {L"卧室的窗帘",L"臥室的窗簾",L"卧室的窗簾"},
        {L"脱离危险",L"脫離危險",L"脱離危險"},
        {L"锐利的剪刀",L"銳利的剪刀",L"鋭利的剪刀"},
        {L"发送 PDF 文件（第 2 版）",L"發送 PDF 文件（第 2 版）"},
        {L"会议改到 14:30，地点不变。",L"會議改到 14:30，地點不變。"},
        {L"欢迎，Mika さん！明天见。",L"歡迎，Mika さん！明天見。"},
        {L"汉字、かな、ABC 和 123",L"漢字、かな、ABC 和 123"},
        {L"输入法  v2.1  更新记录",L"輸入法  v2.1  更新記錄"},
        {L"头发、发展、头发、发现、发型",L"頭髮、發展、頭髮、發現、髮型"},
        {L"书名《时间简史》",L"書名《時間簡史》"},
        {L"车票  NT$180  两张",L"車票  NT$180  兩張"}
    };
    for (const auto& spelling:passages) {
        const auto check=[&](View traditional,bool hk) {
            const Text region=hk ? L"HK" : L"TW";
            b.add(region+L" · "+Text(spelling.simplified),
                  L"Convert the selection to "+Text(hk ? L"Hong Kong" : L"Taiwan")+L" spelling. Preserve both quotes.",
                  pick(traditional),L"「"+Text(traditional)+L"」",L"「",spelling.simplified,L"」")
                  .options={.traditional=true,.hongKong=hk};
            b.add(region+L" → 简 · "+Text(traditional),
                  L"Choose Simplified Chinese with F6. Keep the label and trailing punctuation.",
                  pick(spelling.simplified),L"Note · "+Text(spelling.simplified)+L"…",L"Note · ",traditional,L"…");
        };
        check(spelling.taiwan,false);
        if (!spelling.hongKong.empty()) check(spelling.hongKong,true);
    }

    // Press Enter directly here. An explicit Pick would also pass if a
    // contextually wrong choice moved to the top of the menu.
    struct Fragment { View left, selected, right, replacement; };
    constexpr Fragment fragments[]={
        {L"头",L"发",L"很長",L"髮"},
        {L"新的",L"发",L"型",L"髮"},
        {L"理",L"发",L"店",L"髮"},
        {L"已經出",L"发",L"了",L"發"},
        {L"公司",L"发",L"展",L"發"},
        {L"三年以",L"后",L"再說",L"後"},
        {L"樹",L"干",L"很粗",L"幹"},
        {L"房間很",L"干",L"淨",L"乾"},
        {L"請",L"干",L"杯",L"乾"},
        {L"新任",L"干",L"部",L"幹"},
        {L"一碗牛肉",L"面",L"。",L"麵"},
        {L"剛出爐的",L"面",L"包",L"麵"},
        {L"買一盞",L"台",L"燈",L"檯"},
        {L"防範",L"台",L"風",L"颱"},
        {L"家",L"里",L"有貓",L"裡"},
        {L"電子手",L"表",L"壞了",L"錶"},
        {L"一見",L"钟",L"情",L"鍾"},
        {L"再等三分",L"钟",L"。",L"鐘"},
        {L"重新",L"复",L"製",L"複"},
        {L"作息恢",L"复",L"正常",L"復"},
        {L"她有兩",L"只",L"貓",L"隻"},
        {L"感到輕",L"松",L"了",L"鬆"},
        {L"中國歷",L"史书",L"籍",L"史書"},
        {L"明年的日",L"历",L"。",L"曆"},
        {L"自然",L"历",L"史博物館",L"歷"},
        {L"第一次收",L"获",L"稻米",L"穫"}
    };
    for (const auto& f:fragments) {
        b.add(Text(f.left)+L"["+Text(f.selected)+L"]"+Text(f.right),
              L"Accept the first F6 choice. Adjacent characters help decide the spelling but stay untouched.",
              L"{F6}{Enter}",Text(f.left)+Text(f.replacement)+Text(f.right),f.left,f.selected,f.right)
              .options.traditional=true;
    }

    b.group=L"Pinyin";
    constexpr Fragment choices[]={
        {L"她決定去",L"lifa",L"。",L"理髮"},
        {L"國會通過",L"lifa",L"。",L"立法"},
        {L"我換了新",L"faxing",L"。",L"髮型"},
        {L"唱片將在明年",L"faxing",L"。",L"發行"},
        {L"這是秀",L"fa",L"。",L"髮"},
        {L"明天出",L"fa",L"。",L"發"},
        {L"下班以",L"hou",L"。",L"後"},
        {L"皇",L"hou",L"到了。",L"后"},
        {L"天氣很",L"gan",L"燥。",L"乾"},
        {L"請勿",L"gan",L"涉。",L"干"},
        {L"高大的樹",L"gan",L"。",L"幹"},
        {L"雞蛋",L"mian",L"一碗。",L"麵"},
        {L"見",L"mian",L"了。",L"面"},
        {L"一公",L"li",L"。",L"里"},
        {L"這",L"li",L"有座橋。",L"裡"},
        {L"請打開",L"tai",L"燈。",L"檯"},
        {L"注意",L"tai",L"風。",L"颱"},
        {L"下站是",L"tai",L"北。",L"臺"},
        {L"簡稱「",L"tai",L"」。",L"台"},
        {L"寫一首",L"shi",L"。",L"詩"},
        {L"還有兩小",L"shi",L"。",L"時"},
        {L"有",L"shi",L"個人。",L"十"},
        {L"附近有超",L"shi",L"。",L"市"},
        {L"我",L"shi",L"老師。",L"是"},
        {L"目的地是",L"chang'an",L"。",L"長安"},
        {L"第一次到",L"tian'anmen",L"。",L"天安門"},
        {L"最喜歡",L"lvse",L"。",L"綠色"},
        {L"她是",L"nvsheng",L"。",L"女生"},
        {L"今天去",L"lvxing",L"。",L"旅行"}
    };
    for (const auto& f:choices) {
        b.add(Text(f.selected)+L" · "+Text(f.left)+Text(f.replacement)+Text(f.right),
              L"Choose the spelling that fits this sentence. Leave the rest of the passage intact.",
              pick(f.replacement),Text(f.left)+Text(f.replacement)+Text(f.right),f.left,f.selected,f.right)
              .options.traditional=true;
    }

    struct Example { View keys, expected; };
    constexpr Example phrases[]={
        {L"nimen mingtian qu shanghai.",L"你们明天去上海。"},
        {L"womenjintianqubeijing!",L"我们今天去北京！"},
        {L"women xiageyue qu riben.",L"我们下个月去日本。"},
        {L"tamen zhoumo qu nanjing.",L"他们周末去南京。"},
        {L"woxiangqu xianggang.",L"我想去香港。"},
        {L"women ke yi qu guangzhou.",L"我们可以去广州。"},
        {L"ni xiang qu nali?",L"你想去哪里？"},
        {L"ni shi laoshima?",L"你是老师吗？"},
        {L"zhe shi wo de xuexiao.",L"这是我的学校。"},
        {L"wo shi zhong guo ren.",L"我是中国人。"},
        {L"wo ai ni,wanan!",L"我爱你，晚安！"},
        {L"hen gaoxing renshi ni.",L"很高兴认识你。"},
        {L"ninhao,qingwen ni jiao shenme mingzi?",L"您好，请问你叫什么名字？"},
        {L"da jia hao,xinniankuaile!",L"大家好，新年快乐！"},
        {L"lao shi,zao shang hao!",L"老师，早上好！"},
        {L"wo xihuan tingyinyue.",L"我喜欢听音乐。"},
        {L"woxihuankandianying.",L"我喜欢看电影。"},
        {L"wo yao he kafei.",L"我要喝咖啡。"},
        {L"wo xiang chi jiaozi.",L"我想吃饺子。"},
        {L"wo yao liang bei cha.",L"我要两杯茶。"},
        {L"woyaoyibenshu.",L"我要一本书。"},
        {L"woxiangmai shouji.",L"我想买手机。"},
        {L"zhege hanbao henhaochi!",L"这个汉堡很好吃！"},
        {L"tamen dou xihuan zhongcan.",L"他们都喜欢中餐。"},
        {L"wo meitian xuexi yingyu.",L"我每天学习英语。"},
        {L"wo xiang xuexi zhong wen.",L"我想学习中文。"},
        {L"women yiqi lianxi hanyu.",L"我们一起练习汉语。"},
        {L"ni hui shuo riyuma?",L"你会说日语吗？"},
        {L"nikeyibangzhuwoma?",L"你可以帮助我吗？"},
        {L"wo bu zhi dao.",L"我不知道。"},
        {L"jintian wo hen mang.",L"今天我很忙。"},
        {L"mingtian tianqi hao ma?",L"明天天气好吗？"},
        {L"haode;xiexie!",L"好的；谢谢！"},
        {L"qingwen:nihaoma?",L"请问：你好吗？"},
        {L"xiexie，bukeqi。",L"谢谢，不客气。"},
        {L"nihao！mingtianjian。",L"你好！明天见。"},
        {L"ninhao、zaijian",L"您好、zaijian"},
        {L"duibuqi,meiguanxi.",L"对不起，没关系。"},
        {L"wan shang hao,zai jian!",L"晚上好，再见！"},
        {L"nin hao,wo shi xue sheng.",L"您好，我是学生。"}
    };
    for (auto [input,output]:phrases)
        b.add(input,L"Follow the phrase across each boundary. Check spacing, words and punctuation.",
              input,output);

    b.group=L"Zhuyin";
    constexpr Example tones[]={
        {L"a8{Space}",L"妈"},{L"a86{Space}",L"麻"},{L"a83{Space}",L"马"},
        {L"a84{Space}",L"骂"},{L"a87{Space}",L"吗"},
        {L"ㄇㄚˉ{Space}",L"妈"},{L"ㄇㄚˊ{Space}",L"麻"},{L"ㄇㄚˇ{Space}",L"马"},
        {L"ㄇㄚˋ{Space}",L"骂"},{L"˙ㄇㄚ{Space}",L"吗"},
        {L"sucl{Space}",L"你好"},{L"su3cl{Space}",L"你好"},{L"sucl3{Space}",L"你好"},
        {L"su3 cl3{Space}",L"你好"},{L"ㄋㄧㄏㄠ{Space}",L"你好"},
        {L"su3cl3a87?",L"你好吗？"},{L"ㄋㄧˇㄏㄠˇ˙ㄇㄚ?",L"你好吗？"},
        {L"su3cl3,g4ru,4!",L"你好，世界！"},
        {L"5j4up vu,4vu,4{Space}",L"注音谢谢"},
        {L"ㄊㄡˊ˙ㄈㄚ{Space}",L"头发"},{L"ㄊㄡˊㄈㄚˋ{Space}",L"头发"},
        {L"xm4{Space}",L"绿"},{L"ㄩㄝˋ{Space}",L"月"}
    };
    for (auto [input,output]:tones)
        b.add(Text(input)+L" → "+Text(output),L"Compare the tone marks, syllable breaks and committed characters.",
              input,output).options.zhuyin=true;
    for (View raw:{L"su33cl3",L"su3cl33",L"su63cl3",L"su3cl37",L"94",L"3.14",L"1,000",L"2026",
                   L"python3",L"win32",L"user_su3cl3",L"su3cl3@host.com",L"/su3cl3",L"https://site/su3cl3",
                   L"const x = su3cl3",L"git checkout su3cl3",L"item a.",L"ni hao",L"nihao",L"test.txt"}) {
        b.add(L"Literal · "+Text(raw),L"Ambiguous, technical or invalid input should survive a trailing space.",
              Text(raw)+L"{Space}",Text(raw)+L" ").options.zhuyin=true;
    }
    for (View raw:{L"su3cl3",L"2u04sl3",L"5j/eji6",L"vu,4vu,4",L"ㄊㄡˊㄈㄚˇ",L"ㄌㄧˇㄇㄧㄢˋ"}) {
        b.add(L"Restore · "+Text(raw),L"Undo the conversion and punctuation together. Space should keep the original keys.",
              Text(raw)+L"!{Backspace}{Space}",Text(raw)+L" ").options={.traditional=true,.zhuyin=true};
        b.add(L"Reopen · "+Text(raw),L"Reopen a committed word with F6 and restore its reading before the punctuation.",
              Text(raw)+L"?"+pick(raw),Text(raw)+L"？").options.zhuyin=true;
    }
}
} // namespace mori::play
