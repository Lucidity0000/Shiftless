#include "model.h"
#include <cstdio>

int wmain(int argc,wchar_t** argv) {
    uint32_t test=0;
    if (argc==3 && mori::View(argv[1])==L"--test-once") {
        wchar_t* end=nullptr;
        test=std::wcstoul(argv[2],&end,10);
        if (!test || !end || *end) return 1;
    } else if (argc!=1) return 1;
    if (!test) std::puts("Shiftless offline ranker. Press Ctrl+C to stop.");
    const int status=mori::model::serve(test);
    if (status) std::fprintf(stderr,"Shiftless worker unavailable (%d).\n",status);
    return status;
}
