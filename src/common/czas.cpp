#include "czas.h"

#include <cstdio>
#include <ctime>
#include "bledy.h"
#include "ipc.h"

long teraz_ns() {
    timespec ts;
    // CLOCK_MONOTONIC nie cofa się, gdy ktoś przestawi zegar systemowy
    if (clock_gettime(CLOCK_MONOTONIC, &ts) == -1) blad_krytyczny("clock_gettime");
    return ts.tv_sec * 1000000000L + ts.tv_nsec;
}

int teraz_min() {
    // Najpierw mnożymy, potem dzielimy: ms_na_godzine / 60 dla -t 50 dałoby 0
    return (teraz_ns() - g_shm->start_ns) * 60 / (g_shm->ms_na_godzine * 1000000L);
}

void format_czas(int minuta, char buf[ROZMIAR_CZASU]) {
    int doba = minuta / 1440 + 1;  // 1440 minut = doba, numerowana od 1
    int godzina = minuta / 60 % 24;
    int minuty = minuta % 60;
    snprintf(buf, ROZMIAR_CZASU, "D%d %02d:%02d", doba, godzina, minuty);
}
