#!/usr/bin/env python3
import importlib.util
import pathlib
import struct
p=pathlib.Path(__file__).with_name("fix-vulkan-manifest.py")
spec=importlib.util.spec_from_file_location("repair",p)
m=importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)

strings=["uses-feature",m.ANDROID,"name","required","version","android.hardware.vulkan.level","android.hardware.vulkan.version","false","true","1","0x400003"]
encoded=[]
offsets=[]
for s in strings:
    offsets.append(sum(map(len,encoded)))
    b=s.encode()
    encoded.append(bytes([len(s),len(b)])+b+b"\0")
data=b"".join(encoded)
data+=b"\0"*((-len(data))%4)
pool=struct.pack("<HHIIIIII",1,28,28+4*len(strings)+len(data),len(strings),0,256,28+4*len(strings),0)+struct.pack("<"+"I"*len(strings),*offsets)+data
def attr(key,val):
    return struct.pack("<IIIHBBI",1,key,val,8,0,3,val)
def feature(name,required,version):
    return struct.pack("<HHIIIIIHHHHHH",0x102,16,96,0,0xffffffff,0xffffffff,0,20,20,3,0,0,0)+attr(2,name)+attr(3,required)+attr(4,version)
body=pool+feature(5,7,9)+feature(6,8,10)
raw=struct.pack("<HHI",3,8,8+len(body))+body
fixed,n=m.repair(raw)
assert n==4 and len(fixed)==len(raw)
assert m.repair(fixed)==(fixed,0)
bad=raw.replace(b"0x400003",b"0x400004")
try:
    m.repair(bad)
except AssertionError:
    pass
else:
    raise AssertionError("incorrect feature version accepted")
print("Vulkan manifest typed-attribute tests passed")
