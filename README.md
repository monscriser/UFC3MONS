# UFC UNDISPUTED 3 - UFC3MONS RECOMP

<!-- UFC3MONS 1.16.1 -->

**English** · [Português (Brasil)](README.pt-BR.md) · [Español](README.es.md)

### Experimental native PC project for Windows & Linux

> 🎯 **Main focus: the Reborn mod.** UFC3MONS is built first for the community-created **UFC Undisputed Reborn** mod. Reborn gets
> the most testing and the most fixes; the Original game is supported too. Credit for Reborn belongs to its creators.

**UFC3MONS** is an experimental, unofficial native PC project for UFC Undisputed 3 on Windows and Linux. It uses static
recompilation with ReXGlue and, since 1.13, a native Vulkan renderer (based on NativeXRenderer) by default.

> **Version 1.16.1** addresses missing textures on low-memory GPUs and crashes in Reborn 1.2 when starting Bare Knuckle, browsing WBC heavyweights or finishing a fight.
>
> **Version 1.16** is out: **experimental support for UFC Undisputed Reborn 1.2** (all 8 organizations, automatic edition
> detection, PT-BR translation, PGO & STANDARD builds), CAF skin & portrait fixes, controller vibration toggle (#45), Skip Intro
> option, Linux AppImage updater fix, and HD Texture Pack v6.
>
> **Version 1.15.2** is out: choose between two builds of the game in the launcher (PGO or STANDARD), and the shorts no longer
> show through the shirt after the fight in Reborn and Original. Vulkan Legacy left the launcher.
>
> **Version 1.13** is the biggest update since the project started: Vulkan Native renderer, FXAA/SMAA/MSAA, FSR 3.1, DLSS and
> XeSS, Frame Generation, optional HD textures, Career fight loading 42 % faster, a new launcher, save backups and updates inside
> the launcher. It brings together the internal 1.10, 1.11 and 1.12 work.
> [Read the release notes](https://github.com/monscriser/UFC3MONS/releases). Original game files are not included: you need
> your own copy of the game.

[Explore the source](https://github.com/monscriser/UFC3MONS/tree/main/app) · [Releases](https://github.com/monscriser/UFC3MONS/releases) · [Project website](https://monscriser.github.io/UFC3MONS/) · [Report an issue](https://github.com/monscriser/UFC3MONS/issues)

<p align="center">
  <img src="docs/img/1.13/launcher-home.en.jpg" width="49%" alt="UFC3MONS launcher, Home tab">
  <img src="docs/img/1.13/reborn-career-walkout.jpg" width="49%" alt="Reborn Career fight walkout">
</p>
<p align="center">
  <img src="docs/img/1.13/original-fight.jpg" width="49%" alt="Original, fighter introduction before an Exhibition fight">
  <img src="docs/img/1.13/reborn-create-fighter.jpg" width="49%" alt="Reborn, Create a Fighter">
</p>
<p align="center"><sub>Launcher (Windows) · Reborn Career walkout · Original fighter introduction · Reborn Create a Fighter.
Game screenshots: 1.13, Vulkan Native, 1280×720, SMAA.</sub></p>

## What's New in 1.15 — Visual Showcase

<p align="center">
  <img src="docs/img/1.15/reborn-32x9-title-hd.jpg" width="100%" alt="UFC3MONS 1.15 — Reborn 32:9 (3840x1080) HD BC7 title screen">
</p>
<p align="center">
  <img src="docs/img/1.15/reborn-32x9-fight.jpg" width="100%" alt="UFC3MONS 1.15 — Reborn 32:9 (3840x1080) Hor+ native fight view">
</p>
<p align="center">
  <img src="docs/img/1.15/reborn-21x9-fight.jpg" width="49%" alt="UFC3MONS 1.15 — Reborn 21:9 (2520x1080) Hor+ with clean floor shadows">
  <img src="docs/img/1.15/reborn-4x3-fight.jpg" width="49%" alt="UFC3MONS 1.15 — Reborn 4:3 Vert+ with 1:1 fighters and HUD">
</p>
<p align="center">
  <img src="docs/img/1.15/reborn-32x9-select.jpg" width="49%" alt="UFC3MONS 1.15 — Fighter select in 32:9 with seamless red/blue glow and aligned icons">
  <img src="docs/img/1.15/original-32x9-fight.jpg" width="49%" alt="UFC3MONS 1.15 — Original Edition in 32:9 Hor+">
</p>
<p align="center">
  <img src="docs/img/1.15/career-title-prefight.jpg" width="49%" alt="UFC3MONS 1.15 — Career Mode pre-fight championship title card">
  <img src="docs/img/1.15/career-hd-banners-before-after.jpg" width="49%" alt="UFC3MONS 1.15 — HD Texture Pack v5: 89 remastered Career Mode HD textures before and after">
</p>
<p align="center"><sub>1.15 in Vulkan Native: 32:9 HD BC7 title screen · 32:9 Hor+ fight · 21:9 Hor+ &amp; 4:3 Vert+ · 32:9 Fighter Select &amp; Original Edition · Career championship title card &amp; HD Pack v5 textures.</sub></p>

## UFC Undisputed 3 on PC: Quick Overview

| Feature | Status / details |
| --- | --- |
| Windows | Reborn Career and Exhibition playable; Original playable |
| Linux | AppImage that updates itself and keeps its file name; FSR 3.1 and Frame Generation; ROG Ally / Steam Deck |
| Graphics | Vulkan Native; PGO or STANDARD build of the game; **Dynamic Aspect Ratios / Ultrawide *(experimental — report bugs in Issues)*** (Auto, 16:9, 16:10, 21:9, 32:9, 4:3, 5:4, Custom); 540p–2160p; FXAA, SMAA, MSAA; FSR 1/3.1, DLSS, XeSS |
| Frame Generation | AMD FSR 3.1 and NVIDIA DLSS, 30→60 and 60→120, off by default |
| HD textures | Optional **v5 pack (2,905 textures, +89 remastered Career textures)** stored next to the game, downloaded and updated inside the launcher |
| Shaders | Compiled once on the first start, with a progress bar (also from Steam Game Mode on Linux) |
| Saves | Automatic ZIP backup next to the game (keeps 2 latest auto-backups; manual backups never deleted); verified SHA-256 auto-migration; restore from F1 menu |
| Audio | Full commentary, including Bruce Buffer's ring announcements |
| Input | Controller with Xbox, PlayStation or Switch icons, remappable keyboard, mouse on the right stick |
| Editions | Reborn folder, Original (XEX or folder) or ISO, read directly without extracting |
| Launcher | PT-BR / EN / ES; **Portable Mode (`portable.txt`)**; silent Windows & Linux/ROG Ally updates; dark-themed shader window; RecompLauncher (`--prepare` + HMM mods); Add to Steam |
| Achievements | Offline achievements replace the 8 Xbox Live ones; Trophies tab |
| Game content | Required separately; not distributed here |

Every feature works in both Reborn and Original; only the Portuguese translation is Reborn's, since Original has its own.

## Performance

Real measurements; one run per variant unless stated. Desktop: Ryzen 7 5700X, RTX 5060 Ti, Windows 11, Reborn Exhibition at
1280×720 with a warm shader cache.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/1.13/pc-60fps.en.dark.svg">
  <img src="docs/img/1.13/pc-60fps.en.light.svg" alt="1.9 versus 1.13 at 60 FPS: 0.1% low, worst frame and fight loading">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/1.13/pc-native.en.dark.svg">
  <img src="docs/img/1.13/pc-native.en.light.svg" alt="Vulkan Native: GPU use, power, video memory and uncapped FPS against 1.9">
</picture>

Vulkan Native costs about 1 ms more CPU per frame on the game thread and about 1.1 GB more RAM, which is why the minimum
stays at 8 GB.

<details>
<summary><b>ROG Ally and a low-end laptop (GeForce MX130)</b></summary>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/1.13/ally.en.dark.svg">
  <img src="docs/img/1.13/ally.en.light.svg" alt="ROG Ally: average FPS and power by internal resolution, and FPS by TDP">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/1.13/mx130.en.dark.svg">
  <img src="docs/img/1.13/mx130.en.light.svg" alt="GeForce MX130 laptop: average FPS by internal resolution">
</picture>

- **ROG Ally:** 60 FPS from 540p to 1440p internal; native 1080p holds 60 FPS down to 12 W. FSR 3.1 does not save power there:
  on battery use native 1080p or FSR 1.
- **MX130:** use an internal scale of 0.5 to 0.75 and leave FSR and Frame Generation off; the GPU is already at its limit.
</details>

Performance depends on the scene, hardware, driver, settings and shader-cache state. Static recompilation alone does not
guarantee higher performance than an emulator.

## Requirements

| | Minimum | Recommended (60 FPS at 1080p) |
|---|---|---|
| GPU | Vulkan, GeForce MX130 class (2 GB) | ROG Ally (Z1 Extreme) integrated GPU or better; 4 GB with HD textures |
| CPU | x86-64 with SSSE3 and SSE4.1 (SSE4.2 for Reborn on Windows) | Same; **AVX2 is not required** |
| RAM | 8 GB | 8 GB or more |

If the processor lacks a required instruction set, the launcher says so before the game starts.

## What's new

```
1.9  ── back-to-back flyweight fights · shirts by organization · PT-BR accents in Reborn · PRIDE arena wheel
1.10 ── Vulkan Native renderer · six internal resolutions · Native visual fixes · Reborn Exhibition and Career hangs fixed
1.11 ── fight load −42 % · fewer hitches before and during fights · Reborn Career crashes from 1.9 fixed · PGO on game code
1.12 ── shader catalog · thread priorities · HD textures · pause menu crash fixed · Vulkan Native becomes the default
1.13 ── FXAA/SMAA/MSAA · FSR 3.1/DLSS/XeSS · Frame Generation · new launcher · save backups · updates inside the launcher
1.14 ── stability: crash after a few fights fixed · PRIDE post-fight shapes fixed · FPS counter off by default
1.15 ── ultrawide and other aspect ratios (experimental) · Career titles · HD Pack v5 · portable mode · silent Windows updater
1.15.1 ── fixes: Reborn closing at the start of a fight · mouse in the F1 menu · HUD and menus in other aspect ratios · R3 in Career
1.15.2 ── PGO or STANDARD in the launcher · shirts after the fight in Reborn and Original · Vulkan Legacy removed
1.16.1 ── VRAM (#51) · Bare Knuckle · WBC · Reborn 1.2 (#53)
1.16   ── Reborn 1.2 support (experimental) · CAF skin & portrait fixes · vibration toggle (#45) · skip intro · Linux updater fix · HD Pack v6
```

1.10, 1.11 and 1.12 were internal and are published together as 1.13. Detailed changelogs with measurements, and the history
back to the first builds, are in the [Releases](https://github.com/monscriser/UFC3MONS/releases).

## Features

### Launcher
- Tabs: **Home, Graphics, Cheats, Trophies, Mods, Settings, Diagnostics**.
- Game source: **Reborn folder, Original XEX/folder or ISO** (the ISO is read directly); Reborn DLC detected.
- One-click HD texture download with every stage shown; **Add to Steam** creates a shortcut with artwork.
- Checks once on opening for a new UFC3MONS version and a new HD texture pack.
- **Linux:** the AppImage updates from inside the launcher. The new file is tested before it replaces the old one and keeps the
  same name and folder, so Steam shortcuts keep working.
- Remappable keyboard; controller support; mouse on the right stick (on by default).
- Diagnostic ZIP export. **Write logs** is off by default.
- Graphics safety: after a video failure, restore the last working settings, or play once in safe mode.
- Windows updates are checked (SHA-256) and roll back on their own if anything fails.

<p align="center">
  <img src="docs/img/1.13/launcher-graphics.en.jpg" width="49%" alt="Launcher, Graphics tab">
  <img src="docs/img/1.13/launcher-diagnostics.en.jpg" width="49%" alt="Launcher, Diagnostics tab">
</p>

### Graphics, Timing and Performance
- **Vulkan Native** renderer. The previous renderer (Legacy) was removed from the launcher in 1.15.2.
- Internal resolution 540p, 720p, 900p, 1080p, 1440p or 2160p, set separately from the output and the upscaler.
- Anti-aliasing: FXAA, SMAA (on by default), MSAA 2x/4x. Upscalers: FSR 1, FSR 3.1, DLSS, XeSS. Shadow maps 2x/4x.
- Frame Generation (FSR 3.1, DLSS), off by default; the FPS counter (**F6**) tells real frames from generated ones.
- A shader catalog is shipped and compiled once for your GPU on the first start, so nothing goes missing and fights don't hitch.

<details>
<summary>Anti-aliasing compared (4× zoom)</summary>
<p align="center"><img src="docs/img/1.13/antialiasing.en.jpg" width="80%" alt="No AA, FXAA, SMAA, MSAA 2x and MSAA 4x"></p>
</details>

### Saves
- A ZIP backup of the save is made next to the game at every start ("UFC3MONS - Backups de save"); the last 5 are kept.
- **F1 › Diagnostics:** make a backup now or choose one to restore at the next start (the current save is copied first).

### In-game menu (F1)
- **F1**, or Back + Start held for 3 s: pauses the game and the audio; works with mouse, keyboard or controller (LB/RB change tabs).
- Tabs: **Pause** (back, restart, quit), **Graphics** (video and HD textures), **Cheats**, **Trophies**, **Controls** (game language,
  keyboard and controller) and **Diagnostics** (save backups and logs), with the launcher's look.

### Achievements
- The 8 achievements that needed Xbox LIVE are earned offline (Exhibition fights and streaks, tournament, Event Mode, two players).
- In-game notice with picture and sound, in UFC3MONS or Xbox 360 style (both can be turned off).
- **Trophies** tab in the launcher and in F1: progress, Gamerscore, unlock dates, filters and secret achievements.

### Cheats (Career, off by default)
- **Full training rewards (Auto):** AUTO training pays the same as 4 stars in manual training.
- **Maximum technique reward (Auto):** learning or improving a move on AUTO gives 1,000 points and the top reward.
- **Max skill in one session** and **Train every skill at once:** together, a session takes every skill to the game's maximum.
- **Double money:** each Career fight pays double Creds, up to the game's limit. Cheats work with the game open.

### Save Editor (Cheats tab)
- Edit the Career fighter's **Creds**, **22 attributes** ("All at 100"), **actions left** and **record** (W/L/D).
- The launcher signs the save again the way the game does, so the game accepts it.
- The fighter's folder is copied to a backup before every write. Edit with the game closed.

### Button icons
- Xbox, PlayStation, Nintendo Switch or keyboard icons on every game screen (both renderers), in the launcher and in F1.
  **Automatic** follows the controller in use; with the keyboard the icons show your own keys. Switch Pro uses Nintendo's A/B, X/Y order.

### Reborn
- Exhibition no longer hangs on the blue corner fighter; Career hang and two Career crashes from 1.9 fixed.
- Created fighters' pre-fight card shows hometown, three strengths and record numbers, updated after every fight.
- Menus with a font that has real accented letters; 5,373 texts reviewed against the official UFC Brasil terms.
- Shirts for all **342** fighter models, by organization.
- Original game files are never modified; compatible copies are created on first start.
- DLC fighters are back on the Exhibition roster.

## Original and Reborn Compatibility

| Configuration | Current development status |
| --- | --- |
| Reborn | Career and Exhibition playable on Windows and Linux |
| Original | Playable from XEX/folder or ISO; created fighters (CAF) save correctly |
| Both | DLC supported. Wider gameplay, save, controller and hardware testing is still welcome |

## Getting Started

### For Players
1. Download the Windows zip or the Linux AppImage from [Releases](https://github.com/monscriser/UFC3MONS/releases) and check
   its SHA-256 against the release notes.
2. Open the launcher and point it to **your own** game: Reborn folder, Original XEX/folder or ISO.
3. Optional: download the HD textures, pick resolution, anti-aliasing and upscaler, or use **Add to Steam**.
4. Press **PLAY**. The first start compiles the shaders once, with a progress bar.

GitHub's **Download ZIP** button downloads source code, not a playable game. No game data, DLC or saves are included.

### For Developers
1. Read [dependencies and build limitations](docs/DEPENDENCIAS.md).
2. Use `app/common/` for the current launcher and integration sources.
3. Review `sdk-modified/` for the GPU and runtime changes.
4. Treat `scripts/` as records of the original environment, not portable build commands.

A clean build still requires a compatible SDK, code generated from your own game copy and other local dependencies.

## Repository Layout

| Path | Contents |
| --- | --- |
| `app/common/` | Shared integration and launcher sources |
| `app/variants/` | Platform- and edition-specific integration files |
| `app/fixes/` | Input/presentation fixes and optional diagnostic samplers |
| `sdk-modified/` | GPU/runtime modifications and support headers |
| `renderer/nxr-ufc3/` | Vulkan Native renderer (NativeXRenderer, MIT) as shipped in 1.15.2; changes in `docs/decisions.md` |
| `scripts/` | Patch, build, packaging and measurement scripts (local paths) |
| `docs/` | Development state, dependencies, release notes, screenshots and charts |
| `LICENSES/` | Included third-party licenses |
| `index.html` | Standalone project page for GitHub Pages |

## Known Limitations

- Below 30 FPS the action still slows down (between 60 and 30 FPS the speed stays normal).
- Some menus, videos (Bink) and loading screens run at 30 FPS or drop briefly.
- On the ROG Ally, one 60–120 ms pause when the fighters walk in (in the game's own code) keeps the 1 % low near 45 FPS.
- Exclusive fullscreen has not been tested on a real screen; borderless fullscreen is the tested mode.
- Spanish is available in the launcher and the documentation, not inside the game.
- Historical recipes reuse local objects and precompiled headers. Portable, reproducible builds are pending.
- Generated game code and `ufc_offline_memory.h` are deliberately excluded from the sources.

## Reporting Issues and Contributing

Open an [issue](https://github.com/monscriser/UFC3MONS/issues) and include the version (for example 1.15.2), Original/Reborn
edition, build (PGO or STANDARD), operating system, CPU, GPU, driver, scene, game mode, reproduction steps and display
settings. The **Diagnostics** tab exports a ZIP with the logs; turn on **Write logs** first, play, then export it. Screenshots are
useful when private information is removed.

Do not upload game files, DLC, generated game code or personal saves to public issues.

## Support My Work

If you would like to support my work as an independent developer, you can do so on [Patreon](https://www.patreon.com/monscriser). Support is entirely optional: every release stays free and identical for everyone, and no game files are ever offered.

## Credits and Licensing

Thanks to the people and projects whose work and ideas shaped this project:
- [ReXGlue](https://github.com/rexglue/rexglue-sdk) and [Xenia](https://xenia.jp/): static recompilation and compatibility base.
- [NativeXRenderer](https://github.com/ElGuslml/NativeXRenderer) (ElGuslml): base of the Vulkan Native renderer. [DiligentCore](https://github.com/DiligentGraphics/DiligentCore): graphics layer.
- [WWE SVR 2010 RECOMP](https://github.com/nefariousjosiah/WWE-SVR2010-RECOMP) (nefariousjosiah): ideas for faster fight loading and CPU work.
- [UFC3ReX](https://github.com/360recomper/UFC3ReX) (360recomper): ideas behind several fixes. We studied how each problem was
  explained and wrote our own implementation; no UFC3ReX code is included.
- [UFC3MONS-Cheat-Table](https://github.com/Tostika/UFC3MONS-Cheat-Table) (Tostika): an important reference for the Cheats tab.
- [SpartanPort](https://github.com/FelipePrado0/SpartanPort): reference for the new launcher layout. [SavageWindRecomp](https://github.com/Revivedx/SavageWindRecomp) (Revivedx): the idea for the AppImage update that
  keeps the file name. Earlier [HydroThunderPORT](https://github.com/monscriser/HydroThunderPORT) performance work informed several optimizations.
- Adapted fixes from [skullburglar](https://github.com/nlwstein/skullburglar) (nlwstein), [RecompiledHaloReach](https://github.com/Dyotson/RecompiledHaloReach) (Dyotson), [pgr4-native](https://github.com/shaunsingh/pgr4-native) (shaunsingh), [Xenia
  Canary](https://github.com/xenia-canary/xenia-canary) and [Xenia Edge](https://github.com/has207/xenia-edge).
- [AMD FidelityFX (FSR 1, FSR 3.1, Frame Generation, CAS)](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK), [NVIDIA DLSS](https://github.com/NVIDIA/DLSS) and [NIS](https://github.com/NVIDIAGameWorks/NVIDIAImageScaling), [Intel XeSS](https://github.com/intel/xess), [SMAA](https://github.com/iryoku/smaa), [FXAA](https://docs.nvidia.com/gameworks/content/gameworkslibrary/graphicssamples/opengl_samples/fxaa.htm),
  [Upscayl](https://github.com/upscayl/upscayl) (HD textures), [Dear ImGui](https://github.com/ocornut/imgui), [RenderDoc](https://renderdoc.org/) and the [Barlow](https://github.com/jpt/barlow) font.
- [XERJ](https://xerj.org/): local code search used during development.
- The [UFC Undisputed Reborn](https://discord.com/servers/undisputed-reborn-1444050108072333516) team, whose mod is the main focus of UFC3MONS.

Own code uses [MIT](LICENSE). ReXGlue/Xenia-derived files retain BSD licensing; every third-party component keeps its own license.
See [third-party notices](THIRD_PARTY_NOTICES.md) and [LICENSES](LICENSES/).

UFC3MONS is an unofficial community project, not affiliated with or endorsed by the original game's developers, publishers
or trademark owners. UFC Undisputed 3 names, artwork and content belong to their respective rights holders. This repository
grants no license to those materials.
