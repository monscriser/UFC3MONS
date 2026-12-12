# UFC3MONS 1.13

Click your language to open · Clique no idioma para abrir · Haz clic en tu idioma para abrir

<details open>
<summary><b>English</b></summary>

UFC3MONS 1.13 is the biggest update since the project started. It brings a native Vulkan renderer, new anti-aliasing and upscaling options, optional HD textures, faster fight loading, a new launcher, automatic save backups and a long list of fixes for Reborn and Original, on Windows and Linux. It includes all the internal work of 1.10, 1.11 and 1.12.

Original game files are not included: you need your own copy of the game.

Every feature works in both editions, Reborn and Original. The Portuguese translation is Reborn's only, since Original already has its own.

<p align="center">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/launcher-home.en.jpg" width="49%" alt="UFC3MONS launcher, Home tab">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/reborn-career-walkout.jpg" width="49%" alt="Reborn Career fight walkout">
</p>
<p align="center"><sub>Left: the new launcher (Windows). Right: Reborn, Career walkout. Vulkan Native, 1280×720, SMAA.</sub></p>

### Highlights

- **Vulkan Native renderer by default**, with internal resolutions from 540p to 2160p. The previous renderer (Legacy) is still in the launcher.
- **FXAA, SMAA and MSAA**, **AMD FSR 1 and 3.1, NVIDIA DLSS and Intel XeSS**, and **Frame Generation** (FSR 3.1 and DLSS, off by default).
- **Optional HD textures**: 2,782 textures, downloaded and installed by the launcher.
- **Faster and smoother fights**: Career fight loading 42 % faster; fewer and shorter hitches.
- **Shaders are compiled once, on the first start**, with a progress bar. On Linux this also works from Steam Game Mode.
- **Save backups**: a ZIP of your save is made next to the game at every start, and a backup can be restored from the in-game menu (F1).
- **In-game menu (F1)**, **offline achievements**, **Cheats with a Career Save Editor** and **Xbox, PlayStation, Switch or keyboard button icons** in the game.
- **Updates inside the launcher**: it checks once on opening for a new UFC3MONS version and a new HD texture pack. On Linux the AppImage updates itself and keeps the same file name, so your Steam shortcut keeps working.

### Measured results

Numbers below are real measurements, one run per variant unless stated. Performance depends on the scene, hardware, driver, settings and shader-cache state.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/pc-60fps.en.dark.svg">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/pc-60fps.en.light.svg" alt="1.9 versus 1.13 at 60 FPS: 0.1% low, worst frame and fight loading">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/pc-native.en.dark.svg">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/pc-native.en.light.svg" alt="Vulkan Native: GPU use, power, video memory and uncapped FPS against 1.9">
</picture>

The cost of Vulkan Native on this PC: about 1 ms more CPU per frame on the game thread (2.7 ms out of a 16.7 ms frame) and about 1.1 GB more RAM.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/career-load.en.dark.svg">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/career-load.en.light.svg" alt="Career fight loading: 10.04 s in 1.9, 5.87 s in 1.13">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/ally.en.dark.svg">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/ally.en.light.svg" alt="ROG Ally: average FPS and power by internal resolution, and FPS by TDP">
</picture>

On the ROG Ally, the 1 % low stays around 45 FPS because of one pause of 60 to 120 ms when the fighters walk in. That pause is in the game's own code. FSR 3.1 does not save power there: on battery, use native 1080p or FSR 1. Frame Generation 60→120 holds 59.7 game FPS (about 119 on screen) at scale 1.0 on the 120 Hz screen.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/mx130.en.dark.svg">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/mx130.en.light.svg" alt="GeForce MX130 laptop: average FPS by internal resolution">
</picture>

On a weak GPU such as the MX130, use an internal scale of 0.5 to 0.75 and leave FSR and Frame Generation off: there the GPU is already at its limit, so they add cost without gaining frames.

### What's new

#### Vulkan Native renderer (new default)

- A native Vulkan renderer, based on NativeXRenderer, replaces the emulated graphics path by default. Legacy stays in the launcher. If you had Legacy saved, you are moved to Native once, with a notice.
- Six internal resolutions: 540p, 720p, 900p, 1080p, 1440p and 2160p, set separately from the output and the upscaler.
- Fixed in Native: the arena floor shadow and the fighters' light on the canvas, stable skin lighting, created fighters (CAF) and their textures in Career, Tale of the Tape flags, the Original HUD, black scenery in close-ups and some fight cameras, canvas blotches on AMD/RADV, and fighters missing on character select with FSR.

#### Image quality and upscaling

- Anti-aliasing: FXAA, SMAA (on by default) and MSAA 2x/4x. Fighters on character select also get SMAA, so their outline is no longer jagged.
- Upscalers: AMD FSR 1 and FSR 3.1, NVIDIA DLSS and DLAA, Intel XeSS.
- Frame Generation: AMD FSR 3.1 and NVIDIA DLSS, off by default: 30→60 and 60→120.
- 2x and 4x shadow maps, anisotropic filtering with generated mipmaps, and octagon logos that no longer shimmer at a distance.

<details>
<summary>Anti-aliasing compared (4× zoom)</summary>
<p align="center"><img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/antialiasing.en.jpg" width="80%" alt="No AA, FXAA, SMAA, MSAA 2x and MSAA 4x on shoulder, hair and glove"></p>
</details>

#### HD textures (optional)

- 2,782 textures upscaled with Upscayl and checked one by one. The launcher downloads, verifies and installs them in one click, showing each stage (download, extraction, cleanup).
- The launcher notices when a new texture pack is published and offers the update.
- Covers logos, arenas (including PRIDE's ring and the second UFC mat), banners, walls, clothing, medals, icons, faces and flags, plus the game's normal maps in HD.

#### Shaders and first start

- A shader catalog is shipped. On the first start the game compiles it once for your GPU, with a progress bar, in Legacy and in Native. After that no object goes missing and there are no compile hitches during fights.
- On Linux, starting from Steam Game Mode shows the same progress window before the game opens.

#### Performance and loading

- Career fight loading at 60 FPS is 42 % faster, and the loading screen still runs at the right speed.
- PGO on the game code: less CPU on the game thread in menus and fights.
- Fewer hitches before and during fights.
- Linux: a black screen of about 10 seconds when Reborn started is gone.

#### Saves

- At every start, a ZIP backup of your save is made in a folder next to the game ("UFC3MONS - Backups de save"). The last 5 are kept.
- In the in-game menu (F1 › Diagnostics) you can make a backup now or pick one to restore. The restore happens the next time the game starts, after a safety copy of the current save.

#### In-game menu (F1)

- Press **F1**, or hold Back + Start for 3 seconds on the controller. The game and its audio pause, and the menu works with the mouse, the keyboard or the controller (LB/RB change tabs).
- **Pause:** back to the game, restart or quit (with a confirmation).
- **Graphics:** video options and the HD textures switch, without leaving the game.
- **Cheats** and **Trophies:** the same as in the launcher.
- **Controls:** game language and keyboard/controller mapping.
- **Diagnostics:** save backups (make one now, or restore one at the next start) and the log switch.
- Same look and fonts as the launcher. Some changes apply the next time the game opens, and the menu says which.

#### Achievements

- The 8 achievements that needed Xbox LIVE are now earned offline, for example: play 10 Exhibition fights, beat the CPU for the first time, win 10 in a row, win a tournament, fight in your own event in Event Mode, play a two-player fight.
- An in-game notice with picture and sound when one unlocks, in UFC3MONS style or Xbox 360 style. Notice and sound can be turned off.
- Trophies tab in the launcher and in F1: progress and Gamerscore (G), filters for all, unlocked and remaining, unlock dates, and secret achievements hidden until earned.

#### Cheats (Career, off by default)

- **Full training rewards (Auto):** AUTO training pays the same as 4 stars in manual training.
- **Maximum technique reward (Auto):** learning or improving a move on AUTO gives 1,000 points and the top reward.
- **Max skill in one session** and **Train every skill at once**: together, a session takes every skill to the game's maximum.
- **Double money:** each Career fight pays double Creds, up to the game's limit.
- They work with the game open, from the next fight or training session.
#### Save Editor (Cheats tab)

- Change the Career fighter's **Creds**, the **22 attributes** (with "All at 100"), the **actions left** and the **record** (wins, losses, draws). The game works out the ranking from the record.
- The launcher signs the save again the way the game does, so the game accepts it.
- Before writing, it copies the fighter's folder to a backup.
- A save whose signature is already broken is not edited, and "Check saves" tests every save file.
- Edit with the game closed.

#### Button icons

- Xbox, PlayStation, Nintendo Switch or keyboard icons on every game screen, in both renderers, in the launcher and in F1. **Automatic** follows the controller in use.
- With the keyboard, the icons show the keys you chose. A Switch Pro Controller uses Nintendo's A/B and X/Y order, moves included.

#### New launcher

- New layout in Portuguese, English and Spanish; it opens in the system language.
- Tabs: Home, Graphics, Cheats, Trophies, Mods, Settings and Diagnostics. Diagnostics exports a ZIP with the logs.
- Original as a folder, XEX or straight from the ISO; Reborn DLC detected; install status shown.
- Checks once on opening for a new UFC3MONS version and a new HD texture pack, and marks the button when there is one.
- Linux: the AppImage updates from inside the launcher, with a progress bar. The new file is tested once before it replaces the old one, and it keeps the same name and folder, so Steam shortcuts keep working. The old copy is removed after the new version opens.
- Add to Steam with artwork. A RecompLauncher profile is included, with all the game options.
- First-start setup inside the launcher: choose the game and the DLC, with a visual keyboard and controller mapper.
- Windows: the update is downloaded, checked (SHA-256) and installed with automatic rollback if anything fails.
- Graphics safety: if a video setting fails, the launcher offers to restore the last working settings, switch to Legacy or play once in safe mode (windowed Legacy at 720p). A button reports a black screen from the last session.
- The launcher and the F1 menu share the same settings file, so a change in one shows in the other.
- The window fits small screens such as the ROG Ally's and stays above the Linux taskbar.
- Controller: mouse on the right stick, on by default. The FPS counter (F6) tells real frames from generated ones.

#### Gameplay and fixes

- Mods tab: add, turn off or remove community files without changing the game folder.
- Reborn: Exhibition no longer hangs on the blue corner fighter; Career hang fixed (issue #29); two Career crashes from 1.9 fixed (issue #31); CARTEL background and striped banner on the Tale of the Tape fixed; PRIDE with its own arena, referee and health bars.
- Reborn created fighters: the pre-fight card shows the hometown, the fighter's three strengths and record numbers (for example knockout wins and first-round wins), updated after every fight.
- Reborn: the shorts' waistband no longer shows through some shirts.
- Vulkan Native with MSAA: the skin layers the game paints on every fighter are drawn again, so the walkout and result screens no longer show stretched polygons.
- Vulkan Native above 720p: a created fighter's skin, muscles, tattoos, shorts and logos come out whole instead of in misaligned blocks.
- Vulkan Native with MSAA: fighters' ears and outlines no longer get a bright rim.
- Vulkan Native: a hand resting on the shorts' waistband stays in front of it, with every finger showing.
- Round clock and footer ticker at the right speed; walkouts, intros and replays at 60 FPS at the original speed.
- Pause menu crash fixed.
- Reborn DLC fighters are back on the Exhibition roster.
- Original: a created fighter's photo is saved intact with Vulkan Native.
- The FPS limit no longer turns off in the team training menu.
- Windows: DLC in long folder paths and ISO files with accented names now load.

#### Portuguese (Brazil)

- Reborn menus use a font with real accented letters.
- 5,373 Reborn texts reviewed against the official UFC Brasil terms: weight classes, referee, Career news, magazines, awards, units (kg, cm), fighter facts and PRIDE.

### Requirements

| | Minimum | Recommended (60 FPS at 1080p) |
|---|---|---|
| GPU | Vulkan, GeForce MX130 class (2 GB) | ROG Ally (Z1 Extreme) integrated GPU or better; 4 GB with HD textures |
| CPU | x86-64 with SSSE3 and SSE4.1 (SSE4.2 for Reborn on Windows), Core i5 8th gen class | Same; **AVX2 is not required** |
| RAM | 8 GB | 8 GB or more |
| Settings | Internal scale 0.5–0.75, no FSR, no Frame Generation (about 30–50 FPS) | Native 1080p; on handhelds 12–15 W, FSR 1 on battery |

If the processor lacks a required instruction set, the launcher says so before the game starts. Below the minimum there are no measurements.

### Known limitations

- On the ROG Ally, one pause of 60 to 120 ms when the fighters walk in keeps the 1 % low near 45 FPS. It is in the game's own code.
- Below 30 FPS the action slows down (between 60 and 30 FPS the speed stays normal).
- Exclusive fullscreen has not been tested on a real screen; borderless fullscreen is the tested mode.
- The tournament, two-player and Event mode achievements have not been confirmed in a real playthrough yet.
- Spanish is available in the launcher and the documentation, not inside the game.

### Project history

```
P7 – P14  ── constant-buffer cache · shirts for all 342 Reborn models · first launcher (PT/EN/ES) · AMD FSR 1 · cheats
BETA 1.0  ── no slow motion from 60 to 30 FPS · Mods tab · optional shader pre-compile · texture filtering
BETA 1.1  ── direct texture loading · VSync option · RenderDoc overlay fix on Linux
BETA 1.2  ── −28 % GPU per frame · blood fix at 2× and above · Original created-fighter shirt and hat fixed
BETA 1.3  ── Original: scaled copies no longer read back (3×: ~30 → 59 FPS) · no FPS decline in long fights
BETA 1.4  ── Linux, Original: no more multi-second freezes on scene changes
BETA 1.5  ── less CPU per draw · Reborn crash fix
BETA 1.6  ── safer GPU readback for created fighters · experimental Auto reward for Career techniques
BETA 1.7  ── 60 FPS walkouts and intros at original speed · created fighter on select in ~1.5 s
BETA 1.8  ── no black created fighters on AMD · true 60 FPS pre-fight presentation · PGO
1.9       ── back-to-back flyweight fights · shirts by organization · PT-BR accents in Reborn · PRIDE arena wheel
1.10 *    ── Vulkan Native renderer · six internal resolutions · Reborn Exhibition and Career hangs fixed
1.11 *    ── fight load −42 % · fewer hitches · Reborn Career crashes from 1.9 fixed · PGO on the game code
1.12 *    ── shader catalog · thread priorities · HD textures · pause menu crash fixed · Vulkan Native by default
1.13      ── FXAA/SMAA/MSAA · FSR 3.1/DLSS/XeSS · Frame Generation · new launcher · save backups · in-launcher updates
```
<sub>* internal versions, published together as 1.13.</sub>

### How the numbers were measured

- **PC:** Ryzen 7 5700X, RTX 5060 Ti, 32 GB, Windows 11. Reborn Exhibition, CPU vs CPU, Portuguese, 1280×720, warm shader cache, two fights per variant (mean shown). Uncapped: fight 1 only. 1.13 build: release candidate.
- **Career loading:** same PC, Reborn Career at 60 FPS.
- **ROG Ally:** Z1 Extreme, CachyOS with RADV, 20 W unless stated, 90 s fights, 60 FPS cap, vsync off.
- **MX130 laptop:** Core i5-8265U, 8 GB, GeForce MX130 2 GB, hard disk, Linux Mint 22.3, NVIDIA 535, 90 s fights with the shader cache already built.

### Credits

Thanks to the people and projects whose work and ideas shaped this release:
- [ReXGlue](https://github.com/rexglue/rexglue-sdk) and [Xenia](https://xenia.jp/): static recompilation and compatibility base.
- [NativeXRenderer](https://github.com/ElGuslml/NativeXRenderer) (ElGuslml): base of the Vulkan Native renderer. [DiligentCore](https://github.com/DiligentGraphics/DiligentCore): graphics layer.
- [WWE SVR 2010 RECOMP](https://github.com/nefariousjosiah/WWE-SVR2010-RECOMP) (nefariousjosiah): ideas for faster fight loading and CPU work.
- [UFC3ReX](https://github.com/360recomper/UFC3ReX) (360recomper): ideas behind earlier fixes; we wrote our own code.
- [UFC3MONS-Cheat-Table](https://github.com/Tostika/UFC3MONS-Cheat-Table) (Tostika): an important reference for the Cheats tab.
- [SpartanPort](https://github.com/FelipePrado0/SpartanPort): reference for the new launcher layout. [SavageWindRecomp](https://github.com/Revivedx/SavageWindRecomp) (Revivedx): the idea for the AppImage update that keeps the file name.
- [AMD FidelityFX (FSR 1, FSR 3.1, Frame Generation)](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK), [NVIDIA DLSS](https://github.com/NVIDIA/DLSS), [Intel XeSS](https://github.com/intel/xess), [SMAA](https://github.com/iryoku/smaa) and [FXAA](https://docs.nvidia.com/gameworks/content/gameworkslibrary/graphicssamples/opengl_samples/fxaa.htm).
- [Upscayl](https://github.com/upscayl/upscayl): HD textures. [Dear ImGui](https://github.com/ocornut/imgui): launcher and in-game menu. [Barlow](https://github.com/jpt/barlow) font.
- [XERJ](https://xerj.org/): local code search that let the AI work read only what it needed, saving a lot of tokens during development.
- The [UFC Undisputed Reborn](https://discord.com/servers/undisputed-reborn-1444050108072333516) team, whose mod is the main focus of UFC3MONS.
- Adapted fixes, with their licenses in `THIRD_PARTY_NOTICES.md`: [skullburglar](https://github.com/nlwstein/skullburglar) (nlwstein), [RecompiledHaloReach](https://github.com/Dyotson/RecompiledHaloReach) (Dyotson), [pgr4-native](https://github.com/shaunsingh/pgr4-native) (shaunsingh), [Xenia Canary](https://github.com/xenia-canary/xenia-canary) and [Xenia Edge](https://github.com/has207/xenia-edge); [AMD CAS](https://gpuopen.com/fidelityfx-cas/), [NVIDIA NIS](https://github.com/NVIDIAGameWorks/NVIDIAImageScaling) and the [RenderDoc](https://renderdoc.org/) API header.

UFC3MONS is an unofficial community project, not affiliated with or endorsed by the original game's developers, publishers or trademark owners.

### SHA-256

| File | SHA-256 |
|---|---|
| UFC3MONS-1.13-Windows.zip | `67b2924e75a24cd2b4b9817d0d5c8a705449d66a3d35c6de317d3cbaa8b5e0bc` |
| UFC3MONS-1.13-Linux-x86_64.AppImage | `e130f1ef8831de1ed3a6c501a28be5abec6bc416e6fbd8610871e829f1218670` |
| Windows `data/ufc3-launcher-l1.exe` (Reborn) | `52411a4ba6e264300b624953ef69a665f057cd9cf942dc0687527ae7d05fad94` |
| Windows `data/ufc3-original-v48.exe` (Original) | `d00f170f762725e7dc54ac1090907980191d1a04dd8058e564a2f2952b459723` |
| Windows `UFC3.exe` / `Launcher-Config.exe` | `39d54dd5f0a315c39cb71eae5db240676ecdcc3e956ca6fff4b301344662f643` |
| Windows `data/rexgpu-native.dll` | `9178f71f9801c30422fda464b5d7952a01ee3bbeb9cbab417832321bb2361fcb` |
| Windows `data/rexgpu-xenos.dll` | `389c245182623096429adfde5499e63177f1dd803d9e7f68c46650220add9260` |
| Windows `data/librexruntime.dll` | `55e57406813650c3c903b810deea5eb02832cb0f32753fdf6ef5d35f158651dc` |
| Linux `ufc3-launcher-l1` (Reborn) | `de9fa19c13b081a498562010d962836076eeae1a2a761485e186e02c79ccf757` |
| Linux `ufc3-original-v48` (Original) | `d91dc29cadbe5fa528bb217654caa79758af8b7aa780ea9f0f7e991c06edfae3` |
| Linux `UFC3` | `4dde8cef068dcc415be5c994e2bf55417698720b7e1a67814d5a8771fa153d98` |
| Linux `librexgpu-native.so` | `d91e64ba51a1112c1b81a1fe4443e9994355369dd2196b5feed4d218e09f7445` |
| Linux `librexgpu-xenos.so` | `9eadd4d299319f4c8189280d0e19e56f644cea41ab09b809d82ba8017b6c8943` |
| Linux `librexruntime.so` | `9e2554978fdf0bb0e35cb82be26e966737593f1267692a2d02e08528806b3b0e` |

---

*This is the last build of the year. I made it with a lot of care and tried to solve every problem you reported. Thank you for playing and for your patience.*

</details>

<details>
<summary><b>Português (Brasil)</b></summary>

O UFC3MONS 1.13 é a maior atualização desde o começo do projeto. Traz um renderizador Vulkan nativo, novas opções de antisserrilhamento e upscaling, texturas HD opcionais, carregamento mais rápido das lutas, um launcher novo, backup automático do save e uma longa lista de correções no Reborn e no Original, para Windows e Linux. Ela reúne todo o trabalho interno da 1.10, 1.11 e 1.12.

Os arquivos do jogo original não estão incluídos: é preciso ter a sua própria cópia do jogo.

Todas as funções valem nas duas edições, Reborn e Original. Só a tradução para o português é exclusiva do Reborn, porque o Original já tem a sua.

<p align="center">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/launcher-home.pt-BR.jpg" width="49%" alt="Launcher do UFC3MONS, aba Início">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/reborn-news-ptbr.jpg" width="49%" alt="Notícias de MMA da Carreira do Reborn em português">
</p>
<p align="center"><sub>À esquerda: o launcher novo (Windows). À direita: Reborn, notícias da Carreira em português. Vulkan Native, 1280×720, SMAA.</sub></p>

### Destaques

- **Renderizador Vulkan Native como padrão**, com resolução interna de 540p a 2160p. O renderizador anterior (Legacy) continua no launcher.
- **FXAA, SMAA e MSAA**, **AMD FSR 1 e 3.1, NVIDIA DLSS e Intel XeSS**, e **geração de quadros** (FSR 3.1 e DLSS, desligada por padrão).
- **Texturas HD opcionais**: 2.782 texturas, baixadas e instaladas pelo launcher.
- **Lutas mais rápidas e mais fluidas**: carregamento da luta na Carreira 42% mais rápido; travadas menores e menos frequentes.
- **Shaders compilados uma vez, na primeira abertura**, com barra de progresso. No Linux funciona também pelo Modo Jogo da Steam.
- **Backup do save**: a cada abertura um ZIP do save é criado ao lado do jogo, e dá para restaurar um backup pelo menu do jogo (F1).
- **Menu do jogo (F1)**, **conquistas offline**, **Cheats com Save Editor da Carreira** e **ícones de Xbox, PlayStation, Switch ou teclado** no jogo.
- **Atualizações dentro do launcher**: ao abrir, ele confere uma vez se há versão nova do UFC3MONS e pacote novo de texturas HD. No Linux o AppImage se atualiza e mantém o mesmo nome de arquivo, então o atalho da Steam continua funcionando.

### Resultados medidos

Os números abaixo são medições reais, uma rodada por variante salvo indicação. O desempenho depende da cena, do hardware, do driver, das configurações e do cache de shaders.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/pc-60fps.pt-BR.dark.svg">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/pc-60fps.pt-BR.light.svg" alt="1.9 contra 1.13 a 60 FPS: 0,1% low, pior quadro e carregamento da luta">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/pc-native.pt-BR.dark.svg">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/pc-native.pt-BR.light.svg" alt="Vulkan Native: uso da GPU, consumo, memória de vídeo e FPS sem limite contra a 1.9">
</picture>

O custo do Vulkan Native neste PC: cerca de 1 ms a mais de CPU por quadro na thread do jogo (2,7 ms num quadro de 16,7 ms) e cerca de 1,1 GB a mais de RAM.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/career-load.pt-BR.dark.svg">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/career-load.pt-BR.light.svg" alt="Carregamento da luta na Carreira: 10,04 s na 1.9, 5,87 s na 1.13">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/ally.pt-BR.dark.svg">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/ally.pt-BR.light.svg" alt="ROG Ally: FPS médio e energia por resolução interna, e FPS por TDP">
</picture>

No ROG Ally, o 1% low fica perto de 45 FPS por causa de uma única parada de 60 a 120 ms na entrada dos lutadores, no código do próprio jogo. O FSR 3.1 não economiza energia ali: na bateria, use 1080p nativo ou FSR 1. A geração de quadros 60→120 mantém 59,7 FPS do jogo (cerca de 119 na tela) com escala 1,0 na tela de 120 Hz.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/mx130.pt-BR.dark.svg">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/mx130.pt-BR.light.svg" alt="Notebook com GeForce MX130: FPS médio por resolução interna">
</picture>

Numa GPU fraca como a MX130, use escala interna de 0,5 a 0,75 e deixe o FSR e a geração de quadros desligados: ali a GPU já está no limite, então eles só somam custo, sem ganhar quadros.

### Novidades

#### Renderizador Vulkan Native (novo padrão)

- Um renderizador Vulkan nativo, baseado no NativeXRenderer, substitui por padrão o caminho gráfico emulado. O Legacy continua no launcher. Quem tinha o Legacy salvo passa para o Native uma vez, com um aviso.
- Seis resoluções internas: 540p, 720p, 900p, 1080p, 1440p e 2160p, ajustadas à parte da saída e do upscaler.
- Corrigido no Native: sombra do tapete e luz dos lutadores na lona, brilho estável da pele, lutadores criados (CAF) e suas texturas na Carreira, bandeiras do Tale of the Tape, HUD do Original, cenário preto nos closes e em algumas câmeras da luta, manchas na lona em AMD/RADV e lutadores sumindo na seleção com FSR.

#### Qualidade de imagem e upscaling

- Antisserrilhamento: FXAA, SMAA (ligado por padrão) e MSAA 2x/4x. Os lutadores da seleção também recebem SMAA, sem contorno serrilhado.
- Upscalers: AMD FSR 1 e FSR 3.1, NVIDIA DLSS e DLAA, Intel XeSS.
- Geração de quadros: AMD FSR 3.1 e NVIDIA DLSS, desligada por padrão: 30→60 e 60→120.
- Mapas de sombra 2x e 4x, filtragem anisotrópica com mipmaps gerados, e logos do Octógono que não cintilam mais à distância.

<details>
<summary>Antisserrilhamento comparado (zoom de 4×)</summary>
<p align="center"><img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/antialiasing.pt-BR.jpg" width="80%" alt="Sem AA, FXAA, SMAA, MSAA 2x e MSAA 4x no ombro, no cabelo e na luva"></p>
</details>

#### Texturas HD (opcionais)

- 2.782 texturas ampliadas com o Upscayl e conferidas uma a uma. O launcher baixa, confere e instala com um clique, mostrando cada etapa (download, extração e limpeza).
- O launcher percebe quando um pacote novo de texturas é publicado e oferece a atualização.
- Cobre logos, arenas (inclusive o ringue do PRIDE e o segundo tapete do UFC), banners, paredes, roupas, medalhas, ícones, rostos e bandeiras, além dos mapas de normais do jogo em HD.

#### Shaders e primeira abertura

- Um catálogo de shaders vem junto. Na primeira abertura o jogo o compila uma vez para a sua placa, com barra de progresso, no Legacy e no Native. Depois disso nenhum objeto some e não há travadas de compilação nas lutas.
- No Linux, abrir pelo Modo Jogo da Steam mostra a mesma janela de progresso antes de o jogo abrir.

#### Desempenho e carregamento

- Carregamento da luta na Carreira a 60 FPS 42% mais rápido, com a tela de carregamento na velocidade certa.
- PGO no código do jogo: menos CPU na thread do jogo nos menus e na luta.
- Menos travadas antes e durante a luta.
- Linux: acabou a tela preta de uns 10 segundos ao abrir o Reborn.

#### Saves

- A cada abertura, um backup em ZIP do save é criado numa pasta ao lado do jogo ("UFC3MONS - Backups de save"). Os 5 últimos ficam guardados.
- No menu do jogo (F1 › Diagnóstico) dá para criar um backup na hora ou escolher um para restaurar. A restauração acontece na próxima vez que o jogo abrir, depois de uma cópia de segurança do save atual.

#### Menu do jogo (F1)

- Aperte **F1**, ou segure Back + Start por 3 segundos no controle. O jogo e o áudio pausam, e o menu funciona com mouse, teclado ou controle (LB/RB trocam de aba).
- **Pausa:** voltar ao jogo, reiniciar ou sair (com confirmação).
- **Gráficos:** opções de vídeo e a chave das texturas HD, sem sair do jogo.
- **Cheats** e **Troféus:** os mesmos do launcher.
- **Controles:** idioma do jogo e teclas do teclado/controle.
- **Diagnóstico:** backups do save (criar agora ou restaurar na próxima abertura) e a opção de registros.
- Mesmo visual e fontes do launcher. Algumas mudanças só valem quando o jogo abre de novo, e o menu avisa quais.

#### Conquistas

- As 8 conquistas que exigiam Xbox LIVE agora são ganhas offline, por exemplo: jogar 10 lutas na Exibição, vencer a CPU pela primeira vez, vencer 10 seguidas, vencer um torneio, lutar no seu próprio evento no Modo Evento, jogar uma luta de dois jogadores.
- Aviso no jogo com figura e som ao desbloquear, no estilo UFC3MONS ou no do Xbox 360. Aviso e som podem ser desligados.
- Aba Troféus no launcher e no F1: progresso e Gamerscore (G), filtros de todas, desbloqueadas e restantes, data de cada desbloqueio e conquistas secretas escondidas até serem ganhas.

#### Cheats (Carreira, desligados por padrão)

- **Recompensa completa no treino automático:** o treino em AUTO rende o mesmo que 4 estrelas no treino manual.
- **Recompensa máxima ao aprender/aprimorar técnica (Auto):** aprender ou melhorar um golpe em AUTO rende 1.000 pontos e a recompensa máxima.
- **Habilidade no máximo em um treino** e **Treinar todas as habilidades de uma vez**: juntas, uma sessão leva todas as habilidades ao máximo do jogo.
- **Dinheiro em dobro:** cada luta da Carreira paga o dobro de Creds, até o limite do jogo.
- Funcionam com o jogo aberto, a partir da próxima luta ou treino.
#### Save Editor (aba Cheats)

- Altere os **Creds** do lutador da Carreira, os **22 atributos** (com "Tudo em 100"), as **ações restantes** e o **cartel** (vitórias, derrotas e empates). O jogo calcula o ranking a partir do cartel.
- O launcher assina o save de novo como o jogo faz, então o jogo aceita o arquivo.
- Antes de gravar, ele copia a pasta do lutador para um backup.
- Um save que já está com a assinatura inválida não é editado, e "Verificar saves" confere todos os arquivos de save.
- Edite com o jogo fechado.

#### Ícones dos botões

- Ícones de Xbox, PlayStation, Nintendo Switch ou teclado em todas as telas do jogo, nos dois renderizadores, no launcher e no F1. O modo **Automático** segue o controle em uso.
- No teclado, os ícones mostram as teclas que você escolheu. O Switch Pro Controller usa a ordem A/B e X/Y da Nintendo, inclusive nos golpes.

#### Launcher novo

- Visual novo em português, inglês e espanhol; abre no idioma do sistema.
- Abas: Início, Gráficos, Cheats, Troféus, Mods, Configurações e Diagnóstico. O Diagnóstico exporta um ZIP com os logs.
- Original como pasta, XEX ou direto da ISO; DLC do Reborn detectada; mostra o que está instalado.
- Ao abrir, confere uma vez se há versão nova do UFC3MONS e pacote novo de texturas HD, e marca o botão quando houver.
- Linux: o AppImage se atualiza de dentro do launcher, com barra de progresso. O arquivo novo é testado uma vez antes de substituir o antigo e fica com o mesmo nome e pasta, então os atalhos da Steam continuam funcionando. A cópia antiga é apagada depois que a versão nova abre.
- Adicionar à Steam com as artes. Inclui um perfil para o RecompLauncher com todas as opções do jogo.
- Configuração da primeira abertura dentro do launcher: escolha do jogo e da DLC, com mapeamento visual do teclado e do controle.
- Windows: a atualização é baixada, conferida (SHA-256) e instalada, voltando à versão anterior sozinha se algo falhar.
- Segurança dos gráficos: se uma configuração de vídeo falhar, o launcher oferece restaurar a última que funcionou, trocar para o Legacy ou jogar uma vez no modo seguro (Legacy 720p em janela). Um botão avisa que a última sessão ficou com a tela preta.
- O launcher e o menu F1 usam o mesmo arquivo de configurações: o que muda em um aparece no outro.
- A janela cabe em telas pequenas, como a do ROG Ally, e fica acima da barra de tarefas do Linux.
- Controle: mouse no analógico direito, ligado por padrão. O contador de FPS (F6) separa quadros reais e gerados.

#### Jogo e correções

- Aba Mods: adicione, desligue ou remova arquivos da comunidade sem mexer na pasta do jogo.
- Reborn: a Exibição não trava mais no lutador do corner azul; travamento da Carreira corrigido (issue #29); dois fechamentos da Carreira da 1.9 corrigidos (issue #31); fundo de CARTEL e tarja listrada do Tale of the Tape corrigidos; PRIDE com arena, árbitro e barras de energia próprios.
- Lutadores criados no Reborn: a ficha do lutador antes da luta mostra a cidade natal, os três pontos fortes do lutador e números do cartel (por exemplo, vitórias por nocaute e vitórias no primeiro round), atualizados a cada luta.
- Reborn: o cós do short não aparece mais através de algumas camisas.
- Vulkan Native com MSAA: as camadas de pele que o jogo pinta em todos os lutadores voltam a ser desenhadas, e as telas de apresentação e de resultado não mostram mais polígonos esticados.
- Vulkan Native acima de 720p: pele, músculos, tatuagens, short e logos do lutador criado saem inteiros, sem blocos desencontrados.
- Vulkan Native com MSAA: orelhas e contornos dos lutadores sem a borda clara estourada.
- Vulkan Native: a mão apoiada no cós do short fica na frente dele, com todos os dedos à mostra.
- Relógio do round e letreiro do rodapé na velocidade certa; entradas, apresentações e replays a 60 FPS na velocidade original.
- Falha ao abrir o menu de pausa corrigida.
- Os lutadores das DLCs voltaram à lista da Exibição no Reborn.
- Original: a foto do lutador criado é salva inteira no Vulkan Native.
- O limite de FPS não desliga mais no menu de treinamentos para equipe.
- Windows: DLC em pastas com caminho longo e ISO com acento no nome agora carregam.

#### Português (Brasil)

- Os menus do Reborn usam uma fonte com letras acentuadas de verdade.
- 5.373 textos do Reborn revisados pelos termos oficiais do UFC Brasil: categorias de peso, árbitro, notícias da Carreira, revistas, prêmios, unidades (kg, cm), fatos dos lutadores e PRIDE.

### Requisitos

| | Mínimo | Recomendado (60 FPS a 1080p) |
|---|---|---|
| GPU | Vulkan, nível da GeForce MX130 (2 GB) | GPU integrada do ROG Ally (Z1 Extreme) ou melhor; 4 GB com texturas HD |
| CPU | x86-64 com SSSE3 e SSE4.1 (SSE4.2 no Reborn para Windows), nível do Core i5 de 8ª geração | O mesmo; **AVX2 não é necessário** |
| RAM | 8 GB | 8 GB ou mais |
| Configuração | Escala interna de 0,5 a 0,75, sem FSR e sem geração de quadros (cerca de 30 a 50 FPS) | 1080p nativo; em portáteis 12–15 W, FSR 1 na bateria |

Se faltar alguma instrução exigida no processador, o launcher avisa antes de o jogo abrir. Abaixo do mínimo não há medição.

### Limitações conhecidas

- No ROG Ally, uma parada de 60 a 120 ms na entrada dos lutadores segura o 1% low perto de 45 FPS. Ela está no código do próprio jogo.
- Abaixo de 30 FPS a ação fica lenta (entre 60 e 30 FPS a velocidade continua normal).
- A tela cheia exclusiva não foi testada numa tela real; a tela cheia sem bordas é o modo testado.
- As conquistas de torneio, de dois jogadores e do Modo Evento ainda não foram confirmadas jogando.
- O espanhol está no launcher e na documentação, não dentro do jogo.

### Histórico do projeto

```
P7 – P14  ── cache de constantes · camisas para os 342 modelos do Reborn · primeiro launcher (PT/EN/ES) · AMD FSR 1 · cheats
BETA 1.0  ── sem câmera lenta entre 60 e 30 FPS · aba Mods · pré-compilação opcional de shaders · filtragem de texturas
BETA 1.1  ── texturas carregadas direto · opção de VSync · correção do overlay do RenderDoc no Linux
BETA 1.2  ── −28% de GPU por quadro · sangue corrigido a 2× ou mais · camisa e boné do lutador criado no Original
BETA 1.3  ── Original: cópias escaladas sem leitura de volta (3×: ~30 → 59 FPS) · FPS estável em lutas longas
BETA 1.4  ── Linux, Original: fim das travadas de segundos na troca de cena
BETA 1.5  ── menos CPU por desenho · correção de fechamento do Reborn
BETA 1.6  ── leitura da GPU mais segura para lutadores criados · recompensa Auto experimental das técnicas da Carreira
BETA 1.7  ── entradas e apresentações a 60 FPS na velocidade original · lutador criado na seleção em ~1,5 s
BETA 1.8  ── lutadores criados sem ficar pretos na AMD · apresentação pré-luta a 60 FPS de verdade · PGO
1.9       ── lutas seguidas do peso-mosca · camisas por organização · acentos do PT-BR no Reborn · roleta de arenas do PRIDE
1.10 *    ── renderizador Vulkan Native · seis resoluções internas · travamentos da Exibição e da Carreira do Reborn corrigidos
1.11 *    ── carregamento da luta −42% · menos travadas · fechamentos da Carreira da 1.9 corrigidos · PGO no código do jogo
1.12 *    ── catálogo de shaders · prioridade das threads · texturas HD · falha do menu de pausa corrigida · Native padrão
1.13      ── FXAA/SMAA/MSAA · FSR 3.1/DLSS/XeSS · geração de quadros · launcher novo · backup do save · atualização no launcher
```
<sub>* versões internas, publicadas juntas como 1.13.</sub>

### Como os números foram medidos

- **PC:** Ryzen 7 5700X, RTX 5060 Ti, 32 GB, Windows 11. Exibição no Reborn, CPU contra CPU, em português, 1280×720, cache de shaders pronto, duas lutas por variante (mostrada a média). Sem limite de FPS: só a luta 1. Build 1.13: candidata a lançamento.
- **Carregamento na Carreira:** o mesmo PC, Carreira do Reborn a 60 FPS.
- **ROG Ally:** Z1 Extreme, CachyOS com RADV, 20 W salvo indicação, lutas de 90 s, trava de 60 FPS, vsync desligado.
- **Notebook com MX130:** Core i5-8265U, 8 GB, GeForce MX130 de 2 GB, disco rígido, Linux Mint 22.3, NVIDIA 535, lutas de 90 s com o cache de shaders já criado.

### Créditos

Obrigado às pessoas e aos projetos cujo trabalho e ideias moldaram esta versão:
- [ReXGlue](https://github.com/rexglue/rexglue-sdk) e [Xenia](https://xenia.jp/): base de recompilação estática e compatibilidade.
- [NativeXRenderer](https://github.com/ElGuslml/NativeXRenderer) (ElGuslml): base do renderizador Vulkan Native. [DiligentCore](https://github.com/DiligentGraphics/DiligentCore): camada gráfica.
- [WWE SVR 2010 RECOMP](https://github.com/nefariousjosiah/WWE-SVR2010-RECOMP) (nefariousjosiah): ideias para a carga mais rápida das lutas e o trabalho de CPU.
- [UFC3ReX](https://github.com/360recomper/UFC3ReX) (360recomper): ideias de correções anteriores; o código é nosso.
- [UFC3MONS-Cheat-Table](https://github.com/Tostika/UFC3MONS-Cheat-Table) (Tostika): referência importante para a aba Cheats.
- [SpartanPort](https://github.com/FelipePrado0/SpartanPort): referência para a organização do launcher novo. [SavageWindRecomp](https://github.com/Revivedx/SavageWindRecomp) (Revivedx): a ideia da atualização do AppImage que mantém o nome do arquivo.
- [AMD FidelityFX (FSR 1, FSR 3.1, Frame Generation)](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK), [NVIDIA DLSS](https://github.com/NVIDIA/DLSS), [Intel XeSS](https://github.com/intel/xess), [SMAA](https://github.com/iryoku/smaa) e [FXAA](https://docs.nvidia.com/gameworks/content/gameworkslibrary/graphicssamples/opengl_samples/fxaa.htm).
- [Upscayl](https://github.com/upscayl/upscayl): texturas HD. [Dear ImGui](https://github.com/ocornut/imgui): launcher e menu do jogo. Fonte [Barlow](https://github.com/jpt/barlow).
- [XERJ](https://xerj.org/): busca local de código que permitiu à IA ler só o necessário, economizando muitos tokens durante o desenvolvimento.
- A equipe do [UFC Undisputed Reborn](https://discord.com/servers/undisputed-reborn-1444050108072333516), cujo mod é o foco principal do UFC3MONS.
- Correções adaptadas, com as licenças em `THIRD_PARTY_NOTICES.md`: [skullburglar](https://github.com/nlwstein/skullburglar) (nlwstein), [RecompiledHaloReach](https://github.com/Dyotson/RecompiledHaloReach) (Dyotson), [pgr4-native](https://github.com/shaunsingh/pgr4-native) (shaunsingh), [Xenia Canary](https://github.com/xenia-canary/xenia-canary) e [Xenia Edge](https://github.com/has207/xenia-edge); [AMD CAS](https://gpuopen.com/fidelityfx-cas/), [NVIDIA NIS](https://github.com/NVIDIAGameWorks/NVIDIAImageScaling) e o cabeçalho da API do [RenderDoc](https://renderdoc.org/).

O UFC3MONS é um projeto não oficial da comunidade, sem afiliação nem endosso dos desenvolvedores, das distribuidoras ou dos donos das marcas do jogo original.

### SHA-256

| File | SHA-256 |
|---|---|
| UFC3MONS-1.13-Windows.zip | `67b2924e75a24cd2b4b9817d0d5c8a705449d66a3d35c6de317d3cbaa8b5e0bc` |
| UFC3MONS-1.13-Linux-x86_64.AppImage | `e130f1ef8831de1ed3a6c501a28be5abec6bc416e6fbd8610871e829f1218670` |
| Windows `data/ufc3-launcher-l1.exe` (Reborn) | `52411a4ba6e264300b624953ef69a665f057cd9cf942dc0687527ae7d05fad94` |
| Windows `data/ufc3-original-v48.exe` (Original) | `d00f170f762725e7dc54ac1090907980191d1a04dd8058e564a2f2952b459723` |
| Windows `UFC3.exe` / `Launcher-Config.exe` | `39d54dd5f0a315c39cb71eae5db240676ecdcc3e956ca6fff4b301344662f643` |
| Windows `data/rexgpu-native.dll` | `9178f71f9801c30422fda464b5d7952a01ee3bbeb9cbab417832321bb2361fcb` |
| Windows `data/rexgpu-xenos.dll` | `389c245182623096429adfde5499e63177f1dd803d9e7f68c46650220add9260` |
| Windows `data/librexruntime.dll` | `55e57406813650c3c903b810deea5eb02832cb0f32753fdf6ef5d35f158651dc` |
| Linux `ufc3-launcher-l1` (Reborn) | `de9fa19c13b081a498562010d962836076eeae1a2a761485e186e02c79ccf757` |
| Linux `ufc3-original-v48` (Original) | `d91dc29cadbe5fa528bb217654caa79758af8b7aa780ea9f0f7e991c06edfae3` |
| Linux `UFC3` | `4dde8cef068dcc415be5c994e2bf55417698720b7e1a67814d5a8771fa153d98` |
| Linux `librexgpu-native.so` | `d91e64ba51a1112c1b81a1fe4443e9994355369dd2196b5feed4d218e09f7445` |
| Linux `librexgpu-xenos.so` | `9eadd4d299319f4c8189280d0e19e56f644cea41ab09b809d82ba8017b6c8943` |
| Linux `librexruntime.so` | `9e2554978fdf0bb0e35cb82be26e966737593f1267692a2d02e08528806b3b0e` |

---

*Esta é a última build do ano. Fiz com muito carinho e me dediquei a tentar resolver todos os problemas que vocês relataram. Obrigado por jogarem e pela paciência.*

</details>

<details>
<summary><b>Español</b></summary>

UFC3MONS 1.13 es la mayor actualización desde el inicio del proyecto. Trae un renderizador Vulkan nativo, nuevas opciones de antialiasing y reescalado, texturas HD opcionales, cargas de pelea más rápidas, un launcher nuevo, copias de seguridad automáticas de la partida y una larga lista de correcciones en Reborn y en el Original, para Windows y Linux. Reúne todo el trabajo interno de la 1.10, 1.11 y 1.12.

Los archivos del juego original no están incluidos: necesitas tu propia copia del juego.

Todas las funciones están en las dos ediciones, Reborn y Original. Solo la traducción al portugués es exclusiva de Reborn, porque el Original ya tiene la suya.

<p align="center">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/launcher-home.es.jpg" width="49%" alt="Launcher de UFC3MONS, pestaña Inicio">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/original-select.jpg" width="49%" alt="Selección de luchadores del Original">
</p>
<p align="center"><sub>Izquierda: el launcher nuevo (Windows). Derecha: Original, selección de luchadores. Vulkan Native, 1280×720, SMAA.</sub></p>

### Lo más destacado

- **Renderizador Vulkan Native por defecto**, con resolución interna de 540p a 2160p. El renderizador anterior (Legacy) sigue en el launcher.
- **FXAA, SMAA y MSAA**, **AMD FSR 1 y 3.1, NVIDIA DLSS e Intel XeSS**, y **generación de fotogramas** (FSR 3.1 y DLSS, desactivada por defecto).
- **Texturas HD opcionales**: 2.782 texturas, descargadas e instaladas por el launcher.
- **Peleas más rápidas y fluidas**: la carga de la pelea en el Modo Carrera es un 42 % más rápida; tirones más cortos y menos frecuentes.
- **Los shaders se compilan una vez, en el primer inicio**, con barra de progreso. En Linux también funciona desde el Modo Juego de Steam.
- **Copias de seguridad de la partida**: en cada inicio se crea un ZIP de la partida junto al juego, y se puede restaurar una copia desde el menú del juego (F1).
- **Menú del juego (F1)**, **logros sin conexión**, **Trucos con Save Editor del Modo Carrera** e **iconos de Xbox, PlayStation, Switch o teclado** en el juego.
- **Actualizaciones dentro del launcher**: al abrirse comprueba una vez si hay una versión nueva de UFC3MONS y un paquete nuevo de texturas HD. En Linux el AppImage se actualiza solo y conserva el mismo nombre de archivo, así que el acceso directo de Steam sigue funcionando.

### Resultados medidos

Las cifras de abajo son mediciones reales, una ejecución por variante salvo que se indique. El rendimiento depende de la escena, el hardware, el controlador, los ajustes y el estado de la caché de shaders.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/pc-60fps.es.dark.svg">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/pc-60fps.es.light.svg" alt="1.9 frente a 1.13 a 60 FPS: 0,1 % low, peor fotograma y carga de la pelea">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/pc-native.es.dark.svg">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/pc-native.es.light.svg" alt="Vulkan Native: uso de la GPU, consumo, memoria de vídeo y FPS sin límite frente a la 1.9">
</picture>

El coste de Vulkan Native en este PC: alrededor de 1 ms más de CPU por fotograma en el hilo del juego (2,7 ms de un fotograma de 16,7 ms) y alrededor de 1,1 GB más de RAM.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/career-load.es.dark.svg">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/career-load.es.light.svg" alt="Carga de la pelea en el Modo Carrera: 10,04 s en la 1.9, 5,87 s en la 1.13">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/ally.es.dark.svg">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/ally.es.light.svg" alt="ROG Ally: FPS medio y energía por resolución interna, y FPS por TDP">
</picture>

En el ROG Ally, el 1 % low se queda cerca de 45 FPS por una única pausa de 60 a 120 ms cuando entran los luchadores, en el código del propio juego. FSR 3.1 no ahorra energía allí: con batería, usa 1080p nativo o FSR 1. La generación de fotogramas 60→120 mantiene 59,7 FPS del juego (unos 119 en pantalla) con escala 1,0 en la pantalla de 120 Hz.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/mx130.es.dark.svg">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/mx130.es.light.svg" alt="Portátil con GeForce MX130: FPS medio por resolución interna">
</picture>

En una GPU modesta como la MX130, usa una escala interna de 0,5 a 0,75 y deja FSR y la generación de fotogramas desactivados: allí la GPU ya está al límite, así que solo suman coste sin ganar fotogramas.

### Novedades

#### Renderizador Vulkan Native (nuevo predeterminado)

- Un renderizador Vulkan nativo, basado en NativeXRenderer, sustituye por defecto la ruta gráfica emulada. Legacy sigue en el launcher. Quien tenía Legacy guardado pasa a Native una vez, con un aviso.
- Seis resoluciones internas: 540p, 720p, 900p, 1080p, 1440p y 2160p, ajustadas por separado de la salida y del reescalador.
- Corregido en Native: sombra del tapiz y luz de los luchadores sobre la lona, brillo estable de la piel, luchadores creados (CAF) y sus texturas en el Modo Carrera, banderas del Tale of the Tape, HUD del Original, escenario negro en primeros planos y en algunas cámaras de la pelea, manchas en la lona en AMD/RADV y luchadores que desaparecían en la selección con FSR.

#### Calidad de imagen y reescalado

- Antialiasing: FXAA, SMAA (activado por defecto) y MSAA 2x/4x. Los luchadores de la selección también reciben SMAA, sin contorno dentado.
- Reescaladores: AMD FSR 1 y FSR 3.1, NVIDIA DLSS y DLAA, Intel XeSS.
- Generación de fotogramas: AMD FSR 3.1 y NVIDIA DLSS, desactivada por defecto: 30→60 y 60→120.
- Mapas de sombra 2x y 4x, filtrado anisotrópico con mipmaps generados, y logotipos del octágono que ya no parpadean a distancia.

<details>
<summary>Antialiasing comparado (zoom de 4×)</summary>
<p align="center"><img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.13/antialiasing.es.jpg" width="80%" alt="Sin AA, FXAA, SMAA, MSAA 2x y MSAA 4x en hombro, pelo y guante"></p>
</details>

#### Texturas HD (opcionales)

- 2.782 texturas ampliadas con Upscayl y revisadas una por una. El launcher las descarga, verifica e instala con un clic, mostrando cada etapa (descarga, extracción y limpieza).
- El launcher detecta cuando se publica un paquete nuevo de texturas y ofrece la actualización.
- Cubre logotipos, arenas (incluido el ring de PRIDE y el segundo tapiz de UFC), pancartas, paredes, ropa, medallas, iconos, caras y banderas, además de los mapas de normales del juego en HD.

#### Shaders y primer inicio

- Se incluye un catálogo de shaders. En el primer inicio el juego lo compila una vez para tu tarjeta, con barra de progreso, en Legacy y en Native. Después ningún objeto desaparece y no hay tirones de compilación en las peleas.
- En Linux, abrir desde el Modo Juego de Steam muestra la misma ventana de progreso antes de que se abra el juego.

#### Rendimiento y carga

- La carga de la pelea en el Modo Carrera a 60 FPS es un 42 % más rápida, con la pantalla de carga a la velocidad correcta.
- PGO en el código del juego: menos CPU en el hilo del juego en menús y peleas.
- Menos tirones antes y durante la pelea.
- Linux: desapareció la pantalla negra de unos 10 segundos al abrir Reborn.

#### Partidas guardadas

- En cada inicio se crea una copia de seguridad en ZIP de la partida en una carpeta junto al juego ("UFC3MONS - Backups de save"). Se conservan las 5 últimas.
- En el menú del juego (F1 › Diagnóstico) puedes crear una copia al momento o elegir una para restaurar. La restauración ocurre la próxima vez que se abre el juego, después de una copia de seguridad de la partida actual.

#### Menú del juego (F1)

- Pulsa **F1**, o mantén Back + Start 3 segundos en el mando. El juego y el audio se pausan, y el menú funciona con ratón, teclado o mando (LB/RB cambian de pestaña).
- **Pausa:** volver al juego, reiniciar o salir (con confirmación).
- **Gráficos:** opciones de vídeo y el interruptor de texturas HD, sin salir del juego.
- **Trucos** y **Trofeos:** los mismos del launcher.
- **Controles:** idioma del juego y teclas del teclado/mando.
- **Diagnóstico:** copias de la partida (crear una ahora o restaurar en el próximo inicio) y la opción de registros.
- Mismo aspecto y fuentes que el launcher. Algunos cambios se aplican la próxima vez que se abre el juego, y el menú dice cuáles.

#### Logros

- Los 8 logros que exigían Xbox LIVE ahora se consiguen sin conexión, por ejemplo: jugar 10 peleas en Exhibición, vencer a la CPU por primera vez, ganar 10 seguidas, ganar un torneo, pelear en tu propio evento en el Modo Evento, jugar una pelea de dos jugadores.
- Aviso en el juego con imagen y sonido al desbloquear, al estilo UFC3MONS o al de Xbox 360. El aviso y el sonido se pueden desactivar.
- Pestaña Trofeos en el launcher y en F1: progreso y Gamerscore (G), filtros de todos, desbloqueados y restantes, fecha de cada desbloqueo y logros secretos ocultos hasta conseguirlos.

#### Trucos (Modo Carrera, desactivados por defecto)

- **Recompensa completa en el entrenamiento automático:** entrenar en AUTO rinde lo mismo que 4 estrellas en el entrenamiento manual.
- **Recompensa máxima al aprender/mejorar técnicas (Auto):** aprender o mejorar un golpe en AUTO da 1.000 puntos y la recompensa máxima.
- **Habilidad al máximo en un entrenamiento** y **Entrenar todas las habilidades a la vez**: juntas, una sesión lleva todas las habilidades al máximo del juego.
- **Dinero doble:** cada pelea del Modo Carrera paga el doble de Creds, hasta el límite del juego.
- Funcionan con el juego abierto, desde la próxima pelea o entrenamiento.
#### Save Editor (pestaña Trucos)

- Cambia los **Creds** del luchador del Modo Carrera, los **22 atributos** (con "Todo a 100"), las **acciones restantes** y el **récord** (victorias, derrotas y empates). El juego calcula el ranking a partir del récord.
- El launcher vuelve a firmar la partida como hace el juego, así que el juego la acepta.
- Antes de escribir, copia la carpeta del luchador a una copia de seguridad.
- Una partida cuya firma ya es inválida no se edita, y "Verificar partidas" comprueba todos los archivos.
- Edita con el juego cerrado.

#### Iconos de los botones

- Iconos de Xbox, PlayStation, Nintendo Switch o teclado en todas las pantallas del juego, en los dos renderizadores, en el launcher y en F1. El modo **Automático** sigue al mando en uso.
- Con teclado, los iconos muestran las teclas que elegiste. El Switch Pro Controller usa el orden A/B y X/Y de Nintendo, también en los golpes.

#### Launcher nuevo

- Diseño nuevo en portugués, inglés y español; se abre en el idioma del sistema.
- Pestañas: Inicio, Gráficos, Trucos, Trofeos, Mods, Ajustes y Diagnóstico. Diagnóstico exporta un ZIP con los registros.
- Original como carpeta, XEX o directamente desde la ISO; DLC de Reborn detectado; muestra lo que está instalado.
- Al abrirse comprueba una vez si hay una versión nueva de UFC3MONS y un paquete nuevo de texturas HD, y marca el botón cuando lo hay.
- Linux: el AppImage se actualiza desde el launcher, con barra de progreso. El archivo nuevo se prueba una vez antes de reemplazar al anterior y conserva el mismo nombre y carpeta, así que los accesos directos de Steam siguen funcionando. La copia anterior se borra después de que abre la versión nueva.
- Añadir a Steam con ilustraciones. Incluye un perfil para RecompLauncher con todas las opciones del juego.
- Configuración del primer inicio dentro del launcher: elección del juego y del DLC, con asignación visual de teclado y mando.
- Windows: la actualización se descarga, se verifica (SHA-256) y se instala, y vuelve sola a la versión anterior si algo falla.
- Seguridad gráfica: si un ajuste de vídeo falla, el launcher ofrece restaurar el último que funcionó, cambiar a Legacy o jugar una vez en modo seguro (Legacy a 720p en ventana). Un botón avisa de que la última sesión se quedó con la pantalla negra.
- El launcher y el menú F1 usan el mismo archivo de ajustes: lo que cambia en uno aparece en el otro.
- La ventana cabe en pantallas pequeñas, como la del ROG Ally, y queda por encima de la barra de tareas de Linux.
- Mando: ratón en el stick derecho, activado por defecto. El contador de FPS (F6) distingue los fotogramas reales de los generados.

#### Juego y correcciones

- Pestaña Mods: añade, desactiva o quita archivos de la comunidad sin tocar la carpeta del juego.
- Reborn: la Exhibición ya no se bloquea en el luchador de la esquina azul; bloqueo del Modo Carrera corregido (issue #29); dos cierres del Modo Carrera de la 1.9 corregidos (issue #31); fondo de CARTEL y franja rayada del Tale of the Tape corregidos; PRIDE con arena, árbitro y barras de energía propios.
- Luchadores creados en Reborn: la tarjeta antes de la pelea muestra la ciudad natal, los tres puntos fuertes del luchador y cifras de su récord (por ejemplo, victorias por nocaut y victorias en el primer asalto), actualizadas tras cada pelea.
- Reborn: la cintura del pantalón ya no se ve a través de algunas camisetas.
- Vulkan Native con MSAA: las capas de piel que el juego pinta en todos los luchadores vuelven a dibujarse, y las pantallas de presentación y de resultado ya no muestran polígonos estirados.
- Vulkan Native por encima de 720p: la piel, los músculos, los tatuajes, el pantalón y los logos del luchador creado salen enteros, sin bloques desencajados.
- Vulkan Native con MSAA: las orejas y los contornos de los luchadores ya no tienen un borde claro.
- Vulkan Native: una mano apoyada en la cintura del pantalón queda delante de ella, con todos los dedos a la vista.
- Reloj del asalto y letrero inferior a la velocidad correcta; entradas, presentaciones y repeticiones a 60 FPS a la velocidad original.
- Corregido el cierre al abrir el menú de pausa.
- Los luchadores de los DLC vuelven a la lista de Exhibición en Reborn.
- Original: la foto del luchador creado se guarda completa con Vulkan Native.
- El límite de FPS ya no se desactiva en el menú de entrenamientos de equipo.
- Windows: los DLC en rutas largas y las ISO con acentos en el nombre ahora cargan.

#### Portugués (Brasil)

- Los menús de Reborn usan una fuente con letras acentuadas de verdad.
- 5.373 textos de Reborn revisados con los términos oficiales de UFC Brasil: categorías de peso, árbitro, noticias del Modo Carrera, revistas, premios, unidades (kg, cm), datos de los luchadores y PRIDE.

### Requisitos

| | Mínimo | Recomendado (60 FPS a 1080p) |
|---|---|---|
| GPU | Vulkan, nivel GeForce MX130 (2 GB) | GPU integrada del ROG Ally (Z1 Extreme) o superior; 4 GB con texturas HD |
| CPU | x86-64 con SSSE3 y SSE4.1 (SSE4.2 en Reborn para Windows), nivel Core i5 de 8.ª generación | Igual; **AVX2 no es necesario** |
| RAM | 8 GB | 8 GB o más |
| Ajustes | Escala interna de 0,5 a 0,75, sin FSR ni generación de fotogramas (unos 30 a 50 FPS) | 1080p nativo; en portátiles de mano 12–15 W, FSR 1 con batería |

Si al procesador le falta un conjunto de instrucciones necesario, el launcher lo avisa antes de abrir el juego. Por debajo del mínimo no hay mediciones.

### Limitaciones conocidas

- En el ROG Ally, una pausa de 60 a 120 ms cuando entran los luchadores mantiene el 1 % low cerca de 45 FPS. Está en el código del propio juego.
- Por debajo de 30 FPS la acción se ralentiza (entre 60 y 30 FPS la velocidad sigue siendo normal).
- La pantalla completa exclusiva no se probó en una pantalla real; la pantalla completa sin bordes es el modo probado.
- Los logros de torneo, de dos jugadores y del Modo Evento aún no se confirmaron jugando.
- El español está en el launcher y en la documentación, no dentro del juego.

### Historia del proyecto

```
P7 – P14  ── caché de constantes · camisetas para los 342 modelos de Reborn · primer launcher (PT/EN/ES) · AMD FSR 1 · trucos
BETA 1.0  ── sin cámara lenta entre 60 y 30 FPS · pestaña Mods · precompilación opcional de shaders · filtrado de texturas
BETA 1.1  ── carga directa de texturas · opción de VSync · corrección del overlay de RenderDoc en Linux
BETA 1.2  ── −28 % de GPU por fotograma · sangre corregida a 2× o más · camiseta y gorra del luchador creado en el Original
BETA 1.3  ── Original: copias escaladas sin lectura de vuelta (3×: ~30 → 59 FPS) · FPS estable en peleas largas
BETA 1.4  ── Linux, Original: sin congelaciones de varios segundos al cambiar de escena
BETA 1.5  ── menos CPU por dibujo · corrección de cierre en Reborn
BETA 1.6  ── lectura de GPU más segura para luchadores creados · recompensa Auto experimental de técnicas del Modo Carrera
BETA 1.7  ── entradas y presentaciones a 60 FPS a la velocidad original · luchador creado en la selección en ~1,5 s
BETA 1.8  ── luchadores creados sin quedar negros en AMD · presentación previa a 60 FPS reales · PGO
1.9       ── peleas seguidas del peso mosca · camisetas por organización · acentos de PT-BR en Reborn · ruleta de arenas de PRIDE
1.10 *    ── renderizador Vulkan Native · seis resoluciones internas · bloqueos de Exhibición y Modo Carrera de Reborn corregidos
1.11 *    ── carga de la pelea −42 % · menos tirones · cierres del Modo Carrera de la 1.9 corregidos · PGO en el código del juego
1.12 *    ── catálogo de shaders · prioridad de hilos · texturas HD · cierre del menú de pausa corregido · Native por defecto
1.13      ── FXAA/SMAA/MSAA · FSR 3.1/DLSS/XeSS · generación de fotogramas · launcher nuevo · copias de partida · actualización en el launcher
```
<sub>* versiones internas, publicadas juntas como 1.13.</sub>

### Cómo se midieron las cifras

- **PC:** Ryzen 7 5700X, RTX 5060 Ti, 32 GB, Windows 11. Exhibición en Reborn, CPU contra CPU, en portugués, 1280×720, caché de shaders lista, dos peleas por variante (se muestra la media). Sin límite de FPS: solo la pelea 1. Build 1.13: candidata a lanzamiento.
- **Carga en el Modo Carrera:** el mismo PC, Modo Carrera de Reborn a 60 FPS.
- **ROG Ally:** Z1 Extreme, CachyOS con RADV, 20 W salvo indicación, peleas de 90 s, límite de 60 FPS, vsync desactivado.
- **Portátil con MX130:** Core i5-8265U, 8 GB, GeForce MX130 de 2 GB, disco duro, Linux Mint 22.3, NVIDIA 535, peleas de 90 s con la caché de shaders ya creada.

### Créditos

Gracias a las personas y proyectos cuyo trabajo e ideas dieron forma a esta versión:
- [ReXGlue](https://github.com/rexglue/rexglue-sdk) y [Xenia](https://xenia.jp/): base de recompilación estática y compatibilidad.
- [NativeXRenderer](https://github.com/ElGuslml/NativeXRenderer) (ElGuslml): base del renderizador Vulkan Native. [DiligentCore](https://github.com/DiligentGraphics/DiligentCore): capa gráfica.
- [WWE SVR 2010 RECOMP](https://github.com/nefariousjosiah/WWE-SVR2010-RECOMP) (nefariousjosiah): ideas para cargar las peleas más rápido y para el trabajo de CPU.
- [UFC3ReX](https://github.com/360recomper/UFC3ReX) (360recomper): ideas de correcciones anteriores; el código es nuestro.
- [UFC3MONS-Cheat-Table](https://github.com/Tostika/UFC3MONS-Cheat-Table) (Tostika): referencia importante para la pestaña Trucos.
- [SpartanPort](https://github.com/FelipePrado0/SpartanPort): referencia para la organización del launcher nuevo. [SavageWindRecomp](https://github.com/Revivedx/SavageWindRecomp) (Revivedx): la idea de la actualización del AppImage que conserva el nombre del archivo.
- [AMD FidelityFX (FSR 1, FSR 3.1, Frame Generation)](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK), [NVIDIA DLSS](https://github.com/NVIDIA/DLSS), [Intel XeSS](https://github.com/intel/xess), [SMAA](https://github.com/iryoku/smaa) y [FXAA](https://docs.nvidia.com/gameworks/content/gameworkslibrary/graphicssamples/opengl_samples/fxaa.htm).
- [Upscayl](https://github.com/upscayl/upscayl): texturas HD. [Dear ImGui](https://github.com/ocornut/imgui): launcher y menú del juego. Fuente [Barlow](https://github.com/jpt/barlow).
- [XERJ](https://xerj.org/): búsqueda local de código que permitió a la IA leer solo lo necesario, ahorrando muchos tokens durante el desarrollo.
- El equipo de [UFC Undisputed Reborn](https://discord.com/servers/undisputed-reborn-1444050108072333516), cuyo mod es el foco principal de UFC3MONS.
- Correcciones adaptadas, con sus licencias en `THIRD_PARTY_NOTICES.md`: [skullburglar](https://github.com/nlwstein/skullburglar) (nlwstein), [RecompiledHaloReach](https://github.com/Dyotson/RecompiledHaloReach) (Dyotson), [pgr4-native](https://github.com/shaunsingh/pgr4-native) (shaunsingh), [Xenia Canary](https://github.com/xenia-canary/xenia-canary) y [Xenia Edge](https://github.com/has207/xenia-edge); [AMD CAS](https://gpuopen.com/fidelityfx-cas/), [NVIDIA NIS](https://github.com/NVIDIAGameWorks/NVIDIAImageScaling) y la cabecera de la API de [RenderDoc](https://renderdoc.org/).

UFC3MONS es un proyecto no oficial de la comunidad, sin afiliación ni respaldo de los desarrolladores, distribuidores o titulares de las marcas del juego original.

### SHA-256

| File | SHA-256 |
|---|---|
| UFC3MONS-1.13-Windows.zip | `67b2924e75a24cd2b4b9817d0d5c8a705449d66a3d35c6de317d3cbaa8b5e0bc` |
| UFC3MONS-1.13-Linux-x86_64.AppImage | `e130f1ef8831de1ed3a6c501a28be5abec6bc416e6fbd8610871e829f1218670` |
| Windows `data/ufc3-launcher-l1.exe` (Reborn) | `52411a4ba6e264300b624953ef69a665f057cd9cf942dc0687527ae7d05fad94` |
| Windows `data/ufc3-original-v48.exe` (Original) | `d00f170f762725e7dc54ac1090907980191d1a04dd8058e564a2f2952b459723` |
| Windows `UFC3.exe` / `Launcher-Config.exe` | `39d54dd5f0a315c39cb71eae5db240676ecdcc3e956ca6fff4b301344662f643` |
| Windows `data/rexgpu-native.dll` | `9178f71f9801c30422fda464b5d7952a01ee3bbeb9cbab417832321bb2361fcb` |
| Windows `data/rexgpu-xenos.dll` | `389c245182623096429adfde5499e63177f1dd803d9e7f68c46650220add9260` |
| Windows `data/librexruntime.dll` | `55e57406813650c3c903b810deea5eb02832cb0f32753fdf6ef5d35f158651dc` |
| Linux `ufc3-launcher-l1` (Reborn) | `de9fa19c13b081a498562010d962836076eeae1a2a761485e186e02c79ccf757` |
| Linux `ufc3-original-v48` (Original) | `d91dc29cadbe5fa528bb217654caa79758af8b7aa780ea9f0f7e991c06edfae3` |
| Linux `UFC3` | `4dde8cef068dcc415be5c994e2bf55417698720b7e1a67814d5a8771fa153d98` |
| Linux `librexgpu-native.so` | `d91e64ba51a1112c1b81a1fe4443e9994355369dd2196b5feed4d218e09f7445` |
| Linux `librexgpu-xenos.so` | `9eadd4d299319f4c8189280d0e19e56f644cea41ab09b809d82ba8017b6c8943` |
| Linux `librexruntime.so` | `9e2554978fdf0bb0e35cb82be26e966737593f1267692a2d02e08528806b3b0e` |

---

*Esta es la última build del año. La hice con mucho cariño y me esforcé por resolver todos los problemas que reportaron. Gracias por jugar y por su paciencia.*

</details>
