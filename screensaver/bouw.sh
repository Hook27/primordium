#!/bin/sh
# Bouwt Primordia.scr op Linux. Nodig: gcc-mingw-w64-x86-64 (pakket in Debian en Ubuntu). Dezelfde bron geeft
# altijd exact hetzelfde bestand.
cd "$(dirname "$0")" || exit 1
x86_64-w64-mingw32-windres primordia.rc -O coff -o primordia.res &&
x86_64-w64-mingw32-gcc -O2 -ffp-contract=off -Wall -Wextra $EXTRA -mwindows -static -s -Wl,--no-insert-timestamp -o Primordia.scr \
  primordia.c regels.c primordium.c abyssus.c navis.c vlak.c primordia.res -lopengl32 -lgdi32 -lcomctl32 -ladvapi32 &&
rm primordia.res && ls -l Primordia.scr
