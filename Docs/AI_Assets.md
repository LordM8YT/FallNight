# AI-genererte assets

Regel fra Patrick: AI (ForgeGUI, Meshy osv.) kan bare brukes til små bakgrunnsting, som ambient lyd, bakgrunnsteksturer og fjerne props. AI skal ikke brukes i HUD, menyer, logo, våpenlyder eller sentrale modeller. Alle AI-assets skal merkes med «AI_Generated» og føres opp her.

| Asset | Verktøy | Brukt i playtest-builden? | Merknad |
|---|---|---|---|
| `/Game/FallNight/Props/SM_FN_Kran` (og `SM_FN_Kran_Ren`, `_Ren2`) | Meshy (en tidligere kran-versjon, 30 kreditter) | Nei | Bare i Blackridge-arbeidet. Playtesten bruker `SM_FN_Kran_v3`, som er bygget fra bunnen i kode og Blender. Bør merkes AI_Generated eller byttes ut før Steam-utgivelse. |

**Playtest-builden inneholder ingen AI-genererte assets.** Lyd er fra Lyra, UI og fonter er Lyra og egne UMG-widgets, modellene er Synty pluss egne kode/Blender-modeller, og animasjonene er Lyra/GASP retargetet.
