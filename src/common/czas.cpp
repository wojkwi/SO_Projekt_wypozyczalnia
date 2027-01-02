#include "czas.h"

#include <cerrno>
#include <csignal>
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

// Przelicza sekundy symulacji na rzeczywiste nanosekundy.
static long na_ns(long sekundy) {
    // Godzina symulacji (3600 s) trwa ms_na_godzine; najpierw mnożymy, potem dzielimy
    return sekundy * g_shm->ms_na_godzine * 1000000L / 3600;
}

void czekaj_s(long sekundy) {
    long ns = na_ns(sekundy);
    timespec ile;
    ile.tv_sec = ns / 1000000000L;
    ile.tv_nsec = ns % 1000000000L;
    // Po przerwaniu sygnałem nanosleep wpisuje do ile pozostały czas, więc dosypiamy resztę
    while (nanosleep(&ile, &ile) == -1) {
        if (errno != EINTR) blad_krytyczny("nanosleep");
    }
}

bool czekaj_do_sygnalu3(long sekundy) {
    sigset_t zbior;  // czekamy tylko na SIGRTMIN
    if (sigemptyset(&zbior) == -1 || sigaddset(&zbior, SIGRTMIN) == -1) blad_krytyczny("sigaddset");

    // sigtimedwait nie podaje pozostałego czasu, więc zapamiętujemy, kiedy skończyć
    long koniec = teraz_ns() + na_ns(sekundy);
    while (true) {
        long ns = koniec - teraz_ns();
        if (ns < 0) ns = 0;
        timespec ile;
        ile.tv_sec = ns / 1000000000L;
        ile.tv_nsec = ns % 1000000000L;
        if (sigtimedwait(&zbior, nullptr, &ile) != -1) return true;
        if (errno == EAGAIN) return false;  // minął czas
        if (errno != EINTR) blad_krytyczny("sigtimedwait");
        // EINTR: przerwał inny sygnał, czekamy dalej
    }
}
