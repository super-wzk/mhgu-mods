"""Build em107's private BBG1 bank using the supplied Vita cue table and JP streams."""
from prepare import root,repo,w
from package import native,rom
import imageio_ffmpeg,zipfile,subprocess,struct,os
from frontier_quest import members,archive
from elftools.elf.elffile import ELFFile
from pathlib import Path

tool=w/'music-compiler'
(tool/'src').mkdir(exist_ok=True,parents=True)
# Reuse the existing 4U -> Switch codec with a PCM entry point. No shared edits.
tools=repo/'tools'
(tool/'Cargo.toml').write_text(f"""[package]
name="disufiroa-music"
version="0.1.0"
edition="2024"
[dependencies]
anyhow="1"
mhfz-resource={{path="{tools.as_posix()}/mhfz-resource"}}
mh4u-resource={{path="{tools.as_posix()}/mh4u-resource"}}
""",encoding='utf8')
code=(tools/'mh4u-resource/src/opus.rs').read_text(encoding='utf8')
code=code.replace('use crate::audio::','use mh4u_resource::audio::').replace('Command::new("ffmpeg")','Command::new(std::env::var_os("MUSIC_FFMPEG").unwrap())')
marker='    let pcm = decode_madp_pcm(mca_bytes)?;'
assert marker in code
code=code.replace(marker,marker+"""
    convert_pcm(pcm)
}
pub fn convert_pcm(pcm: DecodedPcm) -> Result<(Vec<u8>, SwitchOpusMeta)> {""")
(tool/'src/opus.rs').write_text(code,encoding='utf8')
(tool/'src/main.rs').write_bytes((root/'music.rs').read_bytes())
with zipfile.ZipFile(w.parents[1]/'Monster Hunter Frontier Online_JP.zip') as z,(w.parent/'frontier-rusted-kushala-20261215/HC84-dev01/work/mhfz/eboot.bin.elf').open('rb') as f:
    segment=next(seg for seg in ELFFile(f).iter_segments() if seg['p_vaddr']==0x81000000)
    data=segment.data()
    songs=[]
    for index,expected in [(539,'s_mhf062'),(540,'efdemo107b'),(541,'s_mhf063'),(615,'s_mhf063rdis'),(616,'s_mhf063rd'),(556,'s_m62_00'),(557,'s_m62_10')]:
        off,start,end,flags=struct.unpack_from('<4I',data,0x17ca524+16*index)
        name=data[off-0x81000000:off-0x81000000+36].split(b'\0')[0].decode()
        assert name==expected+'.mus' and flags==1
        (tool/name).write_bytes(z.read('Monster Hunter Frontier Online/dat/sound/mus/'+name))
        songs.append(f'{index} {name} {start} {end}')
(tool/'tracks.txt').write_text('\n'.join(songs),encoding='ascii')
stage=native/'arc/stage/m72d/m72d.arc'
table,=[read() for name,k,_,_,read in members(stage.read_bytes()) if k==0x167dbbff]
(tool/'stage.stqr').write_bytes(table)
env=dict(os.environ,MUSIC_FFMPEG=imageio_ffmpeg.get_ffmpeg_exe())
subprocess.run(['cargo','run','--release','--offline','--',str(rom/'nativeNX'),str(native)],cwd=tool,env=env,check=True)

def replace_map(name,kind,read):
    if kind==0x167dbbff:
        assert name==r'sound\bgm\map\m72d\bgm_m72d'
        return name,(tool/'ready.stqr').read_bytes()
stage.write_bytes(archive(stage,replace_map))
