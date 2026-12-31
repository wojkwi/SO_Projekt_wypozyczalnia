#include "ipc.h"
#include "bledy.h"
#include <cerrno>
#include <cstdio>
#include <sys/ipc.h>
#include <sys/shm.h>

int g_shmid = -1;
Wypozyczalnia* g_shm = nullptr;

// Tworzy segment pamięci dzielonej i dołącza go do procesu.
void ipc_utworz() {
    key_t klucz = ftok(".", KLUCZ_SHM);
    if (klucz == -1) blad_krytyczny("ftok");

    // IPC_EXCL: błąd zamiast cichego użycia segmentu z innego uruchomienia
    g_shmid = shmget(klucz, sizeof(Wypozyczalnia), IPC_CREAT | IPC_EXCL | 0600);
    if (g_shmid == -1) {
        if (errno == EEXIST) {
            fprintf(stderr, "Program już działa albo został stary segment, usuń go: ipcrm -M 0x%x\n",
                    (unsigned)klucz);
            errno = EEXIST;  // fprintf może zmienić errno
        }
        blad_krytyczny("shmget");
    }

    void* adres = shmat(g_shmid, nullptr, 0);
    if (adres == (void*)-1) blad_krytyczny("shmat");
    g_shm = (Wypozyczalnia*)adres;
}

// Odłącza i usuwa segment; błędy to tylko ostrzeżenia, żeby dokończyć sprzątanie.
void ipc_usun() {
    if (g_shm != nullptr) {
        if (shmdt(g_shm) == -1) blad_ostrzezenie("shmdt");
        g_shm = nullptr;
    }
    if (g_shmid != -1) {
        if (shmctl(g_shmid, IPC_RMID, nullptr) == -1) blad_ostrzezenie("shmctl IPC_RMID");
        g_shmid = -1;
    }
}
