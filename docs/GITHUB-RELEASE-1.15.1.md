# UFC3MONS 1.15.1

Click your language to open · Clique no idioma para abrir · Haz clic en tu idioma para abrir

<details open>
<summary><b>English</b></summary>

1.15.1 is a fix release for 1.15: stability, the mouse in the F1 menu, and the HUD and menus in screens other than 16:9.

Original game files are not included: you need your own copy of the game.

### Fixed

- **Reborn could close a few seconds into a fight:** fixed. Two parts of the game shared the same fighter name plate data at the same time.
- **Game closing during a fight (#43):** added protection against the exact error in the report. We could not reproduce that closing, so we cannot promise it is gone. If it happens again, the log now shows where it came from.
- **Low-end CPUs (#43):** on processors with fewer than 6 threads, a warning was written to the log about 120 times a second. It is now written once.
- **Created fighter's hair and shirt (#41, #43):** textures saved by older versions are rebuilt once, because some could be damaged.
- **Mouse in the F1 menu:** the cursor shows up and every click works, on tabs, options and buttons.
- **Skip music (R3) in Career:** works in the Career menus too, in Reborn and Original.
- **Other aspect ratios (Vulkan Native, still experimental):** fighter select, menu bars, scoreboard, clock and pause legend are in the right place in 16:10, 4:3, 5:4, 21:9 and 32:9.

### Changed

- **PGO is back:** 1.15 was built without this compiler optimization by mistake. 1.15.1 uses it again, like 1.14.
- **RecompLauncher:** the game profile now declares mod support (`ModsDB.ini`).

### Known issue

- In PRIDE fights in 4:3, the shorts color plate sits slightly higher than in 16:9.

### How to update

- Open the launcher and accept the update, or download the file below. Your saves, backups, HD textures and settings are kept.
- **Windows:** extract the ZIP and open `UFC3.exe`. **Linux:** make the AppImage executable and open it.

Thanks to @cm447868-code for the report and logs in #43.

</details>

<details>
<summary><b>Português (Brasil)</b></summary>

A 1.15.1 é uma versão de correções da 1.15: estabilidade, mouse no menu F1, e HUD e menus em telas que não são 16:9.

Os arquivos do jogo não estão incluídos: você precisa da sua própria cópia.

### Corrigido

- **O Reborn podia fechar poucos segundos depois do começo da luta:** corrigido. Duas partes do jogo usavam ao mesmo tempo os dados da placa com o nome do lutador.
- **Jogo fechando durante a luta (#43):** adicionada proteção contra o erro exato do relato. Não conseguimos reproduzir esse fechamento, então não podemos garantir que acabou. Se acontecer de novo, o log agora mostra de onde veio.
- **Processadores simples (#43):** em processadores com menos de 6 threads, um aviso era gravado no log cerca de 120 vezes por segundo. Agora é gravado uma vez.
- **Cabelo e camisa do lutador criado (#41, #43):** as texturas salvas por versões antigas são refeitas uma vez, porque algumas podiam estar danificadas.
- **Mouse no menu F1:** o cursor aparece e todos os cliques funcionam, nas abas, opções e botões.
- **Pular música (R3) na Carreira:** funciona também nos menus da Carreira, no Reborn e no Original.
- **Outras proporções de tela (Vulkan Native, ainda experimental):** seleção de lutador, barras dos menus, placar, relógio e legenda da pausa no lugar certo em 16:10, 4:3, 5:4, 21:9 e 32:9.

### Mudou

- **PGO de volta:** por engano, a 1.15 saiu sem essa otimização de compilação. A 1.15.1 volta a usá-la, como a 1.14.
- **RecompLauncher:** o perfil do jogo agora declara suporte a mods (`ModsDB.ini`).

### Problema conhecido

- Nas lutas do PRIDE em 4:3, a placa com a cor do short fica um pouco mais alta que em 16:9.

### Como atualizar

- Abra o launcher e aceite a atualização, ou baixe o arquivo abaixo. Seus saves, backups, texturas HD e configurações são mantidos.
- **Windows:** extraia o ZIP e abra o `UFC3.exe`. **Linux:** torne o AppImage executável e abra.

Obrigado a @cm447868-code pelo relato e pelos logs na #43.

</details>

<details>
<summary><b>Español</b></summary>

La 1.15.1 es una versión de correcciones de la 1.15: estabilidad, ratón en el menú F1, y HUD y menús en pantallas que no son 16:9.

Los archivos del juego no están incluidos: necesitas tu propia copia.

### Corregido

- **Reborn podía cerrarse a los pocos segundos de empezar una pelea:** corregido. Dos partes del juego usaban a la vez los datos de la placa con el nombre del luchador.
- **Cierre del juego durante la pelea (#43):** se añadió protección contra el error exacto del reporte. No pudimos reproducir ese cierre, así que no podemos garantizar que haya desaparecido. Si vuelve a pasar, el registro ahora muestra de dónde vino.
- **Procesadores modestos (#43):** en procesadores con menos de 6 hilos, un aviso se escribía en el registro unas 120 veces por segundo. Ahora se escribe una vez.
- **Cabello y camiseta del luchador creado (#41, #43):** las texturas guardadas por versiones anteriores se rehacen una vez, porque algunas podían estar dañadas.
- **Ratón en el menú F1:** el cursor aparece y todos los clics funcionan, en pestañas, opciones y botones.
- **Saltar canción (R3) en Carrera:** funciona también en los menús de Carrera, en Reborn y Original.
- **Otras relaciones de aspecto (Vulkan Native, aún experimental):** selección de luchador, barras de los menús, marcador, reloj y leyenda de la pausa en su lugar en 16:10, 4:3, 5:4, 21:9 y 32:9.

### Cambios

- **PGO de vuelta:** por error, la 1.15 salió sin esta optimización de compilación. La 1.15.1 vuelve a usarla, como la 1.14.
- **RecompLauncher:** el perfil del juego ahora declara soporte de mods (`ModsDB.ini`).

### Problema conocido

- En las peleas de PRIDE en 4:3, la placa con el color del pantalón queda un poco más alta que en 16:9.

### Cómo actualizar

- Abre el launcher y acepta la actualización, o descarga el archivo de abajo. Tus partidas, respaldos, texturas HD y ajustes se conservan.
- **Windows:** extrae el ZIP y abre `UFC3.exe`. **Linux:** haz ejecutable la AppImage y ábrela.

Gracias a @cm447868-code por el reporte y los registros de la #43.

</details>

### SHA-256 & VirusTotal

| File | SHA-256 | VirusTotal |
|---|---|---|
| `UFC3MONS-1.15.1-Windows.zip` | `8918380eefb100768fd0df82c2b22946d078a54795756a25ca0d404990567731` | [0/50 (clean)](https://www.virustotal.com/gui/file/8918380eefb100768fd0df82c2b22946d078a54795756a25ca0d404990567731) |
| `UFC3MONS-1.15.1-Linux-x86_64.AppImage` | `92b3eff4687261e633e37147fdf59b57791ccee15f5682f6fa3ca8e999571fb2` | [0/62 (clean)](https://www.virustotal.com/gui/file/92b3eff4687261e633e37147fdf59b57791ccee15f5682f6fa3ca8e999571fb2) |
| `UFC3MONS-update-v1.json` | `2a21c2f5b93efca16b561dbc2a35ae90f338faaec1c771a409b18ea250250db9` | — |

Scanned on its own, `UFC3.exe` gets one alert, from Microsoft (`Wacatac.B!ml`, 1 of 68 engines), the same as in 1.15. We believe it is a false positive: the file matches what the source code builds.
