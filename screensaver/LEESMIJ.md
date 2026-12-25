# Abyssus als schermbeveiliging

De diepte van [Abyssus](../abyssus.html) als schermbeveiliging voor Windows 10 en 11 (64-bits). Het is één
los bestand, `Abyssus.scr`, zonder installatie, browser, .NET of andere onderdelen: het gebruikt alleen wat
Windows zelf al heeft, en OpenGL 3.3 van de grafische kaart.

## Gebruiken

1. Zet `Abyssus.scr` op een vaste plek, bijvoorbeeld in Documenten. Verplaats je het later, dan is Windows het kwijt.
2. Klik er met rechts op en kies **Installeren** (in Windows 11 eerst **Meer opties weergeven**).
3. Stel in het venster dat opengaat de wachttijd in en klik op **OK**.

Dubbelklikken start hem meteen. Het bestand is niet ondertekend, dus Windows kan de eerste keer waarschuwen:
kies dan **Meer informatie** en **Toch uitvoeren**. Weghalen: kies een andere schermbeveiliging en gooi het bestand weg.

## Wat je ziet

- De camera cirkelt om de diepte en reist af en toe een poosje mee met de grootste vorm in de buurt.
- Om de vier minuten krijgt de wereld nieuwe regels en een ander palet: de vormen lossen op en er groeien andere.
- Elk scherm kijkt vanaf een eigen kant in dezelfde diepte.
- Kan de grafische kaart het niet bijhouden, dan wordt met minder beeldpunten getekend.
- Een muisbeweging, klik, aanraking of toets stopt hem. Er valt niets in te stellen.

Gaat er iets mis, klik dan in het venster van Windows op **Instellingen**: daar staat een verslagje van de laatste keer
(grafische kaart, schermen, snelheid en waardoor hij stopte). Het wordt bewaard als `Abyssus.txt` in de tijdelijke map van
Windows en elke keer overschreven.

## Bestanden

| Bestand | Wat |
|---|---|
| `abyssus.c` | het programma |
| `abyssus.rc` | naam, versie, icoon en schaalinstelling voor Windows |
| `abyssus.ico` | icoon |
| `bouw.sh` | bouwt `Abyssus.scr` (Linux met mingw-w64) |

## Bouwen en testen

```sh
./bouw.sh
EXTRA=-DPROEF ./bouw.sh   # testbouw met twee extra opdrachten (draai daarna ./bouw.sh weer gewoon):
Abyssus.scr /t 1 12345 600 960 600 0.65 0.3 924 beeld.raw   # één beeld (RGBA, onderste rij eerst) van een vast moment
Abyssus.scr /f 1 684 456 300 10 film                        # vijf minuten regie, elke tien seconden een beeld
```

De functies heten zoals in `abyssus.html` en rekenen in dezelfde volgorde. Vergeleken op 25-12-2026: hetzelfde
zaad en dezelfde soep geven tot 3000 stappen ver bit voor bit dezelfde posities, en het beeld van hetzelfde
moment verschilt gemiddeld minder dan 0,1 op 255. Alleen deeltjes vlak voor de lens vervagen hier, wat op de site niet
gebeurt. Wijzigt de krachtwet of een shader in `abyssus.html`, neem dat dan hier over.

Getest onder Wine met een nagebootste grafische kaart. Twee dingen die op een echte computer misgingen, en waar je bij
een wijziging op moet letten:

- Windows zet niet altijd aanhalingstekens om het pad. Test ook vanuit een map met een `ö` of een spatie.
- Een OpenGL-venster dat het scherm precies vult, kan flitsen met het bureaublad. Daarom ligt er een zwart venster over het
  hele scherm, met de tekening als onderdeel daarin, één rij beeldpunten korter.

## Bewust weggelaten (t.o.v. Abyssus)

Terugspoelen, levensverhaal, slepen, voeren, reizen met gasten, geluid, schuiven en matrix-editor.
