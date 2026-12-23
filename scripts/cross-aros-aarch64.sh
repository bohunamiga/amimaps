#!/usr/bin/env bash
# Cross-builds AmiMaps for AROS aarch64 inside the arm64 Linux toolchain container.
# Needs /Users/tomasz/aros-toolchains (aarch64-aros-gcc) and an AROS aarch64 SDK
# (Developer/ directory from an AROS aarch64 build, with libz and mbedTLS).
set -euo pipefail

AROS_TOOLCHAINS="${AROS_TOOLCHAINS:-/Users/tomasz/aros-toolchains}"
AROS_SDK="${AROS_SDK:-/Users/tomasz/Downloads/aros-raspi-aarch64-smp-20261213-ac8f8469/Developer}"
AROS_IMAGE="${AROS_IMAGE:-aros-builder:tools}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"

exec docker run --rm \
  -v "$ROOT:/src" \
  -v "$AROS_TOOLCHAINS:/tc" \
  -v "$AROS_SDK:/sdk" \
  -w /src "$AROS_IMAGE" bash -c '
set -euo pipefail
export PATH=/tc/aros-toolchain-aarch64/bin:$PATH

# collect-aros looks for the binutils next to its historical /work/toolchain-aarch64 path.
mkdir -p /work/toolchain-aarch64
for t in /tc/aros-toolchain-aarch64/bin/aarch64-aros-*; do
  ln -sf "$t" /work/toolchain-aarch64/
done

CORE=$(ls src/core/*.c)
AMIGA=$(ls src/amiga/*.c | grep -v -e /fetchtest.c$ -e /net.c$)
# -fno-common: GCC 6.5 defaults to -fcommon, which puts tentative globals in
# SHN_COMMON; AROS ELF loader cannot resolve COMMON symbols and fails with
# ERROR_NOT_EXECUTABLE ("file is not executable").
CFLAGS="--sysroot=/sdk -std=gnu99 -O2 -fno-common -Isrc"
LIBS="-L/sdk/lib -lm -lz -lmbedtls -lmbedx509 -lmbedcrypto"

mkdir -p build /tmp/aros-obj
for f in $CORE $AMIGA src/amiga/net_aros.c; do
  aarch64-aros-gcc $CFLAGS -c "$f" -o "/tmp/aros-obj/$(basename "$f").o"
done
aarch64-aros-gcc --sysroot=/sdk -o build/AmiMaps-aros-aarch64 /tmp/aros-obj/*.o $LIBS

rm -rf /tmp/aros-test-obj
mkdir -p /tmp/aros-test-obj
for f in $CORE src/amiga/fetchtest.c src/amiga/fetcher.c src/amiga/net_aros.c src/amiga/platform_amiga.c; do
  aarch64-aros-gcc $CFLAGS -c "$f" -o "/tmp/aros-test-obj/$(basename "$f").o"
done
aarch64-aros-gcc --sysroot=/sdk -o build/FetchTest-aros-aarch64 /tmp/aros-test-obj/*.o $LIBS

echo "AROS aarch64 build OK: build/AmiMaps-aros-aarch64 build/FetchTest-aros-aarch64"
'
