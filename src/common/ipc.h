// Tworzenie i usuwanie struktur IPC.
#pragma once

#include "wspolne.h"

extern int g_shmid;           // id segmentu pamięci dzielonej (-1 = brak)
extern Wypozyczalnia* g_shm;  // dołączona pamięć dzielona (nullptr = brak)
extern int g_semid;           // id zbioru semaforów (-1 = brak)
extern int g_q_zadania;       // id kolejki żądań klient -> obsługa (-1 = brak)
extern int g_q_odpowiedzi;    // id kolejki odpowiedzi obsługa -> klient (-1 = brak)

// Tworzy pamięć dzieloną, semafory i kolejki (tylko program startowy).
void ipc_utworz();

// Usuwa pamięć dzieloną, semafory i kolejki (tylko program startowy); można ją wywołać kilka razy.
void ipc_usun();
