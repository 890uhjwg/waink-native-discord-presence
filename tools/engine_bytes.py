# Prints engine_table.hpp's kOriginal table from the game's executable: each engine function's first
# bytes (64, or the length its hash covers when longer), checked against the hash the table already has.
#   python tools/engine_bytes.py path/to/game_scarlett_master.exe
import re, struct, sys

def fnv1a64(data):
    h = 0xCBF29CE484222325
    for b in data:
        h = ((h ^ b) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h

exe = open(sys.argv[1], 'rb').read()
pe = struct.unpack_from('<I', exe, 0x3C)[0]
sections = []
for i in range(struct.unpack_from('<H', exe, pe + 6)[0]):
    at = pe + 24 + struct.unpack_from('<H', exe, pe + 20)[0] + 40 * i
    vsize, va, rsize, raw = struct.unpack_from('<IIII', exe, at + 8)
    sections.append((va, max(vsize, rsize), raw))

def read(rva, n):
    for va, size, raw in sections:
        if va <= rva < va + size:
            return exe[raw + rva - va: raw + rva - va + n]
    raise SystemExit('rva %#x is in no section' % rva)

table = open(__file__.replace('tools/engine_bytes.py', 'src/engine_table.hpp').replace('tools\\engine_bytes.py', 'src\\engine_table.hpp')).read()
rows = []
for name, rva, head, length in re.findall(r'constexpr Function k\w+\{"(\w+)", (0x[0-9A-Fa-f]+), (0x[0-9a-fA-F]+)ULL(?:, (0x[0-9A-Fa-f]+))?\}', table):
    rva, head, length = int(rva, 16), int(head, 16), int(length, 16) if length else 16
    if fnv1a64(read(rva, length)) != head:
        raise SystemExit('%s: the executable does not have the bytes its hash says' % name)
    data = read(rva, max(64, length))
    rows.append('    {0x%08X, %d, // %s\n        "%s"},' % (rva, len(data), name, ''.join('\\x%02X' % b for b in data)))
print('constexpr Original kOriginal[] = {\n' + '\n'.join(rows) + '\n};')
