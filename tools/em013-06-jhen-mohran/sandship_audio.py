"""Resolve sandship sound dependencies in the same order as GU's ARC loader."""
import struct

import snd4u2gu as snd

BANK = snd.TG['BANK']
REQ = snd.TG['REQ']
FACILITY_IDS = set(range(40, 52)) | {500}


def _pair(rows, path):
    data = {(n, t): b for n, t, b in rows}
    if len(rows) != len(data):
        raise ValueError(f'Duplicate ARC member while binding {path}')
    bank = snd.bank_parse(data[path, BANK])
    req = data[path, REQ]
    table = struct.unpack_from('<I', req, 32)[0]
    offset = struct.unpack_from('<I', req, table)[0]
    if req[offset:req.index(b'\0', offset)].decode('ascii') != path:
        raise ValueError(f'Unexpected first bank in {path}')
    return bank, req


def _bank_bytes(bank):
    return (struct.pack('<4s4I', bank['magic'], bank['ver'], len(bank['recs']),
                        len(bank['ents']), bank['x'])
            + b''.join(struct.pack('<HHII', *r) for r in bank['recs'])
            + b''.join(n.encode('ascii') + b'\0' + struct.pack('<I', t) + meta
                       for n, t, meta in bank['ents'])
            + bank['tail_raw'])


def _requests(rows, path, old):
    out, _ = snd.req_build({'ents': []}, {}, [path], keep_volume=True,
                           extra=[struct.pack('<33I', *w) for w in rows])
    return out[:28] + old[28:32] + out[32:]


def _add_facilities(data, path, bank, req, deck):
    # The day deck already carries the GU group for both launchers.
    # Retain its 11 wave references (two keys share the same hit wave).
    source = r'sound\se\map\m56d\m56a01d\snd_m56a01d'
    donor, raw = _pair(deck, source)
    files = {(n, t): b for n, t, b in deck}
    add = [w for w in snd.reqgu_parse(raw)['ents'] if (w[0] & 65535) in FACILITY_IDS]
    if ({w[0] & 65535 for w in add} != FACILITY_IDS or len(add) != len(FACILITY_IDS)
            or any(w[7] >> 16 != 1 or w[21] != 0 for w in add)):
        raise ValueError('Unexpected day deck facility group')
    keys = {(w[0] >> 16) & 255 for w in add}
    _, flags, start, _ = donor['recs'][1]
    entries = [(n, t, b) for n, t, b in donor['ents'][start:start + (flags & 2047) // 2]
               if b[71] == b[72] and b[71] in keys]
    if len(entries) != len(keys) or {b[71] for _, _, b in entries} != keys:
        raise ValueError('Incomplete facility wave bindings')
    old = snd.reqgu_parse(req)['ents']
    if (len(bank['recs']) != 1 or _requests(old, path, req) != req
            or any((w[0] & 65535) in FACILITY_IDS for w in old)):
        raise ValueError(f'Expected original ambient bank for {path}')
    bank['recs'].append((1, 2 * len(entries), len(bank['ents']), 0))
    for n, t, meta in entries:
        # Hallowed deck already has m25 waves. Arenas need local copies.
        key = n if (n, t) in data else path.rsplit('\\', 1)[0] + '\\wav\\' + n.rsplit('\\', 1)[1]
        if data.setdefault((key, t), files[n, t]) != files[n, t]:
            raise ValueError(f'Different wave already exists at {key}')
        bank['ents'].append((key, t, meta))
    data[path, BANK] = _bank_bytes(bank)
    data[path, REQ] = _requests(old + add, path, req)


def order_audio(rows, path, deck=None):
    """Only move the named pair. Leave the common, donor and gong banks alone."""
    bank, req = _pair(rows, path)
    data = {(n, t): b for n, t, b in rows}
    if deck is not None:
        _add_facilities(data, path, bank, req, deck)
    pair = [(path, t, data.pop((path, t))) for t in (BANK, REQ)]
    result = [row for row in rows if row[:2] in data]
    pos = {row[:2]: i for i, row in enumerate(result)}
    at = 1 + max(pos[n, t] for n, t, _ in bank['ents'] if (n, t) in pos)
    added = [(n, t, b) for (n, t), b in data.items() if (n, t) not in pos]
    result[at:at] = added + pair
    return result


def monster_audio(rows, variant):
    return order_audio(rows, fr'sound\se\em\em013_{variant:02d}\snd_em013_{variant:02d}')


def area_audio_rows(rows, stage, area, deck=None):
    path = fr'sound\se\map\m{stage}d\m{stage}a{area:02d}d\snd_m{stage}a{area:02d}d'
    return order_audio(rows, path, deck)
