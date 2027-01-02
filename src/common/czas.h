// Czas symulacji: zegar liczony od startu zapisanego w pamięci dzielonej.
#pragma once

const int ROZMIAR_CZASU = 20;  // bufor na tekst z format_czas (przy 16 g++ ostrzega o obcięciu)

// Zwraca czas zegara monotonicznego w nanosekundach.
long teraz_ns();

// Zwraca minutę od początku symulacji (po północy rośnie dalej).
int teraz_min();

// Zapisuje do buf dobę i godzinę, np. "D2 07:45".
void format_czas(int minuta, char buf[ROZMIAR_CZASU]);

// Usypia proces na podaną liczbę sekund symulacji.
void czekaj_s(long sekundy);
