# AmiMaps

Przeglądarka map OpenStreetMap i edytor GPX dla AmigaOS 3.2 (68040 z FPU, 32 MB fast, AGA).

Stan: etap 1 gotowy: mapa w oknie, przesuwanie, zmiana skali i pamięć podręczna kafli.

## Użycie

```
AmiMaps [LAT=<szerokość>] [LON=<długość>] [ZOOM=<0..19>] [OFFLINE] [BENCH]
```

- Przeciągnij mapę lewym przyciskiem. Kółko myszy zmienia skalę wokół kursora, a podwójne kliknięcie przybliża.
- Klawisze `+` i `-` zmieniają skalę, strzałki przesuwają mapę o ćwierć okna, `Esc` zamyka program.
- `OFFLINE` wyłącza sieć: program pokazuje tylko kafle zapisane w `Cache` obok programu.
- `BENCH` mierzy szybkość przesuwania i odczytu kafli z dysku, wypisuje wynik i kończy pracę.
- Ostatni widok jest zapisywany w `ENVARC:AmiMaps.view`. Pierwsze uruchomienie pokazuje Warszawę.

Program potrzebuje stosu TCP/IP (`bsdsocket.library`) i AmiSSL 5.

## Budowanie

- `make test` — testy logiki na Linuksie (gcc, zlib).
- `make amiga` — kompilacja na Amigę w kontenerze Docker z `m68k-amigaos-gcc` (`scripts/cross.sh`).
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
| Otwarcie bsdsocket.library i AmiSSL | WinUAE 68040/25 MHz | 1,1–1,9 s |

Maszyna testowa: WinUAE z chipsetem i blitterem w trybie cycle-exact i 68040 taktowanym na 25 MHz bez trybu cycle-exact. W tym trybie WinUAE nie modeluje pamięci podręcznej 68040, przez co wszystko działało 3–5 razy wolniej niż na prawdziwym sprzęcie.

Gdy obszar mapy nie jest zasłonięty, każda klatka trafia z bufora w fast RAM prosto do bitmapy ekranu przez c2p (Kalms, `c2p1x1_8_c5_bm_040`). Przewijanie blitterem 8 bitplanów w hires trwało ok. 250 ms na klatkę, bo blokowało szynę chip. Gdy inne okno zasłania mapę, program przewija przez `ScrollRaster` i dorysowuje pasy.

Sieć w testach to emulacja `bsdsocket.library` w WinUAE, więc czasy sieciowe są orientacyjne. Uzgadnianie TLS liczy procesor 68040, więc ten koszt jest prawdziwy. Dlatego program trzyma jedno połączenie otwarte (keep-alive) i nie łączy się na nowo dla każdego kafla.
