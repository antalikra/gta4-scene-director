"""Writes src/hashes.h: the numbers of the natives the source uses.
Usage: python tools/make_hashes.py <native list> <GTAIV.exe>
The native list is any text with lines like "CREATE_CAR = 0x2F1D6843"; the exe is only read. Exit code 2: a native is unknown or not in this game."""
import pathlib, re, struct, sys

if len(sys.argv) != 3:
    sys.exit(__doc__)
src = pathlib.Path(__file__).resolve().parent.parent / 'src'
names = {m[1]: int(m[2], 16) for m in re.finditer(r'\b([A-Z][A-Z0-9_]+)\s*=\s*(0x[0-9A-Fa-f]+)', pathlib.Path(sys.argv[1]).read_text(encoding='utf-8'))}
code = ''.join(p.read_text(encoding='utf-8') for p in [*src.glob('*.h'), *src.glob('*.cpp')])
used = sorted(set(re.findall(r'\bNAT0?\((\w+)[,)]', code)) - {'name'})
exe = pathlib.Path(sys.argv[2]).read_bytes()
# every native is registered as: push handler; push hash; call
bad = [n for n in used if n not in names or not re.search(rb'\x68....\x68' + re.escape(struct.pack('<I', names[n])) + rb'\xE8', exe, re.S)]
if not used or bad:
    print('not in this game:', *bad); sys.exit(2)
head = '// Written by tools/make_hashes.py. The number under which the game registers each native.\n#pragma once\n'
(src / 'hashes.h').write_text(head + ''.join(f'#define H_{n} 0x{names[n]:08X}u\n' for n in used), encoding='utf-8')
print(len(used), 'natives, all found in the game')
