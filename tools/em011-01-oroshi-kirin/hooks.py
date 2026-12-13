"""Assert the migration contract before publishing empty installation lists."""
import csv,hashlib,re
from pathlib import Path
HERE=Path(__file__).resolve().parent
P=HERE.parents[1]/'plugins'/HERE.name
def emit():
    sources=[P/'build.rs']+sorted(f for sub in ('src','native') for f in (P/sub).rglob('*') if f.is_file())
    data=b''.join(f.read_bytes() for f in sources)
    assert all(x in data for x in (b'MonsterBase::CommonLarge',b'register_hooks',b'spawn_world_shell_group',b'for_species(KIND)',b'oroshi_tick'))
    assert not re.search(rb'(?i)native_hooks|oroshi_originals|bind_actor|global_asm|fnhook|patch_code|shell_methods|0x0*cac0|0x0*48c4f0|0x0*d7(?:049c|07ec|1e54|48d4)',data)
    assert not any(f.suffix.lower() in ('.s','.asm','.o','.a') for f in sources)
    h=0xcbf29ce484222325
    for f in sorted(sources,key=lambda f:f.relative_to(P).as_posix()):
        for c in f.relative_to(P).as_posix().encode()+b'\0'+f.read_bytes()+b'\0':
            h=((h^c)*0x100000001b3)&0xffffffffffffffff
    nro=(P/'em011_01_oroshi_kirin.nro').read_bytes()
    assert ('OROSHI_SRC_%016x_END'%h).encode() in nro
    for suffix,headers in [('', '模块,起始RVA,字节数,方式,处理函数,依据,备注'),('-private','物种,私有槽,表内偏移,原函数RVA,处理函数,用途')]:
        with (HERE/('Oroshi-Main-029-CommonLarge'+suffix+'.csv')).open('w',encoding='utf-8-sig',newline='') as f:
            csv.writer(f).writerow(headers.split(','))
    print('CommonLarge, direct 0, private 0, SHA256',hashlib.sha256(nro).hexdigest())
if __name__=='__main__':emit()
