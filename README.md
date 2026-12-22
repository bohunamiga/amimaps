# AmiMaps

Przeglądarka map OpenStreetMap i edytor GPX dla AmigaOS 3.2 (68040 z FPU, 32 MB fast, AGA).

Wersja 0.3: mapa w oknie, wyszukiwanie miejsc z podpowiedziami, pomiar odległości, pamięć podręczna kafli z limitem, wczytywanie, edycja i zapis plików GPX, wysokości z SRTM, profil wysokości, statystyki, upraszczanie i wygładzanie śladu.

## Użycie

```
AmiMaps [FILE=<plik.gpx>] [LAT=<szerokość>] [LON=<długość>] [ZOOM=<0..19>] [OFFLINE] [BENCH] [LANGUAGE=<język>]
```

- `FILE` otwiera plik GPX i pokazuje cały ślad. Z Workbencha plik otworzysz, gdy ikona pliku GPX ma AmiMaps jako narzędzie domyślne (Default Tool).
- `OFFLINE` wyłącza sieć: program pokazuje tylko kafle zapisane w katalogu kafli.
- `BENCH` mierzy szybkość przesuwania i odczytu kafli z dysku, wypisuje wynik i kończy pracę. Z `FILE` mierzy przesuwanie nad wczytanym śladem.
- `LANGUAGE=polski` wybiera język bez zmiany ustawień systemu. Bez tego argumentu program bierze język z preferencji Locale. Polski katalog leży w `Catalogs/polski/AmiMaps.catalog` obok programu.
- Ostatni widok jest zapisywany w `ENVARC:AmiMaps.view`. Pierwsze uruchomienie pokazuje Warszawę.

### Mapa

- Przeciągnij mapę lewym przyciskiem w trybie F1. W pozostałych trybach przeciągnij środkowym przyciskiem albo z wciśniętym Shift.
- Kółko myszy zmienia skalę wokół kursora, a podwójne kliknięcie przybliża.
- Klawisze `+` i `-` zmieniają skalę, a strzałki przesuwają mapę o ćwierć okna.
- Widok > Pokaż cały ślad (Amiga-W) dopasowuje mapę do wszystkich punktów pliku.

### Wyszukiwanie

Widok > Szukaj miejsca (Amiga-F) otwiera okno z polem tekstowym. Po wpisaniu trzech liter pod polem pojawia się lista miast, ulic i obiektów, a z każdą kolejną literą lista się zawęża. Wyżej stoją miejsca bliżej środka mapy. Return wybiera pierwszą pozycję, kliknięcie wybiera dowolną. Mapa przechodzi do wybranego miejsca i stawia na nim czerwony znacznik. `Esc` zamyka okno, a w oknie mapy zdejmuje znacznik.

Podpowiedzi przychodzą z serwisu Photon (https://photon.komoot.io, dane OpenStreetMap), więc wyszukiwanie potrzebuje sieci.

### Pomiar odległości

F7 albo Tryb > Pomiar odległości. Kliknij kolejne punkty A, B, C…, a pasek stanu pokaże łączną długość linii. `Del` usuwa ostatni punkt, `Esc` czyści pomiar. Pomiar nie trafia do pliku GPX.

### Pamięć podręczna kafli

Obejrzane kafle zostają w katalogu `Cache` obok programu, więc mapa działa też bez sieci.

- Narzędzia > Pamięć podręczna kafli pokazuje, ile miejsca zajmują kafle. Tu ustawisz limit w MB (od 10 do 2048, domyślnie 200) i wyłączysz zapis kafli na dysk.
- Po przekroczeniu limitu program usuwa kafle pobrane najdawniej, aż zajmą 90% limitu.
- Narzędzia > Wyczyść pamięć podręczną usuwa wszystkie zapisane kafle po potwierdzeniu.
- Przy starcie program w tle liczy kafle w katalogu. Do końca liczenia okno ustawień dopisuje „(jeszcze liczę)”.

### Edycja

Tryb wybierasz klawiszem funkcyjnym albo z menu Tryb. Bieżący tryb jest widoczny na pasku stanu.

| Klawisz | Tryb | Kliknięcie w mapę |
|---|---|---|
| F1 | przesuwanie | przesuwa mapę |
| F2 | zaznaczanie | zaznacza punkt; przeciągnięcie przesuwa punkt; podwójne kliknięcie w punkt nawigacyjny otwiera jego nazwę |
| F3 | dodawanie punktów | dodaje punkt za zaznaczonym punktem śladu albo trasy |
| F4 | nowy ślad | zaczyna nowy ślad i przechodzi do F3 |
| F5 | nowa trasa | zaczyna nową trasę i przechodzi do F3 |
| F6 | punkt | dodaje punkt nawigacyjny i pyta o nazwę |
| F7 | pomiar odległości | dodaje punkt pomiaru |

- `Del` albo `Backspace` usuwa zaznaczony punkt.
- `Esc` kończy rysowanie, a drugie `Esc` zdejmuje zaznaczenie.
- Amiga-Z cofa zmianę, Amiga-Y ją ponawia. Historia nie ma limitu.
- Edycja > Podziel ślad w tym punkcie dzieli ślad na dwa. Edycja > Połącz z następnym śladem dokleja następny ślad tego samego rodzaju.
- Tytuł okna pokazuje `*`, gdy plik ma niezapisane zmiany. Przed zamknięciem albo otwarciem innego pliku program pyta o zapis.
- Zapis idzie najpierw do pliku `.tmp`. Plik docelowy jest zastępowany dopiero po udanym zapisie.

### Narzędzia

Narzędzia działają na zaznaczonym śladzie albo trasie. Gdy nic nie jest zaznaczone, działają na wszystkich śladach i trasach.

- Wysokości z SRTM (Amiga-E) wpisuje wysokości z plików SRTM, np. `N52E021.hgt`. Program czyta pliki SRTM1 i SRTM3 z katalogu `SRTM` obok programu. Pliki pobierzesz np. z https://dwtkns.com/srtm30m/. Pole „Zastąp wysokości z GPS” nadpisuje wysokości zapisane przez odbiornik.
- Profil wysokości (Amiga-P) otwiera okno z wykresem wysokości od odległości. Kliknięcie w wykres zaznacza punkt na mapie.
- Statystyki (Amiga-I) pokazują długość, sumę podejść i zejść, najniższą i najwyższą wysokość, czas i średnią prędkość.
- Uprość usuwa punkty, które leżą bliżej niż podana tolerancja od linii śladu (algorytm Douglasa–Peuckera, domyślnie 10 m).
- Wygładź wysokości uśrednia wysokość każdego punktu z sąsiadami (domyślnie okno 5 punktów).
- Ustawienia zmieniają katalog kafli i katalog SRTM. Program zapisuje je w `ENVARC:AmiMaps.prefs`. Nowy katalog kafli działa po ponownym uruchomieniu.

Program potrzebuje stosu TCP/IP (`bsdsocket.library`) i AmiSSL 5.

## Budowanie

- `make test` — testy logiki na Linuksie (gcc, zlib).
- `make amiga` — kompilacja na Amigę w kontenerze Docker z `m68k-amigaos-gcc` (`scripts/cross.sh`).
- `make aros-aarch64` — kompilacja na AROS aarch64 (`scripts/cross-aros-aarch64.sh`); wymaga kontenera `aros-builder:tools`, toolchainu w `~/aros-toolchains` oraz SDK AROS aarch64 (z `libz` i mbedTLS). Ścieżki można nadpisać zmiennymi `AROS_TOOLCHAINS`, `AROS_SDK`, `AROS_IMAGE`. Sieć używa `bsdsocket.library` i mbedTLS z certyfikatami `SYS:Certificates/ca-bundle.crt`.
- `make install` — kopiuje program do `Work:AmiMaps` emulatora z `~/Pulpit/amiga1200`.

Mapa: © OpenStreetMap contributors (https://www.openstreetmap.org/copyright).

## Pomiary

| Pomiar | Gdzie | Wynik |
|---|---|---|
| Dekodowanie kafla PNG (`make bench-host`) | Linux, Ryzen | 0,16 ms |
| Kafel z dysku: odczyt `.amt` i zamiana na pióra (`AmiMaps BENCH`) | WinUAE 68040/25 MHz | 9 ms |
| Przesuwanie mapy 618×400 w 256 kolorach, z zamawianiem kafli (`AmiMaps BENCH`) | WinUAE 68040/25 MHz | 10 klatek/s |
| Pierwszy kafel z sieci: DNS, TCP, TLS 1.3, PNG, paleta, zapis | WinUAE 68040/25 MHz | 1,5 s |
| Kolejny kafel na tym samym połączeniu | WinUAE 68040/25 MHz | 0,23 s |
| Odświeżenie kafla starszego niż 7 dni (304) | WinUAE 68040/25 MHz | 0,1 s |
| Nakładka GPX, ślad 10 000 punktów, pełna klatka 640×480 | Linux, Ryzen | 0,05 ms |
| Przesuwanie mapy z śladem 10 000 punktów / bez śladu (`AmiMaps FILE=… BENCH`) | WinUAE 68060 z JIT (konfiguracja PPC) | 689 / 1587 klatek/s |
| Otwarcie bsdsocket.library i AmiSSL | WinUAE 68040/25 MHz | 1,1–1,9 s |

Maszyna testowa: WinUAE z chipsetem i blitterem w trybie cycle-exact i 68040 taktowanym na 25 MHz bez trybu cycle-exact. W tym trybie WinUAE nie modeluje pamięci podręcznej 68040, przez co wszystko działało 3–5 razy wolniej niż na prawdziwym sprzęcie.

Gdy obszar mapy nie jest zasłonięty, każda klatka trafia z bufora w fast RAM prosto do bitmapy ekranu przez c2p (Kalms, `c2p1x1_8_c5_bm_040`). Przewijanie blitterem 8 bitplanów w hires trwało ok. 250 ms na klatkę, bo blokowało szynę chip. Gdy inne okno zasłania mapę, program przewija przez `ScrollRaster` i dorysowuje pasy.

Sieć w testach to emulacja `bsdsocket.library` w WinUAE, więc czasy sieciowe są orientacyjne. Uzgadnianie TLS liczy procesor 68040, więc ten koszt jest prawdziwy. Dlatego program trzyma jedno połączenie otwarte (keep-alive) i nie łączy się na nowo dla każdego kafla.
