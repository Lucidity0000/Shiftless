cmake_minimum_required(VERSION 3.20)

# Exercise the actual UTF-16 command line and UTF-8 console output. Preserve
# trailing spaces in typed documents, removing only the line terminator.
function(probe code pattern)
  execute_process(COMMAND "${PROBE}" ${ARGN}
    RESULT_VARIABLE status OUTPUT_VARIABLE log ERROR_VARIABLE log
    ENCODING UTF-8 TIMEOUT 10)
  string(REGEX REPLACE "\n$" "" log "${log}")
  if(NOT status STREQUAL code OR NOT log MATCHES "${pattern}")
    message(FATAL_ERROR "ShiftlessProbe ${ARGN}\nExpected exit ${code} matching [${pattern}]\nGot exit ${status} with [${log}]")
  endif()
endfunction()

probe(0 "^Hello こんにちは、你好！$" type "Hello konnichiwa,nihao!")
probe(0 "^里面$" type "limian ")
probe(0 "^裡面$" --traditional type "limian ")
probe(0 "^裏面$" --zhuyin --hong-kong type "ㄌㄧˇㄇㄧㄢˋ ")
probe(0 "^電腦$" --traditional --zhuyin type "2u04sl3 ")
probe(0 "^日本語hello!$" --no-spacing type "nihongo hello!")
probe(0 "^teh nihao [(]中文,$" --code type "teh nihao (中文,")
probe(0 "^teh $" --manual type "teh ")
probe(0 "^the $" --incognito type "teh ")

# Check the order and automatic marker without pinning model scores.
probe(0 "^su3cl3  ㄋㄧˇㄏㄠˇ  你好[*][(]" --zhuyin su3cl3)
probe(0 "^river hashi  橋[(].*\nsushi hashi  箸[(]" --semantic "river hashi" "sushi hashi")
probe(0 "^on my   [+] way!$" --chat "on my")
probe(0 "^women  \\[EN\\] 我们[(]" --reparse women)
probe(0 "^fast  \\[EN\\] quick[(].* rapid[(]" --synonyms fast)
probe(0 "^friend  \\[EN\\] 友達[(].* 朋友[(]" --translate friend)
probe(0 "  she goes to an office[(]" --review "she go to a office")
probe(2 "^Unknown option$" --unknown)
probe(0 "^--unknown " -- --unknown)

if(WITH_LLM)
  probe(0 "^Built-in .*一本书\n  fix +张 → 本$" assist review "一张书" --rules)
  probe(2 "single [|]" --suggest-at "missing marker")
  probe(2 "single [|]" --suggest-at "too|many|markers")
else()
  probe(2 "assist command is unavailable in Shiftless Classic" assist review "一张书" --rules)
  probe(2 "^Unknown option$" --suggest-at "Please send| the file.")
endif()
