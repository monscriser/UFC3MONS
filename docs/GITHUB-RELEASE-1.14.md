# UFC3MONS 1.14

Click your language to open · Clique no idioma para abrir · Haz clic en tu idioma para abrir

<details open>
<summary><b>English</b></summary>

1.14 is a stability update. If 1.13 closed by itself after a few fights, please update.

Original game files are not included: you need your own copy of the game.

### Fixed

- **The game closing after a few fights** (`0xC0000374` / `-1073740940`, heap corruption). Two parts of the game could read the controller at the same moment and damage the same memory. The game now serializes those controller reads. The same defect was in the Linux build and is fixed there too.
- **A rare crash while closing the game**, which left the same error code.
- **A rare crash during fights in Vulkan Native**, when the game released memory at the same moment the renderer was writing to it.
- **Exploding shapes after PRIDE fights.** The cornermen who enter the ring could appear as huge stretched triangles. It was reproduced with MSAA and SMAA.
- **Reborn: crash on fighter select** after pressing LT several times and then moving up, on the created fighter and DLC pages.

### Changed

- **The FPS counter is off by default.** If you had already saved a choice, it is kept. F6 still shows and hides it.
- **The game starts in your system's language** when you have not chosen one, and in English when the game does not have that language.
- **RecompLauncher:** Portuguese now has its correct name in the game language list, and there is a new "Same as your PC" option.
- **Better crash reports:** the diagnostic ZIP now includes where the crash happened, when Windows reports it.

### How it was tested

- Windows, Reborn and Original: 55 minutes of back-to-back fights in each edition with constant controller input, no crash.
- PRIDE: 9 separate fights, none with broken shapes, with SMAA, MSAA 2x and MSAA 4x.
- Linux: start, menus and fighter select were checked in both editions with software rendering. Full fights on Linux and the RecompLauncher client remain unverified. Career post-fight checks covered Reborn.

**Antivirus scan:** VirusTotal reported one Trapmine detection on each of the two internal Windows executables. The Windows ZIP and Linux AppImage had zero detections.

### How to update

- Open the launcher and accept the update, or download the file below. Your saves and settings are kept.
- **Windows:** extract the ZIP and open `UFC3.exe`. **Linux:** make the AppImage executable and open it.

### Thank you

Thanks to everyone who reported the crash and sent logs within hours of the 1.13 release: @DDDMinh (#36), @carlosrinconc23-ux (#37), @cm447868-code (#38) and @pablofavacho (#39). Your reports put this fix at the top of the list.

If the game still closes by itself, please open an [issue](https://github.com/monscriser/UFC3MONS/issues) with the ZIP from the launcher's Diagnostics tab.

</details>

<details>
<summary><b>Português (Brasil)</b></summary>

A 1.14 é uma atualização de estabilidade. Se a 1.13 fechava sozinha depois de algumas lutas, atualize.

Os arquivos do jogo não estão incluídos: você precisa da sua própria cópia.

### Corrigido

- **O jogo fechando depois de algumas lutas** (`0xC0000374` / `-1073740940`, memória corrompida). Duas partes do jogo podiam ler o controle ao mesmo tempo e estragar a mesma memória. Agora a leitura é feita uma de cada vez. O mesmo defeito existia na versão Linux e também foi corrigido.
- **Um crash raro ao fechar o jogo**, que deixava o mesmo código de erro.
- **Um crash raro durante as lutas no Vulkan Native**, quando o jogo liberava memória no mesmo instante em que o renderizador escrevia nela.
- **Formas explodindo depois das lutas do PRIDE.** Os córneres que entram no ringue podiam aparecer como triângulos enormes e esticados. O problema foi reproduzido com MSAA e SMAA.
- **Reborn: crash na seleção de lutadores** ao apertar LT várias vezes e depois ir para cima, nas páginas de lutadores criados e de DLC.

### Mudou

- **O contador de FPS vem desligado por padrão.** Se você já tinha salvo uma escolha, ela é mantida. O F6 continua mostrando e escondendo.
- **O jogo começa no idioma do seu sistema** quando você ainda não escolheu um, e em inglês quando o jogo não tem esse idioma.
- **RecompLauncher:** o português agora aparece com o nome certo na lista de idiomas do jogo, e há a opção nova "Same as your PC" (igual ao do PC).
- **Relatórios de crash melhores:** o ZIP de diagnóstico agora inclui onde o crash aconteceu, quando o Windows informa.

### Como foi testado

- Windows, Reborn e Original: 55 minutos de lutas seguidas em cada edição, com uso constante do controle, sem crash.
- PRIDE: 9 lutas separadas, nenhuma com formas quebradas, com SMAA, MSAA 2x e MSAA 4x.
- Linux: abertura, menus e seleção de lutadores foram conferidos nas duas edições, com renderização por software. Lutas completas no Linux e o cliente do RecompLauncher ainda não foram validados. O pós-luta da Carreira foi conferido no Reborn.

**Análise de antivírus:** o VirusTotal registrou uma detecção do Trapmine em cada um dos dois executáveis internos do Windows. O ZIP do Windows e o AppImage do Linux tiveram zero detecções.

### Como atualizar

- Abra o launcher e aceite a atualização, ou baixe o arquivo abaixo. Seus saves e configurações são mantidos.
- **Windows:** extraia o ZIP e abra o `UFC3.exe`. **Linux:** torne o AppImage executável e abra.

### Agradecimentos

Obrigado a quem avisou do crash e mandou os logs poucas horas depois da 1.13: @DDDMinh (#36), @carlosrinconc23-ux (#37), @cm447868-code (#38) e @pablofavacho (#39). Os relatos de vocês colocaram essa correção no topo da lista.

Se o jogo ainda fechar sozinho, abra uma [issue](https://github.com/monscriser/UFC3MONS/issues) com o ZIP da aba Diagnóstico do launcher.

</details>

<details>
<summary><b>Español</b></summary>

La 1.14 es una actualización de estabilidad. Si la 1.13 se cerraba sola después de algunas peleas, actualiza.

Los archivos del juego no están incluidos: necesitas tu propia copia.

### Corregido

- **El juego se cerraba después de algunas peleas** (`0xC0000374` / `-1073740940`, memoria dañada). Dos partes del juego podían leer el mando al mismo tiempo y dañar la misma memoria. Ahora la lectura se hace de una en una. El mismo defecto estaba en la versión de Linux y también se corrigió.
- **Un cierre inesperado poco frecuente al salir del juego**, que dejaba el mismo código de error.
- **Un cierre inesperado poco frecuente durante las peleas en Vulkan Native**, cuando el juego liberaba memoria en el mismo instante en que el renderizador escribía en ella.
- **Formas que explotaban después de las peleas de PRIDE.** Los asistentes de esquina que suben al ring podían aparecer como triángulos enormes y estirados. El problema se reprodujo con MSAA y SMAA.
- **Reborn: cierre inesperado en la selección de luchadores** al pulsar LT varias veces y luego ir hacia arriba, en las páginas de luchadores creados y de DLC.

### Cambios

- **El contador de FPS viene desactivado por defecto.** Si ya habías guardado una elección, se conserva. F6 sigue mostrándolo y ocultándolo.
- **El juego empieza en el idioma de tu sistema** si todavía no elegiste uno, y en inglés si el juego no tiene ese idioma.
- **RecompLauncher:** el portugués ahora aparece con su nombre correcto en la lista de idiomas del juego, y hay una opción nueva, "Same as your PC" (igual que tu PC).
- **Mejores informes de error:** el ZIP de diagnóstico ahora incluye dónde ocurrió el fallo, cuando Windows lo informa.

### Cómo se probó

- Windows, Reborn y Original: 55 minutos de peleas seguidas en cada edición, con uso constante del mando, sin cierres.
- PRIDE: 9 peleas por separado, ninguna con formas rotas, con SMAA, MSAA 2x y MSAA 4x.
- Linux: el arranque, los menús y la selección de luchadores se comprobaron en las dos ediciones, con renderizado por software. Quedan pendientes las peleas completas en Linux y la validación en el cliente de RecompLauncher. Las pruebas posteriores al combate de Carrera cubrieron Reborn.

**Análisis antivirus:** VirusTotal registró una detección de Trapmine en cada uno de los dos ejecutables internos de Windows. El ZIP de Windows y la AppImage de Linux tuvieron cero detecciones.

### Cómo actualizar

- Abre el launcher y acepta la actualización, o descarga el archivo de abajo. Tus partidas y ajustes se conservan.
- **Windows:** extrae el ZIP y abre `UFC3.exe`. **Linux:** haz ejecutable la AppImage y ábrela.

### Agradecimientos

Gracias a quienes avisaron del cierre y enviaron sus registros pocas horas después de la 1.13: @DDDMinh (#36), @carlosrinconc23-ux (#37), @cm447868-code (#38) y @pablofavacho (#39). Sus informes pusieron esta corrección en lo más alto de la lista.

Si el juego todavía se cierra solo, abre una [issue](https://github.com/monscriser/UFC3MONS/issues) con el ZIP de la pestaña Diagnóstico del launcher.

</details>

### SHA-256

| File | SHA-256 |
|---|---|
| UFC3MONS-1.14-Windows.zip | `ce7dffb5fb1ea96cd19bf20465cbe96ccbac117cb6bf3f871b31576d99d4ff7c` |
| UFC3MONS-1.14-Linux-x86_64.AppImage | `87529bb98c2abd4aed894c1adeb94e8d6af72bbff109f1a3de9a63830706e3e1` |
