# UFC UNDISPUTED 3 - UFC3MONS RECOMP

<!-- UFC3MONS 1.16.1 -->

[English](README.md) · **Português (Brasil)** · [Español](README.es.md)

### Projeto experimental nativo para PC, Windows e Linux

> 🎯 **Foco principal: o mod Reborn.** O UFC3MONS é feito primeiro para o mod da comunidade **UFC Undisputed Reborn**. O Reborn
> recebe mais testes e mais correções; o jogo Original também é suportado. O crédito do Reborn é dos seus criadores.

O **UFC3MONS** é um projeto experimental e não oficial que roda o UFC Undisputed 3 nativamente no PC, no Windows e no Linux. Usa
recompilação estática com o ReXGlue e, desde a 1.13, um renderizador Vulkan nativo (baseado no NativeXRenderer) por padrão.

> **A versão 1.16.1** corrige texturas ausentes em placas com pouca memória e travamentos do Reborn 1.2 ao iniciar o Bare Knuckle, escolher pesos-pesados no WBC ou terminar uma luta.
>
> **A versão 1.16** saiu: **suporte experimental ao UFC Undisputed Reborn 1.2** (todas as 8 organizações, detecção automática de
> edição, tradução PT-BR, builds PGO e STANDARD), correções de pele e retratos de CAF, opção de vibração do controle (#45),
> pular introdução, atualizador Linux (AppImage) corrigido e Pack de Texturas HD v6.
>
> **A versão 1.15.2** saiu: escolha entre duas versões do jogo no launcher (PGO ou STANDARD), e o calção não aparece mais por
> cima da camisa depois da luta no Reborn e no Original. O Vulkan Legacy saiu do launcher.
>
> **A versão 1.13** é a maior atualização desde o início do projeto: renderizador Vulkan Native, FXAA/SMAA/MSAA, FSR 3.1, DLSS e
> XeSS, geração de quadros, texturas HD opcionais, carregamento da luta na Carreira 42% mais rápido, launcher novo, backup do save
> e atualização dentro do launcher. Junta o trabalho interno das versões 1.10, 1.11 e 1.12.
> [Leia as notas das versões](https://github.com/monscriser/UFC3MONS/releases). Os arquivos do jogo não estão incluídos: você precisa
> da sua própria cópia.

[Ver o código](https://github.com/monscriser/UFC3MONS/tree/main/app) · [Releases](https://github.com/monscriser/UFC3MONS/releases) · [Site do projeto](https://monscriser.github.io/UFC3MONS/) · [Relatar um problema](https://github.com/monscriser/UFC3MONS/issues)

<p align="center">
  <img src="docs/img/1.13/launcher-home.pt-BR.jpg" width="49%" alt="Launcher do UFC3MONS, aba Início">
  <img src="docs/img/1.13/reborn-career-walkout.jpg" width="49%" alt="Entrada do lutador numa luta da Carreira do Reborn">
</p>
<p align="center">
  <img src="docs/img/1.13/reborn-news-ptbr.jpg" width="49%" alt="Notícias de MMA da Carreira do Reborn em português">
  <img src="docs/img/1.13/reborn-create-fighter.jpg" width="49%" alt="Criação de lutador no Reborn">
</p>
<p align="center"><sub>Launcher (Windows) · entrada na Carreira do Reborn · notícias da Carreira em português · criação de lutador no Reborn.
Capturas do jogo: 1.13, Vulkan Native, 1280×720, SMAA.</sub></p>

## Novidades da 1.15 em imagens

<p align="center">
  <img src="docs/img/1.15/reborn-32x9-title-hd.jpg" width="100%" alt="UFC3MONS 1.15 — Tela inicial Reborn em 32:9 (3840x1080) BC7 HD">
</p>
<p align="center">
  <img src="docs/img/1.15/reborn-32x9-fight.jpg" width="100%" alt="UFC3MONS 1.15 — Luta Reborn em 32:9 (3840x1080) Hor+ nativo">
</p>
<p align="center">
  <img src="docs/img/1.15/reborn-21x9-fight.jpg" width="49%" alt="UFC3MONS 1.15 — Luta Reborn em 21:9 (2520x1080) Hor+ com sombras limpas">
  <img src="docs/img/1.15/reborn-4x3-fight.jpg" width="49%" alt="UFC3MONS 1.15 — Luta Reborn em 4:3 Vert+ com lutadores 1:1 e HUD ajustado">
</p>
<p align="center">
  <img src="docs/img/1.15/reborn-32x9-select.jpg" width="49%" alt="UFC3MONS 1.15 — Seleção de lutadores em 32:9 com degradês contínuos e ícones alinhados">
  <img src="docs/img/1.15/original-32x9-fight.jpg" width="49%" alt="UFC3MONS 1.15 — Edição Original em 32:9 Hor+">
</p>
<p align="center">
  <img src="docs/img/1.15/career-title-prefight.jpg" width="49%" alt="UFC3MONS 1.15 — Cartão pré-luta da Carreira com título real de campeão">
  <img src="docs/img/1.15/career-hd-banners-before-after.jpg" width="49%" alt="UFC3MONS 1.15 — Pacote HD v5: antes e depois dos 89 novos banners da Carreira">
</p>
<p align="center"><sub>1.15 em Vulkan Native: tela inicial 32:9 BC7 HD · luta 32:9 Hor+ · 21:9 Hor+ e 4:3 Vert+ · seleção 32:9 e edição Original · título de campeão na Carreira e banners HD v5.</sub></p>

## UFC Undisputed 3 no PC: visão rápida

| Recurso | Situação / detalhes |
| --- | --- |
| Windows | Carreira e Exibição do Reborn jogáveis; Original jogável |
| Linux | AppImage que se atualiza e mantém o nome do arquivo; FSR 3.1 e geração de quadros; ROG Ally / Steam Deck |
| Gráficos | Vulkan Native; jogo em versão PGO ou STANDARD; **Proporções Dinâmicas / Ultrawide *(experimental — relate bugs nas Issues)*** (Automático, 16:9, 16:10, 21:9, 32:9, 4:3, 5:4, Personalizada); 540p–2160p; FXAA, SMAA, MSAA; FSR 1/3.1, DLSS, XeSS |
| Geração de quadros | AMD FSR 3.1 e NVIDIA DLSS, 30→60 e 60→120, desligada por padrão |
| Texturas HD | Pacote opcional **v5 (2.905 texturas, +89 banners da Carreira)** salvo ao lado do jogo, baixado e atualizado pelo launcher |
| Shaders | Compilados uma vez na primeira abertura, com barra de progresso (também pelo Modo Jogo da Steam no Linux) |
| Saves | Backup em ZIP ao lado do jogo (mantém os 2 automáticos mais recentes; manuais nunca são apagados); migração automática verificada por SHA-256; restauração pelo menu F1 |
| Áudio | Narração completa, incluindo os anúncios do Bruce Buffer |
| Controles | Controle com ícones de Xbox, PlayStation ou Switch, teclado configurável, mouse no analógico direito |
| Edições | Pasta do Reborn, Original (XEX ou pasta) ou ISO, lida direto sem extrair |
| Launcher | PT-BR / EN / ES; **Modo Portátil (`portable.txt`)**; atualizador sem CMD no Windows e corrigido no Linux/ROG Ally; janela de shaders com tema escuro; RecompLauncher (`--prepare` + HMM); Adicionar à Steam |
| Conquistas | Conquistas offline no lugar das 8 do Xbox Live; aba Troféus |
| Conteúdo do jogo | Necessário à parte; não é distribuído aqui |

Todas as funções valem no Reborn e no Original; só a tradução para o português é do Reborn, porque o Original já tem a sua.

## Desempenho

Medições reais; uma rodada por variante salvo indicação. PC: Ryzen 7 5700X, RTX 5060 Ti, Windows 11, Exibição no Reborn a
1280×720 com o cache de shaders pronto.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/1.13/pc-60fps.pt-BR.dark.svg">
  <img src="docs/img/1.13/pc-60fps.pt-BR.light.svg" alt="1.9 contra 1.13 a 60 FPS: 0,1% low, pior quadro e carregamento da luta">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/1.13/pc-native.pt-BR.dark.svg">
  <img src="docs/img/1.13/pc-native.pt-BR.light.svg" alt="Vulkan Native: uso da GPU, consumo, memória de vídeo e FPS sem limite contra a 1.9">
</picture>

O Vulkan Native custa cerca de 1 ms a mais de CPU por quadro na thread do jogo e cerca de 1,1 GB a mais de RAM; por isso o mínimo
continua em 8 GB.

<details>
<summary><b>ROG Ally e um notebook fraco (GeForce MX130)</b></summary>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/1.13/ally.pt-BR.dark.svg">
  <img src="docs/img/1.13/ally.pt-BR.light.svg" alt="ROG Ally: FPS médio e energia por resolução interna, e FPS por TDP">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/1.13/mx130.pt-BR.dark.svg">
  <img src="docs/img/1.13/mx130.pt-BR.light.svg" alt="Notebook com GeForce MX130: FPS médio por resolução interna">
</picture>

- **ROG Ally:** 60 FPS de 540p a 1440p internos; 1080p nativo segura os 60 FPS até 12 W. O FSR 3.1 não economiza energia ali: na
  bateria, use 1080p nativo ou FSR 1.
- **MX130:** use escala interna de 0,5 a 0,75 e deixe o FSR e a geração de quadros desligados; a GPU já está no limite.
</details>

O desempenho depende da cena, do hardware, do driver, das configurações e do cache de shaders. A recompilação estática sozinha
não garante desempenho maior que o de um emulador.

## Requisitos

| | Mínimo | Recomendado (60 FPS a 1080p) |
|---|---|---|
| GPU | Vulkan, nível da GeForce MX130 (2 GB) | GPU integrada do ROG Ally (Z1 Extreme) ou melhor; 4 GB com texturas HD |
| CPU | x86-64 com SSSE3 e SSE4.1 (SSE4.2 no Reborn para Windows) | O mesmo; **AVX2 não é necessário** |
| RAM | 8 GB | 8 GB ou mais |

Se faltar alguma instrução necessária no processador, o launcher avisa antes de abrir o jogo.

## Novidades

```
1.9  ── lutas seguidas do peso-mosca · camisas por organização · acentos do PT-BR no Reborn · roleta de arenas do PRIDE
1.10 ── renderizador Vulkan Native · seis resoluções internas · correções visuais do Native · travamentos do Reborn corrigidos
1.11 ── carregamento da luta −42% · menos travadas antes e durante a luta · fechamentos da Carreira da 1.9 corrigidos · PGO
1.12 ── catálogo de shaders · prioridade das threads · texturas HD · falha do menu de pausa corrigida · Native vira o padrão
1.13 ── FXAA/SMAA/MSAA · FSR 3.1/DLSS/XeSS · geração de quadros · launcher novo · backup do save · atualização no launcher
1.14 ── estabilidade: crash depois de algumas lutas corrigido · formas do pós-luta do PRIDE corrigidas · contador de FPS desligado por padrão
1.15 ── ultrawide e outras proporções (experimental) · títulos na Carreira · Pacote HD v5 · modo portátil · atualizador silencioso no Windows
1.15.1 ── correções: Reborn fechando no começo da luta · mouse no menu F1 · HUD e menus em outras proporções · R3 na Carreira
1.15.2 ── PGO ou STANDARD no launcher · camisas depois da luta no Reborn e no Original · Vulkan Legacy retirado
1.16.1 ── VRAM (#51) · Bare Knuckle · WBC · Reborn 1.2 (#53)
1.16   ── suporte ao Reborn 1.2 (experimental) · correções de pele e retratos de CAF · vibração (#45) · pular intro · atualizador Linux · Pack HD v6
```

A 1.10, a 1.11 e a 1.12 foram internas e saem juntas como 1.13. As notas detalhadas com as medições, e o histórico desde as
primeiras builds, estão nas [Releases](https://github.com/monscriser/UFC3MONS/releases).

## Recursos

### Launcher
- Abas: **Início, Gráficos, Cheats, Troféus, Mods, Configurações, Diagnóstico**.
- Fonte do jogo: **pasta do Reborn, XEX/pasta do Original ou ISO** (a ISO é lida direto); DLC do Reborn detectada.
- Download das texturas HD com um clique, mostrando cada etapa; **Adicionar à Steam** cria o atalho com as artes.
- Ao abrir, confere uma vez se há versão nova do UFC3MONS e pacote novo de texturas HD.
- **Linux:** o AppImage se atualiza de dentro do launcher. O arquivo novo é testado antes de substituir o antigo e fica com o mesmo
  nome e pasta, então os atalhos da Steam continuam funcionando.
- Teclado configurável; suporte a controle; mouse no analógico direito (ligado por padrão).
- Exportação de ZIP de diagnóstico. **Gravar registros (logs)** vem desligado.
- Segurança dos gráficos: depois de uma falha de vídeo, restaure a última configuração que funcionou ou jogue uma vez no modo seguro.
- No Windows, a atualização é conferida (SHA-256) e volta sozinha à versão anterior se algo falhar.

<p align="center">
  <img src="docs/img/1.13/launcher-graphics.pt-BR.jpg" width="49%" alt="Launcher, aba Gráficos">
  <img src="docs/img/1.13/original-select.jpg" width="49%" alt="Seleção de lutadores do Original">
</p>

### Gráficos, tempo e desempenho
- Renderizador **Vulkan Native**. O renderizador anterior (Legacy) saiu do launcher na 1.15.2.
- Resolução interna 540p, 720p, 900p, 1080p, 1440p ou 2160p, ajustada à parte da saída e do upscaler.
- Antisserrilhamento: FXAA, SMAA (ligado por padrão), MSAA 2x/4x. Upscalers: FSR 1, FSR 3.1, DLSS, XeSS. Mapas de sombra 2x/4x.
- Geração de quadros (FSR 3.1, DLSS), desligada por padrão; o contador de FPS (**F6**) separa quadros reais e gerados.
- Um catálogo de shaders vem junto e é compilado uma vez para a sua placa na primeira abertura: nada some e a luta não trava.

<details>
<summary>Antisserrilhamento comparado (zoom de 4×)</summary>
<p align="center"><img src="docs/img/1.13/antialiasing.pt-BR.jpg" width="80%" alt="Sem AA, FXAA, SMAA, MSAA 2x e MSAA 4x"></p>
</details>

### Saves
- A cada abertura, um backup em ZIP do save é criado ao lado do jogo ("UFC3MONS - Backups de save"); os 5 últimos ficam guardados.
- **F1 › Diagnóstico:** crie um backup na hora ou escolha um para restaurar na próxima abertura (o save atual é copiado antes).

### Menu do jogo (F1)
- **F1**, ou Back + Start segurados por 3 s: pausa o jogo e o áudio; funciona com mouse, teclado ou controle (LB/RB trocam de aba).
- Abas: **Pausa** (voltar, reiniciar, sair), **Gráficos** (vídeo e texturas HD), **Cheats**, **Troféus**, **Controles** (idioma
  do jogo, teclado e controle) e **Diagnóstico** (backups do save e registros), com o visual do launcher.

### Conquistas
- As 8 conquistas que exigiam Xbox LIVE são ganhas offline (lutas e sequências na Exibição, torneio, Modo Evento, dois jogadores).
- Aviso no jogo com figura e som, no estilo UFC3MONS ou Xbox 360 (os dois podem ser desligados).
- Aba **Troféus** no launcher e no F1: progresso, Gamerscore, data dos desbloqueios, filtros e conquistas secretas.

### Cheats (Carreira, desligados por padrão)
- **Recompensa completa no treino automático:** o treino em AUTO rende o mesmo que 4 estrelas no treino manual.
- **Recompensa máxima ao aprender/aprimorar técnica (Auto):** aprender ou melhorar um golpe em AUTO rende 1.000 pontos e a recompensa máxima.
- **Habilidade no máximo em um treino** e **Treinar todas as habilidades de uma vez:** juntas, uma sessão leva tudo ao máximo do jogo.
- **Dinheiro em dobro:** cada luta da Carreira paga o dobro de Creds, até o limite do jogo. Os cheats funcionam com o jogo aberto.

### Save Editor (aba Cheats)
- Altere os **Creds**, os **22 atributos** ("Tudo em 100"), as **ações restantes** e o **cartel** (V-D-E) do lutador da Carreira.
- O launcher assina o save de novo como o jogo faz, então o jogo aceita o arquivo.
- A pasta do lutador é copiada para um backup antes de cada gravação. Edite com o jogo fechado.

### Ícones dos botões
- Ícones de Xbox, PlayStation, Nintendo Switch ou teclado em todas as telas do jogo (nos dois renderizadores), no launcher e no F1.
  O modo **Automático** segue o controle em uso; no teclado, os ícones mostram as suas teclas. O Switch Pro usa a ordem A/B, X/Y da Nintendo.

### Reborn
- A Exibição não trava mais no lutador do corner azul; travamento e dois fechamentos da Carreira vindos da 1.9 corrigidos.
- A ficha do lutador criado antes da luta mostra cidade natal, três pontos fortes e números do cartel, atualizados a cada luta.
- Menus com uma fonte que tem letras acentuadas de verdade; 5.373 textos revistos com os termos oficiais do UFC Brasil.
- Camisas para todos os **342** modelos de lutador, por organização.
- Os arquivos originais do jogo nunca são alterados; cópias compatíveis são criadas na primeira abertura.
- Os lutadores das DLCs voltaram à lista da Exibição.

## Compatibilidade com o Original e o Reborn

| Configuração | Situação atual |
| --- | --- |
| Reborn | Carreira e Exibição jogáveis no Windows e no Linux |
| Original | Jogável a partir de XEX/pasta ou ISO; lutadores criados (CAF) salvam corretamente |
| Os dois | DLC suportada. Mais testes de jogo, saves, controles e hardware continuam bem-vindos |

## Como começar

### Para jogadores
1. Baixe o zip do Windows ou o AppImage do Linux nas [Releases](https://github.com/monscriser/UFC3MONS/releases) e confira o
   SHA-256 com o das notas da versão.
2. Abra o launcher e aponte para o **seu próprio** jogo: pasta do Reborn, XEX/pasta do Original ou ISO.
3. Opcional: baixe as texturas HD, escolha resolução, antisserrilhamento e upscaler, ou use **Adicionar à Steam**.
4. Aperte **JOGAR**. Na primeira abertura os shaders são compilados uma vez, com barra de progresso.

O botão **Download ZIP** do GitHub baixa o código-fonte, não um jogo pronto. Nenhum dado do jogo, DLC ou save está incluído.

### Para desenvolvedores
1. Leia as [dependências e limitações da compilação](docs/DEPENDENCIAS.md).
2. Use `app/common/` para o código atual do launcher e da integração.
3. Veja `sdk-modified/` para as mudanças na GPU e no runtime.
4. Trate `scripts/` como registro do ambiente original, não como comandos de compilação portáteis.

Uma compilação limpa ainda exige um SDK compatível, o código gerado a partir da sua cópia do jogo e outras dependências locais.

## Estrutura do repositório

| Caminho | Conteúdo |
| --- | --- |
| `app/common/` | Código compartilhado da integração e do launcher |
| `app/variants/` | Arquivos de integração por plataforma e edição |
| `app/fixes/` | Correções de entrada/apresentação e amostradores de diagnóstico opcionais |
| `sdk-modified/` | Mudanças na GPU/runtime e cabeçalhos de apoio |
| `renderer/nxr-ufc3/` | Renderizador Vulkan Native (NativeXRenderer, MIT) como saiu na 1.15.2; mudanças em `docs/decisions.md` |
| `scripts/` | Scripts de patch, compilação, empacotamento e medição (caminhos locais) |
| `docs/` | Estado do desenvolvimento, dependências, notas de versão, capturas e gráficos |
| `LICENSES/` | Licenças de terceiros incluídas |
| `index.html` | Página do projeto para o GitHub Pages |

## Limitações conhecidas

- Abaixo de 30 FPS a ação ainda fica lenta (entre 60 e 30 FPS a velocidade continua normal).
- Alguns menus, vídeos (Bink) e telas de carregamento rodam a 30 FPS ou caem por instantes.
- No ROG Ally, uma parada de 60 a 120 ms na entrada dos lutadores (no código do próprio jogo) segura o 1% low perto de 45 FPS.
- A tela cheia exclusiva não foi testada numa tela real; a tela cheia sem bordas é o modo testado.
- O espanhol está no launcher e na documentação, não dentro do jogo.
- As receitas históricas reaproveitam objetos e cabeçalhos pré-compilados locais. Compilações portáteis e reproduzíveis estão pendentes.
- O código gerado do jogo e o `ufc_offline_memory.h` ficam de fora do código-fonte de propósito.

## Relatar problemas e contribuir

Abra uma [issue](https://github.com/monscriser/UFC3MONS/issues) com a versão (por exemplo 1.15.2), a edição Original/Reborn, a
versão do jogo (PGO ou STANDARD), o sistema, CPU, GPU, driver, cena, modo de jogo, os passos para reproduzir e as opções de tela. A
aba **Diagnóstico** exporta um ZIP com os registros; ligue **Gravar registros (logs)** antes, jogue e depois exporte. Capturas de
tela ajudam, desde que sem informações pessoais.

Não envie arquivos do jogo, DLC, código gerado do jogo nem saves pessoais em issues públicas.

## Créditos e licenças

Obrigado às pessoas e aos projetos cujo trabalho e ideias moldaram este projeto:
- [ReXGlue](https://github.com/rexglue/rexglue-sdk) e [Xenia](https://xenia.jp/): base da recompilação estática e da compatibilidade.
- [NativeXRenderer](https://github.com/ElGuslml/NativeXRenderer) (ElGuslml): base do renderizador Vulkan Native. [DiligentCore](https://github.com/DiligentGraphics/DiligentCore): camada gráfica.
- [WWE SVR 2010 RECOMP](https://github.com/nefariousjosiah/WWE-SVR2010-RECOMP) (nefariousjosiah): ideias para carregar as lutas mais rápido e aliviar a CPU.
- [UFC3ReX](https://github.com/360recomper/UFC3ReX) (360recomper): ideias por trás de várias correções. Estudamos como cada
  problema foi explicado e escrevemos a nossa própria implementação; nenhum código do UFC3ReX está incluído.
- [UFC3MONS-Cheat-Table](https://github.com/Tostika/UFC3MONS-Cheat-Table) (Tostika): referência importante para a aba Cheats.
- [SpartanPort](https://github.com/FelipePrado0/SpartanPort): referência para o visual do launcher novo. [SavageWindRecomp](https://github.com/Revivedx/SavageWindRecomp) (Revivedx): a ideia da atualização do AppImage
  que mantém o nome do arquivo. O trabalho de desempenho do [HydroThunderPORT](https://github.com/monscriser/HydroThunderPORT) inspirou várias otimizações.
- Correções adaptadas de [skullburglar](https://github.com/nlwstein/skullburglar) (nlwstein), [RecompiledHaloReach](https://github.com/Dyotson/RecompiledHaloReach) (Dyotson), [pgr4-native](https://github.com/shaunsingh/pgr4-native) (shaunsingh), [Xenia
  Canary](https://github.com/xenia-canary/xenia-canary) e [Xenia Edge](https://github.com/has207/xenia-edge).
- [AMD FidelityFX (FSR 1, FSR 3.1, geração de quadros, CAS)](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK), [NVIDIA DLSS](https://github.com/NVIDIA/DLSS) e [NIS](https://github.com/NVIDIAGameWorks/NVIDIAImageScaling), [Intel XeSS](https://github.com/intel/xess), [SMAA](https://github.com/iryoku/smaa), [FXAA](https://docs.nvidia.com/gameworks/content/gameworkslibrary/graphicssamples/opengl_samples/fxaa.htm),
  [Upscayl](https://github.com/upscayl/upscayl) (texturas HD), [Dear ImGui](https://github.com/ocornut/imgui), [RenderDoc](https://renderdoc.org/) e a fonte [Barlow](https://github.com/jpt/barlow).
- [XERJ](https://xerj.org/): busca local de código usada no desenvolvimento.
- A equipe do [UFC Undisputed Reborn](https://discord.com/servers/undisputed-reborn-1444050108072333516), cujo mod é o foco principal do UFC3MONS.

O código próprio usa a licença [MIT](LICENSE). Os arquivos derivados do ReXGlue/Xenia mantêm a licença BSD; cada componente de
terceiros mantém a sua. Veja os [avisos de terceiros](THIRD_PARTY_NOTICES.md) e as [LICENSES](LICENSES/).

O UFC3MONS é um projeto não oficial da comunidade, sem ligação com os desenvolvedores, distribuidoras ou donos das marcas do jogo
original, nem aprovado por eles. Nomes, artes e conteúdo do UFC Undisputed 3 pertencem aos seus donos. Este repositório não concede
licença sobre esses materiais.
