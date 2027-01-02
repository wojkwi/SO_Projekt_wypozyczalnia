// Tworzenie, dołączanie, odłączanie i usuwanie struktur IPC, operacje na semaforach i komunikaty.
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

// P: zajmuje semafor nr (zmniejsza o 1); gdy ma wartość 0, czeka w jądrze.
void sem_P(int nr);

// V: zwalnia semafor nr (zwiększa o 1).
void sem_V(int nr);

// Czeka, aż tyle serwerów (ile) zgłosi gotowość; po 10 s kończy program błędem.
void sem_czekaj_gotowych(int ile);

// Wysyła żądanie do adresata z pola mtype.
void wyslij_zadanie(const Zadanie& z);

// Czeka na żądanie dla adresata mtype; 0 = odebrano, -1 = przerwał sygnał.
int odbierz_zadanie(long mtype, Zadanie& z);

// Wysyła odpowiedź do klienta, którego PID jest w polu mtype.
void wyslij_odpowiedz(const Odpowiedz& o);

// Czeka na odpowiedź dla klienta o podanym PID.
void odbierz_odpowiedz(pid_t pid, Odpowiedz& o);
