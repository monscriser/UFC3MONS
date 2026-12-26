# Dependências e partes que ficam fora do git

Consulte [BUILDING.md](BUILDING.md) para compilar diretamente a partir deste repositório usando o `CMakeLists.txt` raiz e o workflow `.github/workflows/build.yml`.

## O que fica fora do repositório público (por direitos autorais)

1. **Arquivos do jogo e código PPC gerado:** `default.xex`, arquivos `.pac`/`.mpc`/`.bik`/`.wmv`, e o código C++ gerado a partir da cópia do próprio jogador (`generated/`, `ufc3_init.h`, `ufc3_register`, `ufc3_recomp.*.cpp`). Todos permanecem excluídos do git.
2. **Payloads derivados do jogo/mod:** `ufc_offline_memory.h` (e os deltas binários opcionais `ufc_gym_patch.h`, `ufc_button_art_data_p6.h` e `ufc_shirt_alias_data.h`). O script [`scripts/generate_offline_memory.py`](../scripts/generate_offline_memory.py) gera `ufc_offline_memory.h` localmente a partir da cópia do jogador (ou um stub vazio para o Original), e os `#include` em `app/common/` possuem guarda `#if __has_include(...)` para compilar diretamente a partir de um clone limpo.
3. **Dependências de terceiros:** SDK ReXGlue (C++23, Vulkan, SDL, ImGui) e DiligentCore (baixadas/fornecidas no ambiente de build via `-DREXSDK_DIR` e `-DNATIVE_X_RENDERER_DILIGENT_DIR`; o `toml++` do frontdoor é obtido automaticamente pelo CMake `FetchContent`).

## Headers do renderizador legado (incluídos no repositório)

Os três headers próprios do renderizador Vulkan legado usados em `sdk-modified/beta12..beta15/gpu/` estão agora incluídos diretamente no repositório:

- `ufc_texture_set_cache_p10.h`
- `ufc_constant_set_cache.h`
- `ufc_hoist_uploads.h`

O shader próprio `kUfcLosslessSpirv` também tem seu fonte GLSL em `sdk-modified/shaders/copy_delta128.comp`.

Nenhum jogo, ISO, save, cache, captura RenderDoc ou executável proprietário é incluído neste repositório.
