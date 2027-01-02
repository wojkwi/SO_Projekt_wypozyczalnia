# Architektura – Temat 15: Wypożyczalnia samochodów

Autor: Wojciech Kwinta (158187) · Systemy Operacyjne, PK WIiM, 2026/27

---

## 1. Założenia ogólne

- Każda rola z tematu to **osobny program** uruchamiany przez `fork()` + `execl()` (brak rozwiązania scentralizowanego).
- Dane wspólne (flota, flagi, statystyki) → **pamięć dzielona** System V.
- Rozmowy klient ↔ obsługa (żądanie/odpowiedź) → **kolejki komunikatów** System V.
- Wzajemne wykluczanie i bariera startowa → **semafory** System V. Żadnego aktywnego czekania: proces czeka zawsze w `semop()`, `msgrcv()`, `waitpid()`, `read()`, `sigwait()`, `sigtimedwait()` albo `nanosleep()`.
- Polecenia kierownika → **sygnały**.
- Tworzenie i sprzątanie procesów oraz IPC → osobny **program startowy**, który nie prowadzi symulacji.
- Symulacja trwa, **aż obsłużymy wszystkich `-n` klientów** (do 1 000 000), a jednocześnie działa ich najwyżej `-m`. Przy małym `-n` wystarcza około doby czasu symulacji, przy dużym mija ich wiele. Najem trwa maks. 24 h, rezerwacja maks. 23 h.
- Wszystkie struktury IPC mają prawa **0600** i są usuwane na końcu przez program startowy (`IPC_RMID`).

## 2. Programy i drzewo procesów

```
wypozyczalnia                  (program startowy, uruchamia użytkownik)
 ├── rezerwacja                (1 proces)
 ├── kasa                      (1 proces)
 ├── pracownik 1 … pracownik 5 (po jednym na punkt W1–W5, argv[1] = nr punktu)
 ├── generator                 (własna grupa procesów, setpgid)
 │    └── klient × N           (argv[1] = punkt startowy, argv[2] = nr klienta)
 └── kierownik                 (1 proces)
```

„Serwery” w tym dokumencie = `rezerwacja`, `kasa` i 5 × `pracownik` (7 procesów).

| Program | Rola |
|---|---|
| `wypozyczalnia` | Start i koniec, bez logiki wypożyczalni: waliduje parametry, tworzy IPC, losuje flotę, uruchamia procesy, czeka na ich koniec, sprawdza niezmienniki, drukuje podsumowanie i usuwa IPC. |
| `kierownik` | Czyta polecenia z klawiatury i wysyła sygnały 1/2/3. |
| `rezerwacja` | Obsługuje rezerwacje „przez internet”, anulowanie rezerwacji oraz pytanie „gdzie mam zwrócić auto?”. |
| `kasa` | Blokuje kaucję i pobiera opłatę przy wydaniu; przy zwrocie dolicza dopłaty i zwraca kaucję. Prowadzi utarg. |
| `pracownik N` | Obsługa punktu WN: weryfikuje kierowcę, wydaje auto (ew. klasę wyższą), proponuje auto z innego punktu, przyjmuje zwrot, spisuje protokół, wysyła auto do sprzątania lub oznacza jako uszkodzone. |
| `generator` | Pomocniczy: w losowych odstępach tworzy procesy `klient` (fork+exec), pilnuje limitu procesów przez `waitpid()`, na końcu czeka na wszystkich klientów (`wait`). |
| `klient` | Jedna osoba lub grupa (1–9 osób, jeden kierowca). Losuje swoje cechy, rezerwuje (80%) lub nie, wypożycza, jeździ, zwraca, rozlicza się. |

**Dlaczego osobny program startowy?**
- Kierownik jest zwykłą rolą uruchamianą przez `fork()` + `exec()`, jak pozostałe, a nie centrum programu (pkt 4.1g wytycznych).
- Jeden proces czeka na dzieci, drugi na klawiaturę. Gdyby robił to jeden, musiałby czekać na dwie rzeczy naraz.
- IPC sprząta proces, który nie prowadzi symulacji, więc awaria kierownika nie zostawia struktur w systemie, a symulacja dobiega końca bez niego.

**Dlaczego osobny `generator`?** Tworzenie klientów to czekanie na losowy czas i na wolne miejsce w limicie, więc wymaga własnego procesu. Osobna grupa procesów pozwala wysłać sygnał 3 do wszystkich klientów naraz (`kill(-pgid, …)`).

**Dlaczego bez wątków?** Wymagane konstrukcje (procesy, synchronizacja, 2×IPC, sygnały, obsługa błędów, moduły) są pokryte procesami. Wątki tylko zwiększyłyby ryzyko błędów.

## 3. Pamięć dzielona (`shmget/shmat`, klucz `ftok(".", 'M')`, 0600)

Jeden segment z jedną strukturą (`include/wspolne.h`):

```cpp
enum Klasa  { A, B, C, D, SUV, VAN, LICZBA_KLAS };           // kolejność = "wyżej" przy zamianie
enum Stan   { WOLNE, ZAREZERWOWANE, WYPOZYCZONE, SPRZATANIE, USZKODZONE };

struct Auto {
    int id; Klasa klasa; int punkt;   // punkt, w którym auto stoi (1–5 = W1–W5)
    Stan stan; pid_t klient;          // kto zarezerwował/wypożyczył
    int gotowe_od_min;                // dla SPRZATANIE i USZKODZONE: minuta symulacji, od której auto znów jest wolne
};

struct Wypozyczalnia {
    // parametry (wpisuje program startowy)
    int limit_klasy[LICZBA_KLAS];     // K1..K6
    int liczba_klientow, max_klientow; // -n, -m (czyta generator)
    int ms_na_godzine;                // skala czasu
    long start_ns;                    // początek symulacji (CLOCK_MONOTONIC)
    // PID-y procesów (do wysyłania sygnałów)
    pid_t pid_rezerwacja, pid_kasa, pid_pracownik[6], pid_generator;  // indeks = nr punktu 1–5
    // flagi poleceń kierownika
    int punkt_otwarty[6];             // sygnał 1; indeks = nr punktu 1–5
    int rezerwacje_aktywne;           // sygnał 2
    int zwrot_wszystkich;             // sygnał 3
    // flota
    int liczba_aut; Auto auta[150];   // maks. 5 punktów × 6 klas × 5 aut
    // statystyki (do podsumowania i testów)
    int obsluzeni, odmowy_wymogi, przekierowani, rezygnacje, wypozyczone_teraz;
    long utarg;
    long kaucje;                      // suma zablokowanych kaucji; na końcu musi być 0
};
```

- Całą strukturę chroni **jeden mutex `SEM_SHM`** → nie ma kolejności blokowania, więc nie ma zakleszczenia między semaforami.
- **Sprzątanie bez osobnego procesu:** po zwrocie auto dostaje `SPRZATANIE` i `gotowe_od_min = teraz + losowo(15–60 min)`. Przy szukaniu wolnego auta `SPRZATANIE` z minionym czasem traktujemy jak `WOLNE`. Nic nie trzeba „budzić”, więc zero aktywnego czekania.
- Auto `USZKODZONE` nie wraca do puli „w danym dniu”: dostaje `gotowe_od_min` = najbliższa północ i dopiero od niej traktujemy je jak `WOLNE` (ten sam mechanizm co sprzątanie). Bez tego przy dużej liczbie klientów po kilkunastu dobach nie byłoby czego wypożyczać.
- **PID-y się powtarzają:** system ma ich ograniczoną liczbę (`/proc/sys/kernel/pid_max`, często 32768), a klientów może być więcej. Dlatego przy zwolnieniu auta zerujemy `klient`, a w logu klienta rozpoznajemy po numerze (`argv[2]`), nie po PID.

## 4. Kolejki komunikatów (`msgget`, 0600)

Dwie kolejki:

| Kolejka | Kierunek | `mtype` |
|---|---|---|
| `Q_ZADANIA` (`ftok(".", 'Q')`) | klient → obsługa | adresat: `1..5` = pracownik W1–W5, `6` = rezerwacja, `7` = kasa |
| `Q_ODPOWIEDZI` (`ftok(".", 'R')`) | obsługa → klient | `PID klienta` |

```cpp
struct Zadanie {                 // klient -> obsługa
    long mtype;                  // adresat (1..7)
    int  typ;                    // REZERWUJ, ANULUJ, GDZIE_ZWROT, WYPOZYCZ, ZWROC, ZAPLAC, ROZLICZ, KONIEC
    pid_t nadawca;
    int  punkt, klasa, osoby, godziny, auto_id;   // klasa: zamówiona; do kasy klasa_ceny
    int  wiek, staz_mies, dokumenty, karta;   // dane kierowcy do weryfikacji
    int  opcje;                  // bity: UBEZPIECZENIE, LIMIT_KM, DODATKOWY_KIEROWCA
    int  pelny_bak, uszkodzenie; // przy zwrocie
};
struct Odpowiedz {               // obsługa -> klient
    long mtype;                  // PID klienta
    int  status;                 // OK, BRAK, PROPOZYCJA, ZAMKNIETE, ODMOWA_WYMOGI, REZ_WYLACZONE, KONIEC_NAJMU
    int  auto_id, punkt, kwota;
    int  klasa_ceny;             // klasa do rozliczenia: przy rezerwacji zamówiona, inaczej wydana
};
```

**Dlaczego dwie kolejki?** Gdyby żądania i odpowiedzi szły jedną kolejką, a kolejka zapełniła się żądaniami, serwery nie mogłyby odpowiedzieć → zakleszczenie. Przy dwóch kolejkach klient zawsze od razu odbiera swoją odpowiedź, więc `Q_ODPOWIEDZI` się opróżnia. Klient ma naraz najwyżej jedno żądanie, a jednocześnie działa ich maks. 200, więc wszystkie żądania mieszczą się w `Q_ZADANIA`.

**Zasada:** każde żądanie klienta (także `ANULUJ`) ma dokładnie jedną odpowiedź i klient zawsze ją odbiera, zanim zrobi cokolwiek innego. Kolejki są więc puste na końcu.

`KONIEC` – wysyła program startowy do każdego serwera (mtype 1..7), gdy nie ma już klientów; serwer kończy pętlę i `exit(0)`. Na `KONIEC` nie ma odpowiedzi.

## 5. Semafory (jeden zbiór, `ftok(".", 'S')`, 0600)

| Nr | Nazwa | Wartość pocz. | Co chroni / do czego |
|---|---|---|---|
| 0 | `SEM_SHM` | 1 | mutex na całą pamięć dzieloną (flota, flagi, statystyki). `SEM_UNDO`, żeby zabity proces nie zostawił blokady. |
| 1 | `SEM_LOG` | 1 | mutex na zapis linii do pliku logu i na terminal (linie się nie przeplatają). `SEM_UNDO`. |
| 2 | `SEM_GOTOWI` | 0 | bariera startowa: każdy z 7 serwerów robi V po instalacji handlerów, program startowy robi P o wartość 7 (jedno `semop` z `sem_op = -7`) i dopiero wtedy uruchamia generator i kierownika. Bez niej sygnał wysłany przed instalacją handlera zabiłby serwer. Program startowy czeka najwyżej 10 s (`semtimedop`), żeby nie zawisnąć, gdy któryś serwer nie wystartuje. |

Funkcje pomocnicze w `ipc.cpp`: `sem_P(nr)`, `sem_V(nr)` – z obsługą `EINTR` (ponowienie) i `perror()`.

**Zasada:** proces nigdy nie wysyła ani nie odbiera komunikatu, trzymając `SEM_SHM`. Zajmuje semafor, zmienia stan, zwalnia semafor i dopiero wtedy używa kolejki. Dzięki temu nikt nie śpi z zajętym mutexem.

**Limit klientów nie ma semafora.** Generator jest rodzicem klientów, więc sam liczy działających; gdy jest ich `max_klientow`, śpi w `waitpid()` do końca któregokolwiek. Miejsce zwalnia się dopiero, gdy proces naprawdę zniknął, także wtedy, gdy klient został zabity. Semafor zwalniany przez klienta tego nie gwarantuje.

## 6. Sygnały

| Sygnał tematu | Sygnał systemowy | Kto wysyła → kto odbiera | Reakcja |
|---|---|---|---|
| **1** – zamknij punkt Wn | `SIGUSR1` | kierownik → `pracownik n` | Handler ustawia flagę. Pracownik ustawia `punkt_otwarty[n]=0` w shm i od teraz odpowiada `ZAMKNIETE` + najbliższy otwarty punkt. Rezerwacja pomija zamknięte punkty, a na `GDZIE_ZWROT` podaje otwarty. **Ostatniego otwartego punktu nie da się zamknąć** (inaczej nie byłoby gdzie zwrócić aut) – pracownik odmawia i wpisuje to do logu. |
| **2** – wyłącz rezerwacje | `SIGUSR2` | kierownik → `rezerwacja` | `rezerwacje_aktywne=0`. Nowe `REZERWUJ` → `REZ_WYLACZONE`, klient idzie do punktu bez rezerwacji. Istniejące rezerwacje zostają ważne. |
| **3** – wszyscy zwracają | `SIGRTMIN` | kierownik → grupa generatora (`kill(-pid_generator, SIGRTMIN)`) | Kierownik (`zakoncz_najem()`) najpierw ustawia `zwrot_wszystkich=1` w shm, potem wysyła sygnał. Klient przerywa jazdę i od razu zwraca auto. Pracownicy nie wydają nowych aut. Generator przestaje tworzyć klientów → symulacja kończy się po zwrocie wszystkich aut. |
| Ctrl+C | `SIGINT` | terminal → `wypozyczalnia` | Łagodne zakończenie: to samo co sygnał 3, potem normalne sprzątanie IPC. Dzieci dziedziczą zablokowany `SIGINT`, więc Ctrl+C ich nie zabija. |
| koniec potomka | `SIGCHLD` | system → `wypozyczalnia` | Budzi program startowy; `waitpid(-1, WNOHANG)` mówi, kto się skończył: generator = koniec symulacji, serwer = awaria. |
| zakończenie | `SIGTERM` | `wypozyczalnia` → kierownik | Kończy kierownika czekającego w `read()`, gdy symulacja już się skończyła (akcja domyślna, bez handlera). |

### Jak nie zgubić sygnału

Sygnał, który przyjdzie **tuż przed** zaśnięciem procesu, nie przerwie snu – proces zaśnie, jakby sygnału nie było. Dlatego:

- **Sygnały 1 i 2** (`sigaction()` bez `SA_RESTART`, handler tylko ustawia `volatile sig_atomic_t`): serwer sprawdza flagę po **każdym** powrocie z `msgrcv()`, nie tylko po `EINTR`. Spóźniony sygnał zostaje więc obsłużony przed najbliższym klientem.
- **Sygnał 3**: `SIGRTMIN` jest zablokowany (`sigprocmask`) już w programie startowym przed `fork()`; maska przechodzi przez `fork()` i `exec()`. Zablokowany sygnał nie ginie, tylko czeka. Klient jeździ w `sigtimedwait()`, czyli „śpij podany czas albo do sygnału” – jeśli sygnał już czeka, funkcja wraca natychmiast.
- **`SIGCHLD` i `SIGINT`**: program startowy ma je zablokowane i odbiera przez `sigwait()`. Sygnał, który przyszedł wcześniej, czeka, więc koniec generatora zawsze go obudzi. Handlery nie są tu potrzebne.

`-1` z `errno == EINTR` to **nie jest błąd**: sprawdzamy flagę i wracamy do pętli.

Sygnały 1 i 2 można też wysłać ręcznie: `kill -USR1 <pid pracownika>` (PID-y wypisuje program startowy).

Polecenia kierownika (stdin): `1 <nr 1-5>`, `2`, `3`. Błędne polecenie → komunikat. Dzięki czytaniu z stdin testy można skryptować: `(sleep 3; echo "1 2"; sleep 3; echo 3) | ./wypozyczalnia ...`.

## 7. Czas symulacji

- Parametr `-t <ms>` = ile milisekund rzeczywistych trwa **1 godzina symulacji** (domyślnie 1000 ms → doba ≈ 24 s). Przy dużym `-n` używamy `-t 50`.
- Liczymy na `int64_t` w nanosekundach i **najpierw mnożymy, potem dzielimy** (`ms_na_godzine/60` dla `-t 50` dałoby 0).
- `czas.cpp`:
  - `teraz_min()` = `(teraz_ns − start_ns) · 60 / (ms_na_godzine · 1 000 000)` → minuta od początku symulacji (rośnie dalej po północy),
  - `czekaj_s(s)` = `nanosleep()` na `s · ms_na_godzine · 1 000 000 / 3600` ns (s = sekundy symulacji); po `EINTR` dosypia resztę,
  - `czekaj_do_sygnalu3(s)` = to samo przez `sigtimedwait()`; zwraca `true`, gdy przyszedł sygnał 3, `false`, gdy minął czas (`EAGAIN`),
  - `format_czas()` → `"D2 07:45"` (doba i godzina) do logów.
- Północ niczego nie kończy. Gdyby generator stawał o 24:00, przy `-m 200` zdążyłoby przyjść tylko kilka tysięcy klientów, bo każdy zajmuje miejsce w limicie przez czas dojazdu i jazdy.

## 8. Przebieg – pseudokody

### Program startowy (`wypozyczalnia`)
```
waliduj argumenty (inaczej: komunikat + użycie + exit(1))
utwórz log (O_TRUNC), IPC z IPC_CREAT|IPC_EXCL|0600 (EEXIST → podpowiedz ipcrm)
wylosuj flotę: dla punktu, dla klasy: los(0..5), ale suma klasy ≤ K[klasa]; wszystkie punkty otwarte, rezerwacje aktywne
zablokuj SIGINT, SIGCHLD, SIGRTMIN              // maskę dziedziczą wszystkie dzieci
7 serwerów: fork(); w dziecku execl(...); perror; _exit(1); PID-y do shm
P(SEM_GOTOWI, 7), maks. 10 s                    // czekaj aż wszyscy gotowi; po czasie blad_krytyczny
start_ns = teraz
fork+exec generator; setpgid w rodzicu i w dziecku; PID do shm
fork+exec kierownik                             // na końcu, bo potrzebuje wszystkich PID-ów
pętla: sigwait({SIGINT, SIGCHLD})               // śpi do Ctrl+C albo końca dziecka
    SIGINT  → zakoncz_najem()
    SIGCHLD → dopóki waitpid(-1, WNOHANG) > 0:
        generator, kod 0 → koniec symulacji, wyjdź z pętli
        kierownik        → log; symulacja trwa dalej
        inny             → awaria: SIGTERM do grupy generatora i pozostałych dzieci, wait, usuń IPC, exit(1)
wyślij KONIEC do 7 serwerów; SIGTERM do kierownika, jeśli jeszcze działa; waitpid na każdego
sprawdź niezmienniki: liczby aut w klasach = początkowe, 0 WYPOZYCZONE, 0 ZAREZERWOWANE, kaucje = 0
wypisz podsumowanie, usuń IPC (IPC_RMID), close(log)

zakoncz_najem(): pod SEM_SHM zwrot_wszystkich = 1; kill(-pid_generator, SIGRTMIN)   // wspólna z kierownikiem
```

### Kierownik
```
dołącz IPC; wypisz listę poleceń
pętla: read(stdin)                              // śpi do wpisania linii
    "1 n" (n = 1..5) → kill(pid_pracownik[n], SIGUSR1)
    "2"              → kill(pid_rezerwacja, SIGUSR2)
    "3"              → zakoncz_najem()
    inne             → komunikat o błędnym poleceniu
    EOF              → exit(0)                  // symulacja trwa dalej
```

### Pracownik obsługi (punkt n)
```
pętla: msgrcv(Q_ZADANIA, mtype = n)      // śpi w jądrze, gdy brak klientów
    jeśli flaga SIGUSR1 (sprawdzana ZAWSZE, także gdy przyszedł komunikat):
        pod SEM_SHM: inny punkt otwarty ? punkt_otwarty[n] = 0 : log "ostatni punkt, nie zamykam"
    EINTR → continue;  KONIEC → break
    WYPOZYCZ:
        P(SEM_SHM)
          punkt zamknięty        → ZAMKNIETE(najbliższy otwarty)
          zwrot_wszystkich       → KONIEC_NAJMU
          wiek < 21 (< 25 dla D), staż < 12 mies., brak dokumentów lub karty → ODMOWA_WYMOGI
          klient ma rezerwację tutaj → wydaj to auto, klasa_ceny = zamówiona (wyższa klasa bez dopłaty)
          inaczej wolne auto klasy ≥ żądanej, mieszczące grupę (A:4, B–SUV:5, VAN:9) → wydaj, klasa_ceny = wydana
                  (kierowcy < 25 lat pomijamy klasę D, także przy zamianie na wyższą)
          brak → szukaj w innym otwartym punkcie, zarezerwuj → PROPOZYCJA(punkt, auto); nigdzie → BRAK
          przy każdej odmowie: zwolnij rezerwację tego klienta (inaczej auto stałoby do końca symulacji)
        V(SEM_SHM); log protokołu wydania; odpowiedz
    ZWROC:
        P(SEM_SHM)
          punkt zamknięty → ZAMKNIETE
          inaczej auto.punkt = n; uszkodzone ? USZKODZONE : SPRZATANIE(gotowe_od = teraz + los(15..60)) → OK
        V(SEM_SHM); log protokołu zwrotu; odpowiedz
```

### Rezerwacja
```
pętla: msgrcv(Q_ZADANIA, mtype = 6)
    jeśli flaga SIGUSR2 (sprawdzana zawsze): pod SEM_SHM rezerwacje_aktywne = 0
    EINTR → continue;  KONIEC → break
    REZERWUJ: wyłączone → REZ_WYLACZONE; inaczej pod SEM_SHM zarezerwuj auto klasy ≥ żądanej
              w wybranym punkcie, jeśli jest otwarty (te same reguły co u pracownika: grupa, D od 25 lat); nie ma → BRAK
    ANULUJ:   pod SEM_SHM auto ZAREZERWOWANE → WOLNE
    GDZIE_ZWROT: planowany punkt otwarty ? on : najbliższy otwarty (n+1, n+2… cyklicznie)
```

### Kasa
```
pętla: msgrcv(Q_ZADANIA, mtype = 7);  KONIEC → break
    ZAPLAC:  kwota = stawka[klasa_ceny]·godziny + opcje (ubezpieczenie, dodatkowy kierowca) + (punkt==W5 ? opłata lotniskowa : 0)
             pod SEM_SHM: utarg += kwota; kaucje += kaucja[klasa_ceny]
    ROZLICZ: dopłaty = (!pelny_bak ? paliwo+tankowanie : 0) + (zwrot w W5 ? opłata lotniskowa : 0)
                     + (przekroczony limit km ? dopłata : 0)
                     + (uszkodzenie i brak pełnego ubezpieczenia ? wkład własny : 0)
             pod SEM_SHM: utarg += dopłaty; kaucje -= kaucja[klasa_ceny]
```

### Generator
```
utworzeni = działający = 0
dopóki utworzeni < N i !zwrot_wszystkich:
    czekaj_do_sygnalu3(los(0 .. 2·86400/N) sekund symulacji)   → true: przerwij pętlę
    dopóki waitpid(-1, WNOHANG) > 0: działający--              // zbieranie zombie
    jeśli działający == max_klientow: waitpid(-1); działający-- // limit procesów – śpi do końca klienta
    jeśli zwrot_wszystkich: przerwij pętlę                     // mogło się zmienić w czasie snu
    fork(); w dziecku execl("./klient", punkt=los(1..5), nr); działający++; utworzeni++
    fork() == -1 i EAGAIN, a działający > 0: waitpid(-1); działający--; ponów fork()
                                                               // chwilowy brak procesów nie przerywa symulacji
na końcu: while (wait(NULL) > 0)                               // czekaj na wszystkich klientów
```

### Klient
```
losuj: osoby (1–9), cechy kierowcy (2% nie spełnia), opcje (2% ubezp., 10% km, 1% kierowca),
       pełny bak przy zwrocie (95%), uszkodzenie (3%), klasa zgodna z liczbą osób i wiekiem
       (D od 25 lat, żeby odmów było ok. 2%),
       godziny (z rezerwacją 1–23, bez 1–24)
80%: REZERWUJ → OK | REZ_WYLACZONE/BRAK → dalej jak bez rezerwacji
dojazd do punktu (czekaj_s)
WYPOZYCZ w punkcie p (maks. 2 próby):
    ZAMKNIETE(q)  → idź do q
    PROPOZYCJA(q) → 50% zgoda: idź do q; 50%: ANULUJ i odejdź
                    (druga PROPOZYCJA z rzędu → też ANULUJ, inaczej auto zostałoby zarezerwowane)
    ODMOWA_WYMOGI / BRAK / KONIEC_NAJMU → odejdź
OK → ZAPLAC w kasie → jazda: czekaj_do_sygnalu3(godziny·3600)   // sygnał 3 skraca jazdę
powtarzaj: GDZIE_ZWROT → punkt r → ZWROC w r, dopóki odpowiedź to ZAMKNIETE   // punkt mógł się zamknąć po drodze
ROZLICZ w kasie; exit(0)
```

## 9. Parametry użytkownika i walidacja

Uruchomienie: `./wypozyczalnia [-n klienci] [-m max_rownoczesnie] [-t ms_na_godzine] [-k K1,K2,K3,K4,K5,K6]`

| Opcja | Znaczenie | Domyślnie | Dozwolone |
|---|---|---|---|
| `-n` | łączna liczba klientów | 200 | 1 – 1000000 |
| `-m` | maks. liczba jednocześnie działających klientów | 50 | 1 – min(200, wolne procesy użytkownika − 9) |
| `-t` | ms rzeczywiste na 1 h symulacji | 1000 | 50 – 60000 |
| `-k` | limity aut w klasach A,B,C,D,SUV,VAN | 15,15,10,10,8,4 | każda 0 – 25 (5 punktów × maks. 5) |

- Losowanie: każdy proces, który losuje, robi raz `srand(time(NULL) ^ getpid())` – PID sprawia, że klienci uruchomieni w tej samej sekundzie dostają różne liczby.
- Parsowanie przez `getopt()` + `strtol()` ze sprawdzeniem `endptr` i `errno == ERANGE` (odrzuca „abc”, „12x”, za duże liczby).
- Limit procesów: `getrlimit(RLIMIT_NPROC)` – od limitu odejmujemy procesy i wątki, które użytkownik już ma uruchomione (`popen("ps -L -U <uid> -o pid=")`, liczymy linie), i 9 procesów stałych (7 serwerów, generator, kierownik). Jeśli `-m` się nie mieści, komunikat i `exit(1)`. Górna granica 200 wynika też z pojemności `Q_ZADANIA` (domyślne `msgmnb` = 16 KB / rozmiar `Zadanie`).
- Błędne polecenie kierownika z klawiatury (np. `1 7`, `x`) → komunikat, program działa dalej.

## 10. Obsługa błędów (`bledy.cpp`)

```cpp
void blad_krytyczny(const char* gdzie);   // perror(gdzie) + wpis do logu z errno + exit(EXIT_FAILURE)
void blad_ostrzezenie(const char* gdzie); // perror(gdzie) + wpis do logu, program działa dalej
```
- **Każde** wywołanie systemowe sprawdzane: `if (semop(...) == -1) { if (errno == EINTR) …; else blad_krytyczny("semop P"); }`.
- Program startowy rejestruje `atexit(ipc_usun)`, więc także po błędzie krytycznym usuwa IPC. Pozostałe procesy dostaną wtedy `EIDRM` z kolejki lub semafora i same się zakończą.

## 11. Logi i terminal (`log.cpp`)

- Jeden plik `symulacja.log`: program startowy tworzy go `open(O_CREAT|O_TRUNC|O_WRONLY, 0600)`, pozostali otwierają `O_WRONLY|O_APPEND`; zapis `write()`, na końcu `close()`.
- Format linii: `[D1 07:45] [PRACOWNIK W2 pid=1234] Wydano auto #17 (C, zamiast B) klientowi 1301`.
- Ta sama linia na terminal **w kolorze roli** (ANSI): program startowy – pogrubiony, kierownik – czerwony, rezerwacja – niebieski, kasa – żółty, pracownik – zielony, generator – fioletowy, klient – domyślny. Zapis pod `SEM_LOG`, więc linie się nie mieszają (element wyróżniający).

## 12. Moduły (pliki)

```
CMakeLists.txt          # biblioteka statyczna "wspolne" + 7 programów
include/wspolne.h       # stałe, enumy, Wypozyczalnia, Zadanie, Odpowiedz
src/common/ipc.{h,cpp}     # tworzenie/dołączanie/usuwanie IPC, sem_P/sem_V, wyslij/odbierz
src/common/bledy.{h,cpp}   # blad_krytyczny, blad_ostrzezenie
src/common/log.{h,cpp}     # log_otworz, loguj(rola, fmt, ...)
src/common/czas.{h,cpp}    # teraz_min, czekaj_s, czekaj_do_sygnalu3, format_czas
src/common/flota.{h,cpp}   # szukaj_auta, rezerwuj, wydaj, przyjmij_zwrot, zwolnij_rezerwacje (wywoływane pod SEM_SHM),
                           # zakoncz_najem (sama zajmuje SEM_SHM)
src/wypozyczalnia.cpp  src/kierownik.cpp  src/rezerwacja.cpp  src/kasa.cpp
src/pracownik.cpp  src/generator.cpp   src/klient.cpp
tests/                  # skrypty testów (bash)
```
Wszystkie programy budują się do jednego katalogu, bo `execl("./klient", …)` i `ftok(".")` zakładają wspólny katalog roboczy.

## 13. Testy

Wytyczne (pkt 5.3b) wymagają minimum 4 testów, a temat 15 nie narzuca własnych. Mamy 7, każdy sprawdza **jedną** rzecz.

| # | Co sprawdza | Jak | Oczekiwany wynik |
|---|---|---|---|
| T1 | Limit procesów pod obciążeniem | `./wypozyczalnia -n 20000 -m 100 -t 50`; skrypt co 0,1 s liczy `pgrep -xc klient` | nigdy > 100, brak błędów `fork` |
| T2 | Brak zakleszczenia przy minimalnej flocie | `./wypozyczalnia -k 1,1,1,1,1,1 -n 500` | program kończy się sam, każdy klient kończy (auto, przekierowanie albo odmowa) |
| T3 | Sygnał 1 – zamknięcie punktu | `(sleep 5; echo "1 2") \| ./wypozyczalnia` | po wpisie „W2 zamknięty” brak wydań i zwrotów w W2, klienci skierowani do innego punktu |
| T4 | Sygnał 2 – wyłączenie rezerwacji | `(sleep 5; echo 2) \| ./wypozyczalnia` | po wpisie „rezerwacje wyłączone” brak nowych rezerwacji, klienci wynajmują w punkcie |
| T5 | Sygnał 3 – zwrot wszystkich aut | `(sleep 10; echo 3) \| ./wypozyczalnia` | brak nowych wydań, wszystkie auta szybko zwrócone, koniec, zanim przyjdzie wszystkich 200 klientów |
| T6 | Sprzątanie po Ctrl+C | `kill -INT <pid wypozyczalnia>` w trakcie | program kończy się sam, `ipcs -m -s -q` bez naszych struktur, `ps` bez naszych procesów |
| T7 | Duża liczba klientów | `./wypozyczalnia -n 100000 -m 200 -t 50 > /dev/null` | program kończy się sam, obsłużeni + odmowy + rezygnacje = 100000, niezmienniki OK |

**Niezmienniki** (program startowy sprawdza je na końcu każdego uruchomienia i wypisuje OK/BŁĄD):
- liczba aut w każdej klasie = początkowa i ≤ K,
- 0 aut `WYPOZYCZONE` i 0 `ZAREZERWOWANE`,
- suma zablokowanych kaucji = 0 (każdy, kto zapłacił, został rozliczony).

Każdy klient zwiększa na końcu dokładnie jeden licznik: `obsluzeni`, `odmowy_wymogi` albo `rezygnacje` (także wtedy, gdy nie było auta albo trwa zwrot wszystkich). Dzięki temu T7 wykryje, że ktoś zginął po drodze. W T1, T2 i T7 terminal kierujemy do `/dev/null`, bo wolny terminal spowalniałby wszystkich czekających na `SEM_LOG`.

Dodatkowo `wydaj()` w `flota.cpp` sprawdza, czy auto nie jest już wypożyczone, i zgłasza błąd – to wykryłoby wydanie jednego auta dwóm klientom.
