#!/usr/bin/env python3
"""Relink the BETA 1.8 Linux GPU library with the readback log fix."""

import argparse
import hashlib
import json
from pathlib import Path
import subprocess


BASE_GPU_HASH = "5b75de141236b9501775763c56e38ad8be36becb4dd95b91ac0bb5411125b006"
WORK = Path("/mnt/e/PROJETOS ANTIGOS/UFC3MONS-trabalho")
GPU = WORK / "gpu-port-blood"
COMMANDS = WORK / "optimization-p10-25-10/texture-descriptors/linux"
BUILD = Path("/mnt/e/UFC3-RexGlue-Lab/build/sdk-linux")
HISTORIC = Path("/mnt/c/Users/Monscriser/Documents/Codex/2026-10-21/continue-o-projeto-ufc3mons-port-nativo/work")
ARCHIVE = Path("/mnt/e/PROJETOS ANTIGOS/Codex-22-10/2026-10-21")
KIT = Path("/mnt/c/UFC3MONS-Kit")


def run(args, log):
    with log.open("w") as output:
        result = subprocess.run(args, cwd="/", stdout=output, stderr=subprocess.STDOUT)
    if result.returncode:
        raise SystemExit(f"Build failed, see {log}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--baseline", type=Path, default=Path("/mnt/e/ufc3mons-gpu-controle"))
    options = parser.parse_args()
    baseline = options.baseline.resolve()
    output = options.output.resolve()
    with (baseline / "librexgpu-xenos.so").open("rb") as published_gpu:
        baseline_hash = hashlib.file_digest(published_gpu, "sha256").hexdigest()
    if baseline_hash != BASE_GPU_HASH:
        parser.error("baseline GPU library differs from the published Linux BETA 1.8")
    output.mkdir(parents=True, exist_ok=False)

    project = Path(__file__).resolve().parents[2]
    compile_args = json.loads((COMMANDS / "compile.command.json").read_text())
    output_index = compile_args.index("-o") + 1
    old_object = compile_args[output_index]
    compile_args[output_index] = str(output / "vcp.o")
    source_index = next(i for i, arg in enumerate(compile_args) if arg.endswith("/vulkan_command_processor.cpp"))
    compile_args[source_index] = str(KIT / "project/sdk-modified/beta15/gpu/vcp_b11.cpp")
    pch_index = compile_args.index("-include-pch")
    # Keep the forced include, but parse it against the current Linux headers.
    del compile_args[pch_index - 1:pch_index + 3]
    compile_args[1:1] = ["-iquote", str(KIT / "dependencias"), "-iquote", str(WORK / "b11-pipeline-memo-05-11")]
    include_index = next(i for i, arg in enumerate(compile_args) if arg.startswith("-I"))
    includes = (
        project / "sdk-modified/beta",
        GPU / "od-linux",
        GPU / "inc",
        GPU,
        Path("/root/ufc-port/overlay"),
    )
    compile_args[include_index:include_index] = ["-I" + str(directory) for directory in includes]
    old_date_root = HISTORIC.parents[1]

    def resolve_archived(arg):
        for prefix in ("-I", ""):
            old_root = prefix + str(old_date_root) + "/"
            if arg.startswith(old_root) and not Path(arg[len(prefix):]).exists():
                return prefix + str(ARCHIVE / arg[len(old_root):])
        return arg

    archived_headers = Path(resolve_archived(str(HISTORIC / "parity-full/include")))
    fixed_header = WORK / "deck-stalls-05-11/fix-inc/ufc_linux_native.h"
    native_header = archived_headers / "ufc_linux_native.h"
    run(["unshare", "--mount", "--propagation", "private", "sh", "-c",
         'mount --bind "$1" "$2" && shift 2 && exec "$@"', "sh",
         str(fixed_header), str(native_header), *map(resolve_archived, compile_args)], output / "compile.log")

    objects = BUILD / "src/graphics/CMakeFiles/rexgpu-xenos.dir"
    async_objects = HISTORIC / "r8-input-lock/gpu84-async/obj"
    replacements = {
        old_object: output / "vcp.o",
        str(objects / "vulkan/texture_cache.cpp.o"): baseline / "texture_cache.cpp.o",
        str(objects / "pipeline/render_target/cache.cpp.o"): baseline / "u4_rt_cache.cpp.o",
        str(objects / "pipeline/texture/cache.cpp.o"): baseline / "u4_tex_cache.cpp.o",
        str(objects / "pipeline/shader/spirv_translator.cpp.o"): baseline / "u4_spirv_translator.cpp.o",
        str(objects / "vulkan/pipeline_cache.cpp.o"): baseline / "u4_pipeline_cache.cpp.o",
        str(async_objects / "vulkan_shared_memory.cpp.o"): baseline / "vulkan_shared_memory.cpp.o",
        str(async_objects / "shared_memory.cpp.o"): baseline / "shared_memory.cpp.o",
        str(async_objects / "render_target_cache.cpp.o"): baseline / "u4_vrtc.o",
    }
    link_args = json.loads((COMMANDS / "link.command.json").read_text())
    for original, replacement in replacements.items():
        if original not in link_args or not replacement.is_file():
            raise ValueError(f"Missing link input: {original} -> {replacement}")
    library = output / "librexgpu-xenos.so"
    link_args[link_args.index("-o") + 1] = str(library)
    run([str(replacements[arg]) if arg in replacements else resolve_archived(arg)
         for arg in link_args], output / "link.log")
    with library.open("rb") as built_gpu:
        print(hashlib.file_digest(built_gpu, "sha256").hexdigest(), library)


if __name__ == "__main__":
    main()
