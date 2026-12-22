# Host tests (Linux gcc) and cross build for AmigaOS 3.2 / 68040.
CORE_SRC := $(wildcard src/core/*.c)
HOST_SRC := $(wildcard src/host/*.c)
TEST_SRC := $(wildcard tests/*.c)

HOST_CC     ?= gcc
HOST_CFLAGS := -std=c99 -O2 -g -Wall -Wextra -Werror -fsanitize=address,undefined -Isrc
HOST_LIBS   := -lz -lm

AMIGA_CC     := m68k-amigaos-gcc
AMIGA_CFLAGS := -std=gnu99 -m68040 -mhard-float -O2 -noixemul -Wall -Wextra -Isrc
# -u ___stkinit links libnix swapstack.o, which honours "unsigned long __stack" in the program.
AMIGA_LIBS   := -Wl,-u,___stkinit -lz -lm -lamisslstubs
AMIGA_SRC    := $(CORE_SRC) $(filter-out src/amiga/fetchtest.c,$(wildcard src/amiga/*.c))

AROS_SCRIPT := scripts/cross-aros-aarch64.sh

.PHONY: test amiga aros-aarch64 install clean
test: build/tests
	./build/tests

build/tests: $(CORE_SRC) $(HOST_SRC) $(TEST_SRC) $(wildcard src/*/*.h tests/*.h tests/*.inc)
	@mkdir -p build
	$(HOST_CC) $(HOST_CFLAGS) -o $@ $(CORE_SRC) $(HOST_SRC) $(TEST_SRC) $(HOST_LIBS)

amiga:
	scripts/cross.sh make build/AmiMaps build/FetchTest build/Inject

aros-aarch64:
	$(AROS_SCRIPT)

build/c2p_040.o: src/amiga/c2p_040.s
	@mkdir -p build
	vasmm68k_mot -Fhunk -m68040 -no-opt -quiet -o $@ $<

build/c2p_bm_040.o: src/amiga/c2p_bm_040.s
	@mkdir -p build
	vasmm68k_mot -Fhunk -m68040 -no-opt -quiet -o $@ $<

build/AmiMaps: Makefile $(AMIGA_SRC) build/c2p_040.o build/c2p_bm_040.o $(wildcard src/*/*.h)
	@mkdir -p build
	$(AMIGA_CC) $(AMIGA_CFLAGS) -o $@ $(AMIGA_SRC) build/c2p_040.o build/c2p_bm_040.o $(AMIGA_LIBS)

build/FetchTest: Makefile $(CORE_SRC) src/amiga/fetchtest.c src/amiga/fetcher.c src/amiga/net.c src/amiga/platform_amiga.c $(wildcard src/*/*.h)
	@mkdir -p build
	$(AMIGA_CC) $(AMIGA_CFLAGS) -o $@ $(CORE_SRC) src/amiga/fetchtest.c src/amiga/fetcher.c src/amiga/net.c src/amiga/platform_amiga.c $(AMIGA_LIBS)

build/Inject: tests/amiga/inject.c
	@mkdir -p build
	$(AMIGA_CC) $(AMIGA_CFLAGS) -o $@ $<

install:
	scripts/install.sh

clean:
	rm -rf build

.PHONY: bench-host
bench-host:
	@mkdir -p build
	$(HOST_CC) -std=c99 -O2 -Isrc -o build/bench_png bench/bench_png.c tests/tutil.c src/core/png.c -lz
	./build/bench_png
