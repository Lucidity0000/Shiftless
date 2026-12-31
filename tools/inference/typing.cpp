#include "typing.h"
#include <cstdlib>

int main(int argc,char** argv) {
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
    if (argc!=2) return 1;
    HANDLE map=reinterpret_cast<HANDLE>(std::strtoull(argv[1],nullptr,10));
    using mori::local::Packet;
    auto p=static_cast<Packet*>(MapViewOfFile(map,FILE_MAP_WRITE,0,0,sizeof(Packet)));
    if (!p) return 1;
    bool ok=false;
    try {ok=mori::typing::run(*p);}
    catch (...) {} // No partial result on allocation or startup failure.
    UnmapViewOfFile(p);
    CloseHandle(map);
    return ok ? 0 : 1;
}
