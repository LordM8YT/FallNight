# AI-genererte assets

Regel fra Patrick: AI skal ikke brukes i HUD, menyer, logo eller våpenlyder. Fra 17.12.2026 vil Patrick at nye modeller lages med Meshy (eller Higgsfield) i stedet for håndlagde Blender-modeller. Alle AI-assets skal merkes med «AI_Generated» og føres opp her.

| Asset | Verktøy | Brukt i playtest-builden? | Merknad |
|---|---|---|---|
| `/Game/FallNight/Props/SM_FN_Kran` (og `SM_FN_Kran_Ren`, `_Ren2`) | Meshy (en tidligere kran-versjon, 30 kreditter) | Nei | Bare i Blackridge-arbeidet. Playtesten bruker `SM_FN_Kran_v3`, som er bygget fra bunnen i kode og Blender. Bør merkes AI_Generated eller byttes ut før Steam-utgivelse. |
| `/Game/FallNight/Radio/Meshy/model/StaticMeshes/SM_FN_Radio_Meshy` + materiale og 3 teksturer | Meshy text-to-3d (preview 20 + refine 10 kreditter, 17.12.2026) | Ja, fra The Last Transmission | Radiosenderen. Metadata-tag `AI_Generated` satt på alle fem assets. Kilde: `Saved/Radio/meshy`, import: `Tools/Radio/import_meshy_radio.py`. |
| `/Game/FallNight/Houses/Meshy/House1..4/.../SM_FN_MeshyHouse_1..4` + materialer og teksturer | Meshy text-to-3d (4 x preview 20 + refine 10 kreditter, 18.12.2026) | Ja, fra 18.12.2026 (ikke i BuildID 27502173) | 16 hus man ikke kan gå inn i, i kantene av byen: naust, hvitt trehus, okergul sjøbu, blått fiskerhus. Metadata-tag `AI_Generated`. Plassering: `Tools/Island/place_meshy_houses.py`. |

**Til og med PT-2026.12.16-1 inneholdt playtest-builden ingen AI-genererte assets.** Fra The Last Transmission er radiosenderen fra Meshy. Lyd er fra Lyra, UI og fonter er Lyra og egne UMG-widgets, modellene er Synty pluss egne kode/Blender-modeller, og animasjonene er Lyra/GASP retargetet.
