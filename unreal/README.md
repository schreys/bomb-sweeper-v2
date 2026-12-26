# Tunnel Rescue (Unreal Engine 5.9, prototype)

2.5D-versie van de webgame in een industriële tunnel: 3D-wereld, vaste schuine camera, hetzelfde raster van 6×4. Vereist Unreal Engine 5.9 en Xcode (Mac).

```sh
./unreal/run.sh          # bouwt indien nodig en start het spel
./unreal/run.sh build    # C++ opnieuw bouwen na wijzigingen
./unreal/run.sh assets   # texturen en materialen opnieuw maken
./unreal/run.sh test     # speelt de oplossing van elk level na
./unreal/run.sh editor   # opent de Unreal-editor
```

Andere installatiemap: `UE_ROOT=/pad/naar/UE_5.9 ./unreal/run.sh`.

### Windows

1. Installeer Unreal Engine **5.9** via de Epic Games Launcher.
2. Installeer Visual Studio 2022 (17.14 of nieuwer) of Visual Studio 2026 met de workload **Game development with C++** en de Windows 11 SDK.
3. Haal de repo binnen en start vanuit de repomap:

```bat
git clone https://github.com/schreys/bomb-sweeper-v2.git
cd bomb-sweeper-v2
unreal\run.bat
```

`run.bat` kent dezelfde opties als `run.sh` (`build`, `assets`, `test`, `editor`). Het script vindt Unreal in `C:\Program Files\Epic Games\UE_5.9` en in `%USERPROFILE%\Epic Games\UE_5.9`; voor een andere map eerst `set UE_ROOT=D:\Epic\UE_5.9`. De materialen en texturen staan in de repo; Python is alleen nodig voor `run.bat assets`.

Toetsen: pijltjes / ZQSD / WASD bewegen en duwen · R ontploffen (kost een leven) · P pauze · F volledig scherm · Enter start · Esc verlaat eerst volledig scherm, pauzeert dan, en stopt het spel als je nog eens drukt (of op het titel- of eindscherm). Het spel pauzeert vanzelf als je naar een ander programma gaat.

Xbox-controller: D-pad of linkerstick bewegen · A start · Y ontploffen · Menu start of pauze · View volledig scherm · B werkt als Esc.

De tijd begint op 50 en zakt elke halve seconde met één. Wat overblijft als je de bom onschadelijk maakt, wordt punt per punt bij je score geteld.

Gele klemmen en een spoor op de vloer tonen welke muren je vanaf je huidige vak kunt duwen. Bovenaan staat het aantal beelden per seconde (FPS).

## Inhoud

- `Source/TunnelRescue/Rules.*` – spelregels, gelijk aan `game/game.js`
- `Source/TunnelRescue/Board.*` – toestanden, 3D-wereld en animaties
- `Source/TunnelRescue/Shapes.*` – afgeschuinde en ronde vormen
- `Source/TunnelRescue/Game.*` – toetsen en HUD
- `Scripts/export_levels.py [aantal]` – levels uit `game/levels.js` naar `Content/Data/levels.json` (standaard 5)
- `Scripts/make_textures.py` – tekent de texturen (beton, staalplaat, roest, rots)
- `Scripts/make_assets.py` – importeert de texturen en maakt de materialen en de lege map

Nog niet in het prototype: geluid, bonuslevel, levels 6–45 en een zelfstandige `.app`.
