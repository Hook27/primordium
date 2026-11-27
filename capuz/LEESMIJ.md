# Navis Zero — Navis op de CaPuZ

Een eenvoudige versie van [Navis](../navis.html) voor de M5Stack CardputerZero (CaPuZ):
deeltjesleven met de krachtwet van Primordium op een wereld zonder randen, gecentreerd op de
camera. Eén C-bestand zonder externe bibliotheken; tekent zelf op `/dev/fb0` (320×170, RGB565)
en leest zelf het toetsenbord.

## Bestanden

| Bestand | Wat |
|---|---|
| `navis-zero.c` | het programma |
| `navis-zero.desktop` | menu-ingang voor het startscherm (APPLaunch) |
| `navis-zero.png` | icoon 90×90 (gemaakt met `maak-icoon.py`) |
| `maak-icoon.py` | maakt het icoon opnieuw (alleen Python-standaardbibliotheek) |

## Toetsen

| Toets | Wat |
|---|---|
| ENTER | vorm in het midden volgen / loslaten |
| TAB | volgende vorm (naar grootte) |
| F X Z C (of fn + F X Z C = pijltjes) | camera schuiven; tijdens volgen: de vorm slepen |
| I / O | in- en uitzoomen |
| R | nieuwe regels |
| N | nieuwe soep |
| G | de gevolgde vorm voeren (20 deeltjes in een ring) |
| T | reizen: nieuwe wereld, de vorm houdt onderling zijn oude regels en kleuren |
| SPATIE | pauze |
| H | hulp aan/uit |
| ESC | terug naar het startscherm |

## Bouwen en testen (op de CaPuZ)

```sh
gcc -O2 -Wall -Wextra -o navis-zero navis-zero.c -lm
./navis-zero --bench 1800          # zonder scherm: snelheid + functietest (eindigt met "functietest: OK")
./navis-zero --shot 900 beeld.raw  # zonder scherm: één beeld als RGB565 (320x170)
```

Gemeten op 27-11-2026: 995 deeltjes, ~250 stappen per seconde (nodig: 60).

## In het menu zetten (eenmalig, met sudo)

```sh
sudo install -m 755 navis-zero /usr/local/bin/navis-zero
sudo install -m 644 navis-zero.png /usr/share/APPLaunch/share/images/navis-zero.png
sudo install -m 644 navis-zero.desktop /usr/share/APPLaunch/applications/navis-zero.desktop
systemctl --user restart APPLaunch.service
```

Weghalen: dezelfde drie bestanden verwijderen en het startscherm herstarten.

## Bewust weggelaten (t.o.v. Navis)

Terugspoelen, spookbeelden, levensverhaal, portret, geluid, eigen natuurwetten per soort,
schuifjes en matrix-editor.
