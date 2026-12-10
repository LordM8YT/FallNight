# FallNight – 20-spiller community playtest: steg 1, gjennomgang og plan

Skrevet 15.11.2026. Jeg har bare lest filer og kode; ingenting er endret i UE, og UE var lukket. Blackridge (`Content/Maps/BR`) er ikke rørt.

## 1. Slik står prosjektet nå

- **Motor og kode:** UE 5.8.4 er installert fra launcheren, ikke bygget fra kildekode. Prosjektet har C++-modulen `FallNight`, og `FallNight.exe` ble sist bygget 7.11. Det finnes et `FallNightServer`-target, men en ekte dedikert server kan ikke bygges med launcher-utgaven (se punkt 6).
- **Kart:**
  - `BR` (Blackridge) er hovedkartet og skal ikke brukes til testen.
  - `L_MainMenu` er menyen.
  - `L_Playtest_20` ble laget 7.–11.11 av et skript. Det er en flat arena på 180 × 140 m av grå kuber, med vegger, åtte dekningsklosser, noen Synty-vegger og 20 PlayerStarts, og spillmodusen er satt til `FNPlaytestGameMode`. Det er altså en blockout, ikke et ferdig lite kart.
- **Playtest-kode i C++ (laget 7.–11.11):**
  - `FNPlaytestGameMode` gir soldaten, HUD-en fra Easy HUD Builder og seamless travel.
  - `FNPlaytestSessionSubsystem` kan hoste, finne og bli med i en Steam-session på inntil 20 spillere som listen server, eller koble til direkte via IP.
  - `FNPlaytestPlayerController` og `FNPlaytestWidget` gir et F8-panel med Host, Finn, Koble til og tilbakemelding. Tilbakemeldingene lagres i `Saved/PlaytestFeedback/feedback.csv` på den som hoster.
- **Nett:** `MaxPlayers=20`, og spillet bruker Steam som nettverk, med IP som reserve når Steam mangler. Ingenting av dette er testet med flere klienter.
- **Spiller:** `BP_FN_Soldier` er en Blueprint oppå C++-klassen `FallNightCharacter`. Den bruker `SK_FN_Soldier` (UE5-beinnavn), `ABP_Rifle_FN` og retargeteren `RTG_Manny_To_Soldier`.
  - Skudd, ammo, liv og skjold ligger i Blueprint (`FN_DoFire`, `EventAnyDamage`). Etter alt å dømme er dette ikke laget for nettverk: ingen server-RPC for skudd, og ingen replikerte liv- eller ammo-verdier.
  - Stigen (`BP_FN_Ladder`) og bilen (`BP_FN_Car`) er laget for én spiller.
- **Annet gameplay:** `BP_FN_Storm`, `BP_FN_Pickup` og `BP_FN_Target` brukes på `BR_Old`, men er ikke flerspiller. Det finnes ikke noe inventory-system, og ingen GameState eller PlayerState for kampen.
- **UI:** Easy HUD Builder (helse og ammo), `WBP_FN_MainMenu` med innstillinger, siktekorset `WBP_FN_Crosshair` og F8-panelet. Lyra-fontene NotoSans og Orbitron og en materialbit er kopiert inn i `/Game/UI/Foundation`.
- **GASP-innhold i prosjektet (kopiert 7.11):** mappene `Blueprints`, `Characters`, `MetaHumans`, `Levels`, `Input`, `Audio` og `Misc` ligger direkte under Content og utgjør ca. 4,4 GB. `Characters` alene er ca. 4 GB, med Paragon, Echo, UE4-, UE5- og UEFN-mannequins. Med på lasset er `SandboxCharacter_CMC` og ABP-en med motion matching.
- **Plugins:** GASP-pluginene er slått på (PoseSearch, Chooser, MotionWarping, AnimationWarping, AnimationLocomotionLibrary). I tillegg er Mover, NetworkPrediction, ChaosMover, MoverExamples, SmartObjects, Locomotor og GameplayInteractions slått på, og trolig trengs de ikke. ChaosVehicles og Steam er også på.
- **Kildeprosjekter på disk:** `Documents\Unreal Projects\GameAnimationSample` (5,5 GB) og `LyraStarterGame` (1,8 GB, med plugins som CommonGame, CommonUser, GameFeatures, ModularGameplayActors og UIExtension). Begge er laget for UE 5.8.
- **PC:** RTX 3070 med 8 GB og 16 GB RAM, og det har vært 0x116-krasj. Det begrenser hvor mange klienter vi kan kjøre lokalt.

## 2. Hva kan gjenbrukes

- Soldaten, `RTG_Manny_To_Soldier` (GASP- og Lyra-animasjoner er laget for UE5 Manny, så retargeting går rett inn), våpensokler og HUD-oppsettet.
- Session-hosting og -søk med Steam og IP-tilkobling, playtest-panelet og CSV-tilbakemeldingene på serveren.
- Synty-pakkene med bygg, rekvisitter og den riggede bilen, Kran v3, `BP_FN_Ladder` (må gjøres om for flerspiller) og veigeneratoren.
- GASP-animasjonene: gange, jogg, sprint, start, stopp, pivot, hopp, landing, crouch og traversal (vault og mantle).
- Lyra: animasjoner for rifle, pistol og hagle (idle, sikte, skudd, lading, bytte), hit reactions, death, aim offsets og oppsettet for våpenlag. Fra UI-et kan vi bruke mønstrene: HUD-layout, kill feed, skjerm for kampslutt, interaksjonshint og fontene.
- Plan- og validator-skriptene i `Saved/Blackridge/planer_20261104` kan brukes til å bygge testkartet raskt med ekte Synty-innhold.

## 3. Hva som trenger arbeid

1. **Kampflyt i C++:** GameMode, GameState og PlayerState med venterom → nedtelling → spawn → kamp → seier → resultat → tilbake til lobby. Antall i live, plassering og kills skal replikeres. Strukturen må tåle Squad senere, med lag-id på PlayerState fra dag én.
2. **Våpen og treff (serverautoritativt):** klienten sender skudd til serveren, serveren sjekker treffet med enkel lag-kompensasjon, skade, eliminering og spectate. Våpendata (DataAsset) for 3–4 våpen.
3. **Loot og inventory:** loot-punkter på kartet, server-rullet loot med seed, replikerte pickups, et enkelt inventory med 2 våpenplasser, ammo, helse og skjold.
4. **Sone:** server-styrt sone i faser med skade utenfor, replikert til alle, og visning på HUD og kart.
5. **Animasjon:** GASP-bevegelse og Lyra-våpenlag på soldaten, med replikert sikting og crouch. Stige og bil gjøres om for flerspiller eller slås av i testen.
6. **Testkartet:** `L_Playtest_20` er bare kuber. Et lite kart (ca. 600–900 m) med ekte innhold må bygges i en egen mappe.
7. **UI:** FallNight-HUD med sone-timer, antall i live, kill feed, ammo, helse og skjold, resultatskjerm og en tilbakemeldingsknapp etter kampen som peker til Discord.
8. **Rydding:** GASP-innholdet bør flyttes til `/Game/Samples/GASP`, og pluginer vi ikke trenger bør slås av. Begge deler krever godkjenning.
9. **Testing:** PIE med 2–4 klienter, så flere standalone-klienter, og til slutt en ekte test med 20 spillere fra Discord.

## 4. Foreslått rekkefølge

1. **Grunnmur for nett i C++:** GameState, PlayerState og kampflyt, og test med to klienter i PIE.
2. **Skudd, skade og eliminering serverautoritativt,** med spectate.
3. **Sone og loot med inventory.**
4. **Animasjonene,** med GASP-bevegelse først og deretter Lyra-våpenlag, og test med to klienter.
5. **Testkartet:** lite, med Synty-innhold og loot-punkter.
6. **UI og flyt:** HUD, resultatskjerm og Discord-tilbakemelding.
7. **Nett- og ytelsestest:** 4–8 klienter lokalt eller fra venner, båndbredde og relevans, og til slutt 20 spillere.
8. **Windows-build,** liste over kjente feil, kunngjøring i Discord og fordeling av builden.

## 5. Kompatibilitet med GASP, Lyra og UE 5.8.4

- Begge kildeprosjektene er laget for 5.8, så det er ingen versjonsproblemer ved migrering.
- **GASP:**
  - Motion matching (PoseSearch) gir best bevegelse, men koster mye CPU per figur. Med 20 spillere må det måles.
  - ABP-en er laget for Manny og UEFN-mannequin, ikke for vår Synty-soldat. Enten retargeter vi animasjonene, eller så lar vi en skjult Manny drive soldaten med samme beinnavn.
  - GASP er først og fremst laget for én spiller. Bevegelsen replikeres via CharacterMovement, men traversal krever egen RPC.
- **Lyra:**
  - Animasjonsklippene kan brukes, men ABP-ene og våpenlogikken bygger på Lyras C++-klasser og GAS og kan ikke kopieres rett over. UI-et bygger på CommonUI, CommonGame og UIExtension.
  - Jeg anbefaler å ta animasjonene og UI-ideene, ikke systemene.
- **Lisens:** Epic-innhold kan brukes i UE-prosjekter, også kommersielle, men ikke i andre motorer, og kildeprosjektene skal ikke deles videre.
- **Størrelse:** GASP-mappene som er kopiert inn (ca. 4,4 GB) gjør prosjektet og builden tunge. Bare det som brukes blir pakket med, men det må styres.

## 6. Valg Patrick må ta

1. **Server for første test:**
   - **A) Listen server via Steam (anbefales):** én spiller hoster. Det er klart i dag, men verten må ha god PC og linje, og spillet stopper hvis verten går ut.
   - **B) Dedikert server:** krever UE 5.8.4 bygget fra kildekode (ca. 150 GB disk og mange timers kompilering), og så en server som kjører den, for eksempel Windows- eller Linux-VPS-en.
   - **Anbefaling:** A til første test. Gameplay-koden skrives uansett serverautoritativt, så B kan komme senere uten ombygging.
2. **Blueprint eller C++:** jeg anbefaler C++ for kamp, skade, inventory, sone og replikering, og Blueprint for innhold og justering. Det betyr at jeg må bygge koden med UE lukket, eller med Live Coding.
3. **Animasjonsløsning:**
   - **(a)** GASP motion matching med en skjult Manny som driver soldaten. Dette gir best kvalitet, men er tyngst.
   - **(b)** Klassisk ABP med GASP- og Lyra-animasjoner retargetet og blendspaces. Dette er lettere og tryggere for 20 spillere.
   - **Anbefaling:** b først, og a vurderes etter en ytelsestest.
4. **CommonUI:** jeg anbefaler å ikke ta inn CommonUI og Lyra-UI-systemet nå. Vi bygger FallNight-UI i vanlig UMG etter Lyras layout og fonter, og kan heller vurdere CommonUI til hovedspillet senere.
5. **Testkartet:** `L_Playtest_20` er en kube-arena. Skal jeg bygge et lite kart på ca. 700 × 700 m med Synty-innhold, i en egen mappe og uten å røre Blackridge? Eller har du et annet kart i tankene?
6. **Rydding og distribusjon:**
   - Kan jeg flytte GASP-innholdet til `/Game/Samples/GASP` og slå av pluginene vi ikke trenger (Mover, MoverExamples, ChaosMover, NetworkPrediction, SmartObjects, Locomotor, GameplayInteractions)? Jeg sletter ingenting uten godkjenning.
   - Distribusjon: Steam Playtest på app 2558030, eller en zip-fil via Discord? Steam-siden håndteres i en annen tråd.

## 7. Ikke testet eller ukjent

- Ingen flerspillerfunksjon er testet ennå, heller ikke Steam-sessionen.
- Jeg vet ikke hvem eller hva som laget playtest-koden og kartet 7.–11.11. Det finnes ingen Claude-transkripsjon for det.
- 20 klienter på samme PC er ikke realistisk med 16 GB RAM og et 8 GB skjermkort, så en test med 20 må gjøres med ekte spillere.

---

# Status 16.11.2026: playtesten er klar til første runde

Detaljer per fil finnes i `Docs/Playtest_Changelog.md`. Lyd står i `Docs/Lyd_mangler.md`, tredjeparts-assets i `Docs/Third_Party_Assets.md` og AI-assets i `Docs/AI_Assets.md`.

## Hva som er laget
- **Kampløkke i C++:** venterom (rifle, ingen skade) → nedtelling (20 s, 8 s med full lobby) → kamp → vinner og resultat (15 s) → tilbake til venterommet. Sene spillere ser på til neste runde.
- **Våpen og skade:** serverstyrte skudd med lag-kompensasjon, 5 våpen, liv og skjold, hodeskudd, skade som faller med avstand, rekyl og spredning, eliminering med ragdoll, kill feed og spectate av den som drepte deg.
- **Gjenoppstand (respawn):** du kommer tilbake etter 20 s med pistol fram til sone 4. Etter det er døden endelig. Det er på som standard, og verten kan bytte med `FNRespawn 0/1`.
- **Sone:** 6 faser, replikert. Den skalerer med antall spillere (8–12 min per kamp), og det er ingen skade før første krymping. Man drukner i havet. Alt kan justeres i `DefaultGame.ini`.
- **Loot og inventory:** loot rulles med en seed fra 142 punkter (bedre loot i fabrikken og på tak). 2 våpenplasser, 3 ammotyper, medkit og skjoldceller. Alt slippes ved død.
- **Testkart Sildholmen:** en original øy på ca. 650 m med fabrikk (landemerke, 4 etasjer og tak), kai med kran, fyr, brakkeleir, landsby, tankanlegg og mast. Klipper, kløft, over 1 000 dekningsobjekter, 3 stiger og høstkveldslys.
- **Animasjon:** Lyra-rifle-ABP-en, crouch fra GASP, stige, treffreaksjon, fire, reload og ragdoll.
- **Lyd:** 348 Lyra-lyder, replikert. Skudd høres ca. 480 m unna, fottrinn ca. 30 m.
- **UI:** HUD i Lyra-stil i UMG, resultatskjerm med Discord-knapp, F8-panel for tilbakemelding (lagres hos verten) og F9 som åpner Discord.
- **Windows-build (Development):** `Saved/Builds/Playtest_Dev/Windows`, 1,1 GB, med startskript og `LES_MEG.txt`.

## Hva som er testet og virker
- I PIE med 3 og 5 spillere (listen server):
  - Hele løkka flere runder på rad.
  - Skudd fra klient via serveren, med kills.
  - Skjold og liv, plasseringer, kill feed og spectate.
  - Sone og soneskade, drukning, loot og plukking.
  - Respawn, og at skudd og fottrinn høres av andre.
- I den pakkede builden med vert og klient over IP på samme PC: hele kampløkka og lyd mellom klientene. FPS var 130–220 med to instanser samtidig på RTX 3070 (scalability High, 960×540).
- Vises riktig: HUD, siktekors og våpen i hendene.

## Hva som må testes av mennesker
- Skyting med ekte mus og tastatur. Selvtesten skyter via kode. Sjekk følelsen: rekyl, spredning og tid til kill.
- Steam-session på tvers av PC-er (Host og Finn Steam-session). Den er ikke testet, fordi det krever to Steam-kontoer. IP-tilkobling virker.
- Ytelse med 20 spillere og ping over internett.
- Stiger, trapper og tak overalt (kan noen sette seg fast?), dører i Synty-husene, og om loot ligger tilgjengelig.
- Om kartet og sonen gir 8–12 minutters kamper.

## Kjente feil og mangler
- Kulesporet er en debug-linje. Det vises i Development-builden, men ikke i Shipping.
- Pistol, SMG og hagle bruker rifle-holdningen.
- Fire-animasjonen spilles over hele kroppen og kan gi et lite hakk i løpet.
- Crouch bruker samme animasjon i alle retninger. Det er ingen egne crouch-animasjoner for rifle.
- Fottrinn følger bevegelsen, ikke anim notifies, og bare to underlag.
- Stiger må gås inn i (W mot stigen). Det kan bli et lite rykk over nett ved av- og påstigning.
- Kameraet ved spectate av andre bruker en forenklet rotasjon.
- I motlys mot lav sol blir figurene mørke silhuetter. Lyset kan justeres.
- Noen props kan sveve eller gå litt inn i skråninger. Synty-husene er ikke sjekket innvendig.
- GASP-innholdet (4 GB) er ikke flyttet til `/Game/Samples/GASP`. Det er bevisst utsatt, se endringsloggen.
- Mangler: havambient, lobbymusikk, lyder for sone og respawn (se `Lyd_mangler.md`), minikart og squad-modus (TeamId er klar).
- Bare Development-build er laget. Shipping slår av konsollen og verts-kommandoene. Den lages når testen er ferdig.

## Slik startes playtesten
1. Del mappen `Saved/Builds/Playtest_Dev/Windows`, enten som zip via Discord eller som Steam Playtest-depot på app 2558030. Opplasting gjøres i Steamworks-tråden.
2. **Med Steam:** verten kjører `Start_Host_Steam.bat` (eller trykker F8 og «Opprett Steam-testserver»). De andre starter `FallNight.exe`, trykker F8 og «Finn Steam-session».
3. **Uten Steam:** verten kjører `Start_Host_IP.bat` og åpner UDP-port 7777 i ruteren. De andre kjører `Bli_med_IP.bat` og skriver inn vertens IP.
4. Kampen starter automatisk når 2 spillere er inne. Verten kan endre det med `FNMinPlayers 10` i konsollen (~), og starte med en gang med `FNStart`.

## Slik testes flere klienter lokalt
- **PIE:** Play-innstillinger «Play As Listen Server», 2–5 klienter og «Run Under One Process». Åpne `L_FN_Sildholmen` og trykk Play. Med 16 GB RAM er 5 det tryggeste maksimum.
- **Automatisk selvtest:** start editoren med `-FNAutoTest`. Kampen kjøres med plukking, sone, skyting, respawn og resultat, og tilstanden skrives til loggen (`FNDump`).
- **Pakket build på én PC:** se steg 3 over. Bruk `127.0.0.1` som IP og `-nosteam`.

## Det som trengs for en kamp med 20 spillere
- **En vert med god maskin og linje:** minst 6 kjerner, 16 GB RAM og helst 20+ Mbit opplasting. Verten spiller selv. Kampen stopper hvis verten går ut.
- **Steam:** alle må eie eller ha tilgang til app 2558030 (Steam Playtest), eller bruke IP-varianten med en port åpnet hos verten.
- **Discord-kanal** for tilbakemelding (ligger i resultatskjermen og på F9). F8-rapportene samles i `Saved/PlaytestFeedback/feedback.csv` hos verten.
- **Senere:** en dedikert server krever UE 5.8 bygget fra kildekode. Koden er allerede serverautoritativ og fungerer uten endringer.

# Neste playtest-build (etter PT-2026.11.17-9)

## Godkjent av Patrick 18.11.2026: solnedgangslys som standard på `L_FN_Sildholmen`
Lyset fra traileren skal settes i kartet før neste build. Ikke gjort ennå.
- **DirectionalLight:** pitch -10, yaw 10, intensitet 8, farge (1.0, 0.50, 0.24)
- **SkyLight:** intensitet 0.85

Editoren skal ikke startes for dette mens trailer-økten bruker Unreal (aldri to UE-instanser).
