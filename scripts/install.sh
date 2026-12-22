#!/usr/bin/env bash
# Copies the built programs to Work:AmiMaps of the emulated Amiga (~/Pulpit/amiga1200).
set -euo pipefail
cd "$(dirname "$0")/.."
dest="$HOME/Amiberry/HardDrives/Work/AmiMaps"
mkdir -p "$dest"
for f in build/AmiMaps build/FetchTest build/Inject; do
  if [ -f "$f" ]; then cp "$f" "$dest/"; echo "installed $f -> Work:AmiMaps/"; fi
done
python3 tools/make_catalog.py polski "$dest/Catalogs/polski/AmiMaps.catalog"
# Workbench icon, left out on the desktop. Copied only once: Workbench keeps the icon's
# desktop position inside the .info file, and the program it starts is always the latest build.
if [ ! -f "$dest/AmiMaps.info" ]; then cp icons/AmiMaps.info "$dest/"; echo "installed icons/AmiMaps.info -> Work:AmiMaps/"; fi
backdrop="$dest/../.backdrop"
if ! grep -qx ':AmiMaps/AmiMaps' "$backdrop" 2>/dev/null; then
  printf ':AmiMaps/AmiMaps\n' >> "$backdrop"
  echo "left out Work:AmiMaps/AmiMaps on the Workbench desktop (after the next Workbench start)"
fi
# Directory Opus desktop (main emulator config): an IconX launcher that runs Work:AmiMaps/AmiMaps,
# so the desktop icon always starts the latest installed build.
dopus="$dest/../Software/DOpus5/Desktop"
if [ -d "$dopus" ]; then
  cp icons/AmiMaps-launcher "$dopus/AmiMaps"
  [ -f "$dopus/AmiMaps.info" ] || cp icons/AmiMaps-launcher.info "$dopus/AmiMaps.info"
  echo "installed launcher -> Work:Software/DOpus5/Desktop/AmiMaps"
fi
