#!/usr/bin/env bash
# Copies the built programs to Work:AmiMaps of the emulated Amiga (~/Pulpit/amiga1200).
set -euo pipefail
cd "$(dirname "$0")/.."
dest="$HOME/Amiberry/HardDrives/Work/AmiMaps"
mkdir -p "$dest"
for f in build/AmiMaps build/FetchTest build/Inject; do
  if [ -f "$f" ]; then cp "$f" "$dest/"; echo "installed $f -> Work:AmiMaps/"; fi
done
