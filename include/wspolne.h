// Wspólne stałe i typy dla wszystkich programów.
#pragma once

#include <sys/types.h>  // pid_t

// Klasy aut; kolejność = "wyżej" przy zamianie na lepszą klasę
enum Klasa { A, B, C, D, SUV, VAN, LICZBA_KLAS };

// Stan auta
enum Stan { WOLNE, ZAREZERWOWANE, WYPOZYCZONE, SPRZATANIE, USZKODZONE };

// Numery semaforów w zbiorze
enum Semafor { SEM_SHM, SEM_LOG, SEM_GOTOWI, LICZBA_SEM };

// Rozmiary
const int LICZBA_PUNKTOW = 5;   // punkty W1-W5
const int LICZBA_SERWEROW = 7;  // rezerwacja, kasa i 5 pracowników
const int MAX_AUT = 150;        // 5 punktów x 6 klas x 5 aut

// Plik logu
const char* const PLIK_LOGU = "symulacja.log";

// Znaki kluczy IPC dla ftok()
const char KLUCZ_SHM = 'M';
const char KLUCZ_SEM = 'S';
const char KLUCZ_ZADANIA = 'Q';
const char KLUCZ_ODPOWIEDZI = 'R';

// Adresaci żądań (mtype); 1-5 to pracownicy punktów W1-W5
const long MT_REZERWACJA = 6;
const long MT_KASA = 7;

// Jedno auto z floty
struct Auto {
    // co to za auto i w którym punkcie stoi (1-5 = W1-W5)
    int id;
    Klasa klasa;
    int punkt;
    // stan i PID klienta, który zarezerwował lub wypożyczył
    Stan stan;
    pid_t klient;
    // dla SPRZATANIE: minuta symulacji, od której auto znów jest wolne
    int gotowe_od_min;
};

// Zawartość pamięci dzielonej; całą strukturę chroni SEM_SHM
struct Wypozyczalnia {
    // parametry (wpisuje program startowy)
    int limit_klasy[LICZBA_KLAS];  // K1..K6
    int liczba_klientow;           // -n
    int max_klientow;              // -m
    int ms_na_godzine;             // skala czasu
    long start_ns;                 // początek symulacji (CLOCK_MONOTONIC)

    // PID-y procesów do wysyłania sygnałów (indeks = nr punktu, 0 nieużywany)
    pid_t pid_rezerwacja;
    pid_t pid_kasa;
    pid_t pid_pracownik[LICZBA_PUNKTOW + 1];
    pid_t pid_generator;

    // flagi poleceń kierownika (indeks = nr punktu, 0 nieużywany)
    int punkt_otwarty[LICZBA_PUNKTOW + 1];  // sygnał 1
    int rezerwacje_aktywne;                 // sygnał 2
    int zwrot_wszystkich;                   // sygnał 3

    // flota
    int liczba_aut;
    Auto auta[MAX_AUT];

    // statystyki (do podsumowania i testów)
    int obsluzeni;
    int odmowy_wymogi;
    int przekierowani;
    int rezygnacje;
    int wypozyczone_teraz;
    long utarg;
    long kaucje;  // suma zablokowanych kaucji; na końcu musi być 0
};
