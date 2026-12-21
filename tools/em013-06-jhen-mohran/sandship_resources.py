"""Shared sandship quest and stage resource bindings."""
import struct

import arcpack


CARRY_BANK = (r'effect\pel\cm\cm002_003', 0x5A525C16)
QUEST_DATA = 0x1BBFD18E
QUEST_LINK = 0x00E0BB1C
SET_EM_MAIN = 0x2553701D


def carry_bank(gu):
    # pl_com_001 uses this list for the item in the hunter's hands. A
    # stage-local empty PEL with the same key can shadow the player copy.
    _, rows = arcpack.read((gu / 'arc/shell/pl/com.arc').read_bytes())
    bank, = (data for name, kind, data in rows if (name, kind) == CARRY_BANK)
    if bank[:4] != b'PEL\0' or struct.unpack_from('<4I', bank, 4) != (15, 0, 0, 63):
        raise ValueError('Unexpected GU pl_com_001 effect list')
    return bank


def bind_spawn(rows, emit):
    """Bind both QDL copies to the live setEmMain member after renumbering."""
    quest, = (data for _, kind, data in rows if kind == QUEST_DATA)
    index, = (i for i, (_, kind, _) in enumerate(rows) if kind == QUEST_LINK)
    path, kind, link = rows[index]
    species = struct.unpack_from('<H', quest, 100)[0]
    if species != struct.unpack_from('<H', quest, 32)[0]:
        raise ValueError(f'{path} target and spawn species differ')
    name = f'b_m{quest[20]:02d}em{species & 255:03d}_{species >> 8:02d}'
    spawn, = (data for n, t, data in rows
              if t == SET_EM_MAIN and n == 'quest\\boss\\setEmMain\\' + name)
    if spawn[12] != 1 or struct.unpack_from('<I', link, 8)[0] != SET_EM_MAIN:
        raise ValueError(f'{path} invalid primary spawn for {name}')
    link = link[:12] + name.encode('ascii').ljust(16, b'\0') + link[28:]
    rows[index] = (path, kind, link)
    emit(path.replace('\\', '/') + '.qdl', link)
