import argparse, csv, hashlib, os, struct, sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]


def parse_args():
    parser = argparse.ArgumentParser(
        description="Repack isolated em072_02.arc with private PEL bank and HDS exports."
    )
    parser.add_argument(
        "--arcpack-dir",
        type=Path,
        default=Path(os.environ.get("MHGU_ARCPACK_DIR", "")),
        help="Directory containing arcpack.py (or set MHGU_ARCPACK_DIR).",
    )
    parser.add_argument(
        "--arc-005",
        type=Path,
        required=True,
        help="Source em072_02.arc input (SHA-256 bded706d8719...).",
    )
    parser.add_argument(
        "--diff-csv",
        type=Path,
        required=True,
        help="CSV listing colliding member keys (columns: 成员, 类型).",
    )
    parser.add_argument("--oroshi-arc", type=Path, help="Optional em011_01.arc for collision check.")
    parser.add_argument("--molten-arc", type=Path, help="Optional em032_02.arc for collision check.")
    parser.add_argument("--lucent-arc", type=Path, help="Optional em037_02.arc for collision check.")
    parser.add_argument(
        "--out-dir",
        type=Path,
        default=Path("build/em072-02-morudomunto"),
        help="Output directory for repacked em072_02.arc.",
    )
    parser.add_argument(
        "--plugin-dir",
        type=Path,
        default=REPO_ROOT / "plugins/em072-02-morudomunto",
        help="Target plugin directory for src/sh*.hds and src/resources.rs.",
    )
    return parser.parse_args()


ARGS = parse_args()
if str(ARGS.arcpack_dir):
    sys.path.insert(0, str(ARGS.arcpack_dir))
import arcpack

ARC_005 = ARGS.arc_005
DIFF_CSV = ARGS.diff_csv
OROSHI_ARC = ARGS.oroshi_arc
MOLTEN_ARC = ARGS.molten_arc
LUCENT_ARC = ARGS.lucent_arc

OUT_DIR = ARGS.out_dir
OUT_DIR.mkdir(parents=True, exist_ok=True)
PLUGIN_DIR = ARGS.plugin_dir

raw005 = ARC_005.read_bytes()
assert hashlib.sha256(raw005).hexdigest() == "bded706d871928d7b1d64abf6028e4bdd3382e0b72022e0aef697da20a3062f6"
ver, orig_entries = arcpack.read(raw005)
orig_map = {(n, t): d for n, t, d in orig_entries}

# Load all keys that differ from em072_00 / em071_00 / em011_01
diff_keys = set()
with DIFF_CSV.open(encoding="utf-8-sig") as f:
    for r in csv.DictReader(f):
        diff_keys.add((r["成员"], int(r["类型"], 16)))

# 1. Extract HDS tables for Rust MWS1 (strip 16-byte header)
for stem, src_name, expected_rows in [
    ("sh00.hds", r"shell\em\em072_00_shell00\em072_00_00_hitdata", 3),
    ("sh01.hds", r"shell\em\em072_00_shell01\em072_00_01_hitdata", 15),
    ("sh11.hds", r"shell\em\em072_00_shell11\em072_00_11_hitdata", 1),
]:
    hds = orig_map[(src_name, 0x4EB68CEE)]
    assert len(hds) == 16 + expected_rows * 56, (stem, len(hds))
    (PLUGIN_DIR / "src" / stem).write_bytes(hds[16:])
    print(f"Wrote {stem}: {expected_rows} rows ({len(hds)-16}B)")

# 2. Build private SDK particle bank `effect\pel\moru\projectiles` (List 1)
#    IDs needed by SDK projectiles: 1 (spear impact), 90 (tar pool), 91 (standing spikes),
#    121 (falling spear), 210 (chest fountain), 2303 (spike exit fragments).
pel_u = orig_map[(r"effect\pel\em\em072_00u", 0x5A525C16)]
j = 8
lists = []
while j < len(pel_u):
    cnt = struct.unpack_from("<I", pel_u, j)[0]
    j += 4
    layer = {}
    for _ in range(cnt):
        head = pel_u[j] + 3
        rid = struct.unpack_from("<H", pel_u, j + head + 48)[0]
        layer[rid] = pel_u[j:j + head + 160]
        j += head + 160
    lists.append(layer)
assert j == len(pel_u)

proj_ids = [1, 90, 91, 121, 210, 2303]
bank_rows = []
for rid in proj_ids:
    row = bytearray(lists[2][rid])
    ground_off = row[0] + 3 + 0x52
    assert row[ground_off] == 0, f"PEL {rid} unexpectedly has ground(+52)={row[ground_off]}"
    bank_rows.append(bytes(row))
proj_bank = pel_u[:8] + struct.pack("<II", 0, len(proj_ids)) + b"".join(bank_rows) + bytes((len(lists) - 2) * 4)
print(f"Built private PEL bank effect\\pel\\moru\\projectiles: {len(proj_ids)} entries, {len(proj_bank)}B")

# 3. Map colliding ARC entries to isolated em072_02 / em071_02 paths (same length for internal patches!)
# Build rename map for individual (name, type) -> new_name
rename_map = {}

# (a) Base texture & material (resolves Oroshi, Shagaru, Gore conflict!)
rename_map[(r"effect\base\em072_00_003_HQ_NOMIP", 0x241F5DEB)] = r"effect\base\em072_02_003_HQ_NOMIP"
rename_map[(r"effect\base\em072_00_000", 0x2749C8A8)] = r"effect\base\em072_02_000"
rename_map[(r"effect\base\em072_00_000", 0x58A15856)] = r"effect\base\em072_02_000"

# (b) All modified EFLs under effect\em\em071 and effect\em\em072
efl_byte_replacements = [
    (b"effect\\base\\em072_00_000", b"effect\\base\\em072_02_000"),
    (b"effect\\base\\em072_00_003_HQ_NOMIP", b"effect\\base\\em072_02_003_HQ_NOMIP"),
    (b"em072_00_003_HQ_NOMIP", b"em072_02_003_HQ_NOMIP"),
]
for n, t in sorted(diff_keys):
    if t == 0x6D5AE854:
        if n.startswith("effect\\em\\em071\\em071_00_"):
            new_n = n.replace("em071_00_", "em071_02_", 1)
        elif n.startswith("effect\\em\\em072\\em072_00_"):
            new_n = n.replace("em072_00_", "em072_02_", 1)
        else:
            continue
        assert len(new_n) == len(n), (n, new_n)
        rename_map[(n, t)] = new_n
        efl_byte_replacements.append((n.encode("ascii"), new_n.encode("ascii")))

# (c) All modified FILES slots (+ paired MRL / SBKR!)
files_renames = [
    (r"enemy\em072\em072_00\mod\em072_00", 0x58A15856, r"enemy\em072\em072_02\mod\em072_02"),
    (r"enemy\em072\em072_00\mod\em072_00", 0x2749C8A8, r"enemy\em072\em072_02\mod\em072_02"),
    (r"enemy\em072\em072_00\mod\em072_00", 0x7CD0E77E, r"enemy\em072\em072_02\mod\em072_02"),
    (r"enemy\em071\em071_00\mot\em071_00_0", 0x76820D81, r"enemy\em072\em072_02\mot\em072_02_0"),
    (r"enemy\em071\em071_00\mot\em071_00_1", 0x76820D81, r"enemy\em072\em072_02\mot\em072_02_1"),
    (r"enemy\em071\em071_00\mot\em071_00_2", 0x76820D81, r"enemy\em072\em072_02\mot\em072_02_2"),
    (r"enemy\em071\em071_00\mot\em071_00_3", 0x76820D81, r"enemy\em072\em072_02\mot\em072_02_3"),
    (r"enemy\em072\em072_00\mot\em072_00_4", 0x76820D81, r"enemy\em072\em072_02\mot\em072_02_4"),
    (r"sound\call\em\em072", 0x10EBE843, r"sound\call\em\em072_02"),
    (r"sound\se\em\em072_00\snd_em072_00", 0x1BCC4966, r"sound\se\em\em072_02\snd_em072_02"),
    (r"sound\se\em\em072_00\snd_em072_00", 0x15D782FB, r"sound\se\em\em072_02\snd_em072_02"),
    (r"effect\pel\em\em072_00c", 0x5A525C16, r"effect\pel\em\em072_02c"),
    (r"effect\pel\em\em072_00u", 0x5A525C16, r"effect\pel\em\em072_02u"),
    (r"effect\psl\enemy\em071\em071_00\mot\em071_00_0", 0x254309C9, r"effect\psl\enemy\em072\em072_02\mot\em072_02_0"),
    (r"effect\psl\enemy\em071\em071_00\mot\em071_00_1", 0x254309C9, r"effect\psl\enemy\em072\em072_02\mot\em072_02_1"),
    (r"effect\psl\enemy\em071\em071_00\mot\em071_00_2", 0x254309C9, r"effect\psl\enemy\em072\em072_02\mot\em072_02_2"),
    (r"effect\psl\enemy\em071\em071_00\mot\em071_00_3", 0x254309C9, r"effect\psl\enemy\em072\em072_02\mot\em072_02_3"),
    (r"effect\psl\enemy\em072\em072_00\mot\em072_00_4", 0x254309C9, r"effect\psl\enemy\em072\em072_02\mot\em072_02_4"),
    (r"enemy\hit_data\em072_00_attackdata", 0x70BB64BA, r"enemy\hit_data\em072_02_attackdata"),
    (r"enemy\hit_data\em072_00_hitsize", 0x5653C1B0, r"enemy\hit_data\em072_02_hitsize"),
    (r"enemy\body_data\em072_00_bodydata", 0x1AC7B52D, r"enemy\body_data\em072_02_bodydata"),
    (r"enemy\dt_tune\em072_00_dttune", 0x48E8AC29, r"enemy\dt_tune\em072_02_dttune"),
    (r"enemy\cmd_tbl\em071_00_cmdtbl", 0x3AABBA02, r"enemy\cmd_tbl\em072_02_cmdtbl"),
    (r"enemy\hagi\hagi_s4_em072_00", 0x33A84E14, r"enemy\hagi\hagi_s4_em072_02"),
]
for old_n, t, new_n in files_renames:
    assert (old_n, t) in orig_map, (old_n, hex(t))
    rename_map[(old_n, t)] = new_n

# Build new entries list:
# - Drop modified `shell\em\em072_00_shell*` copies (CommonLarge never uses Shagaru's shell launchers!)
# - Add private `shell\em\moru\sh00_hitsize`, `sh01_hitsize`, `sh11_hitsize`
# - Add private `effect\pel\moru\projectiles`
new_entries = []
dropped_shells = 0
patched_bytes_count = 0

for n, t, d in orig_entries:
    if n.startswith("shell\\em\\em072_00_shell"):
        dropped_shells += 1
        continue
    new_n = rename_map.get((n, t), n)
    new_d = d
    # Patch internal path references where needed (all same-length byte replacements!)
    if t == 0x1BCC4966 and new_n == r"sound\se\em\em072_02\snd_em072_02":
        old_s = b"sound\\se\\em\\em072_00\\snd_em072_00"
        new_s = b"sound\\se\\em\\em072_02\\snd_em072_02"
        assert old_s in new_d
        new_d = new_d.replace(old_s, new_s)
        patched_bytes_count += 1
    elif t in (0x2749C8A8, 0x6D5AE854, 0x5A525C16):
        tmp = new_d
        for old_b, new_b in efl_byte_replacements:
            if old_b in tmp:
                assert len(old_b) == len(new_b)
                tmp = tmp.replace(old_b, new_b)
        if tmp != new_d:
            new_d = tmp
            patched_bytes_count += 1
    new_entries.append((new_n, t, new_d))

# Add private HTS files & private projectile PEL bank
new_entries.append((r"shell\em\moru\sh00_hitsize", 0x5653C1B0, orig_map[(r"shell\em\em072_00_shell00\em072_00_00_hitsize", 0x5653C1B0)]))
new_entries.append((r"shell\em\moru\sh01_hitsize", 0x5653C1B0, orig_map[(r"shell\em\em072_00_shell01\em072_00_01_hitsize", 0x5653C1B0)]))
new_entries.append((r"shell\em\moru\sh11_hitsize", 0x5653C1B0, orig_map[(r"shell\em\em072_00_shell11\em072_00_11_hitsize", 0x5653C1B0)]))
new_entries.append((r"effect\pel\moru\projectiles", 0x5A525C16, proj_bank))

# Verify NO duplicate (name, type) keys!
keys = [(n, t) for n, t, _ in new_entries]
assert len(keys) == len(set(keys)), "Duplicate ARC keys!"
new_map = {(n, t): d for n, t, d in new_entries}

# Verify ZERO same-key byte differences with Oroshi, Molten, Lucent (when supplied)!
for peer_name, peer_path in [("Oroshi", OROSHI_ARC), ("Molten", MOLTEN_ARC), ("Lucent", LUCENT_ARC)]:
    if peer_path is None:
        continue
    _, p_entries = arcpack.read(peer_path.read_bytes())
    p_map = {(n, t): d for n, t, d in p_entries}
    common = new_map.keys() & p_map.keys()
    diffs = [k for k in common if new_map[k] != p_map[k]]
    print(f"New Moru ARC vs {peer_name}: common={len(common)} diffs={len(diffs)}")
    assert len(diffs) == 0, f"Same-key diffs vs {peer_name}: {diffs}"

# Verify ZERO remaining keys from 同键差异.csv!
remaining_diffs = [k for k in diff_keys if k in new_map]
print(f"Remaining keys from 同键差异.csv in new ARC: {len(remaining_diffs)}")
assert len(remaining_diffs) == 0, f"Remaining colliding keys: {remaining_diffs[:10]}"

# Build & round-trip verify ARC
out_arc = OUT_DIR / "em072_02.arc"
arc_bytes = arcpack.build(new_entries)
out_arc.write_bytes(arc_bytes)
assert arcpack.read(out_arc.read_bytes())[1] == new_entries
print(f"Wrote {out_arc} ({len(arc_bytes)}B, {len(new_entries)} members, dropped {dropped_shells} old shells, patched {patched_bytes_count} files)")
print(f"New ARC SHA256: {hashlib.sha256(arc_bytes).hexdigest()}")

# Generate src/resources.rs
slot_defs = [
    ("Model", r"enemy\em072\em072_02\mod\em072_02", 0x58A15856),
    ("ModelProperties", r"enemy\em072\em072_02\mod\em072_02", 0x7CD0E77E),
    ("Motion0", r"enemy\em072\em072_02\mot\em072_02_0", 0x76820D81),
    ("Motion1", r"enemy\em072\em072_02\mot\em072_02_1", 0x76820D81),
    ("Motion2", r"enemy\em072\em072_02\mot\em072_02_2", 0x76820D81),
    ("Motion3", r"enemy\em072\em072_02\mot\em072_02_3", 0x76820D81),
    ("Motion4", r"enemy\em072\em072_02\mot\em072_02_4", 0x76820D81),
    ("SoundCall", r"sound\call\em\em072_02", 0x10EBE843),
    ("SoundBank", r"sound\se\em\em072_02\snd_em072_02", 0x1BCC4966),
    ("EffectCommon", r"effect\pel\em\em072_02c", 0x5A525C16),
    ("EffectUnique", r"effect\pel\em\em072_02u", 0x5A525C16),
    ("EffectMotion0", r"effect\psl\enemy\em072\em072_02\mot\em072_02_0", 0x254309C9),
    ("EffectMotion1", r"effect\psl\enemy\em072\em072_02\mot\em072_02_1", 0x254309C9),
    ("EffectMotion2", r"effect\psl\enemy\em072\em072_02\mot\em072_02_2", 0x254309C9),
    ("EffectMotion3", r"effect\psl\enemy\em072\em072_02\mot\em072_02_3", 0x254309C9),
    ("EffectMotion4", r"effect\psl\enemy\em072\em072_02\mot\em072_02_4", 0x254309C9),
    ("Attack", r"enemy\hit_data\em072_02_attackdata", 0x70BB64BA),
    ("HitSize", r"enemy\hit_data\em072_02_hitsize", 0x5653C1B0),
    ("Body", r"enemy\body_data\em072_02_bodydata", 0x1AC7B52D),
    ("Tuning", r"enemy\dt_tune\em072_02_dttune", 0x48E8AC29),
    ("Commands", r"enemy\cmd_tbl\em072_02_cmdtbl", 0x3AABBA02),
    ("Carve4", r"enemy\hagi\hagi_s4_em072_02", 0x33A84E14),
]
lines = [
    "// Isolated em072_02 resource overrides (zero same-key conflicts with em072_00, em071_00, em011_01).",
    "use mhgu_sdk::monster::species::{Resource, ResourceSlot};",
    "pub const RESOURCES: &[Resource] = &[",
]
for slot, path, typ in slot_defs:
    assert (path, typ) in new_map, (slot, path, hex(typ))
    esc = path.replace("\\", "\\\\")
    lines.append(f'    Resource {{ slot: ResourceSlot::{slot}, path: c"{esc}" }},')
lines.append("];")
(PLUGIN_DIR / "src/resources.rs").write_text("\n".join(lines) + "\n", encoding="utf-8")
print(f"Wrote src/resources.rs with {len(slot_defs)} isolated slot overrides.")

