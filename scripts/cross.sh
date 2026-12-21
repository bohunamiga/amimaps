#!/usr/bin/env bash
# Runs a command inside the m68k-amigaos-gcc container (bebbo gcc, NDK 3.2, AmiSSL, zlib).
set -euo pipefail
IMAGE="stefanreinauer/amiga-gcc@sha256:865f6c777afee2047d99f5b590034ff36c350c54bf4db1318add1aad452344b6"
cd "$(dirname "$0")/.."
exec docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/src" -w /src "$IMAGE" \
  sh -c 'PATH=/opt/amiga/bin:$PATH; "$@"' sh "$@"
