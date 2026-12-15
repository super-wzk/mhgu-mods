"""Emit original key times from the 4U research extractor, without rerunning its reports."""
from pathlib import Path
from dahren import D, plugin

def generate():
    src = D/'提取镜头震动与音乐.py'
    decoder = {'__file__': str(src)}
    prefix = src.read_text(encoding='utf-8-sig').split('tracks=[]',1)[0]
    exec(compile(prefix, str(src), 'exec'), decoder)
    u, cam = decoder['u'], decoder['cam']
    lines = ['/* Generated from e046_cam LCM v4, slay 1..3 and combat 8..11. */',
             'typedef struct {float frame,v[4];} DhCamKey;',
             'typedef struct {const DhCamKey *keys;unsigned count;} DhCamCurve;']
    slots = []
    for slot in (1,2,3,8,9,10,11):
        base = u(cam,8+4*slot)
        end = u(cam,base+16)-1
        tracks = []
        for k in (28,64,100,136):
            name = f'dh_cam_{slot}_{k}'
            keys = list(decoder['decode_track'](slot,base,k))
            assert len(keys)==1 or (keys[-1][0]==end and all(x[1]>0 for x in keys[:-1]))
            lines.append('static const DhCamKey '+name+'[]={')
            for t,dt,values in keys:
                lines.append('{%d,{%s}},'%(t,','.join('%.9ef'%x for x in values)))
            lines.append('};')
            tracks.append('{%s,%d}'%(name,len(keys)))
        slots.append('{%d,{%s}},'%(end,','.join(tracks)))
    lines+=['static const struct {unsigned end; DhCamCurve tracks[4];} dh_camera_keys[]={',*slots,'};']
    (plugin/'native/dahren_camera_keys.h').write_text(chr(10).join(lines)+chr(10),encoding='utf-8')

if __name__=='__main__':
    generate()
