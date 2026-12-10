# Lyd: hva som mangler og hvor det skal kobles

Sjø- og vind-loopene **finnes allerede** (`/Game/FallNight/Audio/Ambient/A_FN_Sea_Loop` og `A_FN_Wind_Loop`, spilles av `AFNBRPlayerController::BeginPlay` med `CoastFactor`). `Docs/Lyd_mangler.md` er utdatert på det punktet.

Det som faktisk gjenstår, og som krever nye lydfiler:

| Behov | Hvor det spilles | Fil som skal legges inn |
|---|---|---|
| Sone: summing/uro når du står utenfor sonen | `AFNBRPlayerController::UpdateZoneAudio` (loop mens `!GS->IsInsideZone`) | `/Game/FallNight/Audio/Zone/A_FN_Zone_Hum_Loop` |
| Sone: skade hvert sekund | `AFNCharacter::TickZone`-stien | `/Game/FallNight/Audio/Zone/A_FN_Zone_Hit_01..03` |
| Sone: krympe-varsel (i tillegg til `EStinger::ZoneWarning`) | `AFNAudio::Stinger` | `/Game/FallNight/Audio/Zone/A_FN_Zone_Siren` |
| Medkit i bruk | `UFNInventoryComponent::StartUse` | `/Game/FallNight/Audio/Items/A_FN_Medkit_01` |
| Skjoldcelle i bruk | `UFNInventoryComponent::StartUse` | `/Game/FallNight/Audio/Items/A_FN_ShieldCell_01` |
| Fottrinn metall / tre / grus (i dag bare to underlag) | `AFNCharacter::UpdateFootsteps` (`bSoftGround`) | `/Game/FallNight/Audio/Steps/A_FN_Step_Metal_01..04`, `_Wood_`, `_Gravel_` |

## Midlertidig løsning som ligger inne nå (2026-12-05)

- **Sone-summing:** `AFNBRPlayerController::UpdateZoneAudio` spiller `Lyra_RoomTone_01` nedtonet til pitch 0,55 og volum 0,5 mens du er utenfor sonen, og toner ut når du kommer inn eller dør. Bytt bare `ZoneLoopPath` i den funksjonen når `A_FN_Zone_Hum_Loop` er importert.
- **Medkit/skjoldcelle:** `FNAudio::UseItem` prøver `A_FN_Medkit_01` / `A_FN_ShieldCell_01` først, og faller tilbake til Lyra Foley (`Movement_Foley-Step` / `Movement_Foley-Loop`).
- **Importering:** `Saved/Playtest/import_audio.py` tar en mappe med WAV-filer og importerer til riktig `/Game/FallNight/Audio/...` (valgfritt som looping).

## Slik legges de inn

1. Last ned gratis pakker fra Fab (krever Epic-innlogging i nettleser):
   - https://www.fab.com/category/audio/ambient-sounds — sjø, vind, storm
   - https://www.fab.com/category/audio/weapons-and-explosions — kun hvis vi vil ha egne våpenlyder (ikke nødvendig)
   - https://www.fab.com/category/audio/footsteps — fottrinn på metall/tre/grus
   - https://www.fab.com/category/audio/interface — UI/medkit/skjold
2. Importer WAV-ene til mappene over med **samme navn som i tabellen** (loopene må være satt til looping i import-innstillingene).
3. Si fra, så kobler jeg dem inn i `FNAudio` og `UFNInventoryComponent`/`UFNCharacter` — det er 1–3 linjer per lyd fordi `FNAudio::Pick`, `Loop2D` og `EStinger` allerede finnes.

Ingen av disse er AI-generert. Hvis vi heller vil generere ambient/sone-lyder med AI, er det tillatt etter reglene i `Docs/AI_Assets.md`, men de skal da merkes `AI_Generated` og føres opp der.
