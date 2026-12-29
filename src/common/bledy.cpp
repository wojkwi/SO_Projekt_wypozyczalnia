#include "bledy.h"
#include <cstdio>
#include <cstdlib>

// Wypisuje, co się nie udało i dlaczego (errno), i kończy program.
void blad_krytyczny(const char* gdzie) {
    // perror jest pierwsze, bo każde inne wywołanie mogłoby zmienić errno
    perror(gdzie);
    exit(EXIT_FAILURE);
}

// Wypisuje, co się nie udało i dlaczego (errno), ale program działa dalej.
void blad_ostrzezenie(const char* gdzie) {
    perror(gdzie);
}
