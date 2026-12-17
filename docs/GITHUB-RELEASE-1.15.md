# UFC3MONS 1.15

Click your language to open · Clique no idioma para abrir · Haz clic en tu idioma para abrir

<details open>
<summary><b>English</b></summary>

1.15 brings experimental dynamic aspect ratios and ultrawide support in Vulkan Native, real Career Mode championship titles, HD Career textures, portable mode, automatic SHA-256 backup/HD texture migration, a silent Windows updater, Linux/ROG Ally updater fixes, and important Vulkan Native stability fixes.

Original game files are not included: you need your own copy of the game.

### New

- **Dynamic Aspect Ratios & Ultrawide (Vulkan Native — Experimental):** defaults to **Automatic** (detects your monitor's aspect ratio automatically), with manual presets for **16:9**, **16:10**, **21:9**, **32:9**, **4:3**, **5:4**, and **Custom** in **Graphics**.
  - True **Hor+ / Vert+** 3D projection revealing extra octagon, referee, camera crew, and crowd without stretching fighters. Original **16:9** behavior and DLSS / FSR / XeSS / Frame Generation remain untouched.
  - **4K BC7 HD widescreen static screens** (`2560×1080` and `3840×1080`) for Reborn Title, Original Title, Original Menu background, and Legal screen.
  - **Full ultrawide floor shadows:** dynamically expands the 8-light arena shadow projection frustum in ultrawide so fighters keep sharp grounded shadows and the referee casts a complete, uniform shadow even at the far edges of `21:9` and `32:9`.
  - Proportional `cover` menu videos, seamless 2-pass pre-fight VS screen (zero black bars with full 1:1 top `UFC` banner), 1:1 Tale of the Tape card, seamless red/blue fighter-select glow panels, and complete top-corner damage dolls.
  - *Note: Ultrawide and dynamic aspect ratios are in an **experimental phase**. If you run into any visual or HUD bug on your monitor, please open an [issue](https://github.com/monscriser/UFC3MONS/issues) with a screenshot and your aspect ratio so we can fix it.*
- **Career Mode championship titles:** created fighters now show their real championship title (`UFC Champion`, `WFA Champion`, `PRIDE GP Champion`, two/three-division champion, etc.) on the pre-fight card in the game's language; fighters without a title show no extra line.
- **HD Texture Pack v5 (+89 remastered Career textures):** 9 main gym backdrops remastered in 4K BC7 + 80 Career menus, events, arena, and pre-fight banners upscaled with Upscayl `ultrasharp-4x` (**2,905 textures** total; 2,011 without brands), zero FPS loss.
- **Portable Mode (#42):** place a `portable.txt` file (or `portable/` folder) next to `UFC3.exe` / the AppImage to store all settings, logs, and relative game paths inside the folder.
- **RecompLauncher integration:** added headless `--prepare` setup step with live progress and copy validation, Hedge Mod Manager (`ModsDB.ini` / `mod.ini`) mod support alongside `DAT/` mods, and updated `recomplauncher.json`.

### Fixed

- **Crash in Original Edition (fighter menu) and long sessions on AMD drivers (#41, D155):** Vulkan Native now recycles `IShaderResourceBinding` sets instead of freeing descriptor sets individually, eliminating `amdvlk64.dll` corruption.
- **Missing or corrupted Career fighter shirts, skin, and hair textures (#38, #41, D156):** clamped DXT `memexport` synchronization ranges to the 512 MB guest RAM ceiling.
- **Jagged character silhouettes in Create a Fighter with MSAA 4x (D157):** smooth alpha blending on `menu_picture` composites removes stair-stepping around fighters.
- **Folder creation error with Cyrillic / non-ASCII Windows usernames (#40):** Windows environment paths are now read in native UTF-16 (`_wgetenv`).
- **Linux / ROG Ally black screen after updating from the launcher:** cleanly shuts down SDL/Vulkan before relaunching the new AppImage and sanitizes `LD_LIBRARY_PATH`.
- **Controller R3 ("Skip Music") in menus:** clicking the right stick (**R3**) now skips tracks properly in both Reborn and Original (Windows and Linux).

### Changed

- **Silent Windows updater (no CMD):** shows download/extract/verify progress inside the old launcher, swaps atomically with automatic rollback on failure, opens the new launcher without auto-starting the game, and deletes the old version only after the new one opens cleanly.
- **Dark-themed "Compiling shaders" window:** replaces the white box on Windows and shows a compact progress-only card on Linux / Steam Game Mode.
- **Save backups & HD textures next to the game:** stored inside the game folder next to `default.xex` (or next to the `.iso`), shared between Reborn and Original without duplicating downloads, with **automatic SHA-256 migration** from 1.13/1.14 on first launch.
- **Auto save backups:** keeps the **2** newest automatic backups (`save-auto-*.zip`) instead of 5; manual backups and `save-before-restore-*` are never removed.
- **FSR 1 remains off by default:** controlled A/B tests confirmed identical frame pacing between `bilinear` and `fsr` in Vulkan Native (`p99 ≈ 17.4 ms`).

### How to update

- Open the launcher and accept the update, or download the file below. Your saves, backups, HD textures, and settings are migrated and kept automatically.
- **Windows:** extract the ZIP and open `UFC3.exe`. **Linux:** make the AppImage executable and open it.

### Thank you

Thanks to everyone who reported bugs, shared logs/dumps, and suggested improvements for 1.15: @cm447868-code (#38, #41), @lazybstyle-ops (#40), and @DonVito1990 (#42).

If you find any bug (especially in experimental ultrawide/aspect ratios), please open an [issue](https://github.com/monscriser/UFC3MONS/issues).

</details>

<details>
<summary><b>Português (Brasil)</b></summary>

A 1.15 traz suporte experimental a proporções de tela dinâmicas e ultrawide no Vulkan Native, títulos reais no Modo Carreira, texturas HD da Carreira, modo portátil, migração automática verificada por SHA-256 de backups e texturas HD, atualizador silencioso no Windows, correção do atualizador no Linux/ROG Ally e correções importantes de estabilidade no Vulkan Native.

Os arquivos do jogo não estão incluídos: você precisa da sua própria cópia.

### Novidades

- **Proporções de Tela Dinâmicas e Ultrawide (Vulkan Native — Fase Experimental):** padrão em **Automático** (detecta a proporção do monitor sozinho), com opções para **16:9**, **16:10**, **21:9**, **32:9**, **4:3**, **5:4** e **Personalizada** na aba **Gráficos**.
  - Projeção 3D **Hor+ / Vert+** real revelando mais arena, árbitro, cinegrafistas e plateia sem esticar os lutadores. O comportamento original em **16:9** e a compatibilidade com DLSS / FSR / XeSS / Frame Generation seguem intactos.
  - **Telas estáticas ultrawide em 4K BC7 HD** (`2560×1080` e `3840×1080`) para as telas de título do Reborn e do Original, fundo P&B dos menus do Original e tela legal.
  - **Sombras completas em toda a lona no ultrawide:** expansão dinâmica da caixa de projeção das 8 luzes da arena em ultrawide, mantendo sombras firmes nos lutadores e sombra completa e uniforme no árbitro mesmo nas extremidades de `21:9` e `32:9`.
  - Vídeos de menu com zoom proporcional pela diagonal, tela VS em 2 camadas (sem barras pretas e com o logo vermelho `UFC` 1:1 inteiro no topo), cartão Tale of the Tape 1:1, degradês contínuos na seleção de lutadores e bonecos de dano inteiros nos cantos.
  - *Aviso: o suporte a ultrawide e proporções dinâmicas está em **fase experimental**. Se encontrar qualquer bug visual ou de HUD no seu monitor, relate na aba de [Issues](https://github.com/monscriser/UFC3MONS/issues) com um print e a proporção usada para corrigirmos.*
- **Título real no Modo Carreira:** lutadores criados agora exibem seu título real (`Campeão do UFC`, `Campeão do WFA`, `Campeão do GP do PRIDE`, campeão em duas/três categorias, etc.) no cartão pré-luta no idioma do jogo; lutadores sem título mantêm o cartão limpo.
- **Pacote de Texturas HD v5 (+89 texturas da Carreira remasterizadas):** 9 cenários principais de ginásio em 4K BC7 + 80 banners de menus, eventos, arena e apresentação refeitos com Upscayl `ultrasharp-4x` (**2.905 texturas** no total; 2.011 sem marcas), sem perda de FPS.
- **Modo Portátil (#42):** crie `portable.txt` (ou a pasta `portable/`) ao lado do `UFC3.exe` / AppImage para guardar configurações, logs e caminhos relativos dentro da própria pasta.
- **Integração RecompLauncher:** etapa `--prepare` sem janela com progresso real e validação da cópia, suporte a mods no formato Hedge Mod Manager (`ModsDB.ini` / `mod.ini`) junto com `DAT/` e `recomplauncher.json` atualizado.

### Corrigido

- **Crash no Original (menu de lutador) e em sessões longas em drivers AMD (#41, D155):** o Vulkan Native agora recicla `IShaderResourceBinding` em vez de liberar descriptor sets individualmente, eliminando a corrupção no `amdvlk64.dll`.
- **Camisa, pele e cabelo do lutador da Carreira sem textura ou corrompidos (#38, #41, D156):** limite seguro na sincronização de `memexport` dentro dos 512 MB de RAM guest.
- **Contorno serrilhado na Criação de Personagem com MSAA 4x (D157):** composição suave do `menu_picture` elimina o serrilhado nas bordas do lutador.
- **Erro ao criar pastas com nome de usuário do Windows em russo/cirílico (#40):** caminhos de ambiente do Windows agora são lidos em UTF-16 nativo (`_wgetenv`).
- **Tela preta no Linux / ROG Ally ao atualizar pelo launcher:** encerramento limpo do SDL/Vulkan antes de reabrir o novo AppImage e limpeza do `LD_LIBRARY_PATH`.
- **Botão R3 ("Pular Música") nos menus:** clicar no analógico direito (**R3**) agora pula as músicas corretamente no Reborn e no Original (Windows e Linux).

### Mudou

- **Atualizador Windows silencioso (sem CMD):** progresso dentro do launcher antigo, troca atômica com volta automática em caso de falha, abertura do launcher novo sem iniciar o jogo sozinho e remoção da versão antiga só depois que a nova abrir.
- **Janela "Compilando os shaders" com o tema do jogo:** tema escuro do UFC3MONS no Windows e card compacto apenas de progresso no Linux / Modo Jogo da Steam.
- **Backups de save e texturas HD ao lado do jogo:** guardados dentro da pasta do jogo ao lado do `default.xex` (ou ao lado da ISO), compartilhados entre Reborn e Original sem duplicar downloads, com **migração automática verificada por SHA-256** da 1.13/1.14 na primeira abertura.
- **Backup automático:** guarda agora os **2** automáticos mais recentes (`save-auto-*.zip`) em vez de 5; backups manuais e `save-before-restore-*` nunca são apagados.
- **FSR 1 segue desligado por padrão:** testes A/B controlados confirmaram pacing idêntico entre `bilinear` e `fsr` no Vulkan Native (`p99 ≈ 17,4 ms`).

### Como atualizar

- Abra o launcher e aceite a atualização, ou baixe o arquivo abaixo. Seus saves, backups, texturas HD e configurações são migrados e mantidos automaticamente.
- **Windows:** extraia o ZIP e abra o `UFC3.exe`. **Linux:** torne o AppImage executável e abra.

### Agradecimentos

Obrigado a quem relatou bugs, enviou logs/dumps e sugeriu melhorias para a 1.15: @cm447868-code (#38, #41), @lazybstyle-ops (#40) e @DonVito1990 (#42).

Se encontrar qualquer problema (especialmente no modo experimental ultrawide/proporções), abra uma [issue](https://github.com/monscriser/UFC3MONS/issues).

</details>

<details>
<summary><b>Español</b></summary>

La 1.15 añade soporte experimental de relaciones de aspecto dinámicas y ultrawide en Vulkan Native, títulos reales en el Modo Carrera, texturas HD de Carrera, modo portátil, migración automática verificada por SHA-256 de respaldos y texturas HD, actualizador silencioso en Windows, corrección del actualizador en Linux/ROG Ally e importantes mejoras de estabilidad en Vulkan Native.

Los archivos del juego no están incluidos: necesitas tu propia copia.

### Novedades

- **Relaciones de aspecto dinámicas y ultrawide (Vulkan Native — Fase experimental):** en **Automático** por defecto, con opciones para **16:9**, **16:10**, **21:9**, **32:9**, **4:3**, **5:4** y **Personalizada** en **Gráficos**.
  - Proyección 3D **Hor+ / Vert+** real, pantallas ultrawide en **4K BC7 HD**, expansión dinámica de la proyección de las 8 luces para sombras completas y uniformes en toda la lona (incluso para el árbitro en los extremos de `21:9` y `32:9`), pantalla VS sin barras negras con logo `UFC` 1:1 completo y tarjeta Tale of the Tape 1:1.
  - *Nota: el soporte ultrawide se encuentra en **fase experimental**. Si encuentras algún fallo visual o de HUD en tu monitor, repórtalo en [Issues](https://github.com/monscriser/UFC3MONS/issues) con una captura y la relación de aspecto usada para corregirlo.*
- **Título real en el Modo Carrera:** los luchadores creados ahora muestran su título real en la tarjeta previa a la pelea en el idioma del juego.
- **Paquete de Texturas HD v5 (+89 texturas de Carrera remasterizadas):** 9 escenarios principales de gimnasio en 4K BC7 + 80 banners remasterizados con Upscayl `ultrasharp-4x` (**2.905 texturas** en total; 2.011 sin marcas), sin pérdida de FPS.
- **Modo portátil (#42):** crea `portable.txt` (o la carpeta `portable/`) junto a `UFC3.exe` / AppImage para guardar ajustes, registros y rutas relativas dentro de la carpeta.
- **Integración con RecompLauncher:** paso `--prepare` sin ventana con progreso real y validación de copia, soporte para mods Hedge Mod Manager (`ModsDB.ini` / `mod.ini`) y `recomplauncher.json` actualizado.

### Corregido

- **Cierre inesperado en Original (menú de luchador) y sesiones largas en drivers AMD (#41, D155):** reciclaje seguro de `IShaderResourceBinding` en Vulkan Native.
- **Camiseta, piel y cabello del luchador de Carrera sin textura o corruptos (#38, #41, D156):** rango seguro de sincronización de `memexport` dentro de los 512 MB del guest.
- **Contornos dentados en Creación de Personaje con MSAA 4x (D157):** mezcla suave en `menu_picture`.
- **Error al crear carpetas con usuarios de Windows en ruso/cirílico (#40):** lectura nativa en UTF-16 (`_wgetenv`).
- **Pantalla negra en Linux / ROG Ally al actualizar desde el launcher:** cierre limpio de SDL/Vulkan antes de relanzar la AppImage.
- **Botón R3 ("Saltar canción") en menús:** corregido en Reborn y Original (Windows y Linux).

### Cambios

- **Actualizador de Windows sin CMD**, ventana temática oscura de compilación de shaders en Windows y Linux, respaldos y texturas HD guardados junto al juego con **migración automática por SHA-256** desde 1.13/1.14, y límite de **2** respaldos automáticos (`save-auto-*.zip`).

### Cómo actualizar

- Abre el launcher y acepta la actualización, o descarga el archivo de abajo. Tus partidas, respaldos, texturas HD y ajustes se conservan automáticamente.
- **Windows:** extrae el ZIP y abre `UFC3.exe`. **Linux:** haz ejecutable la AppImage y ábrela.

### Agradecimientos

Gracias a quienes informaron errores, enviaron registros y sugirieron mejoras para la 1.15: @cm447868-code (#38, #41), @lazybstyle-ops (#40) y @DonVito1990 (#42).

Si encuentras cualquier error (especialmente en el modo experimental ultrawide), abre una [issue](https://github.com/monscriser/UFC3MONS/issues).

</details>

<details>
<summary><b>Screenshots / Capturas (1.15)</b></summary>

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

</details>

### SHA-256 & VirusTotal

| File | SHA-256 | VirusTotal |
|---|---|---|
| `UFC3MONS-1.15-Windows.zip` | `74237612f83c3e40f802905ec7c47d26861307ec555c6c9fc5e567d07487eda7` | [0/61 (clean)](https://www.virustotal.com/gui/file/74237612f83c3e40f802905ec7c47d26861307ec555c6c9fc5e567d07487eda7) |
| `UFC3MONS-1.15-Linux-x86_64.AppImage` | `1c968957bad8a6b4821ade8b74ea67a825f8a53a2d3ff643cbbe721e409dd3e5` | [0/62 (clean)](https://www.virustotal.com/gui/file/1c968957bad8a6b4821ade8b74ea67a825f8a53a2d3ff643cbbe721e409dd3e5) |
| `UFC3MONS-update-v1.json` | `095189192d5ca3631c8d5d7a86ea537a64ee8b14886a36ac01cc88bba7c0d693` | — |
