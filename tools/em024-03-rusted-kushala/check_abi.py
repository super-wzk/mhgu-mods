"""Verify the built ELF/NRO using the HC84 plugin checks."""
import sys,struct,csv,capstone
from pathlib import Path
from bisect import bisect_right
from elftools.elf.elffile import ELFFile
D=Path(__file__).resolve().parents[2]/'plugins/em024-03-rusted-kushala'
rep=Path(sys.argv[1])
rep.mkdir(parents=True,exist_ok=True)
def report(name,head,items):
    with (rep/(name+'.csv')).open('w',encoding='utf-8-sig',newline='') as f:
        w=csv.writer(f)
        w.writerow(head.split())
        w.writerows(items)
    print(name,len(items))
nro = (D / "rust_hc84.nro").read_bytes()

assert nro[16:20] == b"NRO0" and struct.unpack_from("<I", nro, 24)[0] == len(nro)
elf = ELFFile(open(D / "target/armv7a-none-eabi/release/librust_hc84.so", "rb"))
assert elf.header.e_flags & 0x600 == 0x200
for key in (".text", ".rodata", ".data"):
    sec = elf.get_section_by_name(key)
    at = sec.header.sh_addr
    skip = 128 if key == ".text" else 0
    assert sec.data()[skip:] == nro[at + skip : at + sec.header.sh_size]
sy = list(elf.get_section_by_name(".symtab").iter_symbols())
imports = sorted({f.name for f in sy if f.name and f.entry.st_shndx == "SHN_UNDEF"})
assert set(imports) <= {
    "malloc",
    "free",
    "realloc",
    "forge_mem_getMainTextAddr",
    "forge_log_getLevel",
    "forge_log",
}
functions = {
    f.entry.st_value: f
    for f in sy
    if f.entry.st_info.type == "STT_FUNC" and f.entry.st_size
}


def addr(name):
    return next(f.entry.st_value for f in sy if f.name.endswith(name))


cfg = struct.unpack_from("<HHI", nro, addr("HC84_BINDING"))
assert cfg == (0x318, 1, 11024084), "HC84 Test-002 binding"
for k in [
    rb"enemy\em024\hc84\attackdata",rb"enemy\em024\hc84\hitsize",
    rb"effect\rust_hc_wind\particles",b"mhgu::MonsterAttachedAttack::Handle",b"mhgu::MonsterWorldAttack",
    rb"enemy\em024\hc84\mod\hc84rust",
    rb"enemy\em024\hc84\mod\hc84rust_tail",
    rb"enemy\cmd_tbl\em024_03_cmdtbl",
    rb"enemy\em024\hc84\mot\hc84_2",
    rb"effect\psl\enemy\em024\hc84\mot\hc84_2",
    rb"effect\rust_hc84_private\particles",
    rb"effect\rust_hc84_private\snow",
    rb"shell\em\em024_00_shell00\em024_00_00_hitsize",
    b"mhgu::MonsterWorldAttack::Sweep",
    b"mhgu::MonsterAttackDirections",
    b"mhgu::ParticleObservers",
    b"mhgu::ParticleModelV1",
    b"mhgu::Species",
]:
    assert k + b"\0" in nro, k
assert b"em109_00" not in nro
md = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM)
md.skipdata = True
# ARM mapping symbols exclude embedded literals from call-site decoding.
mapping = sorted(
    (f.entry.st_value, f.name[:2])
    for f in sy
    if f.name.startswith(("$a", "$d", "$t"))
    and f.entry.st_shndx == elf.get_section_index(".text")
)


def code(a):
    f = functions[a]
    return [
        i
        for i in md.disasm(nro[a : a + f.entry.st_size], a)
        if not mapping
        or mapping[bisect_right(mapping, (i.address, "~")) - 1][1] == "$a"
    ]


def asm(seq):
    return " / ".join(i.mnemonic + " " + i.op_str for i in seq)


assert (
    asm(code(addr("slot125")))
    == f"mov r1, lr / ldr r2, [sp, #0xc] / b #{addr('dispatch'):#x}"
)
assert asm(code(addr("play_motion"))) == "vldr s0, [sp] / vmov s1, r2 / bx r3"
assert asm(code(addr("set_speed"))) == "vmov s0, r1 / bx r2"
abi = {
    "play_motion": "actor r0, clip r1, start r2 -> s1, blend [sp] -> s0, bx r3=AFF40, void",
    "set_speed": "actor r0, multiplier r1 -> s0, bx r2=B0870, void",
    "sincosf": "f32 r0 -> (sin r0, cos r1)",
    "atan2f": "f32 y r0, x r1 -> r0",
    "atanf": "f32 r0 -> r0",
    "sqrtf": "f32 r0 -> r0",
    "scalbn": "f64 r0:r1, i32 r2 -> r0:r1",
    "floor": "f64 r0:r1 -> r0:r1",
}
targets = {addr(k): k for k in abi}
assert all(a in targets for a, f in functions.items() if "libm" in f.name)
calls = []
for a, f in functions.items():
    seq = code(a)
    for j, i in enumerate(seq):
        if not i.mnemonic.startswith("b") or not i.op_str.startswith("#0x"):
            continue
        dst = int(i.op_str[1:], 0)
        if dst not in targets or dst == a:
            continue
        k = targets[dst]
        calls.append(
            [
                hex(i.address),
                f.name,
                asm(seq[max(j - 12, 0) : j + 4]),
                hex(dst),
                k,
                abi[k],
                asm(code(dst)[:8]),
            ]
        )
assert set(r[4] for r in calls) == set(abi)
report("float-calls", "site caller instructions target operation ABI prologue", calls)
report(
    "plugin",
    "symbol rva bytes",
    [
        [f.name, hex(x), f.entry.st_size]
        for x, f in functions.items()
        if "rust_hc84" in f.name or x in targets
    ],
)
