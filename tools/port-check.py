"""Does this mod still fit a game executable?  Needs only Python 3.

    python tools/port-check.py "<path to game_scarlett_master.exe>"

Reads the functions from src/game/addresses.h and checks each one's first 16 bytes in the
executable. For one that does not match it looks for the same bytes elsewhere: a single hit is
most likely the function's new address. The file is only read.
"""
import pathlib, re, struct, sys

if len(sys.argv) != 2:
    sys.exit(__doc__)
exe = pathlib.Path(sys.argv[1]).read_bytes()
header = (pathlib.Path(__file__).parent.parent / 'src/game/addresses.h').read_text(encoding='utf-8')
pe = struct.unpack_from('<I', exe, 0x3C)[0]
count, opt = struct.unpack_from('<H', exe, pe + 6)[0], struct.unpack_from('<H', exe, pe + 20)[0]
sections = [struct.unpack_from('<III', exe, pe + 24 + opt + 40 * i + 12) for i in range(count)]
print('build stamp 0x%08x (1.0.2.1 is 0x6af783d4)' % struct.unpack_from('<I', exe, pe + 8)[0])

def to_offset(rva):
    return next((rva - va + raw for va, size, raw in sections if va <= rva < va + size), None)

def to_rva(offset):
    return next((offset - raw + va for va, size, raw in sections if raw <= offset < raw + size), None)

bad = total = 0
for name, rva, body in re.findall(r'constexpr Fn (k\w+)\{(0x[0-9A-Fa-f]+),\s*\{([^}]*)\}\}', header):
    want, at = bytes(int(b, 16) for b in body.split(',')), to_offset(int(rva, 16))
    total += 1
    if at is not None and exe[at:at + 16] == want:
        continue
    bad += 1
    hits, pos = [], exe.find(want)
    while pos >= 0 and len(hits) < 6:
        hits.append(to_rva(pos))
        pos = exe.find(want, pos + 1)
    where = ', '.join('0x%08X' % h for h in hits if h is not None) or 'nowhere: find it by hand'
    print(f'{name}: not at {rva}; same bytes at {where}')
print(f'{total - bad} of {total} functions match')
print('Data addresses (kIconPool, kPlayerVehicle...) cannot be checked this way: see docs/PORTING.md')
sys.exit(bad != 0)
