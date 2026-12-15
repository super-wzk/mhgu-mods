"""Build a private BBG1 bank using GU's three Lao streams, retaining their loop metadata."""
from stage import *
import ast,struct,zlib
bank_path='sound/bgm/battle/bgm_ashen_lao.stqr'
codes=(0x9f8,0x9f9,0x9fa)
def word(data,off=0):return struct.unpack_from('<I',data,off)[0]
def build_bank():
 # Same STQR v8 codec used by BBG1's Jhen build.
 path=d.parent/'vendor/MHGU-DE-upstream/tools/snd_bgm.py'
 tree=ast.parse(path.read_text('utf8'))
 ctx={'struct':struct,'zlib':zlib}
 exec(compile(ast.Module(body=[n for n in tree.body if isinstance(n,ast.FunctionDef)
                    and n.name in ('stqr_parse','stqr_build')],type_ignores=[]),str(path),'exec'),ctx)
 parse=ctx['stqr_parse']
 nx=live/'data/romfs/nativeNX'
 source=parse((nx/'sound/bgm/battle/bgm_bt.stqr').read_bytes())
 stream=[]
 seqs=[]
 for i,track in enumerate(codes):
  raw,=[seq for seq in source['seqs'] if word(seq)==507+i]
  row=source['streams'][word(raw,92)]
  assert row[0]==rf'sound\bgm\battle\wav\bgm_em012_Lao{i+1}'
  file=row[0].replace('\\','/')+'.opus'
  assert (nx/file).stat().st_size==row[1] and 0<=row[5]<row[6]<=row[2]
  assert not any((live/'mods').glob('*/romfs/nativeNX/'+file))
  stream.append(row)
  seq=bytearray(raw)
  struct.pack_into('<I',seq,0,track)
  struct.pack_into('<I',seq,92,i)
  seqs.append(bytes(seq))
 payload=ctx['stqr_build'](dict(head=source['head'],streams=stream,seqs=seqs))
 bank=parse(payload)
 assert bank['seqs']==seqs and bank['streams']==stream
 return payload

def install():
 from package import mods,plugin_key,plugin,nrofile,native,read,dump,sha
 assert out==live and out.name=='Frontier-1130-BBG1-All-02'
 path=native/bank_path
 nro=mods/plugin_key
 binary=(plugin/nrofile).read_bytes()
 assert b'mhgu::BattleBgmV1' in binary and bank_path[:-5].replace('/','\\').encode()+b'\0' in binary
 files={path:build_bank(),nro:binary}
 meta={}
 for short in ['launch','test']:
  f=out/(short+'-manifest.json')
  m=read(f)
  assert m['name']==live.name and m['ashen_map']==51
  for dest,blob in files.items():
   key=dest.relative_to(mods).as_posix()
   current=sha(dest) if dest.exists() else None
   for k in ['ashen_files']+(['mod_files'] if short=='test' else [])+(['nros'] if dest==nro else []):
    assert m[k].get(key)==current,(key,k)
    m[k][key]=hashlib.sha256(blob).hexdigest()
  meta[f]=dump(m)
 files.update(meta)
 saved={f:f.read_bytes() if f.exists() else None for f in files}
 done=[]
 try:
  for f,blob in files.items():
   if saved[f]==blob:continue
   f.parent.mkdir(parents=True,exist_ok=True)
   tmp=f.with_suffix(f.suffix+'.assembling')
   tmp.write_bytes(blob)
   tmp.replace(f)
   done.append(f)
 except:
  for f in reversed(done):
   if saved[f] is None:f.unlink()
   else:f.write_bytes(saved[f])
  raise
 print('BBG1',len(done),'updates, private STQR',sha(path))
if __name__=='__main__':install()
