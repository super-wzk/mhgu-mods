"""Update the All-02 fortress plugin and private camera and their manifest hashes in place."""
from package import *
import hashlib
from intro_lcm import CUTS,WALL_SHOT,EYE_ADVANCE
def camera(n,k,unpack):
 if k==CAMERA and n.endswith('em012_09_cam'):
  return n,intro_lcm(pick(origin,CAMERA))
def update():
 assert out.name=='Frontier-1130-BBG1-All-02'
 target=native/enemy
 manifest=[out/x for x in ('test-manifest.json','launch-manifest.json')]
 items={mods/plugin_key:(plugin/nrofile).read_bytes()}
 if pick(target,CAMERA)!=intro_lcm(pick(origin,CAMERA)):
  items[target]=archive(target,camera)
 for file in manifest:
  m=read(file)
  for path,blob in items.items():
   key=path.relative_to(mods).as_posix()
   assert m['ashen_files'][key]==sha(path),path
   for table in ('ashen_files','mod_files','nros'):
    if key in m.get(table,{}):m[table][key]=hashlib.sha256(blob).hexdigest()
  m['ashen_intro']={'track':70,'samples':2014,'area':1,'quest':q,'fu_event':0x159,'source_offset':0x10748,'cuts':list(CUTS),'wall_shot_range':list(WALL_SHOT),'eye_advance':EYE_ADVANCE}
  m['ashen_march']={'quest':q,'slay_from':2,'rage':1000,'seconds':180,'walk_multiplier':3,'animation_multiplier':1.8,'ramp_ticks':120,'stride_ik':True}
  m['ashen_environment']={'st028':[94,95,90,91],'fall_points':8,'quest':q}
  if file==manifest[0]:meta={file:dump(m)}
  else:meta[file]=dump(m)
 # Same-volume replacement avoids altering linked files from other installations.
 entries={**items,**meta}
 previous={p:p.read_bytes() for p in entries}
 written=[]
 try:
  for p,x in entries.items():
   temp=p.with_name(p.name+'.assembling')
   temp.write_bytes(x)
   temp.replace(p)
   written.append(p)
 except:
  for p in reversed(written):p.write_bytes(previous[p])
  raise
 print(out,sha(target),sha(mods/plugin_key))
if __name__=='__main__':update()
