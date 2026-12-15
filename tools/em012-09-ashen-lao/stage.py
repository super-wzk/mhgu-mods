import sys,shutil,os,hashlib,json
from pathlib import Path
d=Path(os.environ['ASHEN_WORKSPACE']).resolve()
root=d.parents[1]
base=d/'all02-before'
live=root/'MHGU-acceptance/Frontier-1130-BBG1-All-02'
out=live
mod='19-ashen-lao'
def sha(p):return hashlib.file_digest(p.open('rb'),'sha256').hexdigest()
