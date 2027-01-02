#include "ipc.h"
#include "bledy.h"
#include <cerrno>
#include <cstdio>
#include <ctime>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/sem.h>
#include <sys/shm.h>

int g_shmid = -1;
Wypozyczalnia* g_shm = nullptr;
int g_semid = -1;
int g_q_zadania = -1;
int g_q_odpowiedzi = -1;

// Rozmiary treści komunikatów; msgsnd i msgrcv nie wliczają pola mtype
const size_t ROZMIAR_ZADANIA = sizeof(Zadanie) - sizeof(long);
const size_t ROZMIAR_ODPOWIEDZI = sizeof(Odpowiedz) - sizeof(long);

// Argument semctl(); w Linuksie trzeba go zdefiniować samemu
union semun {
    int val;
    struct semid_ds* buf;
    unsigned short* array;
};

// Kończy program po nieudanym tworzeniu; gdy struktura już istnieje, podpowiada, jak ją usunąć.
static void blad_tworzenia(const char* gdzie, char opcja, key_t klucz) {
    if (errno == EEXIST) {
        fprintf(stderr, "Program już działa albo została stara struktura IPC, usuń ją: ipcrm -%c 0x%x\n",
                opcja, (unsigned)klucz);
        errno = EEXIST;  // fprintf może zmienić errno
    }
    blad_krytyczny(gdzie);
}

// Tworzy i dołącza pamięć dzieloną, tworzy semafory z wartościami początkowymi i dwie kolejki.
// IPC_EXCL: błąd zamiast cichego użycia struktur z innego uruchomienia.
void ipc_utworz() {
    // pamięć dzielona
    key_t klucz = ftok(".", KLUCZ_SHM);
    if (klucz == -1) blad_krytyczny("ftok");
    g_shmid = shmget(klucz, sizeof(Wypozyczalnia), IPC_CREAT | IPC_EXCL | 0600);
    if (g_shmid == -1) blad_tworzenia("shmget", 'M', klucz);

    void* adres = shmat(g_shmid, nullptr, 0);
    if (adres == (void*)-1) blad_krytyczny("shmat");
    g_shm = (Wypozyczalnia*)adres;

    // semafory
    klucz = ftok(".", KLUCZ_SEM);
    if (klucz == -1) blad_krytyczny("ftok");
    g_semid = semget(klucz, LICZBA_SEM, IPC_CREAT | IPC_EXCL | 0600);
    if (g_semid == -1) blad_tworzenia("semget", 'S', klucz);

    // SEM_SHM i SEM_LOG to wolne mutexy (1), a SEM_GOTOWI liczy gotowe serwery od 0
    const int wartosci[LICZBA_SEM] = {1, 1, 0};
    for (int nr = 0; nr < LICZBA_SEM; nr++) {
        semun arg;
        arg.val = wartosci[nr];
        if (semctl(g_semid, nr, SETVAL, arg) == -1) blad_krytyczny("semctl SETVAL");
    }

    // Dwie kolejki: przy jednej, zapchanej żądaniami, serwery nie mogłyby odpowiedzieć (zakleszczenie).
    // 'Q' w blad_tworzenia to opcja ipcrm, a nie znak klucza.
    klucz = ftok(".", KLUCZ_ZADANIA);
    if (klucz == -1) blad_krytyczny("ftok");
    g_q_zadania = msgget(klucz, IPC_CREAT | IPC_EXCL | 0600);
    if (g_q_zadania == -1) blad_tworzenia("msgget", 'Q', klucz);

    klucz = ftok(".", KLUCZ_ODPOWIEDZI);
    if (klucz == -1) blad_krytyczny("ftok");
    g_q_odpowiedzi = msgget(klucz, IPC_CREAT | IPC_EXCL | 0600);
    if (g_q_odpowiedzi == -1) blad_tworzenia("msgget", 'Q', klucz);
}

// Znajduje istniejące struktury IPC po tych samych kluczach i dołącza pamięć dzieloną.
// Bez IPC_CREAT: gdy struktur nie ma, ma być błąd, a nie nowe, puste struktury.
void ipc_dolacz() {
    // pamięć dzielona
    key_t klucz = ftok(".", KLUCZ_SHM);
    if (klucz == -1) blad_krytyczny("ftok");
    g_shmid = shmget(klucz, sizeof(Wypozyczalnia), 0600);
    if (g_shmid == -1) {
        if (errno == ENOENT) {
            fprintf(stderr, "Brak struktur IPC, najpierw uruchom ./wypozyczalnia w tym samym katalogu\n");
            errno = ENOENT;  // fprintf może zmienić errno
        }
        blad_krytyczny("shmget");
    }

    void* adres = shmat(g_shmid, nullptr, 0);
    if (adres == (void*)-1) blad_krytyczny("shmat");
    g_shm = (Wypozyczalnia*)adres;

    // semafory
    klucz = ftok(".", KLUCZ_SEM);
    if (klucz == -1) blad_krytyczny("ftok");
    g_semid = semget(klucz, LICZBA_SEM, 0600);
    if (g_semid == -1) blad_krytyczny("semget");

    // kolejki
    klucz = ftok(".", KLUCZ_ZADANIA);
    if (klucz == -1) blad_krytyczny("ftok");
    g_q_zadania = msgget(klucz, 0600);
    if (g_q_zadania == -1) blad_krytyczny("msgget");

    klucz = ftok(".", KLUCZ_ODPOWIEDZI);
    if (klucz == -1) blad_krytyczny("ftok");
    g_q_odpowiedzi = msgget(klucz, 0600);
    if (g_q_odpowiedzi == -1) blad_krytyczny("msgget");
}

// Odłącza pamięć dzieloną od procesu; segment dalej istnieje w systemie.
void ipc_odlacz() {
    if (g_shm != nullptr) {
        if (shmdt(g_shm) == -1) blad_ostrzezenie("shmdt");
        g_shm = nullptr;
    }
}

// Odłącza i usuwa pamięć dzieloną, potem usuwa semafory i obie kolejki.
// Błędy to tylko ostrzeżenia, żeby dokończyć sprzątanie.
void ipc_usun() {
    ipc_odlacz();
    if (g_shmid != -1) {
        if (shmctl(g_shmid, IPC_RMID, nullptr) == -1) blad_ostrzezenie("shmctl IPC_RMID");
        g_shmid = -1;
    }
    if (g_semid != -1) {
        if (semctl(g_semid, 0, IPC_RMID) == -1) blad_ostrzezenie("semctl IPC_RMID");
        g_semid = -1;
    }
    if (g_q_zadania != -1) {
        if (msgctl(g_q_zadania, IPC_RMID, nullptr) == -1) blad_ostrzezenie("msgctl IPC_RMID");
        g_q_zadania = -1;
    }
    if (g_q_odpowiedzi != -1) {
        if (msgctl(g_q_odpowiedzi, IPC_RMID, nullptr) == -1) blad_ostrzezenie("msgctl IPC_RMID");
        g_q_odpowiedzi = -1;
    }
}

// Wykonuje jedną operację na semaforze nr; po przerwaniu sygnałem (EINTR) ponawia.
static void sem_operacja(int nr, int zmiana, const char* gdzie) {
    struct sembuf op;
    op.sem_num = nr;
    op.sem_op = zmiana;
    // Mutexy mają SEM_UNDO, żeby zabity proces nie zostawił zajętego mutexa.
    // SEM_GOTOWI go nie ma, bo koniec procesu cofnąłby zgłoszenie gotowości.
    op.sem_flg = (nr == SEM_SHM || nr == SEM_LOG) ? SEM_UNDO : 0;

    while (semop(g_semid, &op, 1) == -1) {
        if (errno != EINTR) blad_krytyczny(gdzie);
    }
}

// Zajmuje semafor albo czeka, aż będzie wolny.
void sem_P(int nr) {
    sem_operacja(nr, -1, "semop P");
}

// Zwalnia semafor i budzi czekający proces.
void sem_V(int nr) {
    sem_operacja(nr, +1, "semop V");
}

// Bariera startowa: jedną operacją odejmuje ile od SEM_GOTOWI, więc czeka na wszystkie zgłoszenia naraz.
// Limit czasu jest po to, żeby serwer, który nie wystartował, nie zawiesił programu na zawsze.
void sem_czekaj_gotowych(int ile) {
    struct sembuf op;
    op.sem_num = SEM_GOTOWI;
    op.sem_op = -ile;
    op.sem_flg = 0;

    struct timespec limit;
    limit.tv_sec = 10;
    limit.tv_nsec = 0;

    while (semtimedop(g_semid, &op, 1, &limit) == -1) {
        if (errno == EINTR) continue;
        if (errno == EAGAIN) {  // minął limit czasu
            fprintf(stderr, "Nie wszystkie serwery zgłosiły gotowość w ciągu 10 s\n");
            errno = EAGAIN;  // fprintf może zmienić errno
        }
        blad_krytyczny("semtimedop");
    }
}

// Wysyła żądanie; gdy kolejka jest pełna, czeka, a po przerwaniu sygnałem ponawia.
void wyslij_zadanie(const Zadanie& z) {
    while (msgsnd(g_q_zadania, &z, ROZMIAR_ZADANIA, 0) == -1) {
        if (errno != EINTR) blad_krytyczny("msgsnd");
    }
}

// Odbiera jedno żądanie dla adresata mtype; gdy go nie ma, czeka w jądrze.
// Po EINTR nie ponawia, bo serwer ma najpierw sprawdzić flagę sygnału.
int odbierz_zadanie(long mtype, Zadanie& z) {
    if (msgrcv(g_q_zadania, &z, ROZMIAR_ZADANIA, mtype, 0) == -1) {
        if (errno == EINTR) return -1;
        blad_krytyczny("msgrcv");
    }
    return 0;
}

// Wysyła odpowiedź; gdy kolejka jest pełna, czeka, a po przerwaniu sygnałem ponawia.
void wyslij_odpowiedz(const Odpowiedz& o) {
    while (msgsnd(g_q_odpowiedzi, &o, ROZMIAR_ODPOWIEDZI, 0) == -1) {
        if (errno != EINTR) blad_krytyczny("msgsnd");
    }
}

// Odbiera odpowiedź dla klienta o podanym PID; gdy jej nie ma, czeka w jądrze.
// Po EINTR ponawia, bo klient musi odebrać każdą odpowiedź, inaczej zostałaby w kolejce.
void odbierz_odpowiedz(pid_t pid, Odpowiedz& o) {
    while (msgrcv(g_q_odpowiedzi, &o, ROZMIAR_ODPOWIEDZI, pid, 0) == -1) {
        if (errno != EINTR) blad_krytyczny("msgrcv");
    }
}
