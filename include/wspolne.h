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

// Typy żądań klienta; KONIEC wysyła program startowy, żeby zakończyć serwery
enum TypZadania { REZERWUJ, ANULUJ, GDZIE_ZWROT, WYPOZYCZ, ZWROC, ZAPLAC, ROZLICZ, KONIEC };

// Wynik żądania w odpowiedzi obsługi
enum Status { OK, BRAK, PROPOZYCJA, ZAMKNIETE, ODMOWA_WYMOGI, REZ_WYLACZONE, KONIEC_NAJMU };

// Opcje wynajmu; to bity, więc można je łączyć w jednym polu
enum Opcja { UBEZPIECZENIE = 1, LIMIT_KM = 2, DODATKOWY_KIEROWCA = 4 };

// Żądanie: klient -> obsługa
struct Zadanie {
    // adresat: 1-5 = pracownik W1-W5, MT_REZERWACJA albo MT_KASA
    long mtype;
    // rodzaj żądania (TypZadania) i PID klienta, do którego wróci odpowiedź
    int typ;
    pid_t nadawca;
    // czego dotyczy wynajem (klasa: zamówiona, a do kasy klasa_ceny)
    int punkt;
    int klasa;
    int osoby;
    int godziny;
    int auto_id;
    // dane kierowcy do weryfikacji
    int wiek;
    int staz_mies;
    int dokumenty;
    int karta;
    // wybrane opcje (suma bitów z Opcja)
    int opcje;
    // stan auta przy zwrocie
    int pelny_bak;
    int uszkodzenie;
};

// Odpowiedź: obsługa -> klient
struct Odpowiedz {
    // adresat: PID klienta
    long mtype;
    // wynik żądania (Status)
    int status;
    // przydzielone auto, punkt i kwota
    int auto_id;
    int punkt;
    int kwota;
    // klasa do rozliczenia: przy rezerwacji zamówiona, inaczej wydana
    int klasa_ceny;
};
