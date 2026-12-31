// Kasa: docelowo blokuje kaucję, pobiera opłaty, rozlicza zwroty i prowadzi utarg.
#include <cstdio>
#include "ipc.h"

// Na razie tylko dołącza się do IPC, wypisuje swoją nazwę i się odłącza.
int main() {
    ipc_dolacz();
    printf("kasa\n");
    ipc_odlacz();
    return 0;
}
