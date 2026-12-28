// Wspólne stałe i typy dla wszystkich programów.
#pragma once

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
