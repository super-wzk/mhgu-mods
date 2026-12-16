"""Keep the production GU EMC and complete dust PSL together on BBG1."""
import hashlib

# Input fingerprints for the original 10 queries (0x6F) and all motion-2 keys.
MEMBERS = {
    (r'enemy\cmd_tbl\em032_02_cmdtbl', 0x3aabba02): '6bb50c09ef13e9737bc265df2ef71a2d6102e8cbb9fae1f7e3a532e6b5dee2c0',
    (r'effect\psl\enemy\em032\em032_02\mot\em032_02_2', 0x254309c9): 'ee3afbf49ddb864586820dceb9387acae37ccfc87d7ba7897cfdb438e14074b8',
}



def adapt(rows):
    seen = set()
    for name, kind, data in rows:
        key = name, kind
        if key in MEMBERS:
            if key in seen or hashlib.sha256(data).hexdigest() != MEMBERS[key]:
                raise ValueError('Unexpected CommonLarge input: ' + name)
            seen.add(key)
    if seen != MEMBERS.keys():
        raise ValueError('Missing CommonLarge members')
    return rows
