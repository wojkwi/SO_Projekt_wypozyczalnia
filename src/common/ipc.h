// Tworzenie, dołączanie, odłączanie i usuwanie struktur IPC.
#pragma once

#include "wspolne.h"

extern int g_shmid;           // id segmentu pamięci dzielonej (-1 = brak)
extern Wypozyczalnia* g_shm;  // dołączona pamięć dzielona (nullptr = brak)
extern int g_semid;           // id zbioru semaforów (-1 = brak)
extern int g_q_zadania;       // id kolejki żądań klient -> obsługa (-1 = brak)
extern int g_q_odpowiedzi;    // id kolejki odpowiedzi obsługa -> klient (-1 = brak)

// Tworzy pamięć dzieloną, semafory i kolejki (tylko program startowy).
void ipc_utworz();

// Podłącza proces do istniejących struktur IPC (wszystkie programy poza startowym).
void ipc_dolacz();

// Odłącza pamięć dzieloną od procesu, ale jej nie usuwa.
void ipc_odlacz();

// Usuwa pamięć dzieloną, semafory i kolejki (tylko program startowy); można ją wywołać kilka razy.
void ipc_usun();
