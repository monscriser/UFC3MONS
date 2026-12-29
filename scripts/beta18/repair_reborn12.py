"""Check Reborn 1.2 callback discovery and repair split loops in generated sources."""
import argparse
from pathlib import Path
import struct
import re

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('image', type=Path, help='Locally patched Reborn 1.2 XEX with a linear image')
parser.add_argument('generated', type=Path, help='ReXGlue generated sources')
parser.add_argument('output', type=Path, help='New directory for replacement compilation units')
args = parser.parse_args()
GEN = args.generated
ROOT = args.output
# bdnz target -> (translation unit, promotion-specific scoring routine)
LOOPS = {'82B6F1CC': (208, '83DD6240'), '82B6F36C': (129, '83DD6C60'),
         '82B6F418': (173, '83DD6EA0')}


def transform():
    image = args.image.read_bytes()
    off = int.from_bytes(image[8:12], 'big') - 0x82000000
    init = (GEN/'ufc3_init.cpp').read_text()
    for address in ('83673298', '83673424'):
        if not re.search(r'0x' + address + r'\s*,\s*sub_' + address + r'\b', init):
            raise ValueError('Missing Bare Knuckle mapping for ' + address + ', regenerate with hints')
    replacements = {}
    units = {}
    wrappers = []
    for path in GEN.glob('ufc3_recomp.*.cpp'):
        raw = path.read_bytes()
        if b'DEFINE_REX_FUNC(sub_83673D80)' in raw:
            wrappers.append(path)
        for target in LOOPS:
            if f'branch to 0x{target} outside function'.encode() in raw:
                if target in units:
                    raise ValueError('Duplicate branch ' + target)
                units[target] = path
    for target, (unit, resume) in LOOPS.items():
        pc = int(target, 16)
        add, branch = struct.unpack_from('>II', image, off+pc)
        if add != 0x7D694214 or branch != 0x48000000 | (int(resume,16)-pc-4):
            raise ValueError(f'Unexpected scoring instructions at {target}')
        if target not in units:
            raise ValueError('Different code generation, inspect branch ' + target)
        name = units[target].name
        text = replacements.get(name) or (GEN/name).read_text()
        marker = f'/* branch to 0x{target} outside function */ return;'
        if text.count(marker) != 1 or f'// bdnz 0x{target.lower()}' not in text:
            raise ValueError(f'Unexpected codegen at {target}')
        # CTR is already decremented. Preserve the caller frame until the final judge.
        code = f'ctx.r11.u64 = ctx.r9.u64 + ctx.r8.u64; sub_{resume}(ctx, base); return;'
        fixed = text.replace(marker, code)
        pos = fixed.index('\n')
        fixed = fixed[:pos] + f'\nDECLARE_REX_FUNC(sub_{resume});' + fixed[pos:]
        replacements[name] = fixed
        print(name, target, resume, flush=True)
    # A local branch-and-link must resume after the trampoline returns.
    # A goto here skips both the BKFC callback and the 144-byte epilogue.
    wrapper, = wrappers
    text = replacements.get(wrapper.name) or wrapper.read_text()
    call = 'ctx.lr = 0x83673E10;\n\tgoto loc_83673E30;'
    entry = 'loc_83673E30:\n\t// mflr r12\n\tctx.r12.u64 = ctx.lr;\n\t// b 0x82d6a14c\n\tsub_82D6A14C(ctx, base);'
    if (text.count(call) != 1 or text.count(entry) != 1 or
            struct.unpack_from('>I', image, off+0x83673E0C)[0] != 0x48000025):
        raise ValueError('Unexpected BKFC trampoline')
    replacements[wrapper.name] = text.replace(call,
        'ctx.lr = 0x83673E10;\n\tctx.r12.u64 = ctx.lr;\n\tsub_82D6A14C(ctx, base);')
    print(wrapper.name, 'BKFC call and return', flush=True)
    ROOT.mkdir(parents=True, exist_ok=False)
    for name, text in replacements.items():
        (ROOT/name).write_text(text, encoding='utf-8', newline='\n')


if __name__ == '__main__':
    transform()
