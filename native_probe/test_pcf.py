"""Check exact ideal bilinear equivalence, including clamped texture borders."""
import math
import random

def bilinear(tex, x, y):
    i,j=math.floor(x),math.floor(y)
    u,v=x-i,y-j
    def at(a,b):
        return tex[max(0,min(len(tex)-1,b))][max(0,min(len(tex[0])-1,a))]
    return ((1-u)*((1-v)*at(i,j)+v*at(i,j+1))
            +u*((1-v)*at(i+1,j)+v*at(i+1,j+1)))

def reference(tex,x,y):
    return sum(bilinear(tex,x+i,y+j) for i in (-1,0,1) for j in (-1,0,1))/9

def axis(x):
    base=math.floor(x)
    f=x-base
    w0,w1=2-f,1+f
    # Texel-space centers; GLSL adds 0.5 before normalizing.
    return ((base-1+1/w0,w0),(base+1+f/w1,w1))

def candidate(tex,x,y):
    return sum(bilinear(tex,a,b)*wa*wb for a,wa in axis(x) for b,wb in axis(y))/9

rng=random.Random(610)
for _ in range(500):
    # Binary compare outcomes before bilinear interpolation.
    tex=[[rng.randrange(2) for _ in range(7)] for _ in range(5)]
    for x,y in [(rng.uniform(-1,7),rng.uniform(-1,5)),(0,0),(6,4),(-.5,-.5),(6.5,4.5),(2.5,1.5)]:
        assert abs(reference(tex,x,y)-candidate(tex,x,y))<1e-12,(x,y)
# Exhaustive 4x4 binary patterns with fixed fractional offsets.
for mask in range(65536):
    tex=[[(mask>>(j*4+i))&1 for i in range(4)] for j in range(4)]
    assert abs(reference(tex,1.37,1.81)-candidate(tex,1.37,1.81))<1e-12
print("PCF ideal bilinear equivalence: 68,536 cases passed")
