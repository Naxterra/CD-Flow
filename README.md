# Nax-Flow

`Nax-Flow` is a native Windows x64 ASI plugin paired with a lightweight System32 `mfplat.dll` proxy for **Crimson Desert**. It skips unskippable startup intro cinematics, shortens save and fast-travel loading screens, and boosts the game's native hold Fast-Forward speed in NPC dialogues and cutscenes with zero executable code patching, zero GPU/Present hooks, and automatic restoration of every engine value outside loading screens and dialogues.

## Features

- **Skip Startup Logo Cinematics (`SkipStartupCinematics=1`):** The bundled `mfplat.dll` proxy lazily forwards all 234 System32 Media Foundation exports and replaces unskippable company and engine logo MP4s at boot with a 1-frame blank MP4 (`2 KB`). It automatically disarms before save or New Game loading starts so in-game cutscenes are never affected.
- **Dialogue & Cutscene Fast-Forward Boost (`FastDialogueForward=1`, `DialogueFastForwardSpeed=8`):** Speeds up the game's native hold Fast-Forward button in NPC dialogues and cutscenes from vanilla `2.0x` up to `4x..20x` (default `8x`, selectable live in the `F2` overlay). The multiplier applies strictly during dialogue/cutscene phases or active hold and automatically restores the exact vanilla float in normal gameplay, Pause/Settings/Map menus, loading screens, and on shutdown so your game settings file stays clean.
- **Loading-Screen Wait Removal & Stage 4/10/22 Acceleration (`SkipPostLoadSequenceWait=1`, `FastLoadingSequence=1`, `FastPsoHold=1`):** Clears post-load sequence animation waits at loading stage `21` (preserving stages `4` and `10` so terrain textures never unload while visible), accelerates loading sequences at stages `4`, `10`, and `22` (default `20x`), and temporarily lowers the 2.0-second Stage 22 PSO progress-bar hold timer to `0.05` seconds during loads (auto-restored immediately when loading completes).
- **Dynamic Streaming Budgets, Unthrottled Actor Login & Early Worker Scaling:** Temporarily lifts Static Mesh, Texture, Texture Upload Batch, and Actor streaming caps while loading (`LoadStreamingMultiplier`, `1x` to `64x`, default `16x`), completes logging-in actors every frame during loads (`UnthrottledActorLogin=1`), scales the engine's worker thread pool automatically on high-core-count CPUs (`WorkerThreadLimit=auto`), hides launcher splash windows cleanly via Win32 (`SuppressSplashWindow=1`), and sequentially preloads boot metadata, archive mount tables (`0.pamt`), PSO caches, and `.paz` headers on a low-priority background thread (`PreloadArchiveHeaders=1`).
- **Area Artwork Loading Cover (`LoadingArtworkCover=1`):** Opt-in/toggleable zero-DX12-hook fullscreen Dark-Mode codex cover that masks the 20x fast-forwarded 3D loading sequence with the current or destination region's native `512x512` Knowledge illustration, localized region title, lore description, and `Nax-Flow` stage progress bar. Artwork is read directly from your own local game `.paz` archives at runtime (zero copyrighted assets bundled, zero load-time impact, automatic hide on load completion, minimize, or Alt-Tab).
- **Dark-Mode Overlay (`F2`, English & German) & Custom Hotkeys:** Press `F2` in-game to adjust Dialogue Fast-Forward speed (`4x`, `6x`, `8x`, `12x`, `16x`, `20x`), toggle boosts or the Area Artwork Loading Cover live, view live diagnostics, enable a compact loading banner, ready chime, or taskbar flash, and rebind hotkeys to single keys, `Ctrl`/`Alt`/`Shift` combinations, or Mouse 3/4/5. Settings save atomically to `NaxFlow.ini` with live hot-reload.

## Installation

1. Download the Main File if you do not already have an ASI loader (`winmm.dll`) installed, or download the ASI Only package if you already have `winmm.dll` installed from another mod.
2. Extract the archive into your Crimson Desert root folder (for example `...\steamapps\common\Crimson Desert\`) so `NaxFlow.asi`, `NaxFlow.ini`, and `mfplat.dll` (plus `winmm.dll` for the Main File) are placed inside `bin64\` next to `CrimsonDesert.exe`.
3. Launch Crimson Desert normally through Steam and press `F2` in-game whenever you want to adjust Fast-Forward speed or loading options.

## Default Hotkeys

| Key | Action (`NaxFlow.ini`) |
| :--- | :--- |
| `F2` | Open or close the `Nax-Flow` Dark-Mode overlay (rebindable) |
| Unbound (`None` by default) | Master enable/pause toggle (rebindable to any key, modifier chord, or Mouse 3/4/5) |

## Compatibility & Safety

- Built for Crimson Desert (Steam x64, DirectX 12) using dynamic AOB signature and offset discovery designed to remain resilient across game updates.
- Patches zero bytes of executable game code, never modifies save files, and never hooks `IDXGISwapChain::Present`.
- Fully compatible with DX12, HDR, ultrawide monitors, ReShade, RenoDX, NVIDIA DLSS Frame Generation, and sibling plugins (`Nax-AutoLoot`, `Nax-QuestHelper`, `Nax-HDRFix`, `Nax-SpouseJobs`).
- **Do not run simultaneously with other loading-screen or startup accelerator mods** to avoid conflicting engine writes or broken loading transitions.
- Diagnostic logs are written to `bin64\NaxFlow.log`.

## Uninstall

Remove `NaxFlow.asi`, `NaxFlow.ini`, `NaxFlow.log`, and `mfplat.dll` from `bin64\`. If you have no other ASI mods installed, you can also remove `winmm.dll`.

## Changelog

### v1.6.1
- Updated for Crimson Desert `v1.0.0.3999`: replaced the volatile packet-ID `g_client_net` signature with a packet-ID-independent signature, updated the `Stage21_SeqWait`, `Stage22_PsoHoldFloat`, `Stage16_Terrain`, and `ResourceLoader::vftable` AOB patterns for the new build, and updated `LoadingManager` (`+0x08` struct shift: state `+0x254`, destination coordinates `+0x248/+0x24C/+0x250`, flags `+0x259`, sequence phase/handle `+0x268/+0x26C`, terrain manager `+0x188`, `isTerrainReady` vtable slot `+0x288`, `SequenceManager` `+0x1F0`, PSO manager `+0x218`, map ID `+0x220`, blocking actors `+0x130`, sync holder `+0x1B8`) to derive companion offsets dynamically from the AOB-verified loading state offset.

### v1.6.0
- Added the zero-DX12-hook **Area Artwork Loading Cover** (`LoadingArtworkCover=1`, toggleable live in `F2` under Loading UI): displays a fullscreen dark codex cover during loading screens with the current or destination area's native `512x512` Knowledge illustration, localized area title, lore blurb, and `Nax-Flow` stage progress bar, hiding the 20x fast-forwarded 3D loading animation cleanly with zero load-time overhead.
- Reads UI artwork directly from the user's own local `0012\0.pamt` and `.paz` archives at runtime using a bounds-checked `.pamt` trie parser, LZ4 block decompressor, DXT1/DXT5 DDS decoder, WIC PNG fallback (`splashscreen_0` on initial boot), and a bounded 8-image LRU cache.
- Pushes loading-start and loading-end transitions immediately to the overlay (0 ms hide delay) and automatically hides the fullscreen cover if the game is minimized or loses foreground focus.

### v1.5.1
- Expanded `LoadStreamingMultiplier` to `1x..64x` (default `16x`, overlay pills `4x / 8x / 16x / 32x / 64x`) and added temporary loading-screen scaling for the engine's secondary per-frame texture streaming upload batch caps (clamped safely to `<= 512`, never `0xFFFFFFFF`, with automatic exact restoration on load completion, disable, or shutdown) to speed up character-switch, fast-travel, and town/POI streaming stages (`st13` and `st17`).
- Added Stage 13 sub-gate diagnostic logging (`ClientSyncSceneObjectManager` state and pending actor count when Stage 13 exceeds 1 second) in `NaxFlow.log`.

### v1.5.0
- Standardized the release branding, plugin binary (`NaxFlow.asi`), configuration (`NaxFlow.ini`), and log (`NaxFlow.log`) under **Nax-Flow**.

### v1.4.3
- Replaced the loading-state and worker-limit AOB signatures with independent patterns and removed unused legacy save/title signatures as well as the experimental disabled-by-default render-pass toggle.
- Standardized the `NaxFlow.ini` configuration schema (`SuppressSplashWindow`, `PreloadArchiveHeaders`, `PreloadCapMB`, `WorkerThreadLimit`, `SkipPostLoadSequenceWait`, `LoadStreamingMultiplier`, `UnthrottledActorLogin`, `PlayReadyChime`, `FlashTaskbarOnReady`), aligned the streaming multiplier clamp to `1x..32x`, and updated `WorkerThreadLimit=auto` to scale cleanly as half of logical CPU threads (clamped to `6..12` on 12+ thread CPUs).

### v1.4.2
- Fixed terrain texture unloading and low-LOD contour artifacts during two-pass loading screens by restricting `SkipPhaseWaits` to post-load Stage 21 (preserving Stage 4 and Stage 10 so terrain streaming-origin relocation never fires while the 3D loading sequence is still visible) and scaling numeric streaming budgets cleanly without clearing the engine's texture or static-mesh budget enable flags.
- Extended `FastLoadingSequence` (`Sequencer::_playSpeed`) to accelerate Stage 4 (`seq_phase < 1`) and Stage 10 (`seq_phase < 2`) loading sequences legitimately in addition to Stage 22, shortening the cliffside sitting, standing, and portal transitions to under a second without exposing unloaded terrain.

### v1.4.1
- Made the `F2` Dark-Mode overlay resizable from any edge or corner (with a bottom-right resize grip and preserved dimensions across hide/show) and added a visible interactive scrollbar when content exceeds the window height.
- Removed the disabled `Auto-Continue Latest Save` placeholder toggle and `Save Slot` row from the `STARTUP` card and tightened card spacing across the overlay.
- Fixed Win32 `DrawTextW` ampersand rendering (`DT_NOPREFIX`), widened label columns to prevent text clipping, and completed the German localization across live status diagnostics, toggle chips, hotkey prompts, and status toasts.

### v1.4.0
- Added zero-patch Dialogue and Cutscene Fast-Forward Boost (`FastDialogueForward=1`, `DialogueFastForwardSpeed=8`), speeding up the game's native hold Fast-Forward button from vanilla `2.0x` to a configurable `4x` through `20x` (default `8x`).
- Added a dedicated Dialogue & Cutscene Fast-Forward card with a live toggle and `4x / 6x / 8x / 12x / 16x / 20x` speed pills in the `F2` Dark-Mode overlay (English and German), plus live `Dialogue FF` status in the header card.
- Enforced automatic vanilla restoration outside dialogues and cutscenes, including normal gameplay, Pause/Settings/Map menus (even if the hold flag stays active), loading screens, and shutdown, with live pointer and value verification before restoring so game settings files are never modified.
- Added multi-key modifier chord support (`Ctrl`/`Alt`/`Shift` + key or Mouse 3/4/5) for overlay hotkeys.

### v1.3.0
- Added zero-patch Stage 22 loading sequence acceleration (`FastLoadingSequence=1`, default `20x`) via cross-verified `SequenceManager` and `Sequencer::_playSpeed` once pending PSOs and blocking actors finish, reducing Continue save load times significantly while keeping in-game cutscenes untouched.
- Added strict `map_id == 0` gating to the opt-in experimental `SkipPass1TerrainWait` option so Pass 2 and fast travel always build full native terrain collision.

### v1.2.0
- Added zero-patch Stage 22 PSO progress-bar hold reduction (`FastPsoHold=1`), lowering the 2.0-second minimum hold timer to `0.05` seconds during loads and restoring the exact original afterward.
- Added opt-in experimental Pass 1 terrain-wait skipping (`SkipPass1TerrainWait=0` by default) and per-pass (`Pass 1` / `Pass 2`) stage timing diagnostics in `NaxFlow.log`.

### v1.1.0
- Added the zero-patch System32 `mfplat.dll` Media Foundation proxy (`SkipStartupCinematics=1`) that replaces unskippable boot logo videos with a 1-frame blank MP4 and disarms automatically before save loads.
- Added loading-screen sequence animation wait skipping at stages `4`, `10`, and `21` (`SkipPhaseWaits=1`) and a loading stage duration profiler.

### v1.0.0
- Initial zero-patch release of `Nax-Flow` with early `TaskManager` worker scaling, background `AssetPrewarm`, Win32 launcher splash hiding, temporary loading-screen streaming budget and actor-login boosts, and the `F2` Dark-Mode overlay (EN/DE).

## License

Licensed under the **Nax Source-Available License 1.1**. See [LICENSE](./LICENSE) and [THIRD-PARTY-NOTICES.txt](./THIRD-PARTY-NOTICES.txt).

---

# Nax-Flow (Deutsch)

`Nax-Flow` ist ein natives Windows-x64-ASI-Plugin mit einem schlanken System32-`mfplat.dll`-Proxy für **Crimson Desert**. Es überspringt nicht überspringbare Start-Logos, verkürzt Speicherstand- und Schnellreise-Ladebildschirme und beschleunigt die spielinterne Vorspul-Taste in NPC-Dialogen und Zwischensequenzen komplett ohne Code-Patching, ohne GPU-/Present-Hooks und mit automatischer Wiederherstellung aller Engine-Werte außerhalb von Ladebildschirmen und Dialogen.

## Funktionen

- **Start-Logos überspringen (`SkipStartupCinematics=1`):** Der mitgelieferte `mfplat.dll`-Proxy leitet alle 234 System32-Media-Foundation-Exporte verzögert weiter und ersetzt nicht überspringbare Firmen- und Engine-Logo-MP4s beim Spielstart durch ein 1-Frame-Leer-MP4 (`2 KB`). Er deaktiviert sich vor dem Laden eines Spielstands oder dem Start eines neuen Spiels automatisch, sodass Zwischensequenzen im Spiel unberührt bleiben.
- **Dialog- & Zwischensequenz-Vorlauf (`FastDialogueForward=1`, `DialogueFastForwardSpeed=8`):** Beschleunigt das Halten der spielinternen Vorspul-Taste in NPC-Dialogen und Zwischensequenzen von Standard `2,0x` auf `4x` bis `20x` (Standard `8x`, live im `F2`-Overlay wählbar). Der Multiplikator greift ausschließlich in Dialog-/Cutscene-Phasen oder beim aktiven Halten und stellt im normalen Gameplay, in Pause-/Einstellungs-/Karten-Menüs, in Ladebildschirmen und beim Beenden automatisch wieder den exakten Standardwert her, sodass deine Spieldateien sauber bleiben.
- **Lade-Wartezeiten entfernen & Stufe-4/10/22-Beschleunigung (`SkipPostLoadSequenceWait=1`, `FastLoadingSequence=1`, `FastPsoHold=1`):** Überspringt Nachlade-Sequenz-Wartezeiten in Ladestufe `21` (Stufen `4` und `10` bleiben erhalten, damit sichtbare Terrain-Texturen niemals entladen werden), beschleunigt Ladesequenzen in den Stufen `4`, `10` und `22` (Standard `20x`) und senkt den 2,0-Sekunden-PSO-Fortschrittsbalken-Timer in Stufe `22` während des Ladens temporär auf `0,05` Sekunden (wird nach Abschluss des Ladens sofort wiederhergestellt).
- **Dynamische Streaming-Budgets, ungebremster Actor-Login & frühe Worker-Skalierung:** Hebt während des Ladens temporär die Streaming-Limits für Static Meshes, Texturen, Textur-Upload-Batches und Actors an (`LoadStreamingMultiplier`, `1x` bis `64x`, Standard `16x`), schließt einloggende Actors pro Frame ab (`UnthrottledActorLogin=1`), skaliert den Worker-Thread-Pool auf Mehrkern-CPUs automatisch (`WorkerThreadLimit=auto`), blendet Launcher-Splash-Fenster sauber über Win32 aus (`SuppressSplashWindow=1`) und lädt Boot-Metadaten, Archivtabellen (`0.pamt`), PSO-Caches sowie `.paz`-Header auf einem Hintergrund-Thread niedriger Priorität vor (`PreloadArchiveHeaders=1`).
- **Regions-Artwork-Ladebildschirm (`LoadingArtworkCover=1`):** Vollbild-Dark-Mode-Kodex-Ladebildschirm ohne DX12-Hook, der die 20x-beschleunigte 3D-Ladesequenz durch die native `512x512`-Wissensillustration der aktuellen oder Ziel-Region samt lokalisiertem Regionsnamen, Lore-Beschreibung und `Nax-Flow`-Fortschrittsbalken ersetzt. Grafiken werden zur Laufzeit direkt aus den eigenen lokalen `.paz`-Archiven gelesen (keine urheberrechtlich geschützten Assets im Download, null Ladezeitverlust, automatisches Ausblenden bei Ladeende, Minimieren oder Alt-Tab).
- **Dark-Mode-Overlay (`F2`, Englisch & Deutsch) & eigene Tastenkürzel:** Drücke im Spiel `F2`, um das Vorlauf-Tempo (`4x`, `6x`, `8x`, `12x`, `16x`, `20x`) anzupassen, Boosts oder den Regions-Artwork-Ladebildschirm live umzuschalten, Live-Diagnosen einzusehen, ein kompaktes Ladefortschritt-Banner, einen Fertig-Signalton (`PlayReadyChime`) oder Taskleisten-Blinken (`FlashTaskbarOnReady`) zu aktivieren und Tastenkürzel auf Einzeltasten, `Strg`/`Alt`/`Umschalt`-Kombinationen oder Maus 3/4/5 zu legen. Änderungen werden atomar in `NaxFlow.ini` mit Live-Hot-Reload gespeichert.

## Installation

1. Lade die **Hauptdatei** herunter, falls du noch keinen ASI-Loader (`winmm.dll`) installiert hast, oder das **ASI-Only**-Paket, wenn bereits eine `winmm.dll` eines anderen Mods vorhanden ist.
2. Entpacke das Archiv in deinen Crimson-Desert-Hauptordner (zum Beispiel `...\steamapps\common\Crimson Desert\`), sodass `NaxFlow.asi`, `NaxFlow.ini` und `mfplat.dll` (sowie `winmm.dll` bei der Hauptdatei) im Ordner `bin64\` neben `CrimsonDesert.exe` liegen.
3. Starte Crimson Desert wie gewohnt über Steam und drücke im Spiel `F2`, um das Vorlauf-Tempo oder Lade-Optionen jederzeit anzupassen.

## Standard-Tastenkürzel

| Taste | Aktion (`NaxFlow.ini`) |
| :--- | :--- |
| `F2` | `Nax-Flow`-Dark-Mode-Overlay öffnen oder schließen (frei belegbar) |
| Unbelegt (`None`) | Hauptschalter zum Pausieren oder Aktivieren aller Boosts (frei belegbar mit Taste, Modifikator-Kombination oder Maus 3/4/5) |

## Kompatibilität & Sicherheit

- Entwickelt für Crimson Desert (Steam x64, DirectX 12) mit dynamischer AOB-Signatur- und Offset-Erkennung, ausgelegt auf Stabilität über Spiel-Updates hinweg.
- Patcht null Bytes im ausführbaren Spielcode, verändert niemals Spielstände und hookt niemals `IDXGISwapChain::Present`.
- Voll kompatibel mit DX12, HDR, Ultrawide-Monitoren, ReShade, RenoDX, NVIDIA DLSS Frame Generation und den Schwester-Plugins (`Nax-AutoLoot`, `Nax-QuestHelper`, `Nax-HDRFix`, `Nax-SpouseJobs`).
- **Nicht gleichzeitig mit anderen Ladebildschirm- oder Spielstart-Beschleuniger-Mods verwenden**, um Konflikte oder fehlerhafte Ladeübergänge zu vermeiden.
- Diagnose-Logs werden nach `bin64\NaxFlow.log` geschrieben.

## Deinstallation

Entferne `NaxFlow.asi`, `NaxFlow.ini`, `NaxFlow.log` und `mfplat.dll` aus `bin64\`. Falls keine anderen ASI-Mods installiert sind, kannst du auch `winmm.dll` entfernen.

## Änderungsprotokoll

### v1.6.1
- Für Crimson Desert `v1.0.0.3999` aktualisiert: Die Paket-ID-abhängige `g_client_net`-Signatur wurde durch ein stabiles paketunabhängiges Muster ersetzt, die AOB-Muster für `Stage21_SeqWait`, `Stage22_PsoHoldFloat`, `Stage16_Terrain` und `ResourceLoader::vftable` wurden an den neuen Build angepasst und alle `LoadingManager`-Offsets (`+0x08`-Verschiebung sowie `isTerrainReady`-Vtable-Slot `+0x288`) werden nun dynamisch aus dem AOB-geprüften Ladestatus-Offset abgeleitet.

### v1.6.0
- **Regions-Artwork-Ladebildschirm** ohne DX12-Hook ergänzt (`LoadingArtworkCover=1`, live im `F2`-Overlay unter Lade-UI umschaltbar): zeigt während Ladebildschirmen eine dunkle Vollbild-Kodex-Ansicht mit der nativen `512x512`-Wissensillustration der aktuellen oder Ziel-Region, lokalisiertem Regionsnamen, Lore-Kurztext und `Nax-Flow`-Fortschrittsbalken und verdeckt so die 20x-beschleunigte 3D-Ladesequenz ohne Ladezeitverlust.
- Liest UI-Grafiken zur Laufzeit direkt aus den lokalen `0012\0.pamt`- und `.paz`-Archiven per grenzgeprüftem `.pamt`-Parser, LZ4-Block-Dekodierer, DXT1/DXT5-DDS-Dekodierer, WIC-PNG-Fallback (`splashscreen_0` beim ersten Spielstart) und begrenztem 8-Bilder-LRU-Cache.
- Überträgt Ladebeginn und Ladeende verzögerungsfrei an das Overlay und blendet den Vollbild-Ladebildschirm beim Minimieren oder Alt-Tab sofort aus.

### v1.5.1
- `LoadStreamingMultiplier` auf `1x..64x` erweitert (Standard `16x`, Overlay-Schaltflächen `4x / 8x / 16x / 32x / 64x`) und temporäre Skalierung der sekundären Textur-Upload-Batch-Limits pro Frame während des Ladens ergänzt (sicher begrenzt auf `<= 512`, niemals `0xFFFFFFFF`, mit automatischer Wiederherstellung), um Charakterwechsel-, Schnellreise- und Stadt-/POI-Ladezeiten (`st13` und `st17`) zu verkürzen.
- Stufe-13-Diagnose-Logging (`ClientSyncSceneObjectManager`-Status und ausstehende Actors ab 1 Sekunde) in `NaxFlow.log` ergänzt.

### v1.5.0
- Projekt, Plugin-Datei (`NaxFlow.asi`), Konfiguration (`NaxFlow.ini`) und Log (`NaxFlow.log`) unter **Nax-Flow** vereinheitlicht.

### v1.4.3
- Lade-Status- und Worker-Limit-Signaturen durch eigenständige AOB-Muster ersetzt sowie ungenutzte Save-/Titel-Signaturen und den experimentellen, standardmäßig deaktivierten Render-Pass-Schalter entfernt.
- Das `NaxFlow.ini`-Konfigurationsschema vereinheitlicht (`SuppressSplashWindow`, `PreloadArchiveHeaders`, `PreloadCapMB`, `WorkerThreadLimit`, `SkipPostLoadSequenceWait`, `LoadStreamingMultiplier`, `UnthrottledActorLogin`, `PlayReadyChime`, `FlashTaskbarOnReady`), das Streaming-Multiplikator-Limit auf `1x..32x` angeglichen und `WorkerThreadLimit=auto` auf saubere Skalierung als Hälfte der logischen CPU-Threads (begrenzt auf `6..12` ab 12 Threads) umgestellt.

### v1.4.2
- Entladene Terrain-Texturen und niedrige LOD-Konturlinien in zweistufigen Ladebildschirmen behoben, indem `SkipPostLoadSequenceWait` auf Nachlade-Stufe `21` beschränkt wurde (Stufen `4` und `10` bleiben erhalten) und Streaming-Budgets sauber numerisch skaliert werden, ohne die Enable-Flags der Engine zu deaktivieren.
- `FastLoadingSequence` (`Sequencer::_playSpeed`) zusätzlich zu Stufe `22` auf Stufe `4` (`seq_phase < 1`) und Stufe `10` (`seq_phase < 2`) erweitert, sodass Klippen-, Aufsteh- und Portal-Übergänge sauber unter einer Sekunde durchlaufen.

### v1.4.1
- Das `F2`-Dark-Mode-Overlay an allen Kanten und Ecken frei skalierbar gemacht (mit Resize-Griff unten rechts und gespeicherter Fenstergröße) sowie eine sichtbare, interaktive Scrollleiste ergänzt.
- Den deaktivierten Auto-Continue-Platzhalter entfernt, `DrawTextW`-Ampersands (`DT_NOPREFIX`) korrigiert, Beschriftungsspalten verbreitert und die deutsche Lokalisierung vervollständigt.

### v1.4.0
- Zero-Patch-Dialog- und Zwischensequenz-Vorlauf-Boost (`FastDialogueForward=1`, `DialogueFastForwardSpeed=8`) hinzugefügt, der die spielinterne Vorspul-Taste von Standard `2,0x` auf `4x` bis `20x` beschleunigt und außerhalb von Dialogen sowie in Menüs automatisch wiederherstellt.
- Eigene Karte für den Dialog-Vorlauf im `F2`-Overlay sowie Unterstützung für Tastenkombinationen mit Modifikatoren (`Strg`/`Alt`/`Umschalt` oder Maus 3/4/5) ergänzt.

### v1.3.0
- Zero-Patch-Beschleunigung der Stufe-22-Ladesequenz (`FastLoadingSequence=1`, Standard `20x`) nach Abschluss von PSOs und blockierenden Actors hinzugefügt und strenge `map_id == 0`-Prüfung für die optionale experimentelle Option `SkipPass1TerrainWait` ergänzt.

### v1.2.0
- Stufe-22-PSO-Timer-Verkürzung (`FastPsoHold=1`, `2,0s -> 0,05s` mit automatischer Wiederherstellung), optionale experimentelle Pass-1-Terrain-Wartezeit-Überspringung (`SkipPass1TerrainWait=0`) und Pass-1-/Pass-2-Stufen-Timing-Diagnose hinzugefügt.

### v1.1.0
- Zero-Patch-System32-`mfplat.dll`-Proxy (`SkipStartupCinematics=1`) zum Überspringen von Start-Logos per 1-Frame-Leer-MP4 sowie Lade-Sequenz-Wartezeit-Überspringung und Stufen-Profiler ergänzt.

### v1.0.0
- Erste Zero-Patch-Version von `Nax-Flow` mit früher Worker-Skalierung, Hintergrund-Preloading, Win32-Splash-Ausblendung, temporären Streaming- und Actor-Login-Boosts sowie dem `F2`-Dark-Mode-Overlay (EN/DE).

## Lizenz

Lizenziert unter der **Nax Source-Available License 1.1**. Siehe [LICENSE](./LICENSE) und [THIRD-PARTY-NOTICES.txt](./THIRD-PARTY-NOTICES.txt).
