# UFC3MONS 1.15.2

Click your language to open · Clique no idioma para abrir · Haz clic en tu idioma para abrir

<details open>
<summary><b>English</b></summary>

1.15.2 lets you choose between two builds of the game and fixes the fighters' shirts at the end of the fight.

Original game files are not included: you need your own copy of the game.

### New

- **PGO or STANDARD (#43):** the package now has the game built in two ways. Choose in the launcher, Graphics tab.
  - **PGO (default):** optimized from recorded real fights, to use less of the processor.
  - **STANDARD:** the same game without that optimization. Try it if PGO stutters or gives fewer FPS on your PC.
- We could not reproduce the performance loss reported in #43. If your FPS dropped in 1.15.1, please compare both options and tell us.

### PGO or STANDARD: real numbers

Measured on the author’s PC (Ryzen 7 5700X limited to 4 cores, RTX 5060 Ti, Windows 11), CPU against CPU fights with the programs of this package. Average of the fights.

| Test | Average FPS · PGO | Average FPS · STANDARD | 1% low · PGO | 1% low · STANDARD | Cycles per frame* · PGO | Cycles per frame* · STANDARD | CPU use · PGO | CPU use · STANDARD |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Original · no FPS limit | 163 | 160 | 56 | 61 | 10.0 | 11.2 | 17.7 | 18.6 |
| Reborn · no FPS limit | 176 | 168 | 78 | 74 | 9.6 | 10.6 | 17.8 | 18.5 |
| Original · 60 FPS limit | 59.9 | 59.8 | 46 | 42 | 10.0 | 10.7 | 7.0 | 7.2 |
| Reborn · 60 FPS limit | 59.8 | 59.8 | 46 | 45 | 10.0 | 10.8 | 6.5 | 6.9 |

\* Millions of processor cycles the game's main thread uses per frame. CPU use is the share of the whole processor, in %. Lower is better for both.

- **Processor:** PGO uses 6% to 10% fewer cycles per frame. This was the steadiest difference.
- **FPS:** almost a tie. With no limit, PGO gave 2% (Original) and 4% (Reborn) more. At 60 FPS both hold the limit.
- **1% low:** changed a lot from fight to fight. STANDARD was ahead in Original with no limit, PGO in the other tests.
- With no limit: 4 fights per build in Original; 5 (PGO) and 7 (STANDARD) in Reborn. At 60 FPS: 2 per build. We left out 4 Reborn fights (3 PGO, 1 STANDARD) that fell in a much lighter arena, because they would inflate the PGO numbers. No crashes.
- Your PC may give a different result. If it does, use the build that runs better for you.

### Fixed

- **Shirts after the fight:** the shorts could show through the shirt. The fix now covers more fighters in Reborn and also works in Original.

### Changed

- **Vulkan Legacy is gone from the launcher.** If you used it, the game now starts in Vulkan Native and your other options are kept. If Vulkan Native does not open on your PC, update the graphics driver and send us the log.
- **RecompLauncher:** the renderer option was replaced by PGO or STANDARD.

### How to update

- Open the launcher and accept the update, or download the file below. Your saves, backups, HD textures and settings are kept.
- **Windows:** extract the ZIP and open `UFC3.exe`. **Linux:** make the AppImage executable and open it.

</details>

<details>
<summary><b>Português (Brasil)</b></summary>

A 1.15.2 deixa você escolher entre duas versões do jogo e corrige as camisas dos lutadores no fim da luta.

Os arquivos do jogo não estão incluídos: você precisa da sua própria cópia.

### Novo

- **PGO ou STANDARD (#43):** o pacote agora traz o jogo compilado de duas formas. Escolha no launcher, na aba Gráficos.
  - **PGO (padrão):** otimizado a partir de lutas reais gravadas, para usar menos o processador.
  - **STANDARD:** o mesmo jogo sem essa otimização. Teste se o PGO travar ou der menos FPS no seu PC.
- Não conseguimos reproduzir a perda de desempenho relatada na #43. Se o seu FPS caiu na 1.15.1, compare as duas opções e conte para a gente.

### PGO ou STANDARD: números reais

Medido no PC do autor (Ryzen 7 5700X limitado a 4 núcleos, RTX 5060 Ti, Windows 11), em lutas de CPU contra CPU com os programas deste pacote. Média das lutas.

| Teste | FPS médio · PGO | FPS médio · STANDARD | 1% mais baixo · PGO | 1% mais baixo · STANDARD | Ciclos por quadro* · PGO | Ciclos por quadro* · STANDARD | Uso de CPU · PGO | Uso de CPU · STANDARD |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Original · sem limite de FPS | 163 | 160 | 56 | 61 | 10,0 | 11,2 | 17,7 | 18,6 |
| Reborn · sem limite de FPS | 176 | 168 | 78 | 74 | 9,6 | 10,6 | 17,8 | 18,5 |
| Original · limite de 60 FPS | 59,9 | 59,8 | 46 | 42 | 10,0 | 10,7 | 7,0 | 7,2 |
| Reborn · limite de 60 FPS | 59,8 | 59,8 | 46 | 45 | 10,0 | 10,8 | 6,5 | 6,9 |

\* Milhões de ciclos do processador que a parte principal do jogo gasta por quadro. Uso de CPU é a parte do processador inteiro, em %. Nos dois, menor é melhor.

- **Processador:** o PGO gasta de 6% a 10% menos ciclos por quadro. Foi a diferença mais constante.
- **FPS:** quase empate. Sem limite, o PGO deu 2% (Original) e 4% (Reborn) a mais. Em 60 FPS, os dois seguram o limite.
- **1% mais baixo:** variou muito de luta para luta. O STANDARD ficou na frente no Original sem limite, e o PGO nos outros testes.
- Sem limite: 4 lutas por versão no Original; 5 (PGO) e 7 (STANDARD) no Reborn. Em 60 FPS: 2 por versão. Tiramos da conta 4 lutas do Reborn (3 PGO, 1 STANDARD) que caíram numa arena bem mais leve, porque elas inflariam os números do PGO. Nenhuma queda.
- No seu PC o resultado pode ser outro. Se for, use a versão que rodar melhor para você.

### Corrigido

- **Camisas depois da luta:** o calção podia aparecer por cima da camisa. A correção agora cobre mais lutadores no Reborn e vale também para o Original.

### Mudou

- **O Vulkan Legacy saiu do launcher.** Se você usava, o jogo agora abre no Vulkan Native e suas outras opções são mantidas. Se o Vulkan Native não abrir no seu PC, atualize o driver de vídeo e envie o log.
- **RecompLauncher:** a opção de renderizador deu lugar a PGO ou STANDARD.

### Como atualizar

- Abra o launcher e aceite a atualização, ou baixe o arquivo abaixo. Seus saves, backups, texturas HD e configurações são mantidos.
- **Windows:** extraia o ZIP e abra o `UFC3.exe`. **Linux:** torne o AppImage executável e abra.

</details>

<details>
<summary><b>Español</b></summary>

La 1.15.2 te deja elegir entre dos versiones del juego y corrige las camisetas de los luchadores al final de la pelea.

Los archivos del juego no están incluidos: necesitas tu propia copia.

### Nuevo

- **PGO o STANDARD (#43):** el paquete ahora trae el juego compilado de dos formas. Elige en el launcher, pestaña Gráficos.
  - **PGO (predeterminado):** optimizado a partir de peleas reales grabadas, para usar menos el procesador.
  - **STANDARD:** el mismo juego sin esa optimización. Pruébalo si PGO da tirones o menos FPS en tu PC.
- No pudimos reproducir la pérdida de rendimiento reportada en la #43. Si tus FPS bajaron en la 1.15.1, compara las dos opciones y cuéntanos.

### PGO o STANDARD: números reales

Medido en el PC del autor (Ryzen 7 5700X limitado a 4 núcleos, RTX 5060 Ti, Windows 11), en peleas de CPU contra CPU con los programas de este paquete. Promedio de las peleas.

| Prueba | FPS promedio · PGO | FPS promedio · STANDARD | 1% más bajo · PGO | 1% más bajo · STANDARD | Ciclos por cuadro* · PGO | Ciclos por cuadro* · STANDARD | Uso de CPU · PGO | Uso de CPU · STANDARD |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Original · sin límite de FPS | 163 | 160 | 56 | 61 | 10,0 | 11,2 | 17,7 | 18,6 |
| Reborn · sin límite de FPS | 176 | 168 | 78 | 74 | 9,6 | 10,6 | 17,8 | 18,5 |
| Original · límite de 60 FPS | 59,9 | 59,8 | 46 | 42 | 10,0 | 10,7 | 7,0 | 7,2 |
| Reborn · límite de 60 FPS | 59,8 | 59,8 | 46 | 45 | 10,0 | 10,8 | 6,5 | 6,9 |

\* Millones de ciclos del procesador que gasta la parte principal del juego por cuadro. El uso de CPU es la parte del procesador entero, en %. En ambos, menos es mejor.

- **Procesador:** PGO gasta de 6% a 10% menos ciclos por cuadro. Fue la diferencia más constante.
- **FPS:** casi un empate. Sin límite, PGO dio 2% (Original) y 4% (Reborn) más. A 60 FPS, los dos mantienen el límite.
- **1% más bajo:** varió mucho de una pelea a otra. STANDARD quedó por delante en Original sin límite, y PGO en las otras pruebas.
- Sin límite: 4 peleas por versión en Original; 5 (PGO) y 7 (STANDARD) en Reborn. A 60 FPS: 2 por versión. Dejamos fuera 4 peleas de Reborn (3 PGO, 1 STANDARD) que cayeron en una arena mucho más ligera, porque inflarían los números de PGO. Ningún cierre.
- En tu PC el resultado puede ser otro. Si es así, usa la versión que funcione mejor para ti.

### Corregido

- **Camisetas después de la pelea:** el pantalón podía verse por encima de la camiseta. La corrección ahora cubre más luchadores en Reborn y también vale para Original.

### Cambios

- **Vulkan Legacy salió del launcher.** Si lo usabas, el juego ahora abre en Vulkan Native y tus otras opciones se conservan. Si Vulkan Native no abre en tu PC, actualiza el controlador gráfico y envía el registro.
- **RecompLauncher:** la opción de renderizador dio lugar a PGO o STANDARD.

### Cómo actualizar

- Abre el launcher y acepta la actualización, o descarga el archivo de abajo. Tus partidas, respaldos, texturas HD y ajustes se conservan.
- **Windows:** extrae el ZIP y abre `UFC3.exe`. **Linux:** haz ejecutable la AppImage y ábrela.

</details>

Thanks to @cm447868-code for the reports and logs in #43.

### SHA-256 & VirusTotal

| File | SHA-256 | VirusTotal |
|---|---|---|
| `UFC3MONS-1.15.2-Windows.zip` | `994198693934ee09c21a6bf03102f7377ff223282a0a6c71b6861f996b9d482d` | [0/65 (clean)](https://www.virustotal.com/gui/file/994198693934ee09c21a6bf03102f7377ff223282a0a6c71b6861f996b9d482d) |
| `UFC3MONS-1.15.2-Linux-x86_64.AppImage` | `6e63e89106c5d429224339021611446a50ac29b6304f70184db7c08d5f62043a` | [0/63 (clean)](https://www.virustotal.com/gui/file/6e63e89106c5d429224339021611446a50ac29b6304f70184db7c08d5f62043a) |
| `UFC3MONS-update-v1.json` | `5c1a48a95291630633d38ac87333a338c0dd27d9922b7ad3c117c76bb2163403` | — |

Only the closed packages were scanned this time. In 1.15.1, `UFC3.exe` scanned on its own got one alert, from Microsoft (`Wacatac.B!ml`), which we believe is a false positive.
