"""Build the Fix53 em107 carve-only ARC from the unmodified source asset."""
import hashlib, struct, zlib, sys
from pathlib import Path
SOURCE = "066df1f21e20d3f73216686ab57ca37cb7c4a49694652bccd743e9d7f68201b4"
def build(arc):
    if hashlib.sha256(arc).hexdigest()!=SOURCE:
        raise ValueError("Expected Fix53 em107_00.arc")
    result=bytearray(arc)
    count=struct.unpack_from("<H",arc,6)[0]
    idx,=[i for i in range(12,12+count*80,80)
          if arc[i:i+64].rstrip(b"\0")==b"enemy\\dt_base\\em107_00_dtbparts"]
    kind,n,size,pos=struct.unpack_from("<4I",arc,idx+64)
    dtp=bytearray(zlib.decompress(arc[pos:pos+n]))
    assert kind==0x1bbc291e and len(dtp)==125 and dtp[:4]==b"DTP\0"
    assert dtp[10]==2 and dtp[13]==1
    assert struct.unpack_from("<BBxxfxB",dtp,77)==(1,2,160.,255)
    assert struct.unpack_from("<BBxxfxB",dtp,89)==(0,4,400.,2)
    # One body handle. Keep the original shared count and the detached tail.
    struct.pack_into("<f",dtp,93,760.)
    dtp[98]=18
    payload=zlib.compress(dtp,9)
    if len(payload)>n:
        raise ValueError("No room in the original slot")
    result[pos:pos+n]=payload.ljust(n,b"\0")
    struct.pack_into("<I",result,idx+68,len(payload))
    return bytes(result)
if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit("Usage: python build_carve01.py input.arc output.arc")
    src, dest = map(Path, sys.argv[1:])
    if src.resolve() == dest.resolve():
        raise SystemExit("Choose a separate output file")
    output = build(src.read_bytes())
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_bytes(output)
