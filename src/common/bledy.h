// Obsługa błędów funkcji systemowych.
#pragma once

// Wypisuje, co się nie udało i dlaczego (errno), i kończy program.
void blad_krytyczny(const char* gdzie);

// Wypisuje, co się nie udało i dlaczego (errno), ale program działa dalej.
void blad_ostrzezenie(const char* gdzie);
