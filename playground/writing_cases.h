#pragma once
#include "case_builder.h"

namespace mori::play {
inline void appendWritingCases(std::vector<Case>& all) {
    CaseBuilder b{all,L"Spelling"};
    struct EditSample { View left, from, to, right; };
    struct Pair { View from, to; };
    auto title=[](View from,View to) {return Text(from)+L" → "+Text(to);};
    auto pick=[](View key,View value) {return Text(key)+L"{Pick:"+Text(value)+L"}";};

    // Type through the boundary and keep typing so the next word is also checked.
    constexpr EditSample spelling[]={
        {L"Please check ",L"teh ",L"the ",L"invoice."},
        {L"",L"Hte ",L"The ",L"first train is full."},
        {L"Tea ",L"adn ",L"and ",L"biscuits"},
        {L"Bring a pen ",L"nad ",L"and ",L"paper."},
        {L"Who said ",L"taht?",L"that?",L" I missed it."},
        {L"",L"Thsi ",L"This ",L"unit needs service."},
        {L"I meant ",L"tihs,",L"this,",L" not that."},
        {L"Who are you traveling ",L"wiht?",L"with?",L""},
        {L"",L"Wihch ",L"Which ",L"seat is yours?"},
        {L"How much will I ",L"recieve?",L"receive?",L""},
        {L"Order ",L"recieved:",L"received:",L" 17 books."},
        {L"Some people ",L"beleive ",L"believe ",L"otherwise."},
        {L"Call a ",L"freind.",L"friend.",L" Ask for help."},
        {L"That sounds ",L"wierd!",L"weird!",L""},
        {L"Tell me why. ",L"Becuase ",L"Because ",L"I asked."},
        {L"I waited ",L"becasue ",L"because ",L"it was raining."},
        {L"Will you be there? ",L"Definately!",L"Definitely!",L""},
        {L"We can ",L"definatly ",L"definitely ",L"make it."},
        {L"Keep the bags ",L"seperate;",L"separate;",L" one is fragile."},
        {L"An error ",L"occured.",L"occurred.",L" Try again."},
        {L"How many can we ",L"accomodate?",L"accommodate?",L""},
        {L"Thanks ",L"alot!",L"a lot!",L" See you soon."},
        {L"See you ",L"tommorow,",L"tomorrow,",L" Max."},
        {L"",L"Tomorow:",L"Tomorrow:",L" a fresh start."},
        {L"I ",L"woudl ",L"would ",L"love to join."},
        {L"",L"Coudl ",L"Could ",L"you help?"},
        {L"We ",L"shoudl ",L"should ",L"practice."},
        {L"",L"Youre ",L"You're ",L"invited!"},
        {L"Please ",L"dont.",L"don't.",L" Let me try."},
        {L"Even if it ",L"doesnt,",L"doesn't,",L" keep going."},
        {L"I said I ",L"didnt!",L"didn't!",L""},
        {L"What if we ",L"cantt?",L"can't?",L""},
        {L"Hi, ",L"im ",L"I'm ",L"June."},
        {L"",L"ive ",L"I've ",L"already paid."},
        {L"No, I ",L"havent.",L"haven't.",L""},
        {L"",L"Isnt ",L"Isn't ",L"it lovely?"},
        {L"No, it ",L"wasnt;",L"wasn't;",L" it was green."},
        {L"",L"Helllo,",L"Hello,",L" everyone!"},
        {L"Say ",L"helo!",L"hello!",L""},
        {L"Anyone there? ",L"Hellp?",L"Hello?",L""},
        {L"Hello, ",L"wrold!",L"world!",L""},
        {L"Choose a ",L"langauge:",L"language:",L" English."},
        {L"What is your first ",L"langugae?",L"language?",L""},
        {L"New ",L"adress:",L"address:",L" 10 Maple Road"},
        {L"For ",L"exmaple,",L"example,",L" consider a square."},
        {L"Which words do you ",L"mispell?",L"misspell?",L""},
        {L"My name is ",L"mispelled.",L"misspelled.",L""},
        {L"",L"Tahnks!",L"Thanks!",L" That helped."},
        {L"Many ",L"thnaks,",L"thanks,",L" Jo."},
        {L"Wait ",L"untill ",L"until ",L"noon."},
        {L"",L"Realy?",L"Really?",L" I had no idea."}
    };
    for (auto s:spelling) {
        b.add(title(s.from,s.to),L"Finish the word and keep the typed separator, punctuation and capitalization.",
              Text(s.from)+Text(s.right),Text(s.left)+Text(s.to)+Text(s.right),s.left);
    }

    b.group=L"Live grammar";
    constexpr EditSample agreement[]={
        {L"He ",L"am",L"is",L" late."},{L"She ",L"have",L"has",L" a ticket."},
        {L"It ",L"are",L"is",L" ready."},{L"I think she ",L"do",L"does",L" too."},
        {L"If he ",L"don't",L"doesn't",L" mind."},{L"It ",L"dont",L"doesn't",L" matter."},
        {L"Every day she ",L"go",L"goes",L" by train."},{L"We ",L"is",L"are",L" early."},
        {L"They ",L"am",L"are",L" outside."},{L"I know you ",L"has",L"have",L" a map."},
        {L"Yesterday we ",L"was",L"were",L" busy."},{L"I ",L"has",L"have",L" one."},
        {L"I ",L"is",L"am",L" sorry."},{L"Today I ",L"are",L"am",L" free."},
        {L"We should ",L"of",L"have",L" called."},{L"I could ",L"of",L"have",L" helped."},
        {L"She would ",L"of",L"have",L" agreed."}
    };
    for (auto s:agreement)
        b.add(title(Text(s.left)+Text(s.from),s.to),L"Choose the grammar suggestion before typing a boundary. Keep the rest of the sentence.",
              Text(s.from)+pick({},s.to),Text(s.left)+Text(s.to)+Text(s.right),s.left,{},s.right);

    b.group=L"Proofreading";
    constexpr Pair grammar[]={
        {L"He work at the station.",L"He works at the station."},
        {L"She often try again.",L"She often tries again."},
        {L"It really fly!",L"It really flies!"},
        {L"This look better.",L"This looks better."},
        {L"That noise is odd. That need attention.",L"That noise is odd. That needs attention."},
        {L"Everyone usually watch together.",L"Everyone usually watches together."},
        {L"Someone always fix the clock.",L"Someone always fixes the clock."},
        {L"Nobody ever calls. Nobody write.",L"Nobody ever calls. Nobody writes."},
        {L"Everybody also study here.",L"Everybody also studies here."},
        {L"He never finish early.",L"He never finishes early."},
        {L"She sometimes carry two bags.",L"She sometimes carries two bags."},
        {L"It go well with rice.",L"It goes well with rice."},
        {L"She teach and he learn.",L"She teaches and he learns."},
        {L"He play while she enjoy the music.",L"He plays while she enjoys the music."},
        {L"We speaks English.",L"We speak English."},
        {L"They often studies outside.",L"They often study outside."},
        {L"You always brings tea.",L"You always bring tea."},
        {L"These reports vary. These needs work.",L"These reports vary. These need work."},
        {L"Those works well.",L"Those work well."},
        {L"i takes the last train.",L"I take the last train."},
        {L"Yes, she can helps.",L"Yes, she can help."},
        {L"They could tries later.",L"They could try later."},
        {L"We should goes now.",L"We should go now."},
        {L"I would likes more.",L"I would like more."},
        {L"She must watches the road.",L"She must watch the road."},
        {L"It might break. He might fixes it.",L"It might break. He might fix it."},
        {L"We will meets again.",L"We will meet again."},
        {L"He did goes to class.",L"He did go to class."},
        {L"He does knows how.",L"He does know how."},
        {L"She doesn't eats fish.",L"She doesn't eat fish."},
        {L"She should of known.",L"She should have known."},
        {L"I could of waited.",L"I could have waited."},
        {L"They would of stayed.",L"They would have stayed."},
        {L"We might of lost it.",L"We might have lost it."},
        {L"It must of fallen.",L"It must have fallen."},
        {L"I have went home.",L"I have gone home."},
        {L"She has did it.",L"She has done it."},
        {L"We had ate already.",L"We had eaten already."},
        {L"Have you visited? I have saw the photos.",L"Have you visited? I have seen the photos."},
        {L"He has wrote twice.",L"He has written twice."},
        {L"They had took the train.",L"They had taken the train."},
        {L"I have spoke to Lee.",L"I have spoken to Lee."},
        {L"It has broke again.",L"It has broken again."},
        {L"We have chose a name.",L"We have chosen a name."},
        {L"She had gave notice.",L"She had given notice."},
        {L"They was here. I were away.",L"They were here. I was away."},
        {L"Everyone have a map.",L"Everyone has a map."},
        {L"We has time. She have money.",L"We have time. She has money."},
        {L"It don't fit. They doesn't fit.",L"It doesn't fit. They don't fit."},
        {L"i doesnt know. Somebody called.",L"I don't know. Somebody called."},
        {L"Those does fit. This do too.",L"Those do fit. This does too."},
        {L"i are early and you is late.",L"I am early and you are late."},
        {L"Keep the items that were delivered. She are here.",L"Keep the items that were delivered. She is here."},
        {L"i think the books that have arrived are good.",L"I think the books that have arrived are good."},
        {L"She said, “i have teh tickets.”",L"She said, “I have the tickets.”"},
        {L"I've seen it and i agree.",L"I've seen it and I agree."},
        {L"i, too, like tea.",L"I, too, like tea."},
        {L"Was it IM or email? i forget.",L"Was it IM or email? I forget."}
    };
    for (auto s:grammar)
        b.add(s.from,L"Review the current line with F9. Accept the first correction and check every clause.",
              L"{F9}{Enter}",s.to,s.from);

    constexpr Pair articles[]={
        {L"a honest answer",L"an honest answer"},{L"A hour later",L"An hour later"},
        {L"a honor to serve",L"an honor to serve"},{L"A heir to the throne",L"An heir to the throne"},
        {L"an university library",L"a university library"},{L"An user guide",L"A user guide"},
        {L"an unit of time",L"a unit of time"},{L"An European city",L"A European city"},
        {L"an one-way ticket",L"a one-way ticket"},{L"An usual sight",L"A usual sight"},
        {L"a open door",L"an open door"},{L"an small step",L"a small step"},
        {L"A apple and a orange",L"An apple and an orange"},
        {L"a USB cable and an desk",L"a USB cable and a desk"},
        {L"a ice cube in an cup",L"an ice cube in a cup"},
        {L"a a book",L"a book"},{L"the the answer",L"the answer"},
        {L"an an hour",L"an hour"},{L"fish and and chips",L"fish and chips"},
        {L"tea or or coffee",L"tea or coffee"},{L"out of of time",L"out of time"},
        {L"back to to work",L"back to work"},{L"one for for you",L"one for you"},
        {L"in in the room",L"in the room"},{L"on on the wall",L"on the wall"},
        {L"it is is fine",L"it is fine"},{L"they are are here",L"they are here"},
        {L"stay with with me",L"stay with me"},{L"from from here",L"from here"},
        {L"keep it it safe",L"keep it safe"},{L"The the the end",L"The end"},
        {L"the  the door",L"the  door"},{L"Go, go to the the park",L"Go, go to the park"}
    };
    for (auto s:articles)
        b.add(s.from,L"Review only the quoted selection. Check articles and repeated words without changing the surrounding text.",
              L"{F9}{Tab}",L"Note “"+Text(s.to)+L"”.",L"Note “",s.from,L"”.");

    b.group=L"Concise edits";
    constexpr Pair concise[]={
        {L"We left in order to rest.",L"We left to rest."},
        {L"At this point in time, wait.",L"Now, wait."},
        {L"Stay due to the fact that it is late.",L"Stay because it is late."},
        {L"Call in the event that you get lost.",L"Call if you get lost."},
        {L"Keep this for the purpose of testing.",L"Keep this for testing."},
        {L"Go in spite of the fact that it is wet.",L"Go although it is wet."},
        {L"At the present time we agree.",L"Now we agree."},
        {L"i saw a large number of birds.",L"I saw many birds."},
        {L"Prior to the meeting, call me.",L"Before the meeting, call me."},
        {L"Utilize the new tools.",L"Use the new tools."},
        {L"Closed as a result of rain.",L"Closed because of rain."},
        {L"We should make a decision.",L"We should decide."},
        {L"She has the ability to swim.",L"She can swim."},
        {L"Please reach out to teh team.",L"Please contact the team."},
        {L"Please be advised that we is open.",L"Please note that we are open."},
        {L"Utilize it in order to make a decision.",L"Use it to decide."},
        {L"We utilize maps and utilize charts.",L"We use maps and use charts."},
        {L"Reutilize the box. Utilize the tape.",L"Reutilize the box. Use the tape."},
        {L"She utilized it. I utilize it too.",L"She utilized it. I use it too."},
        {L"ここで予約することができます。",L"ここで予約できます。"},
        {L"大丈夫だというふうに思います。",L"大丈夫だと思います。"},
        {L"在目前这个阶段，我门需要时间。",L"目前，我们需要时间。"},
        {L"由于这个原因，他以经出发了。",L"因此，他已经出发了。"},
        {L"在此之前，请先登记。",L"此前，请先登记。"}
    };
    for (auto s:concise)
        b.add(s.from,L"Pick the shorter F9 rewrite. Keep the edits to spelling and grammar as well.",
              pick(L"{F9}",s.to),s.to,s.from);

    b.group=L"CJK review";
    constexpr Pair revisions[]={
        {L"先生、こんにちわ。",L"先生、こんにちは。"},
        {L"みなさん、こんばんわ！",L"みなさん、こんばんは！"},
        {L"すいません、駅はどこですか。",L"すみません、駅はどこですか。"},
        {L"明日は行けれる。",L"明日は行ける。"},
        {L"美しいくないです。",L"美しくないです。"},
        {L"これは本ですです。",L"これは本です。"},
        {L"水ををください。",L"水をください。"},
        {L"桜がが咲いた。",L"桜が咲いた。"},
        {L"こちらは、ははです。",L"こちらは、母です。"},
        {L"すいません、これををお願いします。",L"すみません、これをお願いします。"},
        {L"小狗跑的很快。",L"小狗跑得很快。"},
        {L"这篇文章写的很好！",L"这篇文章写得很好！"},
        {L"他说的很好。",L"他说得很好。"},
        {L"明天的的会议",L"明天的会议"},
        {L"老师，在见！",L"老师，再见！"},
        {L"她以经走了。",L"她已经走了。"},
        {L"我门回家吧。",L"我们回家吧。"},
        {L"我门以经看过了。",L"我们已经看过了。"},
        {L"说的很好，写的很好。",L"说得很好，写得很好。"},
        {L"在见，明天在见！",L"再见，明天再见！"},
        {L"こんにちわ！我门来了。",L"こんにちは！我们来了。"},
        {L"すいません。i mispelled it.",L"すみません。I misspelled it."}
    };
    for (auto s:revisions)
        b.add(s.from,L"Apply all F9 corrections inside the quotation. Leave both quotation marks in place.",
              L"{F9}{Enter}",L"「"+Text(s.to)+L"」",L"「",s.from,L"」");

    b.group=L"Spelling rescue";
    constexpr Pair typos[]={
        // Missing letter, including a doubled letter and either end of a word.
        {L"omputer",L"computer"},{L"Libary",L"Library"},{L"schol",L"school"},
        {L"shouder",L"shoulder"},{L"windo",L"window"},{L"mornng",L"morning"},
        {L"kithen",L"kitchen"},{L"calndar",L"calendar"},{L"Frday",L"Friday"},
        {L"messge",L"message"},{L"univerity",L"university"},{L"progam",L"program"},
        {L"swiming",L"swimming"},{L"passnger",L"passenger"},{L"summe",L"summer"},
        // Extra letter or held key.
        {L"compuuter",L"computer"},{L"frieend",L"friend"},{L"trainn",L"train"},
        {L"sstation",L"station"},{L"Meetting",L"Meeting"},{L"familiy",L"family"},
        {L"tomorrrow",L"tomorrow"},{L"wheather",L"weather"},{L"rainnbow",L"rainbow"},
        {L"cofffee",L"coffee"},{L"adddress",L"address"},{L"attenddance",L"attendance"},
        {L"commputer",L"computer"},{L"toogether",L"together"},{L"shoppinng",L"shopping"},
        // Adjacent transpositions.
        {L"comupter",L"computer"},{L"Sutdent",L"Student"},{L"loev",L"love"},
        {L"muisc",L"music"},{L"publci",L"public"},{L"hbait",L"habit"},
        {L"rpice",L"price"},{L"botlte",L"bottle"},{L"chaneg",L"change"},
        {L"mniute",L"minute"},{L"popluar",L"popular"},{L"importnat",L"important"},
        {L"hosptial",L"hospital"},{L"diffreent",L"different"},{L"teachre",L"teacher"},
        // Adjacent keys and other substitutions.
        {L"compyter",L"computer"},{L"jackrt",L"jacket"},{L"watet",L"water"},
        {L"beauriful",L"beautiful"},{L"prpject",L"project"},{L"succesq",L"success"},
        {L"Gsrden",L"Garden"},{L"mofel",L"model"},{L"lettet",L"letter"},
        {L"drivsr",L"driver"},{L"villagr",L"village"},{L"departmenr",L"department"},
        {L"birrhday",L"birthday"},{L"restauranr",L"restaurant"},{L"documwnt",L"document"}
    };
    for (auto s:typos)
        b.add(title(s.from,s.to),L"Select the misspelling and use F6. Check that the intended word is available with the same capitalization.",
              pick(L"{F6}",s.to),L"Entry “"+Text(s.to)+L"”  ✓",L"Entry “",s.from,L"”  ✓");

    b.group=L"Layout rescue";
    constexpr Pair layouts[]={
        {L"цщкдв",L"world"},{L"цфеук",L"water"},{L"сщьзгеук",L"computer"},
        {L"акшутв",L"friend"},{L"ьууештп",L"meeting"},{L"кшмук",L"river"},
        {L"фкшпфещг",L"ありがとう"},{L"тшрщтпщ",L"日本語"},{L"тшрфщ",L"你好"},
        {L"зутпнщг",L"朋友"},{L"чшучшу",L"谢谢"},
        {L"てらすりし",L"world"},{L"そらははいい",L"coffee"},{L"りちみきなちきい",L"language"},
        {L"とそくららり",L"school"},{L"かすちにみ",L"train"},{L"こちみの",L"bank"},
        {L"ちすにきちからな",L"ありがとう"},{L"みにくらみきら",L"日本語"},
        {L"みにくちら",L"你好"},{L"しにちみみちら",L"电脑"},{L"こいにまにみき",L"北京"},
        {L"gwkki",L"hello"},{L"qieks",L"world"},{L"deuwbs",L"friend"},
        {L"esyrt",L"water"},{L"ytsom",L"train"},{L"dyifrmy",L"student"},
        {L"bugibfi",L"日本語"},{L"mojsp",L"你好"},{L"corcor",L"谢谢"}
    };
    for (auto s:layouts)
        b.add(title(s.from,s.to),L"Recover keys typed in the wrong layout or one key off. F6 can also convert the recovered reading.",
              Text(s.from)+pick(L"{F6}",s.to),L"Label · "+Text(s.to),L"Label · ");

    b.group=L"Synonyms";
    constexpr EditSample synonyms[]={
        {L"",L"Hello",L"Greetings",L", everyone!"},
        {L"Say ",L"hey",L"hi",L" to Kelly."},
        {L"She whispered ",L"goodbye",L"farewell",L"."},
        {L"One last ",L"bye",L"goodbye",L"."},
        {L"",L"Thanks",L"Thank you",L" for waiting."},
        {L"",L"Much appreciated",L"Thanks",L"!"},
        {L"",L"Good morning",L"Morning",L", Dad."},
        {L"",L"Good night",L"Sleep well",L", Sam."},
        {L"Travel the ",L"world",L"globe",L"."},
        {L"Our native ",L"language",L"tongue",L"."},
        {L"She speaks ",L"Chinese",L"Mandarin",L"."},
        {L"Check the ",L"weather",L"conditions",L" first."},
        {L"The ",L"cat",L"kitty",L" is asleep."},
        {L"A ",L"canine",L"dog",L" is missing."},
        {L"Read the second ",L"book",L"volume",L"."},
        {L"A single ",L"flower",L"blossom",L" opened."},
        {L"Heavy ",L"rain",L"rainfall",L" is expected."},
        {L"The new ",L"school",L"academy",L" opens in July."},
        {L"The ",L"student",L"pupil",L" passed."},
        {L"One ",L"learner",L"student",L" arrived late."},
        {L"Who is your ",L"teacher",L"instructor",L"?"},
        {L"An ",L"educator",L"instructor",L" can help."},
        {L"Ask a ",L"friend",L"pal",L" to join."},
        {L"A traveling ",L"companion",L"friend",L" would help."},
        {L"Her ",L"love",L"fondness",L" for birds."},
        {L"Restart the ",L"computer",L"PC",L"."},
        {L"Pick up the ",L"phone",L"telephone",L"."},
        {L"The ",L"job",L"work",L" is done."},
        {L"Start the ",L"meeting",L"discussion",L" now."},
        {L"Join the ",L"conference",L"meeting",L" online."},
        {L"Next ",L"station",L"stop",L" — Central."},
        {L"We need a ",L"fast",L"swift",L" response."},
        {L"A ",L"speedy",L"quick",L" recovery."},
        {L"The ",L"slow",L"sluggish",L" train left."},
        {L"I am ",L"happy",L"delighted",L" to help."},
        {L"A ",L"joyful",L"happy",L" reunion."},
        {L"Such a ",L"beautiful",L"lovely",L" day!"},
        {L"What a ",L"gorgeous",L"beautiful",L" sunset."},
        {L"That looks ",L"good",L"great",L"."},
        {L"Everything is ",L"fine",L"excellent",L"."},
        {L"A ",L"bad",L"poor",L" decision."},
        {L"The delay was ",L"terrible",L"bad",L"."},
        {L"A ",L"big",L"substantial",L" increase."},
        {L"The ",L"huge",L"large",L" room."},
        {L"A ",L"small",L"compact",L" camera."},
        {L"One ",L"tiny",L"little",L" detail."},
        {L"This is ",L"important",L"essential",L"."},
        {L"A ",L"significant",L"crucial",L" step."},
        {L"How can I ",L"help",L"assist",L"?"},
        {L"We ",L"support",L"aid",L" local schools."},
        {L"Press to ",L"start",L"begin",L"."},
        {L"Please ",L"launch",L"start",L" the app."},
        {L"Can you ",L"finish",L"complete",L" it?"},
        {L"We ",L"eat",L"dine",L" at seven."},
        {L"Please ",L"write",L"draft",L" a response."},
        {L"I will ",L"compose",L"write",L" the letter."},
        {L"Please ",L"read",L"review",L" the report."},
        {L"We ",L"study",L"read",L" the text."},
        {L"Use the new ",L"bridge",L"crossing",L"."},
        {L"Visit the ",L"bank",L"financial institution",L"."},
        {L"The ",L"financial institution",L"bank",L" is closed."},
        {L"Cross the ",L"river",L"stream",L"."},
        {L"我很",L"开心",L"高兴",L"。"},
        {L"大家都很",L"高兴",L"开心",L"！"},
        {L"这里很",L"美丽",L"漂亮",L"。"},
        {L"一朵",L"漂亮",L"美丽",L"的花"},
        {L"最",L"重要",L"关键",L"的一步"},
        {L"动作很",L"快",L"迅速",L"。"},
        {L"とても",L"速い",L"迅速な",L"対応"},
        {L"",L"嬉しい",L"喜ばしい",L"知らせ"},
        {L"とても",L"美しい",L"綺麗な",L"花"},
        {L"いつも",L"ありがとう",L"感謝します",L"。"}
    };
    for (auto s:synonyms)
        b.add(title(s.from,s.to),L"Use F7 to replace only the highlighted expression. Keep the rest of the sentence intact.",
              pick(L"{F7}",s.to),Text(s.left)+Text(s.to)+Text(s.right),s.left,s.from,s.right);

    // Independent flash cards exercise the lookup directions. Use aliases
    // for some English prompts and keep script variants explicit.
    struct Card { View english, japanese, chinese, alias{}, traditional{}; };
    constexpr Card cards[]={
        {L"hello",L"こんにちは",L"你好",L"greetings"},
        {L"goodbye",L"さようなら",L"再见",L"farewell",L"再見"},
        {L"thanks",L"ありがとう",L"谢谢",L"thank you",L"謝謝"},
        {L"good morning",L"おはよう",L"早上好",L"morning"},
        {L"good night",L"おやすみ",L"晚安",L"sleep well"},
        {L"world",L"世界",L"世界",L"earth"},
        {L"language",L"言語",L"语言",L"speech",L"語言"},
        {L"English",L"英語",L"英语",{},L"英語"},
        {L"Japanese",L"日本語",L"日语",{},L"日語"},
        {L"Chinese",L"中国語",L"中文",L"Mandarin"},
        {L"Japan",L"日本",L"日本"},
        {L"China",L"中国",L"中国"},
        {L"Tokyo",L"東京",L"东京",{},L"東京"},
        {L"Beijing",L"北京",L"北京"},
        {L"today",L"今日",L"今天"},
        {L"tomorrow",L"明日",L"明天"},
        {L"yesterday",L"昨日",L"昨天"},
        {L"weather",L"天気",L"天气",L"conditions",L"天氣"},
        {L"water",L"水",L"水"},
        {L"coffee",L"コーヒー",L"咖啡"},
        {L"tea",L"お茶",L"茶"},
        {L"rice",L"ご飯",L"米饭",{},L"米飯"},
        {L"cat",L"猫",L"猫",L"feline"},
        {L"dog",L"犬",L"狗",L"pup"},
        {L"book",L"本",L"书",L"volume",L"書"},
        {L"tree",L"木",L"树",{},L"樹"},
        {L"flower",L"花",L"花",L"bloom"},
        {L"rain",L"雨",L"雨",L"shower"},
        {L"school",L"学校",L"学校",L"academy"},
        {L"student",L"学生",L"学生",L"learner"},
        {L"teacher",L"先生",L"老师",L"educator",L"老師"},
        {L"friend",L"友達",L"朋友",L"pal"},
        {L"love",L"愛",L"爱",L"affection",L"愛"},
        {L"computer",L"パソコン",L"电脑",L"PC",L"電腦"},
        {L"phone",L"電話",L"电话",L"telephone",L"電話"},
        {L"work",L"仕事",L"工作",L"task"},
        {L"meeting",L"会議",L"会议",L"discussion",L"會議"},
        {L"music",L"音楽",L"音乐",{},L"音樂"},
        {L"train",L"電車",L"火车",{},L"火車"},
        {L"station",L"駅",L"车站",L"stop",L"車站"},
        {L"time",L"時間",L"时间",{},L"時間"},
        {L"fast",L"速い",L"快",L"rapid"},
        {L"slow",L"遅い",L"慢",L"sluggish"},
        {L"happy",L"嬉しい",L"开心",L"glad",L"開心"},
        {L"beautiful",L"美しい",L"美丽",L"elegant",L"美麗"},
        {L"good",L"良い",L"好",L"excellent"},
        {L"bad",L"悪い",L"坏",L"poor",L"壞"},
        {L"big",L"大きい",L"大",L"large"},
        {L"small",L"小さい",L"小",L"compact"},
        {L"important",L"重要",L"重要",L"significant"},
        {L"help",L"助ける",L"帮助",L"aid",L"幫助"},
        {L"start",L"始める",L"开始",L"begin",L"開始"},
        {L"finish",L"終わる",L"结束",L"end",L"結束"},
        {L"eat",L"食べる",L"吃",L"dine"},
        {L"write",L"書く",L"写",L"compose",L"寫"},
        {L"read",L"読む",L"读",L"study",L"讀"},
        {L"bridge",L"橋",L"桥",L"crossing",L"橋"},
        {L"chopsticks",L"箸",L"筷子"},
        {L"bank",L"銀行",L"银行",L"financial institution",L"銀行"},
        {L"river",L"川",L"河",L"stream"}
    };
    b.group=L"Japanese lookup";
    for (auto card:cards)
        b.add(title(card.english,card.japanese),L"Use F8 at the caret to translate the whole English term. Keep both trailing spaces.",
              pick(L"{F8}",card.japanese),L"JP · "+Text(card.japanese)+L"  ✓",
              L"JP · "+Text(card.english)+L"  ",{},L"✓");

    b.group=L"Chinese lookup";
    for (auto card:cards) {
        const auto prompt=card.alias.empty() ? card.english : card.alias;
        const auto answer=card.traditional.empty() ? card.chinese : card.traditional;
        if (prompt==card.english && answer==card.japanese) continue;
        b.add(title(prompt,answer),L"Select the English term or synonym. Choose the Chinese translation in the requested script.",
              pick(L"{F8}",answer),L"「"+Text(answer)+L"」",L"「",prompt,L"」").options.traditional=!card.traditional.empty();
    }

    b.group=L"English lookup";
    constexpr Pair variants[]={
        {L"中國",L"China"},{L"貓",L"cat"},{L"學校",L"school"},{L"學生",L"student"},
        {L"火車",L"train"},{L"車站",L"station"},{L"老師",L"teacher"},{L"會議",L"meeting"},
        {L"讀",L"read"},{L"幫助",L"help"},{L"謝謝",L"thanks"},{L"開心",L"happy"}
    };
    for (auto s:variants)
        b.add(title(s.from,s.to),L"Translate a Traditional Chinese selection with F8. Leave the surrounding text alone.",
              pick(L"{F8}",s.to),L"Glossary · "+Text(s.to)+L".",L"Glossary · ",s.from,L".");

    for (auto card:cards) {
        b.add(title(card.chinese,card.english),L"Use F8 after an unspaced Chinese term. Only the matching suffix should change.",
              L"{F8}{Enter}",L"英文是"+Text(card.english)+L"。",L"英文是"+Text(card.chinese),{},L"。");
        if (card.japanese!=card.chinese)
            b.add(title(card.japanese,card.english),L"Translate the selected Japanese expression back to English. Keep names capitalized.",
                  L"{F8}{Tab}",L"EN · "+Text(card.english)+L"  ✓",L"EN · ",card.japanese,L"  ✓");
    }

    b.group=L"Reading lookup";
    constexpr Pair readings[]={
        {L"konnichiwa",L"hello"},{L"sayounara",L"goodbye"},{L"ohayou",L"good morning"},
        {L"oyasumi",L"good night"},{L"nihongo",L"Japanese"},{L"toukyou",L"Tokyo"},
        {L"kinou",L"yesterday"},{L"kaigi",L"meeting"},{L"densha",L"train"},
        {L"shigoto",L"work"},{L"arigato",L"谢谢"},{L"tomodachi",L"朋友"},
        {L"nihao",L"こんにちは"},{L"zaijian",L"さようなら"},{L"diannao",L"パソコン"},
        {L"zaoshanghao",L"good morning"},{L"wanan",L"good night"},{L"zhongwen",L"Chinese"},
        {L"dongjing",L"Tokyo"},{L"mingtian",L"tomorrow"},{L"laoshi",L"teacher"},
        {L"gongzuo",L"work"},{L"shijian",L"time"},{L"tianqi",L"weather"}
    };
    for (auto s:readings)
        b.add(title(s.from,s.to),L"Type the reading and press F8 before a boundary. Translate without first committing the reading.",
              Text(s.from)+pick(L"{F8}",s.to),s.to);
}
} // namespace mori::play
