// Tworzenie i usuwanie struktur IPC.
#pragma once

#include "wspolne.h"

extern int g_shmid;           // id segmentu pamięci dzielonej (-1 = brak)
extern Wypozyczalnia* g_shm;  // dołączona pamięć dzielona (nullptr = brak)

// Tworzy struktury IPC (tylko program startowy).
void ipc_utworz();

// Usuwa struktury IPC (tylko program startowy); można ją wywołać kilka razy.
void ipc_usun();
