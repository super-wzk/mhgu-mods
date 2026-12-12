"""Emit only code actually patched by this plugin. Private slots are separate."""
import csv, hashlib, re
from pathlib import Path
HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
P = REPO / 'plugins' / HERE.name
NAME = 'Oroshi-Main-001'
SOURCE = P / 'src/native_hooks.rs'
def digest(f):
    return hashlib.sha256(f.read_bytes()).hexdigest()

def emit():
    rust = SOURCE.read_text('utf-8')
    c = (P/'native/OroshiKirinRuntime.c').read_text('utf-8')
    actions = re.findall(r'\bhook_\w+', c.split('static void (*const hooks[])(Cpu*)={')[1].split('};')[0])
    sites = re.findall(r'^\s*\((\d+), (0x\w+), (0x\w+), (0x\w+)\),', rust, re.M)
    assert len(actions)==9 and {int(v[0]) for v in sites}=={0,1,2,4,5,6,8}
    sig = digest(P/'em011_01_oroshi_kirin.nro')
    with (HERE/(NAME+'.csv')).open('w',encoding='utf-8-sig',newline='') as out:
        tab = csv.writer(out)
        tab.writerow(['模块','起始RVA','字节数','方式','处理函数','依据','备注'])
        for index, offset, a, b in sorted(sites,key=lambda x:int(x[1],16)):
            i = int(index)
            scope = '仅五怪子集独占，禁与其他弹体入口安装者同装。' if i in (1,8) else ''
            tab.writerow(['oroshi_kirin',f'0x{int(offset,16):08X}',8,'函数',actions[i],
                          f'{HERE.name}/src/native_hooks.rs [{i}] {sig[:16]}',
                          scope+f'首次有效出生时安装，原指令 {a} / {b}。不匹配时沿保存的续行返回。'])
    with (HERE/(NAME+'-private.csv')).open('w',encoding='utf-8-sig',newline='') as out:
        tab = csv.writer(out)
        tab.writerow(['物种','私有槽','表内偏移','原函数RVA','处理函数','用途'])
        for slot, target, name, desc in [(0,0xd70170,'destroy','完整析构'),(1,0xd70174,'delete','删除析构'),
                                         (75,0x70028,actions[7],'PSL 第五参'),(78,0x6fe48,actions[3],'PEL 下游第 5、6 参')]:
            assert hex(target) in rust
            tab.writerow(['0x010B',slot,hex(slot*4),hex(target),name,desc])
    print('7 conditional GU entries, 4 private slots')
if __name__=='__main__':
    emit()
