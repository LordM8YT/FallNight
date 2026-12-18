# The Last Transmission

Status 18.12.2026: kjernen, UI, lyd og senderne er ferdige og testet med tre spillere (vert + 2 klienter, uten grafikk) og med skjermbilder i spillet. Pakket bygg og Steam-kamp mellom to PC-er er ikke testet ennå (se Begrensninger).

## Hva det er

Sildholmen har et gammelt kystradionett. Fem radiosendere står på øya (Masta, Fyret, Havna, Leiren, Tankanlegget). En spiller kan gå bort til en sender, trykke **E** og sende en kort melding om et sted på øya til alle i kampen. Spillet sjekker aldri om meldingen er sann, og viser aldri hvem som sendte den.

Nettet sender også **ekte** meldinger av seg selv, i nøyaktig samme format: bevegelse der det faktisk er spillere, skudd der det faktisk ble skutt, «alt rolig» der det er tomt, og forsyningskister som faktisk legges ut. Derfor kan ingen vite om en melding er sann eller en felle.

Hver sending gir en **peiling**: en sirkel på kartet rundt senderen i 45 sekunder. Jo oftere samme sender brukes, jo mindre blir sirkelen (120 m, 60 m, så nøyaktig). Radiopanelet viser «peilerisiko» før du sender.

## Regler (alt sjekkes på serveren)

| Regel | Verdi |
| --- | --- |
| Sendinger per spiller per kamp | 3 |
| Ventetid per spiller | 60 s |
| Ventetid per sender | 30 s |
| Minste tid mellom to meldinger på øya | 10 s |
| Avstand til senderen | 4,5 m |
| Hvem som hører | Alle i kampen (også døde og tilskuere) |
| Når det virker | Bare i en pågående kamp, levende spiller, ikke i fallskjerm |
| Ekte nettmeldinger | Første etter 75 s, så hvert 90.–120. sekund, maks 2 forsyningskister per kamp |

Alle verdiene kan endres uten ny kompilering i `Config/DefaultGame.ini`:

```ini
[/Script/FallNight.FNRadioTransmitter]
PlayerCooldownSeconds=60
MaxUsesPerPlayer=3
TransmitterCooldownSeconds=30
GlobalGapSeconds=10
AutoReportMinSeconds=90
AutoReportMaxSeconds=120
AutoReportFirstDelay=75
TraceShowSeconds=45
HeatWindowSeconds=180
TraceRadius1=12000
TraceRadius2=6000
TraceRadius3=1500
UseRange=450
```

## Slik er det bygget

| Fil | Ansvar |
| --- | --- |
| `Source/FallNight/Playtest/FNRadio.h/.cpp` | Tabeller (meldinger, steder, senderplasser), all servervalidering (`PlayerTransmit`), ekte nettmeldinger (`TickNetwork`), plassering av senderne (`SpawnTransmitters`) |
| `FNRadioTransmitter.h/.cpp` | Senderen på øya: Meshy-modell, rødt antennefyr, statuslys, skilt, støy i nærheten, ventetid og peilevarme (replikert) |
| `FNRadioWidget.h/.cpp` | Radiopanelet (UMG i C++) |
| `FNGameState` | `MulticastRadio` (bare ID-er, reliable) og lokal radiologg |
| `FNPlayerState` | `RadioUses` og `RadioNextServerTime`, replikert bare til eieren |
| `FNCharacter` | Senderen som E-mål, ved siden av kister og pickups |
| `FNBRPlayerController` | Åpne og lukke panelet, `ServerRadioTransmit`, `ClientRadioResult`, testkommandoer |
| `FNBRGameMode` | Setter ut senderne ved oppstart, nullstiller ved kampstart, kaller nettmeldingene hvert sekund |
| `FNHudWidget` | Banner øverst til venstre, peilesirkel på minikart og stort kart, E-hint |
| `FNAudio` | `RadioIncoming`, `RadioTransmit`, `RadioPanel` |

Flyten for én sending: klienten sender bare `(sender, meldings-ID, steds-ID)`. Serveren sjekker fase, at spilleren lever og ikke er i fallskjerm, avstand, gyldige ID-er, kvote og alle tre ventetider. Godkjent sending går ut som tall til alle maskiner på én reliable kanal, så alle får samme melding i samme rekkefølge. Hver klient lager teksten selv på sitt språk. Avvisninger går tilbake til avsenderen med grunn og når det kan prøves igjen.

Senderne settes ut fra kode med et søk etter flatt underlag, fri plass foran og plass til kameraet. Kartet må derfor ikke lagres for å flytte dem.

## Slik legger du til en ny melding

1. Legg en ny linje **nederst** i `Messages[]` i `FNRadio.cpp`: engelsk tekst, norsk tekst, og om den bruker et sted (`EPlaceKind::Poi`) eller en sektor (`EPlaceKind::Sector`). `{0}` blir byttet ut med stedet.
2. Ikke flytt eller slett eksisterende linjer: ID-en er plassen i lista, og den sendes over nettet.
3. Kompiler. Panelet, banneret og valideringen plukker opp den nye meldingen automatisk.
4. Skal nettet sende den som ekte melding, legg den inn i `TickNetwork` med regelen for når den er sann.

Et nytt sted legges til i `Places[]` på samme måte, med senter og radius i cm. Sektorene må stå sist.

## Assets

- Sendermodell: `SM_FN_Radio_Meshy` (Meshy, merket `AI_Generated`, se `Docs/AI_Assets.md`). Importskript: `Tools/Radio/import_meshy_radio.py`.
- Lyder: `/Game/FallNight/Audio/Radio`, syntetisert i kode (`Tools/Radio/make_radio_sounds.py`), ingen AI og ingen samples.

## Testing

| Test | Hvordan | Resultat 17.–18.12.2026 |
| --- | --- | --- |
| Flerspiller, servervalidering | `-FNRadioTest` på vert + 2 klienter med `-nullrhi` (se under) | Bestått: sendt, ventetid spiller og sender, opptatt kanal, ugyldige ID-er, for langt unna, død spiller, etter kampslutt, ekte nettmelding, kvote nullstilt i neste kamp, vertens egen sending |
| Samme melding hos alle | Radiologgen dumpes på alle tre maskiner | Bestått: like ID-er i samme rekkefølge |
| Vanlig kamptest | `-FNAutoTest` med 3 spillere | Kjørte til slutt (kamp, sone, skade, drap, respawn) |
| Visuelt | `-FNAutoTest -ExecCmds="FNRadioShots"` gir skjermbilder i `Saved/RadioShots` | Alle fem sendere står fritt, panel og banner lesbare på engelsk og norsk |

Kjøre flerspillertesten selv (editoren lukket, fra prosjektmappen):

```
UnrealEditor.exe FallNight.uproject /Game/FallNight/Playtest/L_FN_Sildholmen?listen -game -nullrhi -nosteam -FNRadioTest -nosound -abslog=Saved/RadioTest/host.log
UnrealEditor.exe FallNight.uproject 127.0.0.1 -game -nullrhi -nosteam -nosound -abslog=Saved/RadioTest/c1.log
UnrealEditor.exe FallNight.uproject 127.0.0.1 -game -nullrhi -nosteam -nosound -abslog=Saved/RadioTest/c2.log
```

Verten logger `FNRadioTest[T] expect ...`, klientene `FNRadio result: n`.

Testkommandoer i spillet (ikke i Shipping): `FNRadioSend <sender> <melding> <sted> [teleport]`, `FNDebugGoRadio <sender>`, `FNRadioDump`, `FNRadioShots`.

## Begrensninger og ikke testet

- **Ikke testet:** pakket bygg, ekte Steam-kamp mellom to PC-er, handkontroll i panelet, lydene med ører (alle tester kjørte uten lyd).
- Alle hører alle meldinger. Rekkevidde per sender er bevisst utsatt.
- Aktiv sporing (en egen «spor signalet»-handling med begrenset bruk) er ikke laget. Peilesirkelen dekker det enkle tilfellet.
- En spiller som kobler fra og til midt i en kamp får kvoten nullstilt (PlayerState lages på nytt).
- Serverloggen navngir avsenderen (for feilsøking). Den vises ikke i spillet.
