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
