"""Transfer FU em07 -> em50 palette differences to the Switch BC3 atlas."""
import struct
import sys
from functools import lru_cache
from pathlib import Path

import numpy as np
from scipy.ndimage import gaussian_filter
from scipy.ndimage import map_coordinates

from stage import d
lab = d.parent
sys.path[:0] = [str(lab / x) for x in (
    'fortress', 'vendor/modkit-main/packages/mhp-formats/src',
    'vendor/MHGU-Definitive-Edition-main/tools')]
from disc import Disc
from mhp_formats.tmh import Tmh
import tex

# Quadrants are TL, TR, BL, BR. The first one is a GU-only patch atlas.
UV = {1: (None, 1, 3, 2), 2: (0, 6, 4, 5)}

@lru_cache(maxsize=1)
def original_pair():
    def plates(blob):
        offset, length = struct.unpack_from('<II', blob, 20)
        images = Tmh.from_bytes(blob[offset:offset+length]).images
        assert len(images) == 7 and all(i.width == i.height == 128 for i in images)
        return np.stack([np.frombuffer(i.decode(), np.uint8).reshape(128,128,4)
                         for i in images])[...,:3].astype(np.float32)
    with Disc() as disc:
        red = plates(disc.read('data/emmodel/em07.pac'))
        ash = plates(disc.read('data/emmodel/em50.pac'))
    return red, ash - red

def palette(atlas, h):
    red, delta = original_pair()
    base = tex.decode_gu(h)[...,:3].astype(np.float32)
    mean = base.reshape(256,4,256,4,3).mean(axis=(1,3))
    shift = np.empty_like(mean)
    def light(a):
        return (a @ np.array([.299,.587,.114],np.float32))[...,None]
    def smooth(a, sigma):
        return gaussian_filter(a,(sigma,sigma,0),mode='nearest')
    for quadrant, plate in enumerate(UV[atlas]):
        y, x = divmod(quadrant, 2)
        box = np.s_[y*128:y*128+128, x*128:x*128+128]
        if plate is not None:
            # Match on the original red Lao so GU-specific scale detail survives.
            assert np.corrcoef(mean[box].mean(2).ravel(),red[plate].mean(2).ravel())[0,1] > .65
            # Palette indices differ between the two PSP files. Transfer broad
            # light changes only. Replace local hue, retaining GU microcontrast.
            source = red[plate] + delta[plate]
            color = smooth(source - light(source), .85)
            exposure = smooth(light(delta[plate]), 3.0)
            shift[box] = exposure + color - (mean[box]-light(mean[box]))
        else:
            # GU-only pieces: infer a smooth colour correction from the three
            # shell plates in RGB space; avoid copying arbitrary nearby pixels.
            idx = [1,4,5]
            grid = np.arange(-8,264,8)
            def hist(w):
                return np.histogramdd(red[idx].reshape(-1,3),[grid]*3,weights=w)[0]
            count = gaussian_filter(hist(None),1.6)
            coord = np.moveaxis((mean[box]+4)/8,-1,0)
            for ch in range(3):
                lut = gaussian_filter(hist(delta[idx,...,ch].ravel()),1.6)/(count+.05)
                shift[box][...,ch] = map_coordinates(lut,coord,order=1,mode='nearest')
    gain = np.ones((256,256,1),np.float32)
    if atlas == 2:
        # Deep brow in m51. Keep the pupil dark and separate the iris and
        # thin outer rim from the socket without changing the eye geometry.
        y,x = np.mgrid[:256,:256] + .5
        radius = np.hypot(x-36, y-73)
        weight = np.clip((radius-1.8)/1.7,0,1)*np.clip((8.7-radius)/1.9,0,1)
        gain[...,0] += .50 * weight
    return shift, gain

def transfer(n, data):
    h = tex.parse(data)
    assert (h['fmt'], h['width'], h['height'], h['mips']) == (0x17,1024,1024,11)
    shift, gain = palette(int(n.split('_')[-2]), h)
    buf = bytearray(data)
    start = 20 + 4*h['mips']
    for mip,(w,height,bpp,bh,offset,size) in enumerate(tex.gu_layout(1024,1024,h['mips'],'bc3')):
        assert h['offsets'][mip] == offset
        def scale(a):
            return a.reshape(height,256//height,w,256//w,-1).mean(axis=(1,3))
        # Only the 565 endpoint words change. Preserve original selectors,
        # BC3 alpha, tile padding, block order, and the native mip offsets.
        addr = tex.bl_offsets(w,height,bpp,bh) + start + offset + 8
        gain_mip, delta_mip = scale(gain), scale(shift)
        for endpoint in (0,2):
            words = np.frombuffer(buf, '<u2')
            slots = (addr + endpoint)//2
            rgb = (tex._unpack565(words[slots]) + delta_mip) * gain_mip
            q = np.rint(rgb.clip(0,255) * [31/255,63/255,31/255]).astype(np.uint16)
            words[slots] = (q[...,0]<<11) | (q[...,1]<<5) | q[...,2]
    return bytes(buf)
