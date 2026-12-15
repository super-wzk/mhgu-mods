"""Replace only the Chinese quest text, manifest icon and private registration."""
from package import *
def update():
 assert out==live and out.name=='Frontier-1130-BBG1-All-02'
 arc=native/f'loc/arc/quest/q{q}.arc'
 table=native/'table/quest/ashen-lao.json'
 reg=read(table)
 assert len(reg)==1 and reg[0]['quest_id']==q and reg[0]['required_species']==species
 for file in mods.glob('*/romfs/nativeNX/table/quest/*.json'):
  if file!=table:
   assert not any(icon_code in r.get('icons',[]) for r in read(file))
 reg[0]['icons']=[icon_code]
 nro=(plugin/nrofile).read_bytes()
 assert icon_path[:-4].replace('/','\\').encode()+b'\0' in nro
 changes={mods/plugin_key:nro,table:dump(reg),native/icon_path:quest_icon()}
 def text(n,k,get):
  lang=n.split('\\')[0]
  if k!=MESSAGE or lang not in clients:return
  data=get()
  off,fields=quest_messages(data)
  fields[:3]=[titles[lang][0],clients[lang],titles[lang][2]]
  content='\0'.join(fields).encode()
  msg=bytearray(data[:off])
  struct.pack_into('<I',msg,32,len(content))
  blob=bytes(msg)+content
  assert quest_messages(blob)[1]==fields
  dest=native/(n.replace('\\','/')+'.gmd')
  assert dest.read_bytes()==data
  changes[dest]=blob
  return n,blob
 changes[arc]=archive(arc,text)
 assert len(changes)==6
 manifests={}
 for name in ['test','launch']:
  path=out/(name+'-manifest.json')
  m=read(path)
  for f,blob in changes.items():
   key=f.relative_to(mods).as_posix()
   prev=sha(f) if f.exists() else None
   assert prev is not None or f==native/icon_path
   tables=['ashen_files']
   if name=='test':tables.append('mod_files')
   if key==plugin_key:tables.append('nros')
   if 'quest' in key:tables.append('quest_files')
   for index in tables:
    assert m[index].get(key)==prev,(key,index)
    m[index][key]=hashlib.sha256(blob).hexdigest()
  manifests[path]=dump(m)
 changes.update(manifests)
 saved={path:(path.read_bytes() if path.is_file() else None) for path in changes}
 done=[]
 try:
  for path,blob in changes.items():
   path.parent.mkdir(parents=True,exist_ok=True)
   tmp=path.with_suffix(path.suffix+'.assembling')
   tmp.write_bytes(blob)
   tmp.replace(path)
   done.append(path)
 except:
  for path in reversed(done):
   if saved[path] is None:path.unlink()
   else:path.write_bytes(saved[path])
  raise
 print('Installed',len(changes),'files',sha(mods/plugin_key))
if __name__=='__main__':update()
