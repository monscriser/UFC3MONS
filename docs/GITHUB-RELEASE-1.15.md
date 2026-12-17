# UFC3MONS 1.15 (`1.0.18-UFC3MONS`)

**English** · [Português (Brasil)](#português-brasil) · [Español](#español)

---

## Visual Showcase

<p align="center">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.15/reborn-32x9-title-hd.jpg" width="100%" alt="UFC3MONS 1.15 — 32:9 HD BC7 title screen">
</p>
<p align="center">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.15/reborn-32x9-fight.jpg" width="100%" alt="UFC3MONS 1.15 — 32:9 Hor+ native fight">
</p>
<p align="center">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.15/reborn-21x9-fight.jpg" width="49%" alt="21:9 Hor+ fight with clean floor shadows">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.15/reborn-4x3-fight.jpg" width="49%" alt="4:3 Vert+ fight">
</p>
<p align="center">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.15/reborn-32x9-select.jpg" width="49%" alt="32:9 fighter select">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.15/original-32x9-fight.jpg" width="49%" alt="Original Edition 32:9 Hor+">
</p>
<p align="center">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.15/career-title-prefight.jpg" width="49%" alt="Career Mode championship title card">
  <img src="https://raw.githubusercontent.com/monscriser/UFC3MONS/main/docs/img/1.15/career-hd-banners-before-after.jpg" width="49%" alt="HD Texture Pack v5 Career banners before and after">
</p>

---

## English

### Dynamic Aspect Ratios & Ultrawide (Vulkan Native — Experimental)
> **Note:** Dynamic aspect ratios / ultrawide (`21:9`, `32:9`, `16:10`, `4:3`, `5:4`, `Custom`) are currently in an **experimental phase**. If you run into any visual glitches, HUD misalignment, or unexpected behavior on your monitor, please open an [Issue](https://github.com/monscriser/UFC3MONS/issues) with a screenshot and your aspect ratio so we can fix it!
- **Native Dynamic Aspect Ratio system (D158):** Defaults to **`Automatic`** (automatically detects your display aspect ratio, just like language detection), with full manual presets for **`16:9`**, **`16:10`**, **`21:9`**, **`32:9`**, **`4:3`**, **`5:4`**, and **`Custom`** in **Graphics**.
- **True Hor+ / Vert+ 3D projection:** Wider displays (`21:9`, `32:9`) reveal extra octagon, referee, camera crew and crowd geometry on the sides without stretching or zooming fighters; taller displays (`16:10`, `4:3`, `5:4`) open vertical arena space while keeping fighters 1:1. Original `16:9` behavior and DLSS / FSR / XeSS / Frame Generation compatibility remain untouched.
- **HD BC7 widescreen static screens (`aspect-textures/`):** Automatically loads high-resolution **`2560×1080` (`21:9`)** and **`3840×1080` (`32:9`) BC7** screens for the Reborn Title, Original Title, Original Menu background, and Legal screen — built in 4K BC7 with seamless expanded framing (no body cuts, no blur or jagged text).
- **Ultrawide visual polish:**
  - **Full arena floor shadows across the entire ultrawide octagon:** Expanded the PowerPC 8-light shadow projection frustum (`sub_8274CED8` → `sub_8238FBF8`) dynamically for aspects wider than `16:9` (keeping `16:9` and narrower 100% untouched), paired with `CLAMP_TO_BORDER` (`256×256 k_8` black / `512×512` VSM white) — fighters keep sharp grounded shadows and the referee casts a complete, uniform shadow even at the far left/right edges of `21:9` and `32:9`.
  - Fixed additive volumetric arena lights crossing fighters in ultrawide.
  - Background menu videos scale proportionally by diagonal zoom (zero black bars, zero stretching).
  - Seamless red/blue fighter-select glow panels, 1:1 fighter portraits, aligned character grid icons, 1:1 Tale of the Tape card over 3D scenes (Origin/Age/Height/Weight/Reach matching `16:9` scale in every aspect), and complete top-corner damage dolls (head + body) anchored cleanly to the screen edges.

### Career Mode Championship Titles & HD Texture Pack v5
- **Real Championship Titles on the pre-fight card:** Career fighters now display their real championship title (`UFC Champion`, `WFA Champion`, `PRIDE GP Champion`, two-division / three-division champion, etc.) localized in all supported languages; fighters without a title show no extra line.
- **HD Texture Pack v5 (+89 remastered Career Mode HD textures):** 9 main `2048×1024` gym backdrops remastered in crisp 4K (`4096×2048` BC7) + 80 Career menus, events, arena, and pre-fight banners upscaled with Upscayl `ultrasharp-4x` and preserved alpha with full mipmaps (**2,905 textures** total; 2,011 in the no-brands pack), with zero FPS loss. The launcher automatically notifies users to upgrade and removes the old pack cleanly after replacing it.

### Vulkan Native Fixes
- **Fixed crash in long sessions and when entering the fighter menu in Original Edition on AMD drivers (`#41`, D155):** `ReleaseSets` now recycles `IShaderResourceBinding` sets instead of freeing descriptor sets individually, eliminating `amdvlk64.dll` free-list corruption.
- **Fixed missing/corrupted Career fighter shirts and skin textures (`#38`, `#41`, D156):** Clamped DXT `memexport` synchronization ranges to the 512 MB guest RAM ceiling when allocations land near `0x1F000000+`.
- **Fixed jagged silhouettes in Create a Fighter (CAF) with MSAA 4x (D157):** Smooth alpha blending for `menu_picture` resolves eliminates binary alpha-test stair-stepping around fighters.
- **FSR 1 stutter investigation:** Controlled A/B benchmarks confirmed identical frame pacing between Vulkan Native `bilinear` and `fsr` (`p99 ≈ 17.4 ms`); FSR 1 remains **off by default**.

### Portability, Paths, Backups & Automatic Migration
- **Portable Mode (`#42`):** Place a `portable.txt` file (or `portable/` folder) next to `UFC3.exe` / the AppImage to store all settings, logs, and relative game paths inside the folder — moving the installation to another folder or drive works seamlessly.
- **Cyrillic / non-ASCII Windows usernames (`#40`):** Fixed folder creation failures by reading Windows environment paths in native UTF-16 (`_wgetenv`).
- **Save Backups & HD Textures next to the game:** Stored inside the game folder next to `default.xex` (or next to the `.iso`), shared between Reborn and Original without duplicating downloads, with fallback for read-only folders.
- **Automatic SHA-256 migration from 1.13 / 1.14:** On first launch of 1.15, existing save backups and HD textures from all previous locations are moved or verified-copied (size + SHA-256) automatically, with interruption resume, free-space checks, user-file preservation, and a themed progress window when copying across drives.
- **Auto Save Backups limit:** Keeps the **2** newest automatic backups (`save-auto-*.zip`) instead of 5; manual backups and `save-before-restore-*` are never deleted.

### Launcher, Updater & RecompLauncher
- **Silent Windows updater (no CMD):** Downloads, extracts, and verifies inside the old launcher, swaps atomically with automatic rollback on failure, opens the new launcher without auto-starting the game, and deletes the old backup only after the new version boots cleanly.
- **Linux / ROG Ally updater fix:** Fixed black screen after updating from the AppImage by cleanly shutting down SDL/Vulkan before relaunching and sanitizing `LD_LIBRARY_PATH` for system Python.
- **Dark-themed "Compiling shaders" window:** Replaces the white Win32 box on Windows and opens a compact progress-only card on Linux / Steam Game Mode.
- **RecompLauncher integration:** Added headless `--prepare` setup step with live progress, copy validation (`wrong-input`), and idempotency; added Hedge Mod Manager (`ModsDB.ini` / `mod.ini` / `cpkredir.ini`) support alongside existing `DAT/` mods; updated `recomplauncher.json` with all 1.15 graphics options.
- **Controller R3 ("Skip Music") fixed:** Pressing **R3 (Right Stick click)** in menus now properly skips to the next music track in both Reborn and Original (Windows and Linux).

### Public Source Code Update
- Full 1.15 source code updated in the repository (`app/`, `renderer/`, `scripts/`, `assets/aspect-textures/`, `docs/img/1.15/`, `README*.md`).

---

## Português (Brasil)

### Proporções de Tela Dinâmicas e Ultrawide (Vulkan Native — Fase Experimental)
> **Aviso:** O suporte a proporções dinâmicas e **ultrawide** (`21:9`, `32:9`, `16:10`, `4:3`, `5:4`, `Personalizada`) está em **fase experimental**. Caso encontre qualquer bug visual, desalinhamento de HUD ou comportamento inesperado no seu monitor, por favor relate na aba de [Issues](https://github.com/monscriser/UFC3MONS/issues) com um print e a proporção usada para que possamos corrigir!
- **Sistema nativo de proporções dinâmicas (D158):** Padrão em **`Automático`** (identifica a proporção do seu monitor sozinho, igual ao idioma), com opções para **`16:9`**, **`16:10`**, **`21:9`**, **`32:9`**, **`4:3`**, **`5:4`** e **`Personalizada`** na aba **Gráficos**.
- **Projeção 3D Hor+ / Vert+ real:** Telas mais largas (`21:9`, `32:9`) revelam conteúdo adicional real da arena, árbitro, cinegrafistas e plateia sem esticar nem dar zoom nos lutadores; telas mais altas (`16:10`, `4:3`, `5:4`) mantêm os lutadores 1:1. O comportamento original em `16:9` e a compatibilidade com DLSS, FSR, XeSS e Frame Generation seguem intactos.
- **Telas iniciais e fundos estáticos em BC7 4K HD (`aspect-textures/`):** Carregamento automático em **`2560×1080` (`21:9`)** e **`3840×1080` (`32:9`) BC7** para as telas de título do Reborn e do Original, fundo P&B dos menus do Original e tela legal — sem corte abrupto nos corpos e com nitidez máxima em textos e lutadores.
- **Acabamento visual ultrawide:**
  - **Sombras completas em toda a lona do octógono no ultrawide:** Expansão dinâmica em PowerPC da caixa de projeção das 8 luzes da arena (`sub_8274CED8` → `sub_8238FBF8`) em proporções maiores que `16:9` (mantendo `16:9` e menores 100% intocados), combinada com `CLAMP_TO_BORDER` (`256×256 k_8` preto / VSM `512×512` branco) — os lutadores mantêm sombras firmes nos pés e o árbitro projeta sombra completa e uniforme mesmo nas extremidades de `21:9` e `32:9`.
  - Corrigidas luzes volumétricas aditivas atravessando lutadores em ultrawide.
  - Vídeos de fundo nos menus usam zoom proporcional pela diagonal (sem barras pretas e sem esticar).
  - Degradês vermelho/azul contínuos na seleção de lutadores, retratos 1:1, grade de ícones alinhada, cartão Tale of the Tape (Origem/Idade/Altura/Peso/Alcance) em proporção 1:1 idêntica ao `16:9` sobre cenas 3D e bonecos de dano inteiros (cabeça + corpo) ancorados nos cantos.

### Título no Modo Carreira e Pacote de Texturas HD v5
- **Título real no cartão pré-luta da Carreira:** Lutadores criados agora mostram seu título real (`Campeão do UFC`, `Campeão do WFA`, `Campeão do GP do PRIDE`, campeão em duas/três categorias, etc.) no idioma do jogo, seguindo o glossário oficial; lutadores sem título mantêm o cartão limpo.
- **Pacote de Texturas HD v5 (+89 texturas HD da Carreira remasterizadas):** 9 cenários principais de ginásio `2048×1024` remasterizados em 4K (`4096×2048` BC7) + 80 banners de menus, eventos, arena e apresentação refeitos com Upscayl `ultrasharp-4x`, alpha preservado e mipmaps completos (**2.905 texturas** no total; 2.011 na versão sem marcas), sem perda de FPS. O launcher avisa automaticamente sobre a nova versão e remove o pacote antigo ao atualizar.

### Correções no Vulkan Native
- **Crash no Original em drivers AMD ao entrar no menu de lutador e em sessões longas (`#41`, D155):** reciclagem de `IShaderResourceBinding` elimina a corrupção de descriptor sets no `amdvlk64.dll`.
- **Camisa e pele do lutador da Carreira sem textura ou corrompidas (`#38`, `#41`, D156):** limite seguro na sincronização de `memexport` dentro dos 512 MB de RAM guest.
- **Contorno serrilhado na Criação de Personagem com MSAA 4x (D157):** composição suave do `menu_picture` remove o serrilhado nas bordas do lutador.
- **Investigação do FSR 1:** testes A/B controlados confirmaram pacing idêntico entre `bilinear` e `fsr` no Vulkan Native (`p99 ≈ 17,4 ms`); o FSR 1 continua **desligado por padrão**.

### Modo Portátil, Caminhos, Backups e Migração Automática
- **Modo Portátil (`#42`):** crie `portable.txt` (ou a pasta `portable/`) ao lado do `UFC3.exe` / AppImage para manter preferências, logs e caminhos relativos dentro da própria pasta.
- **Usuários do Windows em russo/cirílico (`#40`):** corrigido erro ao criar pastas com leitura nativa em UTF-16 (`_wgetenv`).
- **Backups e Texturas HD ao lado do jogo:** salvos dentro da pasta do jogo ao lado do `default.xex` (ou ao lado da ISO), compartilhando o pacote HD entre Reborn e Original sem duplicar downloads.
- **Migração automática verificada por SHA-256 (1.13 / 1.14 → 1.15):** na primeira abertura, backups e texturas HD antigos são movidos ou copiados com conferência de tamanho e SHA-256, retomada em caso de interrupção, checagem de espaço em disco, preservação de arquivos do usuário e janela de progresso com o tema do launcher se demorar.
- **Backup automático:** agora guarda apenas os **2** automáticos mais recentes (`save-auto-*.zip`); backups manuais e `save-before-restore-*` nunca são apagados.

### Launcher, Atualizador e RecompLauncher
- **Atualizador Windows sem CMD:** progresso dentro do launcher antigo, troca atômica com volta automática em caso de falha, abertura do launcher novo sem iniciar o jogo sozinho e remoção da versão antiga só após o novo launcher abrir.
- **Atualizador Linux / ROG Ally:** corrigida a tela preta ao atualizar pelo AppImage.
- **Janela "Compilando os shaders":** tema escuro do UFC3MONS no Windows e janela compacta apenas de progresso no Linux / Modo Jogo da Steam.
- **RecompLauncher:** adicionado `--prepare` sem janela com progresso real e validação de cópia, suporte a mods no formato Hedge Mod Manager (`ModsDB.ini` / `mod.ini`) e `recomplauncher.json` atualizado com todas as opções da 1.15.
- **Botão R3 ("Pular Música") corrigido:** clicar no analógico direito (**R3**) nos menus agora pula para a próxima música corretamente no Reborn e no Original (Windows e Linux).

### Atualização de Código-Fonte
- Código-fonte público atualizado na íntegra no repositório (`app/`, `renderer/`, `scripts/`, `assets/aspect-textures/`, `docs/img/1.15/`, `README*.md`).

---

## Español

- **Relaciones de aspecto dinámicas y ultrawide (Vulkan Native — Fase experimental):** `Automático` por defecto, `16:9`, `16:10`, `21:9`, `32:9`, `4:3`, `5:4` y `Personalizada` con proyección Hor+/Vert+, pantallas iniciales ultrawide en **BC7 4K HD**, expansión PowerPC de la caja de proyección de las 8 luces para sombras completas y uniformes en toda la lona (incluso para el árbitro en los extremos de `21:9`/`32:9`), Tale of the Tape 1:1 y HUD ajustado sin barras negras. *Nota: el soporte ultrawide se encuentra en fase experimental; si encuentras algún error visual o de HUD, repórtalo en [Issues](https://github.com/monscriser/UFC3MONS/issues) para corregirlo.*
- **Título en modo Carrera y Paquete HD v5 (+89 texturas de Carrera remasterizadas):** Muestra el título real del campeón en la tarjeta previa a la pelea y eleva el paquete HD a **2.905 texturas** (9 escenarios principales de gimnasio en 4K BC7 + 80 banners con UltraSharp 4x).
- **Correcciones en Vulkan Native:** Cierre en Original en drivers AMD (`#41`), camiseta de Carrera corrupta (`#38`, `#41`) y contornos suaves en Creación de Personaje con MSAA 4x.
- **Modo portátil (`#42`), usuarios en cirílico (`#40`), migración automática verificada por SHA-256 de respaldos y texturas HD junto al juego (2 respaldos automáticos), botón R3 ("Saltar canción") corregido en menús, actualizador sin CMD en Windows, corrección de pantalla negra en Linux/ROG Ally, ventana temática de shaders, integración con RecompLauncher (`--prepare` + HMM) y actualización completa del código fuente.**

---

## Checksums (SHA-256) & VirusTotal

| File / Arquivo | Size | SHA-256 | VirusTotal |
|---|---:|---|---|
| `UFC3MONS-1.15-Windows.zip` | 226 MB | `74237612f83c3e40f802905ec7c47d26861307ec555c6c9fc5e567d07487eda7` | [0/61 (clean)](https://www.virustotal.com/gui/file/74237612f83c3e40f802905ec7c47d26861307ec555c6c9fc5e567d07487eda7) |
| `UFC3MONS-1.15-Linux-x86_64.AppImage` | 95 MB | `1c968957bad8a6b4821ade8b74ea67a825f8a53a2d3ff643cbbe721e409dd3e5` | [0/62 (clean)](https://www.virustotal.com/gui/file/1c968957bad8a6b4821ade8b74ea67a825f8a53a2d3ff643cbbe721e409dd3e5) |
| `UFC3MONS-update-v1.json` | 26 KB | `095189192d5ca3631c8d5d7a86ea537a64ee8b14886a36ac01cc88bba7c0d693` | — |
