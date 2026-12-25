#!/bin/sh
# Bouwt Abyssus.scr op Linux. Nodig: gcc-mingw-w64-x86-64 (pakket in Debian en Ubuntu). Dezelfde bron geeft
# altijd exact hetzelfde bestand.
cd "$(dirname "$0")" || exit 1
x86_64-w64-mingw32-windres abyssus.rc -O coff -o abyssus.res &&
x86_64-w64-mingw32-gcc -O2 -ffp-contract=off -Wall -Wextra $EXTRA -mwindows -static -s -Wl,--no-insert-timestamp -o Abyssus.scr abyssus.c abyssus.res -lopengl32 -lgdi32 &&
rm abyssus.res && ls -l Abyssus.scr
