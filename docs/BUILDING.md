# Building UFC3MONS from this repository

UFC3MONS keeps all copyrighted game files and code generated from the player's Xbox 360 copy of UFC Undisputed 3 out of git. Everything written for UFC3MONS itself is in this repository and can be built directly with CMake and Ninja.

## 1. Frontdoor launcher (`UFC3` / `UFC3.exe`) — no game files required

### Linux (Clang 19 + Ninja)
```bash
cmake -S . -B build-linux -G Ninja \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_BUILD_TYPE=Release \
  -DUFC3MONS_BUILD_FRONTDOOR=ON
cmake --build build-linux --target UFC3
```

### Windows (LLVM-MinGW + Ninja)
```powershell
cmake -S . -B build-win -G Ninja `
  -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-clang++ `
  -DCMAKE_RC_COMPILER=x86_64-w64-mingw32-windres `
  -DCMAKE_BUILD_TYPE=Release `
  -DUFC3MONS_BUILD_FRONTDOOR=ON
cmake --build build-win --target UFC3
```

`CMakeLists.txt` automatically fetches header-only `toml++` if `-DUFC3_TOML_INCLUDE_DIR` is not supplied.

## 2. NativeXRenderer GPU plugin (`rexgpu-native.dll` / `librexgpu-native.so`)

Requires the ReXGlue SDK (`-DREXSDK_DIR`) and DiligentCore (`-DNATIVE_X_RENDERER_DILIGENT_DIR`):
```bash
cmake -S . -B build-renderer -G Ninja \
  -DUFC3MONS_BUILD_FRONTDOOR=OFF \
  -DUFC3MONS_BUILD_RENDERER=ON \
  -DREXSDK_DIR=/path/to/rexglue-sdk \
  -DNATIVE_X_RENDERER_DILIGENT_DIR=/path/to/DiligentCore
cmake --build build-renderer --target rexgpu-native
```

## 3. Game executable (from your own copy of the game)

1. Generate the PPC C++ translation units (`ufc3_init.h`, `ufc3_recomp.*.cpp`, etc.) from your own `default.xex` using ReXGlue into a local directory (never commit that directory).
2. Optional: generate `ufc_offline_memory.h` from your own Xenia-format `.patch.toml` (or an empty stub for Original):
   ```bash
   python3 scripts/generate_offline_memory.py --empty --output app/common/ufc_offline_memory.h
   # or with your own patch file:
   python3 scripts/generate_offline_memory.py --patch-toml /path/to/5451087D.patch.toml --output app/common/ufc_offline_memory.h
   ```
3. Configure and build:
   ```bash
   cmake -S . -B build-game -G Ninja \
     -DUFC3MONS_BUILD_GAME=ON \
     -DREXSDK_DIR=/path/to/rexglue-sdk \
     -DUFC3_GENERATED_DIR=/path/to/your/generated
   cmake --build build-game --target ufc3
   ```

## Continuous Integration

`.github/workflows/build.yml` builds and verifies the repository on both `ubuntu-24.04` and `windows-latest` on every push to `main` and pull request.

## Reborn 1.2 callback and scoring checks

Only apply this step to a private Reborn 1.2 build. Register the two Bare Knuckle
callbacks under the existing `[functions]` section of the ReXGlue hints before
generating sources from your own patched image.

```toml
"0x83673298" = { share_registers = true }
"0x83673424" = { share_registers = true }
```

With Python 3.10 or later, run the checker on your generated sources.

```sh
python3 scripts/beta18/repair_reborn12.py default-patched.xex generated score-overlay
```

The checker verifies both callback registrations, the Bare Knuckle trampoline
and the three scoring branches. It restores the return from the local call so
the callback and stack cleanup both run.
It expects an uncompressed linear image. Compile the replacement files in place
of the same filenames in the generated tree. Keep the generated include directory
on the include path. Do this for both PGO and STANDARD. If the generator already
emits the branches or uses a different layout, inspect its output before applying
any changes. Keep game data and all generated sources local.
