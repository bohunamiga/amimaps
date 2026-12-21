# AmiMaps

Przeglądarka map OpenStreetMap i edytor GPX dla AmigaOS 3.2 (68040 z FPU, 32 MB fast, AGA).

Stan: etap 1 w budowie (mapa w oknie, przesuwanie, zmiana skali, pamięć podręczna kafli).

## Budowanie

- `make test` — testy logiki na Linuksie (gcc, zlib).
- `make amiga` — kompilacja na Amigę w kontenerze Docker z `m68k-amigaos-gcc` (`scripts/cross.sh`).
- `make install` — kopiuje program do `Work:AmiMaps` emulatora z `~/Pulpit/amiga1200`.

Mapa: © OpenStreetMap contributors (https://www.openstreetmap.org/copyright).

## Pomiary

| Pomiar | Gdzie | Wynik |
|---|---|---|
| Dekodowanie kafla PNG (`make bench-host`) | Linux, Ryzen | 0,16 ms |
| Kafel z dysku: odczyt `.amt` (`FetchTest`) | WinUAE 68040/25 MHz | 18–19 ms |
| Pierwszy kafel z sieci: DNS, TCP, TLS 1.3, PNG, paleta, zapis | WinUAE 68040/25 MHz | 3,1–3,5 s |
| Kolejny kafel na tym samym połączeniu | WinUAE 68040/25 MHz | 0,4–0,6 s |
| Odświeżenie kafla starszego niż 7 dni (304) | WinUAE 68040/25 MHz | 0,1 s |
| Otwarcie bsdsocket.library i AmiSSL | WinUAE 68040/25 MHz | 1,1–1,9 s |

Sieć w testach to emulacja `bsdsocket.library` w WinUAE, więc czasy sieciowe są orientacyjne. Uzgadnianie TLS liczy procesor 68040, więc ten koszt jest prawdziwy. Dlatego program trzyma jedno połączenie otwarte (keep-alive) i nie łączy się na nowo dla każdego kafla.
