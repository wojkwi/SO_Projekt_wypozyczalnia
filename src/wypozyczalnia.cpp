// Program startowy: docelowo tworzy IPC, uruchamia procesy i sprząta po nich.
#include <cstdlib>
#include "bledy.h"
#include "ipc.h"

// Na razie tylko tworzy IPC; przy wyjściu usuwa je ipc_usun (atexit).
int main() {
    // atexit przed ipc_utworz, żeby posprzątać także po błędzie w trakcie tworzenia
    if (atexit(ipc_usun) != 0) blad_krytyczny("atexit");
    ipc_utworz();

    return 0;
}
