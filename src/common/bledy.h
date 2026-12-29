// Obsługa błędów funkcji systemowych.
#pragma once

// Wypisuje, co się nie udało i dlaczego (errno), i kończy program.
void blad_krytyczny(const char* gdzie);
