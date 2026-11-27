# Generates a 512x512 RGB PNG using only the Python standard library.
import math, struct, sys, zlib
N=512
def chunk(t,d):
    return struct.pack(">I",len(d))+t+d+struct.pack(">I",zlib.crc32(t+d)&0xffffffff)
def distance(x,y,ax,ay,bx,by):
    dx,dy=bx-ax,by-ay
    q=max(0,min(1,((x-ax)*dx+(y-ay)*dy)/(dx*dx+dy*dy)))
    return math.hypot(x-ax-q*dx,y-ay-q*dy)
def pixel(x,y):
    d=math.hypot(x-256,y-256)
    c=(15,24,37) if d>212 else (27,44,63)
    if abs(d-210)<3: c=(94,138,185)
    if min(distance(x,y,151,346,151,152),distance(x,y,151,152,361,346),distance(x,y,361,346,361,152))<19: c=(239,245,252)
    if 197<x<315 and 390<y<403: c=(100,170,244)
    return bytes(c)
raw=b''.join(b'\0'+b''.join(pixel(x,y) for x in range(N)) for y in range(N))
with open(sys.argv[1],"wb") as f:
    f.write(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack(">IIBBBBB",N,N,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(raw,9))+chunk(b'IEND',b''))
