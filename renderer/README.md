# Vulkan Native renderer (1.15.1)

`nxr-ufc3/` is the source of `rexgpu-native.dll` / `librexgpu-native.so` as shipped in UFC3MONS 1.15.1: NativeXRenderer
(MIT, see `nxr-ufc3/LICENSE`) with the changes made for UFC Undisputed 3. Every change is recorded in
`nxr-ufc3/docs/decisions.md` (D1 to D152).

DiligentCore is a git submodule upstream and is not copied here: clone https://github.com/DiligentGraphics/DiligentCore
into `nxr-ufc3/thirdparty/diligent-core` and apply `nxr-ufc3/diligent_patches/*.patch` in order.
