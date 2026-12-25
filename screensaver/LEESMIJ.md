# Primordia als schermbeveiliging

[Primordium](../primordium.html), [Abyssus](../abyssus.html) en [Navis](../navis.html) als schermbeveiliging voor Windows
10 en 11 (64-bits). Het is één los bestand, `Primordia.scr`, zonder installatie, browser, .NET of andere onderdelen: het
gebruikt alleen wat Windows zelf al heeft, en OpenGL 3.3 van de grafische kaart.

## Gebruiken

1. Zet `Primordia.scr` op een vaste plek, bijvoorbeeld in Documenten. Verplaats je het later, dan is Windows het kwijt.
2. Klik er met rechts op en kies **Installeren** (in Windows 11 eerst **Meer opties weergeven**).
3. Kies via **Instellingen** je wereld, stel de wachttijd in en klik op **OK**.

Dubbelklikken start hem meteen. Het bestand is niet ondertekend, dus Windows kan de eerste keer waarschuwen: kies dan
**Meer informatie** en **Toch uitvoeren**. Weghalen: kies een andere schermbeveiliging en gooi het bestand weg.

## Instellingen

Elke wereld onthoudt zijn eigen keuzes (in het register, onder `HKEY_CURRENT_USER\Software\Primordia`).

| Instelling | Wat |
|---|---|
| Wereld | Primordium, Abyssus of Navis |
| Preset | Wild (willekeurig), Cellen, Achtervolging, Slangen of Gas |
| Evolve | de regels veranderen langzaam vanzelf |
| Kleurenpalet | Wisselend, Spectrum, Vuur, IJs, Snoep of Mono |
| Inzoomen | van de hele wereld tot dichtbij; Abyssus staat zo ingesteld dat hij het scherm vult |

Om de vier minuten krijgt een wilde wereld nieuwe regels, en wordt een vaste preset even opgeschud, want die komt anders
tot rust. Met Wisselend verandert dan ook het palet. In Abyssus en Navis reist de camera af en toe een poosje mee met de
grootste vorm in de buurt.

Een muisbeweging, klik, tik op het scherm of toets stopt hem. Kan de grafische kaart het niet bijhouden, dan wordt met
minder beeldpunten getekend. Gaat er iets mis, klik dan bij de instellingen op **Info**: daar staat een verslagje van de
laatste keer (grafische kaart, schermen, snelheid en waardoor hij stopte). Het wordt bewaard als `Primordia.txt` in de
tijdelijke map van Windows en elke keer overschreven.

## Bestanden

| Bestand | Wat |
|---|---|
| `primordia.c` | het programma: vensters, instellingen, tempo en scherpte |
| `primordium.c`, `abyssus.c`, `navis.c` | de drie werelden |
| `vlak.c`, `vlak.h` | tekent de twee platte werelden, met hun sporen |
| `regels.c`, `gemeen.h` | regels, kleuren en toeval, en wat alles deelt |
| `primordia.rc`, `keuzes.h`, `primordia.ico` | instellingenvenster, naam, versie en icoon |
| `bouw.sh` | bouwt `Primordia.scr` (Linux met mingw-w64) |
| `proef.h` | twee extra opdrachten voor de testbouw |

## Bouwen en testen

```sh
./bouw.sh                 # dezelfde bron geeft altijd exact hetzelfde bestand
EXTRA=-DPROEF ./bouw.sh   # testbouw, uitgelegd in proef.h (draai daarna ./bouw.sh weer gewoon)
```

De functies heten zoals op de site en rekenen in dezelfde volgorde. Vergeleken op 25-12-2026: hetzelfde zaad en dezelfde
soep geven in elke wereld tot 3000 stappen ver bit voor bit dezelfde posities, en ook het beeld van hetzelfde moment is
vrijwel gelijk. Twee verschillen zijn bedoeld: in Abyssus vervagen deeltjes vlak voor de lens, en in Primordium laten
sporen geen grijze restjes achter. Wijzigt de krachtwet of een shader op de site, neem dat dan hier over.

Dingen die op een echte computer misgingen, en waar je bij een wijziging op moet letten:

- Windows zet niet altijd aanhalingstekens om het pad. Test ook vanuit een map met een `ö` of een spatie.
- Een OpenGL-venster dat het scherm precies vult, kan flitsen met het bureaublad. Daarom ligt er een zwart venster over het
  hele scherm, met de tekening als onderdeel daarin, één rij beeldpunten korter.
- Windows meldt ook een andere verversing of kleurinstelling als een schermwijziging. Alleen als de schermen echt anders
  zijn, komen er nieuwe vensters.

## Bewust weggelaten (t.o.v. de site)

Terugspoelen, levensverhaal, slepen, voeren, roeren, reizen met gasten, geluid, zaden invoeren, de overige schuiven en de
matrix-editor.
