"""Emit only code actually patched by this plugin. Private slots are separate."""
import csv, hashlib, re
from pathlib import Path
HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
P = REPO / 'plugins' / HERE.name
NAME = 'Oroshi-Main-023-Native'
SOURCE = P / 'src/native_hooks.rs'
def digest(f):
    return hashlib.sha256(f.read_bytes()).hexdigest()

def emit():
    rust = SOURCE.read_text('utf-8')
    c = (P/'native/OroshiKirinRuntime.c').read_text('utf-8')
    actions = re.findall(r'\bhook_\w+', c.split('static void (*const hooks[])(Cpu*)={')[1].split('};')[0])
    sites = re.findall(r'^\s*\((\d+), (0x\w+), (0x\w+), (0x\w+)\),', rust, re.M)
    assert len(actions) == 8 and actions[-1] == 'hook_pillar_update'
    assert sorted(int(v[0]) for v in sites)==[1,2,4,5,6]
    asm = (P/'src/native_hooks.S').read_text('utf-8')
    entries = re.findall(r'^\.word (oroshi_boundary_\w+)$', asm, re.M)
    assert 'oroshi_boundary_entries:\n.word 0\n' in asm
    assert entries==[f'oroshi_boundary_{i}' for i in range(1, 8)]+['oroshi_boundary_8_pillar']
    for i, entry in enumerate(entries, start=1):
        assert f'mov r1,#{i}\nbl oroshi_boundary_dispatch' in asm.split(entry+':')[1].split('bx lr')[0]
    assert 'oroshi_originals[8] = step;' in rust and 'shell.add(84)' in rust
    assert 'shell_methods[2+84] = oroshi_boundary_entries[8]' in c
    assert 'oroshi_boundary_call(c, oroshi_originals[8])' in c
    sig = digest(P/'em011_01_oroshi_kirin.nro')
    with (HERE/(NAME+'.csv')).open('w',encoding='utf-8-sig',newline='') as out:
        tab = csv.writer(out)
        tab.writerow(['模块','起始RVA','字节数','方式','处理函数','依据','备注'])
        for index, offset, a, b in sorted(sites,key=lambda x:int(x[1],16)):
            i = int(index)
            scope = '同步替换并恢复本种 0x7E 定义。' if i==1 else ''
            tab.writerow(['oroshi_kirin',f'0x{int(offset,16):08X}',8,'函数',actions[i - 1],
                          f'{HERE.name}/src/native_hooks.rs [{i}] {sig[:16]}',
                          scope+f'首次有效出生时安装，原指令 {a} / {b}。其他对象沿原入口执行。'])
    with (HERE/(NAME+'-private.csv')).open('w',encoding='utf-8-sig',newline='') as out:
        tab = csv.writer(out)
        tab.writerow(['物种','私有槽','表内偏移','原函数RVA','处理函数','用途'])
        for slot, target, name, desc in [(0,0xd70170,'destroy','完整析构'),(1,0xd70174,'delete','删除析构'),
                                         (75,0x70028,actions[6],'PSL 第五参'),(78,0x6fe48,actions[2],'PEL 下游第 5、6 参')]:
            assert hex(target) in rust
            tab.writerow(['0x010B',slot,hex(slot*4),hex(target),name,desc])
        tab.writerow(['0x010B',84,'0x150','0xd77980',actions[7],
                      'Shell01 私有表，桥 8，仅 0x7E sub 0/1/2。GU 步进后调用原槽一次并检查激活和退场。'])
    print('5 conditional GU entries, 4 private actor slots, 1 private Shell01 slot')
if __name__=='__main__':
    emit()
