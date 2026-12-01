#!/usr/bin/env python3
"""Correct the Godot 4.5.1 prebuilt Android exporter's typed Vulkan feature attributes.
Only the two known Vulkan uses-feature elements may be changed. Preserve
feature declarations/values and all other manifest bytes. Run before signing.
"""
import pathlib
import struct
import sys
import zipfile

ANDROID = "http://schemas.android.com/apk/res/android"
EXPECTED = {"android.hardware.vulkan.level": (False, 1),
            "android.hardware.vulkan.version": (True, 0x400003)}
NO_INDEX = 0xffffffff

def u16(b, i): return struct.unpack_from("<H", b, i)[0]
def u32(b, i): return struct.unpack_from("<I", b, i)[0]

def length8(b, i):
    x = b[i]
    return (((x & 127) << 8) | b[i+1], i+2) if x & 128 else (x, i+1)

def length16(b, i):
    x = u16(b, i)
    return (((x & 32767) << 16) | u16(b, i+2), i+4) if x & 32768 else (x, i+2)

def strings(b, start, end):
    header = u16(b, start+2)
    count = u32(b, start+8)
    flags = u32(b, start+16)
    data = start+u32(b, start+20)
    result = []
    for i in range(count):
        pos = data+u32(b, start+header+4*i)
        if flags & 256:
            _, pos = length8(b, pos)
            size, pos = length8(b, pos)
            stop = pos+size
            assert stop < end and b[stop]==0
            result.append(bytes(b[pos:stop]).decode("utf-8"))
        else:
            size, pos = length16(b, pos)
            stop = pos+size*2
            assert stop+1 < end and u16(b,stop)==0
            result.append(bytes(b[pos:stop]).decode("utf-16-le"))
    return result

def repair(raw):
    b = bytearray(raw)
    assert u16(b,0)==3 and u32(b,4)==len(b), "not binary Android XML"
    i = u16(b,2)
    pool = None
    seen = set()
    changed = 0
    while i < len(b):
        kind, header, size = struct.unpack_from("<HHI", b, i)
        end = i+size
        assert size>=header>=8 and end<=len(b), "invalid XML chunk"
        if kind==1:
            pool=strings(b,i,end)
        if kind==0x102:
            assert pool is not None
            name=pool[u32(b,i+20)]
            if name=="uses-feature":
                off=i+16+u16(b,i+24)
                stride=u16(b,i+26)
                count=u16(b,i+28)
                assert stride>=20 and off+stride*count<=end
                attrs={}
                for j in range(count):
                    a=off+stride*j
                    ns, key, raw_value=struct.unpack_from("<III",b,a)
                    if ns!=NO_INDEX and pool[ns]==ANDROID:
                        attrs[pool[key]]=a
                if "name" in attrs:
                    a=attrs["name"]
                    if b[a+15]==3:
                        feature=pool[u32(b,a+16)]
                        if feature in EXPECTED:
                            assert feature not in seen
                            seen.add(feature)
                            required, version=EXPECTED[feature]
                            for key, target_type, expected in (("required",0x12,required),("version",0x10,version)):
                                a=attrs[key]
                                assert u16(b,a+12)==8 and b[a+14]==0
                                typ=b[a+15]
                                value=u32(b,a+16)
                                if typ==3:
                                    literal=pool[value]
                                    parsed=(literal=="true") if key=="required" else int(literal,0)
                                    if key=="required":
                                        assert literal in ("true","false")
                                    assert parsed==expected
                                    b[a+15]=target_type
                                    struct.pack_into("<I",b,a+16,0xffffffff if key=="required" and expected else int(expected))
                                    changed+=1
                                else:
                                    assert typ in ((0x12,) if key=="required" else (0x10,0x11))
                                    assert (bool(value) if key=="required" else value)==expected
        i=end
    assert i==len(b) and seen==set(EXPECTED), "expected Vulkan feature pair missing"
    return bytes(b),changed

def main(path):
    apk=pathlib.Path(path)
    temp=apk.with_suffix(".manifest-fixed.apk")
    try:
        with zipfile.ZipFile(apk) as src:
            assert src.namelist().count("AndroidManifest.xml")==1
            manifest,count=repair(src.read("AndroidManifest.xml"))
            if not count:
                print("Vulkan manifest already typed correctly")
                return
            with zipfile.ZipFile(temp,"w") as dst:
                for info in src.infolist():
                    dst.writestr(info,manifest if info.filename=="AndroidManifest.xml" else src.read(info))
        temp.replace(apk)
        print(f"Corrected {count} typed Vulkan feature values before signing")
    finally:
        if temp.exists(): temp.unlink()

if __name__=="__main__":
    main(sys.argv[1])
