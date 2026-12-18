# FallNight playtest – endringslogg

## feature/last-transmission (17.–18.12.2026, ikke flettet eller lastet opp ennå)

- **The Last Transmission:** radiosendere på fem steder, falske og ekte radiomeldinger, peiling på kartet, alt validert på serveren. Se `Docs/The_Last_Transmission.md`.
- **Kartet:** 22 hustyper bygget om til norske trehus med saltak, loft, hvite hjørnebord og vinduskarmer (husene hadde mistet Synty-materialet og var grå). Trapper i tre med opptrinn og gelender. Trappetest 54/54.
- **Lys E** (ettermiddag, sol −24°, 4600 K) i stedet for den mørke solnedgangen.
- **Betongplassene** ved Havna, Tankanlegget og Masta har runde kanter. **Havet** har bølger og skum langs kysten.
- **Fikset:** krasj når «Varm opp» lukket en lobbyskjerm som ikke var åpen.
- **Testverktøy:** `FNRadioShots`, `FNAuditShots`, `FNMapShots`, `FNLook`.

Steg 2–5, 15.–16.11.2026. Blackridge (`Content/Maps/BR`) er ikke rørt. Ingenting er slettet; backuper ligger i `Saved/Backup_20261115_steg2` og `Saved/Backup_20261116_kart_v1`.

## Kode (C++, `Source/FallNight/Playtest/`)

| Fil | Hva |
|---|---|
| `FNTypes` | Faser, våpentabell (Pistol, SMG, Rifle, Hagle, Bolt Rifle), sonefaser |
| `FNBRGameMode` | Kampløkke: venterom (rifle, ingen skade) → nedtelling → kamp → vinner og resultat → tilbake til venterom. Loot med seed, sone som skalerer med antall spillere, drukning, Gjenoppstand (respawn) til sone 4, host-kommandoer og automatisk selvtest (`-FNAutoTest`) |
| `FNGameState` / `FNPlayerState` | Replikert fase, timere, sone, antall i live, vinner, kill feed / TeamId (klar for squad), kills, skade, plassering, «drept av», respawn-tid, dødsfall |
| `FNCharacter` | Soldaten: serverstyrt hitscan med lag-kompensasjon (spoler motstanderne tilbake med ping, opptil 0,3 s), hodeskudd, skadefall over avstand, spredning (hofte, sikte, løp, hopp), rekyl, sikte med zoom, sprint, crouch, stiger, plukking, død med ragdoll og at alt utstyr slippes |
| `FNMovementComponent` | Predikert sprint og sikte via saved moves, og stigeklatring i bevegelseskoden |
| `FNHealthComponent` / `FNInventoryComponent` | Liv og skjold (sonen og havet ignorerer skjold) / 2 våpenplasser, ammo, medkit, skjoldceller, lading og bruk med tid |
| `FNPickup`, `FNLootPoint`, `FNLadder`, `FNZoneVisual` | Replikerte pickups, loot-punkter (tier 0/1), nettsikker stige, sonevegg |
| `FNHudWidget` | HUD i UMG etter Lyra-mønsteret: fase og timer, i live og kills, kill feed, liv og skjold, våpen og ammo, hint for plukking, lade- og bruksbar, sonevarsel med retning og avstand, dødsstripe med spectate, nedtelling og resultatskjerm med knapper til Discord og F8 |
| `FNHUD` | Siktekors med spredning og treffmarkør (kanvas) |
| `FNBRPlayerController` | Spectate (venstre/høyre klikk), treffbekreftelse, F9 åpner Discord, host-kommandoer og testkommandoer |
| `FNAudio` | Avspilling av Lyra-lydene med attenuation (nær skudd ~150 m, fjernlag ~480 m, fottrinn ~30 m) |

Endret fra før:
- `FallNightCharacter` har fått en ObjectInitializer-konstruktør.
- Byggefilen har fått `Playtest` som include-sti.
- `FNPlaytestWidget` (F8-panelet) bygges nå i `RebuildWidget`. Før ble den bygget i NativeConstruct og ble aldri vist.
- Sessionen reiser nå til Sildholmen.

## Innhold
- `Content/FallNight/Playtest/L_FN_Sildholmen`: nytt testkart. Det er generert av `Saved/Playtest/island/island2.py`, `layout2.py` og `ue_build2.py`.
- `Content/FallNight/Playtest/Island2/`: terreng, Sildoljefabrikken, fyr, tankanlegg, kai, naust, bunker og bro. Alt er laget av meg i kode, med Synty-atlasfarger.
- `M_FN_Hav` og `M_FN_ZoneWall` er laget av meg.
- `Content/FallNight/Audio/Lyra/`: 348 lydbølger kopiert fra Lyra-prosjektet. Originalene er urørt.
- `SK_FN_Soldier_Skeleton` er satt som kompatibel med UEFN-mannequinen, så GASP-crouch kan spilles direkte.
- `L_Playtest_20` har fått `FNBRGameMode` som spillmodus.

## Konfigurasjon
- **DefaultGame.ini:**
  - Ny seksjon `[/Script/FallNight.FNBRGameMode]` med alle kamp-, sone- og respawn-verdier.
  - Cook-liste med de to kartene, Lyra-lydene, playtest-mappen og våpenmeshene.
- **DefaultEngine.ini:** `GameDefaultMap` er nå Sildholmen.
- **Pluginer slått av:** Mover, MoverExamples, ChaosMover, NetworkPrediction, SmartObjects, Locomotor og GameplayInteractions. Ca. 20 GASP-eksempelfiler som bruker dem, åpnes ikke lenger, men de brukes ikke av FallNight.

## Ikke gjort, og hvorfor
- **GASP-innholdet er ikke flyttet til `/Game/Samples/GASP`.** Det er ca. 4 GB og tusenvis av assets. Å flytte det med redirectors i én editor med 16 GB RAM er en stor risiko for krasj og ødelagte referanser, og det gir ingen gevinst for playtesten. Bare det som brukes, kommer med i builden. Jeg anbefaler å gjøre flyttingen senere, mappe for mappe og med backup.
- **Fottrinn bruker ikke anim notifies.** Animasjonene mangler fot-notifies, så trinnene styres av bevegelsen. Det fungerer likt over nett.

## Polish-runde 16.11.2026 (meny, lyd, UI)

**Menyer** (`Playtest/FNMenuWidgets`, ren UMG i C++ i HUD-stilen):
- Hovedmeny over en kamera-flyover av Sildholmen. Den vises når spillet starter uten `?listen` eller IP: PLAY (Host/Find Steam, Host by IP, Join IP), SETTINGS, FEEDBACK & DISCORD og QUIT. Den vises ikke med `-FNAutoTest` eller `-NoMenu`, og ikke i editoren uten `Saved/FNDebugMenu.txt` eller `fn.MenuInEditor 1`.
- Settings: kvalitetspreset (Low–Epic), vindusmodus, oppløsning, FPS-grense, VSync, FOV 70–110, mus- og ADS-følsomhet, inverter Y, volum (master/effekter/musikk/UI), språk og tasteoversikt. Det lagres i `GameUserSettings.ini` via `UFNGameUserSettings` (`Playtest/FNSettings`, `GameUserSettingsClassName` i DefaultEngine.ini).
- Pausemeny på Esc: Resume, Settings, Send feedback, Leave match (tilbake til hovedmenyen, Steam-sesjonen avsluttes) og Quit.
- Lobbypanel i HUD-en med spillerliste og hint. Det erstatter teksten midt på skjermen.

**Lyd:**
- Alle FallNight-lyder går gjennom volumkategorier (master × effekter/musikk/UI) i `FNAudio`.
- UI-lyd på hover og klikk.
- Ambient: `A_FN_Sea_Loop` og `A_FN_Wind_Loop` i `/Game/FallNight/Audio/Ambient`. Begge er syntetisert av meg med filtrert støy (ikke AI). Kilde-WAV ligger i `SourceAssets/FallNight/Audio`, og de importeres med editorkommandoen `FN.ImportAudio`.
- Menymusikk: en Lyra-pad, loopet.
- Stingers fra Lyra: nedtelling, kampstart, sonevarsel (10 s før), sonen krymper, seier og nederlag.

**UI:**
- Våpenikonene er egne hvite silhuetter rendret fra Synty-FBX-ene i Blender (`T_FN_Wep_*`).
- Tomme kort er skjult, og kortene har synlig bakgrunn med aksent på aktivt våpen.
- Siktet skjules bak pausemenyen.

**Grafikk:**
- `Config/DefaultScalability.ini`: volumetriske skyer er av på Effects Low (bare Sky Atmosphere) og har redusert ray-sampling på Medium.

**Build:**
- README og .bat-filer er på engelsk (`Join_By_IP.bat` erstatter `Bli_med_IP.bat`).
- SteamDevAppId er 5544340 (playtest-appen). Hovedspillet beholder 2558030 senere.

## Kjente problemer (Known Issues)
- Hav og vind er et 2D-lydteppe uten retning. Det finnes ingen måkelyder ennå, fordi jeg ikke fant gratis lyd lokalt.
- Tastebinding kan ikke endres i spillet. Settings viser bare oversikten.
- Menyen er ikke testet med handkontroll.
- Host-kommandoer (FNStart osv.) finnes bare i konsollen.

## Test av pakket build 16.11.2026 (`Saved/Builds/Playtest_Dev/Windows`)
- **Vert + klient over IP (`-nosteam`):** selvtesten ble fullført. Den dekker skudd, kill, respawn med pistol, sonen, resultat og retur til venterommet.
- **5 spillere (vert + 4 klienter) over IP:** alle koblet til, og sene spillere ser på til neste runde. Alle klientene hørte alle 45 skuddene. Drukning i havet («Havet») fungerer, og det samme gjør respawn.
- **FPS** på RTX 3070, 1920×1080, én instans (CSV-profil, 1300 bilder ved spawn):
  - Medium: 243 i snitt, 1 % low 182.
  - High: 187 i snitt, 1 % low 129.
  - GPU 4,1 / 5,3 ms, game thread 1,8 ms, draw calls 267 / 326.
  - Med flere instanser på samme GPU blir tallene lavere og er ikke representative.
- **Steam:** loggen viser `[AppId: 5544340] Client API initialized`, og brukeren er subscribed. Development-builden lager selv `FallNight/Binaries/Win64/steam_appid.txt` (5544340) når den startes. Jeg slettet den før opplasting.
- **Fikset under testen:**
  - Selvtesten setter spillere på bakken.
  - Den som faller ut av verden dør, eller settes tilbake på en spawn i venterommet, i stedet for å forsvinne.
  - Medkit-meshen er kopiert til `/Game/FallNight/Playtest/Props`, siden Synty-Props ikke er med i builden.
- **Kjent:** Synty-materialet `M_FX` mangler shader i builden og vises med standardmaterialet. Det er kosmetisk.
- **Ikke testet:** Steam host/join mellom to PC-er (gjøres ved opplasting), 1440p og ultrawide, GTX 970.

## SJEKKPUNKT FABLE – 16.11.2026 kl. ca. 13:30 (build PT-2026.11.16-2, koden kompilerer, editoren er åpen og alt er lagret)

**Ferdig og kompilert (ikke pakket ennå):**
- **a) Connection to host lost:** `UFNPlaytestSessionSubsystem` lytter på `OnNetworkFailure` og `OnTravelFailure` og viser en rød melding i hovedmenyen (lost connection, versjonsforskjell, kunne ikke nå verten).
- **b) Loggmappe og krasj:**
  - OPEN LOG FOLDER finnes i hovedmenyen (Feedback-siden) og i pausemenyen.
  - En markørfil (`Saved/FNRunning.marker`) viser at forrige kjøring krasjet. Da viser menyen en melding og SEND CRASH REPORT. Rapporten inneholder de siste ca. 30 feillinjene fra forrige logg, og PC-navn og brukernavn er fjernet.
- **c) Versjon:** `Source/FallNight/Playtest/FNVersion.h` (`FN_PLAYTEST_VERSION` = PT-2026.11.16-2). Den vises i menyen, pausemenyen og F8-knappen i HUD-en, og står i F8-rapporter og i loggen ved oppstart.
- **e) Kontrolloversikt:** vises i HUD-en (høyre side) med de faktiske tastene. H skjuler den, og den kan slås av og på i Settings (`bShowControlsHint`).
- **F8-feedback (`Playtest/FNFeedback`):**
  - Patricks 7 spørsmål (skala, ja/nei eller kort/passe/lang) og fritekst.
  - Rapporten sendes som Discord-embed med build, kart, modus, plassering, kills, spillere, snitt-FPS (1 min), GPU og ping. Ikke PC-navn, IP eller Steam-ID.
  - Maks 1 rapport per 60 s.
  - Lokal backup i `Saved/PlaytestFeedback/sent_reports.txt`, og verten har fortsatt sin CSV.
  - Testkommando: `FN.TestFeedbackWebhook` (ikke i Shipping).
- **g) Tastebinding:**
  - Settings → KEY BINDINGS gjelder skyt, sikt, lad, plukk opp, våpen 1/2, medkit, skjold, spurt og huk. Klikk, trykk tast eller museknapp, og Esc avbryter. Taster bytter plass ved konflikt.
  - Bindingene lagres i `GameUserSettings.ini` (`KeyBinds`) og tas i bruk med en gang via `AFNCharacter::RebindGameplayKeys`.
  - WASD, mellomrom og musehjul er faste fordi de går gjennom Enhanced Input (IMC_Default).
- **Pausemeny:** verten har fått START MATCH NOW (bare i venterommet), slik at konsollen ikke trengs.

**Venter på Patrick:**
- Webhook-URL-en er ikke lagt inn. `[FallNight.Feedback] DiscordWebhookUrl=` i `Config/DefaultGame.ini` står tom fordi URL-en bare kom via koordinatoren. Når Patrick bekrefter direkte, eller limer den inn selv: legg den inn og kjør `FN.TestFeedbackWebhook` én gang i editoren (send via `-ExecCmds` i cycle.sh, `FNEXEC="FN.TestFeedbackWebhook"`).

**Ikke testet ennå:**
- Tastebinding med ekte klikk.
- Melding om tapt tilkobling, via en ekte frakobling.
- Krasjrapport.
- Ingenting av dette er i en pakket build. Dagens pakkede build er fra før disse endringene.

**Gjenstår (til Fable eller neste økt):**
- **d) Våpenholdning:** pistol, SMG og hagle bruker rifle-holdningen i dag. Bruk retargetede Lyra-poser (idle, aim, fire) per våpen. ABP er `ABP_Rifle_FN`, og retargetede animasjoner finnes som `MM_/MF_*_FN`. Hakket i fire-animasjonen må også fikses.
- **f) Visuelt og lyd:**
  - Props som svever i skråninger (snap til bakken).
  - Mørke silhuetter i motlys. Juster fill light og skylight-intensitet i `light.py` (sol pitch -16, skylight 1.0).
  - Synty `M_FX` mangler shader i pakket build.
  - Måkelyd (fra Lyra/Engine eller laget selv, ikke AI).
  - Havlyd som er sterkere nær kysten. I dag er det et 2D-teppe i `AFNBRPlayerController`; bytt til posisjonerte lydkilder langs kysten eller en volumkurve etter avstand til vann.
- **h) Pakking:**
  - Shipping-build med SteamDevAppId 5544340 og uten `steam_appid.txt` (slett `FallNight/Binaries/Win64/steam_appid.txt` etter test).
  - Merk: Shipping med installert UE skriver ingen logg, så crash report og OPEN LOG FOLDER blir tomme. Vurder Development med konsollen slått av (`ConsoleKeys` tom i DefaultInput.ini) i stedet.
  - `-PlaytestHost` (Start_Host_Steam.bat) er bare med i ikke-Shipping-builder (`#if !UE_BUILD_SHIPPING` i FNPlaytestPlayerController).
  - Test vert og klient over IP.

**Nyttig:**
- Menyskjermbilder i editoren: skriv sidetall i `Saved/FNDebugMenu.txt` (0 hovedmeny, 1 play, 2 feedback, 3 settings, 4 pause, 5 F8-panel), og slett fila etterpå.
- Scripts ligger i scratchpad: `cycle.sh`, `hudshot.sh`, `menushot.sh`.

## Fable-økt 16.11.2026 kveld (build PT-2026.11.16-2 + d/f/h)

**d) Holdning per våpen (ferdig, testet i PIE i 3. person):**
- `ABP_Rifle_FN` er bygd om. Før: ubevæpnet gange pluss prosedyrisk IK av hendene mot en gevær-sokkel på brystet (23 ModifyBone-noder og to TwoBoneIK), og fire/reload-montasjene gikk gjennom et slot som bare påvirket hendene, derfor «hakket». Nå: beina beholder gangen, overkroppen (fra `spine_01`) får en Lyra-pose per våpen via Layered blend per bone (mesh space), valgt med nye ABP-variabler `IsArmed`, `IsPistol`, `IsShotgun`, `IsAiming` (og `WeaponType`) som `AFNCharacter::PushAnimVars` setter hvert tick.
  - Rifle/SMG/boltrifle: `MF_Rifle_Idle_Hipfire_FN` / `MF_Rifle_Idle_ADS_FN`. Pistol: `MF_Pistol_Idle_Hipfire_FN` / `MF_Pistol_Idle_ADS_FN`. Hagle: `MM_Shotgun_Idle_Hipfire_FN` / `MM_Shotgun_Idle_ADS_FN`.
  - Fire og reload spilles i `DefaultSlot` (overkroppen): rifle-settet som før, `MM_Pistol_Fire_FN`/`MM_Pistol_Reload_FN` for pistol, `MM_Shotgun_Fire_FN`/`MM_Shotgun_Reload_FN` for hagle. Crouch, stige og treffreaksjon går i et nytt helkropps-slot `FullBody`.
  - Våpenet henger nå i `WeaponSocket_R` (beinet `weapon_r`) i stedet for `Socket_RifleCarry` på brystet.
  - Nye retargetede animasjoner (IK-retargeter `RTG_Manny_To_Soldier`, batch via Unreal-Python): `MM_Shotgun_Fire_FN`, `MM_Shotgun_Reload_FN`, `MF_Shotgun_Idle_Hipfire_FN`, `MM_Shotgun_Idle_ADS_FN`, `MM_Shotgun_Idle_Hipfire_FN`, `MF_Pistol_Idle_Hipfire_FN`, `MF_Rifle_Idle_Hipfire_FN`. Kildene ligger i `Content/Characters/Heroes/Mannequin/` (kopiert fra Lyra-prosjektet sammen med `SK_Mannequin`, som er satt som kompatibelt skjelett med malpakkens `SK_Mannequin`).
  - Backup av den gamle ABP-en: `Content/FallNight/Characters/Anims/Backup/ABP_Rifle_FN_backup_20261116`.
  - Testkommando: `FNDebugGive Pistol|SMG|Rifle|Shotgun|Sniper` (ikke i Shipping).
  - Merk for senere: aim-offset-posene `MM_Rifle_Idle_ADS_AO_*_FN` peker fortsatt på malpakkens basepose; de brukes ikke av ABP-en (pitch gjøres med ModifyBone på `spine_03`).

**f) Visuelt og lyd:**
- Lys: sol og skylight var `Stationary` uten bygget lys, så alle skyggesider var helt svarte. Begge er nå `Movable`; skylight 1,3 med nedre halvkule (0,10/0,11/0,13) i stedet for svart. Før/etter-bilder i galleriet.
- 59 svevende props (steiner, busker, trær, noen hus) i `Sildholmen/POI`, `Town` og `Cover` er snappet til flaten under (linjesporing fra bunnen av bounds, gangbroer unntatt). Nivået er lagret.
- `M_FX` (Synty: muzzle flash, gnister, blod): teksturparameteren `MainTexture` pekte på en Quixel Bridge-tekstur som ikke finnes, så materialet kompilerte ikke i cook og falt tilbake til standardmaterialet. Satt til `/Engine/EngineResources/WhiteSquareTexture`, rekompilert og lagret.
- Måker: fire skrik syntetisert med ren DSP (harmonisk tone med tonehøyde-kurve, vibrato og pust; ikke AI) i `SourceAssets/FallNight/Audio/A_FN_Gull_01..04.wav`, importert til `/Game/FallNight/Audio/Ambient`. `AFNBRPlayerController::UpdateCoast` spiller dem hvert 7–18 s nær kysten.
- Havlyd: `UpdateCoast` måler avstand til vann med 24 nedoverrettede sporinger (6/18/45 m) hvert 0,5 s og skalerer sjøloopen 1,0 nær vannet til 0,3 inne på øya (glidende).
- Ikke gjort: decals og lys i vinduer (nedprioritert for å rekke builden).

**Webhook:** URL-en ligger i `Config/DefaultGame.ini`. `FN.TestFeedbackWebhook` i editoren sa «no Discord webhook configured» selv etter omstart, så `FNFeedback::WebhookUrl` leser nå `DefaultGame.ini` direkte som reserve hvis `GConfig` ikke finner seksjonen. Testmelding ble ikke sendt (Patrick ba om å hoppe over).

**h) Pakking:** `Saved/Builds/Playtest_Dev/Windows`, Development, SteamDevAppId 5544340, konsollen av (`ConsoleKeys` kommentert ut i `DefaultInput.ini` under pakking, satt tilbake etterpå), `steam_appid.txt` slettet. Vert/klient-test og FPS-måling ble hoppet over etter beskjed fra Patrick, så tallene fra tidligere i dag (Medium 243, High 187) gjelder fortsatt med forbehold om nytt lysoppsett (Movable skylight/sol koster litt mer).

**Kjente feil / å se etter i testen:**
- Pistolens venstre hånd ligger ikke helt på våpenet (Lyra-animasjonen er laget for Lyra-pistolen).
- Crouch bruker fortsatt UEFN-nøytral crouch uten våpen i hendene.
- Sikte-posen (ADS) er ikke sjekket visuelt, bare hipfire.
- Lysendringen er ikke sjekket på Low/Medium scalability.

## Økt 17.11.2026 natt (build PT-2026.11.17-1)

**Animasjon (`ABP_Rifle_FN`, backup fra i går i `Content/FallNight/Characters/Anims/Backup/`):**
- Pistol: ny `TwoBoneIK` på `hand_l` (effektor i `hand_r`-rom, 6/7/2 cm, albuen beholdes via `lowerarm_l`), bare aktiv når `IsPistol`. Venstre hånd ligger nå på grepet.
- Crouch med våpen: nytt montasje-slot `Crouch` (egen slotgruppe `LowerBodyGroup`) mellom bevegelsen og «Layered blend per bone», så overkroppen beholder våpenposen. Ubevæpnet crouch og stige bruker fortsatt `FullBody` (nå i egen gruppe `FullBodyGroup`, så skudd/lading ikke stopper den). Slot-gruppene settes med ny editor-funksjon `UFNPlaytestEditorLibrary::SetSkeletonSlotGroup`.
- ADS: rifle og pistol sjekket fra siden og ser riktige ut. Hagla sto med kolben under kinnet; den bruker nå rifle-ADS-posen (`MF_Rifle_Idle_ADS_FN`).
- Nye testverktøy (ikke i Shipping): `FNDebugPose <sikte 0/1> <huk 0/1>`, `fn.FreezeFacing 1` (figuren snur seg ikke etter kameraet, for skjermbilder), `FNMap`.

**HUD:**
- Alle paneler (`MakePanel`) tegnes med én avrundet flate i stedet for Lyra-materialet `M_UI_AngledBox_Base`, som tegnet en forskjøvet indre boks som ikke fulgte panelstørrelsen. Panelene autosizer etter innholdet.
- Lobbypanelet: hinteteksten lå i en SizeBox med høyde 0 og fløt ut av rammen; fikset (`Sized` setter bare overstyringer > 0).
- Minimap: POI-navnene er fjernet fra teksturen (`SourceAssets/FallNight/Playtest/T_FN_Minimap.png`, original med navn i `T_FN_Minimap_with_labels.png`). Nytt stort kart på **M** (80 % av skjermhøyden) med lesbare navn tegnet i kode. «M kart» lagt til i kontroll-lista.
- Testet i 960×540, 1280×720, 1920×1080 og 2560×1440 (PIE-vinduer, DPI-skalering fra prosjektet).

**Sone:** første ring = ytterste spawn/loot-punkt + `ZoneStartMargin` (10 m), maks `MaxInitialZoneRadius=36000` (var ×1,15 og maks 450 m, som ga 397 m mot øyas ~357 m). Første ventetid 90 → 60 s. Tidsskala 1,0 (små lobbyer) / 1,25 (20 spillere): siste sirkel etter ca. 7,9 min med 4 spillere og ca. 9,9 min med 20. Skaleringen etter antall spillere er beholdt (4 spillere: start 196 m).

**Tester (17.11):**
- PIE, listen server + 3 klienter, selvtest (`-FNAutoTest`): alle fire kom inn, loot, skyting/treff, 3 kills, sone-skade, respawn, kill feed. Våpen, sikte (`bIsAiming`), crouch og aim-pitch (`GetBaseAimRotation`) replikeres riktig til alle klienter (sjekket som verdier og i skjermbilder). Merk: i PIE tikker ikke ABP-en i skjulte klientvinduer, så tallene der henger igjen; det er normal optimalisering. Rundeslutt ble testet med `FNEnd`: resultatskjerm («MATCH OVER», vinner), tilbake til lobby og ny nedtelling. Selvtesten selv når ikke resultatskjermen med respawn på, fordi de respawnede havner langt fra skytteren (svakhet i selvtesten, ikke i spillet).
- Pakket build, vert (`?listen -nosteam -FNAutoTest`) + 2 klienter mot 127.0.0.1 på samme PC (800×450-vinduer): tilkobling («Welcomed by server»), de ser hverandre, treff, kills, sone og respawn som over. FPS hos verten med tre instanser på samme GPU: 10–20 (ikke representativt).
- **FPS, pakket build, 1920×1080 High, én instans** (CSV, 1500 bilder ved spawn, VSync av): **157 i snitt, 1 % low 115**. GPU 6,4 ms, game thread 1,6 ms, render thread 6,2 ms, 351 draw calls. Før Movable sol/skylight: 187 / 129.
- **Steam-hosting** (`-PlaytestHost`, som `Start_Host_Steam.bat`): Steam-SDK lastes, `[AppId: 5544340] Client API initialized`, verten laster kartet og venter på spillere. Men Steam-lobbyen ble **ikke** opprettet: `CreateLobby ... k_EResultNoConnection (no connection)`. Steam-klienten hadde ikke forbindelse til Steam-serverne (også `user stats ... no connection`); tre `steamcmd.exe` var innlogget samtidig, noe som kan kaste klienten av nett. Må testes på nytt med Steam online. Steam mellom to PC-er er ikke testet.
- Development-builden lager fortsatt `steam_appid.txt` når den startes; slettet etter testen.

**Kjente feil / gjenstår:**
- Steam-lobby ikke verifisert (se over).
- Hagla bruker rifle-ADS-posen; venstre hånd ligger litt foran pumpen.
- Rifle-/hagle-ADS: venstre hånd er åpen under forskjeftet (Lyra-posen), ikke lukket grep.
- Selvtesten bør avslutte runden selv når respawn er på (f.eks. `FNEnd` til slutt).

## Steam-hosting fikset 17.11.2026 morgen (build PT-2026.11.17-2)
- **Steam offline:** Steam-klienten ble logget av i går kl. 19:42 (`RecvMsgClientLoggedOff('Session Replaced')` i Steam\logs\connection_log.txt) da steamcmd logget inn med samme konto. Da feilet lobbyen med `CreateLobby ... k_EResultNoConnection`. Patrick lukket steamcmd og startet Steam på nytt. Bruk egen byggkonto til steamcmd, eller lukk den etter opplasting.
- **Tilbake til hovedmenyen etter «Host Steam match»:** `UFNPlaytestSessionSubsystem::OnCreateSessionComplete` brukte `ServerTravel(...?listen)`. Fra standalone med seamless travel blir ikke verden listen server, så menyen kom tilbake. Nå `UGameplayStatics::OpenLevel(map, "listen")`.
- **Feil nettverksdriver:** `DefaultEngine.ini` pekte på `/Script/OnlineSubsystemSteam.SteamNetDriver`, som ikke finnes i UE 5.8 (flyttet til pluginen SocketSubsystemSteamIP), og motorens IpNetDriver lå først. Steam-matcher gikk derfor stille over vanlig IP, og Steam-venner kunne ikke nå verten. Nå: pluginen **SteamSockets** er på, `!NetDriverDefinitions=ClearArray` og `GameNetDriver = /Script/SteamSockets.SteamSocketsNetDriver` med IpNetDriver som reserve (`-nosteam` / Host by IP).
- Feilmelding i menyen når lobbyen ikke kan lages (sjekk at Steam er online / ikke innlogget et annet sted, eller bruk Host by IP). En gammel session ryddes bort. `-PlaytestHost` starter bare hosting fra standalone (rettet en krasj i en mellomversjon der kartet startet hosting på nytt).
- **Testet:** `Start_Host_Steam.bat`-oppsettet (`-PlaytestHost`): `SessionId: Lobby[0x1860000E9AE3DC8]`, `SteamSocketsNetDriver ... started listening on 7777`, `SDR RelayNetworkStatus: avail=OK`. IP-hosting: `IpNetDriver listening on port 7777`, `Join succeeded: Player 2`. **Ikke testet:** join via Steam fra en annen konto/PC.

## Soldaten over på UE5 Manny-skjelettet 17.11.2026 (build PT-2026.11.17-3)
**Diagnose:** `SK_FN_Soldier` hadde en forenklet hjemmelaget rigg (52 bein mot Mannys 89): ingen spine_04/05, neck_02, twist-bein, metacarpaler eller ring-/lillefinger, skuldrene hang på spine_03, og den sto i T-pose med andre proporsjoner. Retargetingen av hver Lyra-/mal-animasjon måtte gjette, og det ga vridde håndledd og hender som ikke traff våpenet.

**Løsning (nye assets, ingenting slettet):**
- `Content/FallNight/Characters/Manny/SKM_FN_Soldier_Manny`: Synty-soldatens mesh på malpakkens `SK_Mannequin`-skjelett (`/Game/UE_Maler/Characters/Mannequins/Meshes/SK_Mannequin`). Laget i Blender 5.2 (`Saved`-uavhengig skript: scratchpad `rig/build.py` + `reexp3.py`, kilde i `SourceAssets` er ikke endret):
  - soldaten poseres inn i Mannys A-pose (lem-retninger og håndflater),
  - Mannys skjelett flyttes inn i soldatens ledd **med Mannys beinorienteringer uendret** (målt i UE: referanse-rotasjonene er identiske med Manny),
  - vektene tas fra soldaten; spine_03 → spine_03/04/05, neck_01 → neck_01/02, og over-/underarm, lår og legg deles på twist-beina.
- Skjelettet: translation retargeting = Skeleton for alle bein (root/IK = Animation, pelvis = AnimationScaled), så soldatens proporsjoner beholdes. Kompatible skjeletter: Lyra (Heroes), GASP (UE5_Mannequins), UEFN og gamle `SK_FN_Soldier_Skeleton`.
- `Content/FallNight/Characters/Manny/ABP_FN_Manny`: kopi av `ABP_Rifle_FN` på Manny-skjelettet med de **originale** animasjonene (MF/MM Rifle/Pistol/Shotgun idle hipfire/ADS, BS_Idle_Walk_Run, MM_Idle/Jump/Fall_Loop/Land). Skudd/lading/treffreaksjon i C++ peker på originalene. Hagle-ADS bruker rifle-ADS-posen.
- Stige: `AS_FN_Ladder2_Climb_Anim_Manny1`, retargetet med ny `RTG_Soldier_To_Manny`.
- Våpenet festes på `hand_r` med offset målt fra gammel rigg (`WeaponGripOffset`) når meshet ikke har `WeaponSocket_R`.
- **Venstre hånd på alle våpen:** `LeftHandGrips` per våpen (våpenets lokale rom) → `LeftHandIK` (hand_r-rom) og `LeftHandIKAlpha` til ABP-ens Two Bone IK hver frame. Alpha 0 under lading, på stige og ved død (myk overgang).
- Gamle `SK_FN_Soldier`, `ABP_Rifle_FN` og `_FN`-animasjonene ligger urørt.

**Testet:** PIE (bilder fra siden av rifle, pistol og hagle i hofte- og sikteposisjon, crouch, forfra), vert + klient i PIE (klienten ser vertens våpen, sikting, crouch, IK og aim pitch). Pakket staging-build (`Playtest_Staging`, kopiert til `Playtest_Dev`): vert + 2 klienter, selvtest gjennom til lobby. Steam-host i denne testen feilet fordi Steam-klienten igjen var logget av av steamcmd-opplastingen kl. 07:37 (`Session Replaced`); spillet viser nå feilmeldingen i menyen. Steam-hosting med samme kode ble verifisert i PT-2026.11.17-2.

**Gjenstår:** finjustere grepspunktene per våpen, lukket fingerpose for venstre hånd, sprint/gange med våpen (Lyra jog-animasjoner finnes) og aim offset i stedet for ModifyBone på spine_03.

## Steam-join 17.11.2026 ettermiddag (build PT-2026.11.17-4)
- **Problem:** «Host with Steam» virket, men ingen kunne bli med. Vertsloggen viser at lobbyen ble opprettet og at verten lyttet via SteamSocketsNetDriver; klientloggen fra vennen var ikke tilgjengelig.
- **Funnet:** spillet hadde ingen håndtering av Steam-invitasjoner eller «Bli med i spill» fra vennelista (`OnSessionUserInviteAccepted`, også `+connect_lobby` ved oppstart fra invitasjon). Lobbysøket i Steam-OSS viser bare lobbyer med samme BuildUniqueId (`Removed incompatible build`) og i samme region (`k_ELobbyDistanceFilterDefault`), så vert og klient på ulike builds (f.eks. -2 fra Steam og -3 lokalt) finner ikke hverandre.
- **Fikset:** join via invitasjon og vennelista (`UFNPlaytestSessionSubsystem::OnInviteAccepted` → `JoinSearchResult`, forlater gammel session først). Søket logger hver lobby (vert, ledige plasser, ping, build-ID), join-resultat og tilkoblingsadresse (`FNSession:` i loggen). Menyen viser årsak ved feil (full, verten har gått, annen feil, ingen funnet + tips om invitasjon / Join by IP).
- **Testet lokalt:** IP-join (`Join succeeded`), Steam-host (`Lobby[...]`, `SteamSocketsNetDriver started listening on 7777`). **Ikke testet:** join fra en annen Steam-konto (krever en venn). Alle må ha samme build fra Steam.

## Venne-build med Steam-testapp 480 (PT-2026.11.17-5)
- Venner som starter spillet fra en mappe har ikke tilgang til app 5544340, så Steam-lobbyer for den appen fungerer ikke for dem. Egen build i `Saved/Builds/Playtest_Folder480/Windows` (+ `FallNight_PT-2026.11.17-5.zip`, ca. 1 GB) bygget med `SteamDevAppId=480` (Spacewar), bare under pakkingen; `DefaultEngine.ini` er tilbake på 5544340. `Playtest_Dev` og Steam-builden er ikke rørt.
- Lobbyene får nøkkelen `FALLNIGHT_PT=1`, og søket filtrerer på den (Steam-OSS filtrerer i tillegg på build-ID). Nytt flagg `-PlaytestFind` (søk og bli med). Nye filer: `Start_Host_Steam_Venner.bat`, `Bli_med_Steam_Venner.bat`, README med forklaring på engelsk og norsk.
- **Testet:** `[AppId: 480] Client API initialized`, lobby opprettet, `SteamSocketsNetDriver started listening on 7777`. En annen instans med samme konto fant lobbyen (`NumResults: 1`) men fikk timeout på lobbydata, fordi samme konto allerede er medlem av lobbyen. Join fra en annen konto er ikke testet.

## Skyting og sikting med mus virket ikke (build PT-2026.11.17-6)
- **Årsak:** `AFNBRPlayerController::SetupInputComponent` bandt venstre/høyre musknapp (bytte tilskuer-mål) med standard `bConsumeInput = true`. Kontrollerens input-komponent behandles før figurens, så figuren fikk aldri `OnFirePressed`/`OnAimPressed`. Tidligere tester brukte `FNDebugFire`/`FNDebugPose` (server- og konsollvei) og fanget det ikke.
- **Fiks:** de to bindingene har `bConsumeInput = false`; handlerne gjør fortsatt ingenting når man har en figur.
- **Testet i pakket build med ekte museklikk (SendInput):** vert: ammo 30 → 23 med venstre knapp holdt, høyre knapp gir sikte-zoom. Klient over IP: munningsflamme ved skudd og sikte-zoom. Ikke testet med ekte input: treff på en annen spiller og skyting etter respawn/ny runde (samme kodevei som over).
- Build: `Playtest_Dev/Windows` (Steam, 5544340) og `Playtest_Folder480` + `FallNight_PT-2026.11.17-6.zip` (venner, app 480).

## Storm etter sjangerstandard og våpenretning (build PT-2026.11.17-6, fortsatt)
- **Storm:** `ZoneFormSeconds=120`: ingen storm ved kampstart ("STORM FORMS IN"), deretter vises første trygge sone (hvit ring, `GS->ZoneRevealTime`, lyd) og "SAFE ZONE REVEALED · STORM CLOSING IN", så krymping. Første ring = ytterste punkt + 50 m (396 m), også med 2–4 spillere (`ZoneSmallLobbyRadiusScale=1.0`). 6 faser (0.58/0.33/0.18/0.09/0.04/0), skade 1/2/3/5/7/10 rett på helse. Hvit linje på minimapet mot sonen når man er utenfor. Tidsskala 0.85 (2–4 spillere, ca. 9.4 min) og 1.2 (20 spillere, ca. 12.5 min).
- **Testet i pakket build (2 spillere):** 0 s ring 396 m utenfor øya, 120 s sone vist, 171 s første krymping, 235 s fase 2, 337 s fase 3, 414 s fase 4.
- **Våpenretning:** våpenet satt ca. 29° til venstre i hånda (feste målt fra gammel rigg). Ny `WeaponGripOffset`-rotasjon (10.553, 84.984, 11.436) regnet fra Mannys hånd: målt løpsretning innen 1° av blikket i hofteposisjon og ca. 5° ved sikting, opp/ned/sideveis, for alle fem våpen og under skudd-animasjon. Sikte-pitch i ABP-en er nå 100 % (−1.0, var −0.8).
- **Ikke testet med ekte museklikk etter våpen-fiksen:** testvinduene ble lukket mens Patrick brukte PC-en. Målingene over er gjort i PIE.

## Synty Battle Royale-figurer som spillere (build PT-2026.11.17-7)
- Patrick valgte ferdig riggede Synty-figurer. Løsning: `GetMesh()` (SKM_FN_Soldier_Manny + ABP_FN_Manny) kjører fortsatt all animasjon, IK, sikte, våpenfeste og ragdoll, men er skjult (`AlwaysTickPoseAndRefreshBones`). Ny `SkinMesh` viser Syntys egen riggede figur (UE4-mannequin-skjelett) og kopierer posen hver frame med `RetargetPoseFromMesh` i `Content/FallNight/Characters/Skins/ABP_FN_SkinRetarget` via `RTG_SoldierManny_To_UE4`.
- Skins: SK_Chr_MilitaryMale_01 (standard), MercenaryMale_01, GhillieSuit_01, RedneckMale_01. Tilfeldig per spiller (`SkinIndex`, replikert).
- `FallNight.Build.cs` avhenger av IKRig, og skin-ABP-en lastes som soft-referanse i BeginPlay (ellers lastes den før IKRig-pluginen og noden forsvinner). Mappene `FallNight/Characters/Skins` og `Polygon_BattleRoyale/Meshes/CharactersUE4Mannequin` er lagt i DirectoriesToAlwaysCook (soft-referanser kokes ellers ikke med; første pakkede test viste T-pose).
- Prøve: `Content/FallNight/Characters/Proto_UE4/*_UE4` (batch-retargetede animasjoner) og `RTG_Manny_To_UE4`. Ingenting slettet.
- **Testet i pakket build:** vert + klient (IP); Synty-figuren holder våpenet, skyting med ekte museklikk (ammo 29 → 23), sikte-zoom. I PIE: rifle hofte/sikte, pistol, hagle, crouch.
- **Ikke testet:** kvinnelige figurer (ikke lagt inn; kortere armer gir dårligere grep), ragdoll-utseende på Synty-figuren, Steam-join med ekte venn.

## Kun Synty-figur, ingen skjult Manny (build PT-2026.11.17-8)
- Spilleren er nå bare Synty Battle Royale-figuren (`SK_Chr_MilitaryMale_01` på `UE4_Mannequin_Skeleton`). Den skjulte Manny-meshen og `SkinMesh`-komponenten er fjernet fra `AFNCharacter`; skin byttes med `SetSkeletalMeshAsset` på hovedmeshen.
- Skins (tilfeldig per spiller, replikert `SkinIndex`): Military (standard), Mercenary, Ghillie, Redneck.
- Ny `ABP_FN_Synty` (`/Game/FallNight/Characters/Synty`): kopi av Manny-ABP-en med samme logikk (lag fra spine_01, crouch-/fullbody-slots, venstrehånds-IK, sikte-pitch på spine_03), flyttet til Synty-skjelettet.
- Animasjonene er retargetet offline til Synty-skjelettet (`*_Syn` ved siden av originalene). Ingen kjøretids-retargeting.
- Våpengrep regnet om for Synty-hånden; venstrehånds-grep per våpentype.
- Cook-liste: `/Game/Pakker/Polygon_BattleRoyale/Meshes/CharactersUE4Mannequin`.
- Gamle assets (Manny-soldat, retargetere, ABP_FN_Manny) er ikke slettet, bare ubrukt.
- Testet i pakket build (host + klient lokalt, ekte museklikk): skyting (ammo 30→23), sikting med zoom, crouch med våpen, ingen T-pose, klient ser figuren med annen skin. Ikke testet i pakket build: stige, død/ragdoll, Steam-join med venn.

## Animasjoner fikset og filmet (build PT-2026.11.17-9)
Patrick så at figuren gled i -8. Årsakene, funnet på video og med målinger:
- **Frosset pose:** karakteren oppdaterte bare animasjonen «når meshen er synlig» (`OnlyTickPoseWhenRendered`). Synty-meshen ble aldri regnet som synlig, så posen sto stille mens kapselen flyttet seg. Nå `AlwaysTickPoseAndRefreshBones`.
- Gå- og jogganimasjonene var ikke overført til Synty-skjelettet. Retargeteren la framdriften i hoften (root-op brukte pelvis). Begge er rettet (`RTG_SoldierManny_To_UE4`, root-op = root).
- Krum rygg uten våpen: retarget-posen for spine/nakke er justert (-13°), så hode mot hofte stemmer med Manny.
- Fot-IK-riggen fra Manny (`CR_Mannequin_FootIK`) låste føttene. Den er koblet ut i `ABP_FN_Synty`.
- Ragdoll: Synty-figurene manglet fysikk-asset. De får nå `SK_Mannequin_PhysicsAsset` (`RagdollPhysics`).
- **Epic Animation Starter Pack** (gratis, lagt inn av Patrick) brukes direkte på Synty-skjelettet (kopier i `Characters/Synty/ASPS`): rifle idle og ADS, jogg i 4 retninger, skudd, lading, hagle og crouch-gange i 4 retninger. Ny blendspace `BS_FN_Armed3` (fart 0–600) er koblet inn foran Locomotion-cachen.
- Våpengrepet er målt på nytt for ASP-posene (løpet peker fram innen 3°). Pistolen beholder Lyra-grepet (`PistolGripOffset`).
- Testkameraet `FNDebugWatch <vinkel> <avstand> <høyde>` følger nærmeste andre spiller, for opptak.
- Video: `Saved/AnimReview` og galleriet. Ikke filmet: død/ragdoll (fallet tok ikke liv), stige.

## Våpengrep finjustert 09.12.2026 (pakket til Playtest_Staging, ikke lastet opp)
- **Problem:** geværene satt ca. 9 cm over høyre knyttneve (offset målt for en eldre rigg), og venstrehåndens IK-mål lå på feil side av forskjeftet, så hånda vred seg og pekefingeren stakk ut.
- **Fiks (`AFNCharacter`):** nytt `WeaponGrips` (høyrehåndsgrep per våpen-id, faller tilbake til `WeaponGripOffset`/`PistolGripOffset`). Rifle, SMG, hagle og sniper senket inn i hånda; pistolen senket ~9 cm. `LeftHandGrips` flyttet til venstre side av forskjeftet (X = 8), slik at animasjonens lukkede hånd griper rundt det: rifle (8, 28, 5), SMG (8, 18, 3), hagle (8, 38, 4, på pumpa), sniper (8, 36, 4). Egen fingerpose trengtes ikke.
- **Nye lokale testkommandoer (påvirker bare egen klient):** `FNGrip <våpen> x y z pitch yaw roll`, `FNLeftGrip <våpen> x y z`, `FNHandDump` (hånd- og fingerbein i våpenrom), `fn.LeftHandIK 0/1`. `FNDebugWatch` filmer egen figur når det ikke finnes andre spillere, og ser vannrett på figuren i kameraets høyde.
- **Testet:** `-game` på Sildholmen, bilder fra begge sider av alle fem våpen i hofte og rifle/pistol/hagle i sikte. Før/etter-bilder: `Saved/AnimReview/grep_foer_20261209.png`, `grep_etter_20261209.png`.
- **Ikke testet:** under skudd- og jogganimasjon, crouch med våpen fra siden, i pakket build, kvinnelige figurer.

## Hav og versjon 11.12.2026
- **Havet manglet:** `Hav` i `L_FN_Sildholmen` var `/Engine/BasicShapes/Plane` (1 m) skalert 60 × 60, altså 60 m, og lå under midten av øya. Skala satt til 10000 × 10000 (10 km), uten skygge. Lagret med Python-commandlet (`EditorLoadingAndSavingUtils.save_map`). Sjekket i `-game` fra luften over havet.
- `FN_PLAYTEST_VERSION` satt til `PT-2026.12.11-1` (builden 09.12 viste fortsatt `PT-2026.12.05-1`).

## Trapper, våpen og ytelse 11.12.2026 (build PT-2026.12.11-1, pakket til Playtest_Staging)
- **Trapper:** gesimsen under taket i alle genererte hus (`island3.py building()`) var én hel plate som stengte trappeåpningen, så siste trapp opp til taket var blokkert. Nå er gesimsen en ring. Husene er bygd på nytt som `SM_FN_Oy3c_Bygg_*` (`Saved/Playtest/island/regen3c.py`, samme mål som Oy3b) og byttet på 203 aktører. To sentrumshus som sto inni industrihallene (-10000,-13600 og -8000,-13600) er fjernet med lysene sine, og 18 gangbroer som lå over takåpninger er fjernet.
- **Testet:** `FNStairTest` (ny testkommando) går figuren opp alle 529 trappeløp: 529/529 OK (før: siste trapp feilet i alle hus).
- **Lading:** venstre hånd følger våpenet under lading (grep → magasin → ned → magasin → grep) i stedet for å henge i lufta.
- **Ytelse:** FPS-tak 144 som standard og for eksisterende innstillinger med «ubegrenset» (`SettingsRevision`); ResolutionQuality under 25 settes til 100. Flytur i pakket build, 1080p Epic: snitt 7,4 ms per bilde, maks 12,4 ms, spillogikk 3,5 ms, ingen spikes utenom én teleport-hitch.
- **Testkommandoer:** `FNFlyTour`, `-FNFlyTour -FNFlyTourQuit`, `FNStairTest`, `FNDebugMove`, `FNDebugShoot`, `FNDebugReload`, `FNDebugTeleport`.
- Unity-bygg er slått av for spillmodulen (`bUseUnity = false`), fordi flere filer har like navn i anonyme navnerom.
- **Ikke gjort:** pistolen holdes høyt med strake armer også ved sprint (Lyra-animasjonen), og det krever endring i ABP-en.

## Våpenvinkel, sjeldenhet og lootkister 11.12.2026 kveld (fortsatt PT-2026.12.11-1, pakket til Playtest_Staging)
- **Kolben gjennom armen:** Starter Pack-hofteposen holder høyre underarm over kolben. Langvåpnene vris derfor `HipTilt` (0, 20, -6) rundt grepet (`HipTiltPivot`) når man ikke sikter, og går mykt tilbake til rett grep ved sikte (`AFNCharacter::UpdateWeaponTilt`). Testkommando: `FNHipTilt p y r`.
- **Sjeldenhet (`EFNRarity`):** Common, Uncommon, Rare, Epic, Legendary (grå, grønn, blå, lilla, gull). Skade x1,00–1,21, spredning x1,00–0,80 (`FNRarity`). Lagres i våpenspor og pickup, og følger med ved bytte og når noen dør. Gulv-loot vektes 45/30/17/6/2, høynivåpunkter 25/35/25/11/4.
- **Våpen på bakken** lyser i sjeldenhetsfargen (punktlys, maks 35 m). Navnet viser sjeldenheten, og HUD-en farger våpennavn og spor.
- **Lootkister (`AFNLootChest`):** Synty-militærkasse med lokk på hengsel, pulserende gyllen glød. «ÅPNE KISTE» med E. Gir våpen (aldri grått; 40/35/18/7 for grønn/blå/lilla/gull), ammo til våpenet og 2 skjoldceller eller 1 medkit. Lokket åpnes på alle klienter.
- **Flere loot-steder:** ved kampstart får hvert generert hus 60 % sjanse for gulv-loot per etasje og 40 % sjanse for en kiste (`ChestChancePerHouse`) mot innerveggen i en tilfeldig etasje (`FNBuildings`, felles hustabell). Typisk kamp: ca. 320 nye punkter og 75–85 kister, ca. 850–900 pickups totalt.
- **Testet:** `-game` (kister åpnes, loot med riktig glød) og pakket build (85 kister, 854 pickups, ingen lastefeil). HUD-teksten er ikke bekreftet på bilde (UMG vises ikke i skjermbilder).
- Testkommandoer: `FNDebugGoChest n`, `FNDebugInteract`, `FNDebugSkin n`.

## Lobby, sky drop og quick play 16.12.2026 (build PT-2026.12.16-1, branch `playtest-polish-20261216`)

**Kritisk fiks (P0):**
- **Respawn som ble nektet, hengte kampen:** når Gjenoppstand var over (eller ingen respawn-plass fantes), ble spilleren stående som «i live» uten figur. Kampen kunne da ikke slutte, eller en spiller uten kropp kunne vinne. Nå blir spilleren eliminert med riktig plassering (`EliminateWaitingPlayer`). Når respawn slås av midt i en sonefase, elimineres alle som venter (`EliminateAllWaitingPlayers`).

**Nytt:**
- **Ventelobby (Fortnite-stil, `UFNLobbyWidget`):** kamera foran egen figur, partyliste med READY / NOT READY, INVITE FRIENDS (Steam-overlay), WARM UP (lukker lobbyen så du kan teste våpen), MENU & SETTINGS, LEAVE, antrekksvelger og en stor PLAY-knapp som blir grønn READY. Nedtellingen starter først når alle har trykket PLAY (og minst `MinPlayersToStart` er med). Den avbrytes hvis noen trekker seg. Verten har «HOST: START NOW». Pausemenyen har «BACK TO LOBBY SCREEN». Skjules med `-FNAutoTest` og `-NoLobby`.
- **PLAY AGAIN / RETURN TO LOBBY** på resultatskjermen, med topp 6-tavle (plassering, kills, skade) når det er flere enn én spiller. PLAY AGAIN = klar til neste runde. Lobbyen åpnes tidligere når alle har valgt (minst `MinResultsSeconds` = 4 s).
- **Quick play:** PLAY i hovedmenyen søker etter en Steam-kamp og blir med. Finnes ingen (eller søk eller join feiler), hostes en ny automatisk. Uten Steam hostes en lokal listen-kamp. De gamle valgene ligger under MORE PLAY OPTIONS.
- **Hopp fra himmelen:** alle starter 200 m over spawnpunktet (`DeployHeight`) og styrer fallet med WASD (maks 13 m/s ned, 15 m/s glid). Respawn skjer fra 90 m. HUD-en viser høyde og «DROPPING IN». Kameraet er lenger bak under fallet. Av i `-FNAutoTest`.
- **Antrekket huskes** (`PreferredSkin` i GameUserSettings, kopieres mellom kamper). Før fikk man nytt tilfeldig antrekk ved hver spawn.
- **Små lobbyer:** stormen formes etter 75 s med få spillere (`ZoneSmallLobbyFormSeconds`), skalert opp mot full tid for full lobby.
- **F8-panelet er lesbart:** mørkt kort midt på skjermen med dempet bakgrunn, NotoSans 13–16 pt, lys tekst, stripete rader, mørkt tekstfelt med lys skrift og større knapper.
- **Testkommandoer:** `FNReady 0/1`, `FNPostMatch 1/2`, `FNQuickPlay`, `FNFeedback` (åpner og lukker F8).
- Lobbyens statuslinje og hint ligger ikke lenger oppå hverandre.

**Testet (editor `-game`, én instans, `-nosteam`):**
- Lobby → PLAY/READY → nedtelling starter først etter READY (logg: «Player 1 is ready» → Countdown).
- Fallet fra ~210 m, 13 m/s ned, glid 15 m/s med W. Landet etter ca. 15 s.
- FNEnd → resultatskjerm → PLAY AGAIN → tilbake i lobbyen etter 4 s med READY på. F8-panelet åpnes og lukkes.
- Quick play fra hovedmenyen uten Steam → «hosting a local match» → `?listen` → lobby. READY av og på.
- Skjermbilder: `Saved/Screenshots` (flyt), TikTok-råopptak i `Saved/Trailer/TikTok_raw`.

**Ikke testet:**
- To eller flere spillere: party-lista, at nedtellingen venter på alle, scoreboardet, `-FNAutoTest`-selvtesten (trenger flere UE-instanser samtidig).
- Quick play med Steam (søk → join, og to venner som trykker samtidig kan ende med hver sin kamp).
- INVITE FRIENDS i Steam-overlay og pakket build med Steam.

## Ny meny-UI 16.12.2026 kveld (fortsatt PT-2026.12.16-1, ikke pakket)
- **Hovedmeny og lobby er tegnet på nytt i AAA-stil:** navigasjonslinje øverst (FALLNIGHT, faner med oransje strek under aktiv fane), myke verlauf over 3D-scenen i stedet for grå bokser, skrått sølvkort med modus og status over en stor skrå PLAY-plate nede til høyre, og tastehint nederst («Esc Tilbake», «F8 Tilbakemelding»).
- **Palett fra Sildholmen i skumring:** Fjord Ink #122431, Herring Silver #A9B8C2, Sodium Lamp #FF9A2E (bare PLAY, aktiv fane og nedtelling), Sea Fog #EEF1EE, Buoy Red #E0412F (Forlat), Kelp #5CCB8A (Klar).
- **Skrift:** Barlow Condensed (OFL) erstatter Orbitron. TTF-ene ligger i `Content/Fonts/Barlow`, stages i paken (`DirectoriesToAlwaysStageAsUFS=Fonts`), og fonten bygges ved oppstart (`BarlowFont()` i `FNMenuWidgets.cpp`). Import av font-asset virker ikke i commandlet (Slate-assert).
- **Hovedmeny:** SILDHOLMEN-tittel, kort beskrivelse, «Nytt i denne builden»-kort. PLAY = quick play. «More ways to play» åpner Steam og IP. FEEDBACK er en egen fane.
- **Lobby:** gruppe-rader med grønn eller grå kant og «+ INVITE A FRIEND», stor nedtelling øverst i midten, antrekksvelger med ‹ ›, faner for Warm up, Meny og Feedback, INVITE FRIENDS og Leave oppe til høyre. Statusen står i modus-kortet.
- Settings og pausemenyen får de nye knappene og fargene automatisk.
- **Testet:** `-game` 1920×1080 (hovedmeny, quick play til lobby, READY, nedtelling og Settings). Bilder i `Saved/Screenshots`.
- **Ikke testet:** pakket build (fontene fra paken), pausemenyen med det nye utseendet, og hover-tilstander på bilde.
