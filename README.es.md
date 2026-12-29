# UFC UNDISPUTED 3 - UFC3MONS RECOMP

<!-- UFC3MONS 1.16.1 -->

[English](README.md) · [Português (Brasil)](README.pt-BR.md) · **Español**

### Proyecto experimental nativo para PC, Windows y Linux

> 🎯 **Enfoque principal: el mod Reborn.** UFC3MONS se hace primero para el mod de la comunidad **UFC Undisputed Reborn**. Reborn
> recibe más pruebas y más correcciones; el juego Original también es compatible. El mérito de Reborn es de sus creadores.

**UFC3MONS** es un proyecto experimental y no oficial que ejecuta UFC Undisputed 3 de forma nativa en PC, en Windows y Linux. Usa
recompilación estática con ReXGlue y, desde la 1.13, un renderizador Vulkan nativo (basado en NativeXRenderer) por defecto.

> **La versión 1.16.1** corrige texturas ausentes en tarjetas con poca memoria y cierres de Reborn 1.2 al iniciar Bare Knuckle, elegir pesos pesados en WBC o terminar un combate.
>
> **La versión 1.16** ya está disponible: **soporte experimental para UFC Undisputed Reborn 1.2** (las 8 organizaciones,
> detección automática de edición, compilaciones PGO y STANDARD), correcciones de piel y retratos de CAF, opción de vibración del
> mando (#45), saltar introducción, actualizador de Linux (AppImage) corregido y Pack de Texturas HD v6.
>
> **La versión 1.15.2** ya está disponible: elige entre dos versiones del juego en el launcher (PGO o STANDARD), y el pantalón ya
> no se ve por encima de la camiseta después de la pelea en Reborn y Original. Vulkan Legacy salió del launcher.
>
> **La versión 1.13** es la mayor actualización desde el inicio del proyecto: renderizador Vulkan Native, FXAA/SMAA/MSAA, FSR 3.1,
> DLSS y XeSS, generación de fotogramas, texturas HD opcionales, carga de la pelea en el Modo Carrera un 42 % más rápida, un
> launcher nuevo, copias de seguridad de la partida y actualizaciones dentro del launcher. Reúne el trabajo interno de las
> versiones 1.10, 1.11 y 1.12. [Lee las notas de las versiones](https://github.com/monscriser/UFC3MONS/releases). Los archivos del juego
> no están incluidos: necesitas tu propia copia.

[Ver el código](https://github.com/monscriser/UFC3MONS/tree/main/app) · [Releases](https://github.com/monscriser/UFC3MONS/releases) · [Sitio del proyecto](https://monscriser.github.io/UFC3MONS/) · [Informar un problema](https://github.com/monscriser/UFC3MONS/issues)

<p align="center">
  <img src="docs/img/1.13/launcher-home.es.jpg" width="49%" alt="Launcher de UFC3MONS, pestaña Inicio">
  <img src="docs/img/1.13/reborn-career-walkout.jpg" width="49%" alt="Entrada del luchador en una pelea del Modo Carrera de Reborn">
</p>
<p align="center">
  <img src="docs/img/1.13/original-fight.jpg" width="49%" alt="Original, presentación del luchador antes de una Exhibición">
  <img src="docs/img/1.13/original-arena.jpg" width="49%" alt="Original, selección de arena y árbitro">
</p>
<p align="center"><sub>Launcher (Windows) · entrada en el Modo Carrera de Reborn · presentación en el Original · selección de arena en el Original.
Capturas del juego: 1.13, Vulkan Native, 1280×720, SMAA.</sub></p>

## UFC Undisputed 3 en PC: resumen rápido

| Función | Estado / detalles |
| --- | --- |
| Windows | Modo Carrera y Exhibición de Reborn jugables; Original jugable |
| Linux | AppImage que se actualiza solo y conserva el nombre del archivo; FSR 3.1 y generación de fotogramas; ROG Ally / Steam Deck |
| Gráficos | Vulkan Native; juego en versión PGO o STANDARD; resolución interna de 540p a 2160p; FXAA, SMAA, MSAA; FSR 1, FSR 3.1, DLSS, XeSS |
| Generación de fotogramas | AMD FSR 3.1 y NVIDIA DLSS, 30→60 y 60→120, desactivada por defecto |
| Texturas HD | Paquete opcional de 2.782 texturas, descargado, verificado e instalado por el launcher |
| Shaders | Se compilan una vez en el primer inicio, con barra de progreso (también desde el Modo Juego de Steam en Linux) |
| Partidas | Copia en ZIP junto al juego en cada inicio; restauración desde el menú F1 del juego |
| Audio | Comentarios completos, incluidos los anuncios de Bruce Buffer |
| Controles | Mando con iconos de Xbox, PlayStation o Switch, teclado configurable, ratón en el stick derecho |
| Ediciones | Carpeta de Reborn, Original (XEX o carpeta) o ISO, leída directamente sin extraer |
| Launcher | Portugués (Brasil), inglés y español; Añadir a Steam con ilustraciones; perfil de RecompLauncher; ZIP de diagnóstico |
| Logros | Logros sin conexión en lugar de los 8 de Xbox Live; pestaña Trofeos |
| Contenido del juego | Se necesita aparte; no se distribuye aquí |

Todas las funciones están en Reborn y en el Original; solo la traducción al portugués es de Reborn, porque el Original ya tiene la suya.

## Rendimiento

Mediciones reales; una ejecución por variante salvo que se indique. PC: Ryzen 7 5700X, RTX 5060 Ti, Windows 11, Exhibición en
Reborn a 1280×720 con la caché de shaders lista.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/1.13/pc-60fps.es.dark.svg">
  <img src="docs/img/1.13/pc-60fps.es.light.svg" alt="1.9 frente a 1.13 a 60 FPS: 0,1 % low, peor fotograma y carga de la pelea">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/1.13/pc-native.es.dark.svg">
  <img src="docs/img/1.13/pc-native.es.light.svg" alt="Vulkan Native: uso de la GPU, consumo, memoria de vídeo y FPS sin límite frente a la 1.9">
</picture>

Vulkan Native cuesta alrededor de 1 ms más de CPU por fotograma en el hilo del juego y alrededor de 1,1 GB más de RAM; por eso el
mínimo sigue en 8 GB.

<details>
<summary><b>ROG Ally y un portátil modesto (GeForce MX130)</b></summary>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/1.13/ally.es.dark.svg">
  <img src="docs/img/1.13/ally.es.light.svg" alt="ROG Ally: FPS medio y energía por resolución interna, y FPS por TDP">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/1.13/mx130.es.dark.svg">
  <img src="docs/img/1.13/mx130.es.light.svg" alt="Portátil con GeForce MX130: FPS medio por resolución interna">
</picture>

- **ROG Ally:** 60 FPS de 540p a 1440p internos; 1080p nativo mantiene 60 FPS hasta 12 W. FSR 3.1 no ahorra energía allí: con
  batería, usa 1080p nativo o FSR 1.
- **MX130:** usa una escala interna de 0,5 a 0,75 y deja FSR y la generación de fotogramas desactivados; la GPU ya está al límite.
</details>

El rendimiento depende de la escena, el hardware, el controlador, los ajustes y el estado de la caché de shaders. La recompilación
estática por sí sola no garantiza más rendimiento que un emulador.

## Requisitos

| | Mínimo | Recomendado (60 FPS a 1080p) |
|---|---|---|
| GPU | Vulkan, nivel GeForce MX130 (2 GB) | GPU integrada del ROG Ally (Z1 Extreme) o superior; 4 GB con texturas HD |
| CPU | x86-64 con SSSE3 y SSE4.1 (SSE4.2 en Reborn para Windows) | Igual; **AVX2 no es necesario** |
| RAM | 8 GB | 8 GB o más |

Si al procesador le falta una instrucción necesaria, el launcher lo avisa antes de abrir el juego.

## Novedades

```
1.9  ── peleas seguidas del peso mosca · camisetas por organización · acentos de PT-BR en Reborn · ruleta de arenas de PRIDE
1.10 ── renderizador Vulkan Native · seis resoluciones internas · correcciones visuales de Native · bloqueos de Reborn corregidos
1.11 ── carga de la pelea −42 % · menos tirones antes y durante la pelea · cierres del Modo Carrera de la 1.9 corregidos · PGO
1.12 ── catálogo de shaders · prioridad de hilos · texturas HD · cierre del menú de pausa corregido · Native por defecto
1.13 ── FXAA/SMAA/MSAA · FSR 3.1/DLSS/XeSS · generación de fotogramas · launcher nuevo · copias de partida · actualización en el launcher
1.14 ── estabilidad: cierre tras algunas peleas corregido · formas tras las peleas de PRIDE corregidas · contador de FPS desactivado por defecto
1.15 ── ultrawide y otras relaciones de aspecto (experimental) · títulos en Carrera · Paquete HD v5 · modo portátil · actualizador silencioso en Windows
1.15.1 ── correcciones: cierre de Reborn al empezar una pelea · ratón en el menú F1 · HUD y menús en otras relaciones de aspecto · R3 en Carrera
1.15.2 ── PGO o STANDARD en el launcher · camisetas después de la pelea en Reborn y Original · Vulkan Legacy retirado
1.16.1 ── VRAM (#51) · Bare Knuckle · WBC · Reborn 1.2 (#53)
1.16   ── soporte Reborn 1.2 (experimental) · correcciones de piel y retratos CAF · vibración (#45) · saltar intro · actualizador Linux · Pack HD v6
```

La 1.10, la 1.11 y la 1.12 fueron internas y se publican juntas como 1.13. Las notas detalladas con mediciones, y la historia desde
las primeras builds, están en las [Releases](https://github.com/monscriser/UFC3MONS/releases).

## Funciones

### Launcher
- Pestañas: **Inicio, Gráficos, Trucos, Trofeos, Mods, Ajustes, Diagnóstico**.
- Origen del juego: **carpeta de Reborn, XEX/carpeta del Original o ISO** (la ISO se lee directamente); DLC de Reborn detectado.
- Descarga de texturas HD con un clic, mostrando cada etapa; **Añadir a Steam** crea el acceso directo con ilustraciones.
- Al abrirse comprueba una vez si hay una versión nueva de UFC3MONS y un paquete nuevo de texturas HD.
- **Linux:** el AppImage se actualiza desde el launcher. El archivo nuevo se prueba antes de reemplazar al anterior y conserva el
  mismo nombre y carpeta, así que los accesos directos de Steam siguen funcionando.
- Teclado configurable; compatibilidad con mando; ratón en el stick derecho (activado por defecto).
- Exportación de ZIP de diagnóstico. **Guardar registros (logs)** viene desactivado.
- Seguridad gráfica: tras un fallo de vídeo, restaura el último ajuste que funcionó o juega una vez en modo seguro.
- En Windows, la actualización se verifica (SHA-256) y vuelve sola a la versión anterior si algo falla.

<p align="center">
  <img src="docs/img/1.13/launcher-graphics.es.jpg" width="49%" alt="Launcher, pestaña Gráficos">
  <img src="docs/img/1.13/original-select.jpg" width="49%" alt="Selección de luchadores del Original">
</p>

### Gráficos, tiempo y rendimiento
- Renderizador **Vulkan Native**. El renderizador anterior (Legacy) salió del launcher en la 1.15.2.
- Resolución interna 540p, 720p, 900p, 1080p, 1440p o 2160p, ajustada por separado de la salida y del reescalador.
- Antialiasing: FXAA, SMAA (activado por defecto), MSAA 2x/4x. Reescaladores: FSR 1, FSR 3.1, DLSS, XeSS. Mapas de sombra 2x/4x.
- Generación de fotogramas (FSR 3.1, DLSS), desactivada por defecto; el contador de FPS (**F6**) distingue fotogramas reales y generados.
- Se incluye un catálogo de shaders que se compila una vez para tu tarjeta en el primer inicio: nada desaparece y la pelea no da tirones.

<details>
<summary>Antialiasing comparado (zoom de 4×)</summary>
<p align="center"><img src="docs/img/1.13/antialiasing.es.jpg" width="80%" alt="Sin AA, FXAA, SMAA, MSAA 2x y MSAA 4x"></p>
</details>

### Partidas guardadas
- En cada inicio se crea una copia en ZIP de la partida junto al juego ("UFC3MONS - Backups de save"); se conservan las 5 últimas.
- **F1 › Diagnóstico:** crea una copia al momento o elige una para restaurar en el próximo inicio (antes se copia la partida actual).

### Menú del juego (F1)
- **F1**, o Back + Start mantenidos 3 s: pausa el juego y el audio; funciona con ratón, teclado o mando (LB/RB cambian de pestaña).
- Pestañas: **Pausa** (volver, reiniciar, salir), **Gráficos** (vídeo y texturas HD), **Trucos**, **Trofeos**, **Controles** (idioma
  del juego, teclado y mando) y **Diagnóstico** (copias de la partida y registros), con el aspecto del launcher.

### Logros
- Los 8 logros que exigían Xbox LIVE se consiguen sin conexión (peleas y rachas en Exhibición, torneo, Modo Evento, dos jugadores).
- Aviso en el juego con imagen y sonido, al estilo UFC3MONS o Xbox 360 (ambos se pueden desactivar).
- Pestaña **Trofeos** en el launcher y en F1: progreso, Gamerscore, fechas de desbloqueo, filtros y logros secretos.

### Trucos (Modo Carrera, desactivados por defecto)
- **Recompensa completa en el entrenamiento automático:** entrenar en AUTO rinde lo mismo que 4 estrellas en el manual.
- **Recompensa máxima al aprender/mejorar técnicas (Auto):** aprender o mejorar un golpe en AUTO da 1.000 puntos y la recompensa máxima.
- **Habilidad al máximo en un entrenamiento** y **Entrenar todas las habilidades a la vez:** juntas, una sesión lleva todo al máximo del juego.
- **Dinero doble:** cada pelea del Modo Carrera paga el doble de Creds, hasta el límite del juego. Los trucos funcionan con el juego abierto.

### Save Editor (pestaña Trucos)
- Cambia los **Creds**, los **22 atributos** ("Todo a 100"), las **acciones restantes** y el **récord** (V-D-E) del luchador del Modo Carrera.
- El launcher vuelve a firmar la partida como hace el juego, así que el juego la acepta.
- La carpeta del luchador se copia a una copia de seguridad antes de cada escritura. Edita con el juego cerrado.

### Iconos de los botones
- Iconos de Xbox, PlayStation, Nintendo Switch o teclado en todas las pantallas del juego (en los dos renderizadores), en el launcher y en F1.
  El modo **Automático** sigue al mando en uso; con teclado, los iconos muestran tus teclas. El Switch Pro usa el orden A/B, X/Y de Nintendo.

### Reborn
- La Exhibición ya no se bloquea con el luchador de la esquina azul; bloqueo y dos cierres del Modo Carrera de la 1.9 corregidos.
- La tarjeta del luchador creado antes de la pelea muestra la ciudad natal, tres puntos fuertes y cifras de su récord, actualizadas tras cada pelea.
- Menús en portugués con una fuente que tiene letras acentuadas de verdad; 5.373 textos revisados con los términos oficiales de UFC Brasil.
- Camisetas para los **342** modelos de luchador, por organización.
- Los archivos originales del juego nunca se modifican; se crean copias compatibles en el primer inicio.
- Los luchadores de los DLC vuelven a la lista de Exhibición.

## Compatibilidad con el Original y Reborn

| Configuración | Estado actual |
| --- | --- |
| Reborn | Modo Carrera y Exhibición jugables en Windows y Linux |
| Original | Jugable desde XEX/carpeta o ISO; los luchadores creados (CAF) se guardan correctamente |
| Ambos | DLC compatible. Se agradecen más pruebas de juego, partidas, mandos y hardware |

## Primeros pasos

### Para jugadores
1. Descarga el zip de Windows o el AppImage de Linux en las [Releases](https://github.com/monscriser/UFC3MONS/releases) y comprueba
   su SHA-256 con el de las notas de la versión.
2. Abre el launcher y apúntalo a **tu propio** juego: carpeta de Reborn, XEX/carpeta del Original o ISO.
3. Opcional: descarga las texturas HD, elige resolución, antialiasing y reescalador, o usa **Añadir a Steam**.
4. Pulsa **JUGAR**. En el primer inicio los shaders se compilan una vez, con barra de progreso.

El botón **Download ZIP** de GitHub descarga el código fuente, no un juego listo. No se incluyen datos del juego, DLC ni partidas.

### Para desarrolladores
1. Lee las [dependencias y limitaciones de compilación](docs/DEPENDENCIAS.md).
2. Usa `app/common/` para el código actual del launcher y de la integración.
3. Revisa `sdk-modified/` para los cambios en la GPU y el runtime.
4. Trata `scripts/` como registro del entorno original, no como comandos de compilación portables.

Una compilación limpia aún requiere un SDK compatible, el código generado a partir de tu copia del juego y otras dependencias locales.

## Estructura del repositorio

| Ruta | Contenido |
| --- | --- |
| `app/common/` | Código compartido de la integración y del launcher |
| `app/variants/` | Archivos de integración por plataforma y edición |
| `app/fixes/` | Correcciones de entrada/presentación y muestreadores de diagnóstico opcionales |
| `sdk-modified/` | Cambios en la GPU/runtime y cabeceras de apoyo |
| `renderer/nxr-ufc3/` | Renderizador Vulkan Native (NativeXRenderer, MIT) tal como salió en la 1.15.2; cambios en `docs/decisions.md` |
| `scripts/` | Scripts de parche, compilación, empaquetado y medición (rutas locales) |
| `docs/` | Estado del desarrollo, dependencias, notas de versión, capturas y gráficos |
| `LICENSES/` | Licencias de terceros incluidas |
| `index.html` | Página del proyecto para GitHub Pages |

## Limitaciones conocidas

- Por debajo de 30 FPS la acción aún se ralentiza (entre 60 y 30 FPS la velocidad sigue siendo normal).
- Algunos menús, vídeos (Bink) y pantallas de carga van a 30 FPS o bajan por momentos.
- En el ROG Ally, una pausa de 60 a 120 ms cuando entran los luchadores (en el código del propio juego) mantiene el 1 % low cerca de 45 FPS.
- La pantalla completa exclusiva no se probó en una pantalla real; la pantalla completa sin bordes es el modo probado.
- El español está en el launcher y en la documentación, no dentro del juego.
- Las recetas históricas reutilizan objetos y cabeceras precompiladas locales. Las compilaciones portables y reproducibles están pendientes.
- El código generado del juego y `ufc_offline_memory.h` quedan fuera del código fuente a propósito.

## Informar problemas y contribuir

Abre una [issue](https://github.com/monscriser/UFC3MONS/issues) con la versión (por ejemplo 1.15.2), la edición Original/Reborn, la
versión del juego (PGO o STANDARD), el sistema, CPU, GPU, controlador, escena, modo de juego, los pasos para reproducirlo y los ajustes de
pantalla. La pestaña **Diagnóstico** exporta un ZIP con los registros; activa **Guardar registros (logs)** antes, juega y después
expórtalo. Las capturas ayudan, siempre que no tengan información personal.

No subas archivos del juego, DLC, código generado del juego ni partidas personales a issues públicas.

## Créditos y licencias

Gracias a las personas y proyectos cuyo trabajo e ideas dieron forma a este proyecto:
- [ReXGlue](https://github.com/rexglue/rexglue-sdk) y [Xenia](https://xenia.jp/): base de la recompilación estática y de la compatibilidad.
- [NativeXRenderer](https://github.com/ElGuslml/NativeXRenderer) (ElGuslml): base del renderizador Vulkan Native. [DiligentCore](https://github.com/DiligentGraphics/DiligentCore): capa gráfica.
- [WWE SVR 2010 RECOMP](https://github.com/nefariousjosiah/WWE-SVR2010-RECOMP) (nefariousjosiah): ideas para cargar las peleas más rápido y aliviar la CPU.
- [UFC3ReX](https://github.com/360recomper/UFC3ReX) (360recomper): ideas detrás de varias correcciones. Estudiamos cómo se explicó
  cada problema y escribimos nuestra propia implementación; no se incluye código de UFC3ReX.
- [UFC3MONS-Cheat-Table](https://github.com/Tostika/UFC3MONS-Cheat-Table) (Tostika): referencia importante para la pestaña Trucos.
- [SpartanPort](https://github.com/FelipePrado0/SpartanPort): referencia para el diseño del launcher nuevo. [SavageWindRecomp](https://github.com/Revivedx/SavageWindRecomp) (Revivedx): la idea de la actualización del
  AppImage que conserva el nombre del archivo. El trabajo de rendimiento de [HydroThunderPORT](https://github.com/monscriser/HydroThunderPORT) inspiró varias optimizaciones.
- Correcciones adaptadas de [skullburglar](https://github.com/nlwstein/skullburglar) (nlwstein), [RecompiledHaloReach](https://github.com/Dyotson/RecompiledHaloReach) (Dyotson), [pgr4-native](https://github.com/shaunsingh/pgr4-native) (shaunsingh), [Xenia
  Canary](https://github.com/xenia-canary/xenia-canary) y [Xenia Edge](https://github.com/has207/xenia-edge).
- [AMD FidelityFX (FSR 1, FSR 3.1, generación de fotogramas, CAS)](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK), [NVIDIA DLSS](https://github.com/NVIDIA/DLSS) y [NIS](https://github.com/NVIDIAGameWorks/NVIDIAImageScaling), [Intel XeSS](https://github.com/intel/xess), [SMAA](https://github.com/iryoku/smaa), [FXAA](https://docs.nvidia.com/gameworks/content/gameworkslibrary/graphicssamples/opengl_samples/fxaa.htm),
  [Upscayl](https://github.com/upscayl/upscayl) (texturas HD), [Dear ImGui](https://github.com/ocornut/imgui), [RenderDoc](https://renderdoc.org/) y la fuente [Barlow](https://github.com/jpt/barlow).
- [XERJ](https://xerj.org/): búsqueda local de código usada en el desarrollo.
- El equipo de [UFC Undisputed Reborn](https://discord.com/servers/undisputed-reborn-1444050108072333516), cuyo mod es el enfoque principal de UFC3MONS.

El código propio usa la licencia [MIT](LICENSE). Los archivos derivados de ReXGlue/Xenia mantienen la licencia BSD; cada componente
de terceros mantiene la suya. Consulta los [avisos de terceros](THIRD_PARTY_NOTICES.md) y las [LICENSES](LICENSES/).

UFC3MONS es un proyecto no oficial de la comunidad, sin relación con los desarrolladores, distribuidoras o titulares de las marcas
del juego original, ni respaldado por ellos. Los nombres, el arte y el contenido de UFC Undisputed 3 pertenecen a sus titulares. Este
repositorio no concede licencia sobre esos materiales.
