# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Allocated ELF sections and normalized relocations, independent of symbol ordering."""
import hashlib,struct
def semantic(path):
    data = path.read_bytes();assert data[:6] == b'\x7fELF\x02\x01'
    assert struct.unpack_from('<HH', data, 16) == (1, 183)
    offset = struct.unpack_from('<Q', data, 40)[0];size, count, strings = struct.unpack_from('<HHH', data, 58)
    sections = [struct.unpack_from('<IIQQQQIIQQ', data, offset+i*size) for i in range(count)]
    names = sections[strings];names = data[names[4]:names[4]+names[5]]
    names = [names[x[0]:].split(b'\0')[0].decode() for x in sections]
    allocated = {names[i]: (x[1], x[2], x[5], x[8], hashlib.sha256(bytes(x[5]) if x[1] == 8 else data[x[4]:x[4]+x[5]]).hexdigest()) for i,x in enumerate(sections) if x[2]&2}
    relocs = []
    for section in sections:
        if section[1] != 4:continue
        symbols = sections[section[6]]
        for pos in range(section[4], section[4]+section[5], 24):
            at, info, addend = struct.unpack_from('<QQq', data, pos)
            name, flags, other, index, value, length = struct.unpack_from('<IBBHQQ', data, symbols[4]+(info>>32)*24)
            relocs.append((names[section[7]], at, info&0xffffffff, names[index] if index<len(names) else str(index), value+addend))
    return allocated, sorted(relocs)
