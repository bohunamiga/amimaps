#!/bin/sh
# Builds the Aminet archive with the emulator's LhA: build/AmiMaps.lha and build/AmiMaps.readme.
# Usage: scripts/dist.sh "Name <email>"   (the Uploader field of the Aminet readme)
set -e
cd "$(dirname "$0")/.."
uploader=${1:?usage: scripts/dist.sh "Name <email>"}
work=$HOME/Amiberry/HardDrives/Work
stage=$work/AmiMaps-dist
rm -rf "$stage"; mkdir -p "$stage/AmiMaps"
sed "s|@UPLOADER@|$uploader|" dist/AmiMaps.readme > build/AmiMaps.readme
cp build/AmiMaps icons/AmiMaps.info LICENSE build/AmiMaps.readme "$stage/AmiMaps/"
python3 tools/make_catalog.py polski "$stage/AmiMaps/Catalogs/polski/AmiMaps.catalog"
rm -f "$stage/AmiMaps.lha"
"$HOME/Pulpit/amiga1200/scripts/amiga" run 'CD Work:AmiMaps-dist' 'Delete RAM:AmiMaps.lha QUIET' 'Work:Software/LhA/LhA -r -x a RAM:AmiMaps.lha AmiMaps' 'Work:Software/LhA/LhA l RAM:AmiMaps.lha' 'Copy RAM:AmiMaps.lha Work:AmiMaps-dist/ QUIET' 'CD SYS:'
cp "$stage/AmiMaps.lha" build/
ls -l build/AmiMaps.lha build/AmiMaps.readme
