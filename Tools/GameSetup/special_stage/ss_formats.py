"""Reads Special Stage's own picture, script and archive formats. The functions follow the game's program, SLPM_652.68."""
import functools
import operator
import re
import struct

from PIL import Image


def decompress(b):
    # SLPM_652.68: 001c5320 (init), 001c54f0 (decode).
    assert b[:3] == bytes.fromhex('12 3d da')
    size, packed = struct.unpack_from('<II', b, 4)
    if b[3] == 0:
        assert len(b) == size + 12
        return b[12:]
    assert b[3] == 1 and packed == len(b)-12
    ring = bytearray(65536)
    pos, at, flags = 0xfefd, 12, 0
    out = bytearray()
    while len(out) < size:
        flags >>= 1
        if not flags & 0x100:
            flags = b[at] | 0xff00
            at += 1
        if flags & 1:
            values = [b[at]]
            at += 1
            for v in values:
                out.append(v); ring[pos] = v; pos = (pos+1)&65535
        else:
            source, count = struct.unpack_from('<HB', b, at)
            at += 3
            for i in range(count+4):
                v = ring[(source+i)&65535]
                out.append(v); ring[pos] = v; pos = (pos+1)&65535
    assert len(out) == size and at == len(b), (size,len(out),at,len(b))
    return bytes(out)

def pac(path):
    b = path.read_bytes()
    assert b[:4] == b'PAC\0'
    n, _, table = struct.unpack_from('<III', b, 4)
    for i in range(n):
        name, off, size, kind, flags = struct.unpack_from('<16sIIII', b, table+i*32)
        assert off >= table+n*32 and off+size <= len(b)
        data = b[off:off+size]
        yield name.rstrip(b'\0').decode('ascii'), kind, decompress(data) if flags&1 else data

def fpk(p):
    b=p.read_bytes();o={};i=0
    while b[i]:
        n=b[i:i+16].split(b'\0')[0].decode();a,s=struct.unpack_from('<II',b,i+16);o[n]=b[a*16:a*16+s];i+=24
    return o
def script(b):
    o=[];i=0
    while i+4<=len(b):
        t=struct.unpack_from('<i',b,i)[0];i+=4
        if t==-1:break
        c=[]
        while i<len(b) and b[i]:
            e=b.index(0,i);c.append(b[i:e].decode('cp932','replace'));i=e+1
        i=(i+4)&~3;o.append((t,c))
    return o
def lz12(b,size):
    # SLPM_652.68 001d7d40: 4 KB window, 3-18 byte copies.
    ring=bytearray(4096);pos=0xfee;at=0;fl=0;o=bytearray()
    while at<len(b) and len(o)<size:
        fl>>=1
        if not fl&0x100:fl=b[at]|0xff00;at+=1
        if fl&1:
            v=b[at];at+=1;o.append(v);ring[pos]=v;pos=pos+1&4095
        else:
            s=b[at]|(b[at+1]&0xf0)<<4;n=(b[at+1]&15)+3;at+=2
            for i in range(n):
                v=ring[s+i&4095];o.append(v);ring[pos]=v;pos=pos+1&4095
    return bytes(o[:size])
def unpack(b):
    assert b[:3]==b'\x12\x3d\xda'
    return b[8:] if b[3]==0 else lz12(b[8:],struct.unpack_from('<I',b,4)[0]) if b[3]==2 else decompress(b)
def tim2(b):
    assert b[:4]==b'TIM2',b[:8]
    total,clut,img,hdr,colors,_,_,ct,it,w,h=struct.unpack_from('<3I2H4B2H',b,16)
    p=b[16+hdr:16+hdr+img];c=b[16+hdr+img:16+hdr+img+clut]
    if it!=5:raise ValueError(('TIM2',it,ct,w,h))
    order=range(256) if ct&0x80 else [(i&~24)|((i&8)<<1)|((i&16)>>1) for i in range(256)]
    return painted(p[:w*h],[c[j*4:j*4+4] for j in order],w,h)
def painted(indices,palette,w,h):
    # The PlayStation 2 counts opacity to 128.
    fill=lambda k:bytes(palette[i][k] if i<len(palette) else 0 for i in range(256))
    planes=[indices.translate(fill(k)) for k in range(3)]+[indices.translate(bytes(min(255,palette[i][3]*2) if i<len(palette) else 0 for i in range(256)))]
    return Image.merge('RGBA',[Image.frombytes('L',(w,h),v) for v in planes])
def gs_address(x,y,width,psm):
    # Address in bits; pages=8192 bytes, blocks=256 bytes.
    if psm==0:
        pw,ph,bw,bh,bits=64,32,8,8,32
        mapping=((0,),(3,),(1,),(2,),(4,),(5,))
    elif psm==19:
        pw,ph,bw,bh,bits=128,64,16,16,8
        mapping=((5,),(3,),(0,),(4,),(1,),(2,5,6),(6,),(7,))
    elif psm==20:
        pw,ph,bw,bh,bits=128,128,32,16,4
        mapping=((6,),(3,),(4,),(0,),(5,),(1,),(2,6,7),(7,),(8,))
    else:
        raise ValueError(('GS format',psm))
    page=(y//ph)*max(1,(width+pw-1)//pw)+x//pw
    bx,by=(x%pw)//bw,(y%ph)//bh
    if psm==20:
        block=(by&1)|((bx&1)<<1)|((by&2)<<1)|((bx&2)<<2)|((by&4)<<2)
    else:
        block=(bx&1)|((by&1)<<1)|((bx&2)<<1)|((by&2)<<2)|((bx&4)<<2)
    xy=(x%bw)|((y%bh)<<(bw-1).bit_length())
    col=sum((sum((xy>>t)&1 for t in terms)%2)<<bit for bit,terms in enumerate(mapping))
    return page*65536+block*2048+col*bits

@functools.lru_cache(maxsize=32)
def permutation(w,h,tw,th,fmt):
    # Simulate the original PSMCT32 transfer, then read as indexed pixels.
    uploaded={gs_address(x,y,tw,0)//8:(y*tw+x)*4 for y in range(th) for x in range(tw)};out=[]
    for y in range(h):
        for x in range(w):
            bit=gs_address(x,y,w,fmt);byte=bit//8;at=uploaded[byte//4*4]+byte%4
            out.append(at if fmt==19 else at*2+(bit%8)//4)
    return operator.itemgetter(*out)
def gim(b):
    """A picture of the race and menu archives."""
    assert b[:4]==b'GIM\0'
    levels,palettes,_=struct.unpack_from('<3H',b,32);assert levels==1 and palettes in(0,1)
    w,h,fmt,tw,th,transfer,off=struct.unpack_from('<6HI',b,48);assert fmt in(0,19,20) and transfer in(0,19,20)
    n=tw*th*{0:32,19:8,20:4}[transfer]//8;pixels=b[off:off+n];assert len(pixels)==n
    if fmt==0:
        assert transfer==0 and tw==w and th==h;im=Image.frombytes('RGBA',(w,h),pixels)
        im.putalpha(im.getchannel('A').point(lambda v:min(255,v*2)));return im
    pw,ph,pfmt,_,_,_,po=struct.unpack_from('<6HI',b,64);assert pfmt==0 and pw*ph=={19:256,20:16}[fmt]
    palette=[]
    for i in range(pw*ph):
        j=(i&~24)|((i&8)<<1)|((i&16)>>1) if fmt==19 else i # 256-entry palettes exchange index bits 3 and 4.
        palette.append(b[po+j*4:po+j*4+4])
    if fmt==20:pixels=bytes(v for p in pixels for v in(p&15,p>>4))
    if fmt==transfer:assert w==tw and h==th
    else:assert transfer==0;pixels=bytes(permutation(w,h,tw,th,fmt)(pixels))
    return painted(pixels[:w*h],palette,w,h)
def pictures(path):
    """The still packed pictures of one archive, by name."""
    d=path.read_bytes();o={}
    for e in range(struct.unpack_from('<I',d,4)[0]):
        q=32+e*32;n=d[q:q+16].split(b'\0')[0].decode('latin1');a,s=struct.unpack_from('<II',d,q+16);o[n]=d[a:a+s]
    return o
def bank(path,images):
    """The game's own picture file."""
    with open(path,'wb') as f:
        f.write(b'IDAS3T1\0'+struct.pack('<2I',1,len(images)))
        for i,m in enumerate(images):m=m.convert('RGBA');f.write(struct.pack('<4I',i,*m.size,m.width*m.height*4)+m.tobytes())
W=lambda b,o,n:struct.unpack_from('<%dI'%n,b,o)
def talk(b):
    """STRnn.BIN/RVLnn.BIN (SLPM_652.68 001d7100): sections of commands, poses and face pieces."""
    assert b[:4]==b'ROBJ';h=W(b,0,7);z=lambda o:b[o:b.index(0,o)]
    sections={}
    for i in range(24):
        p=W(b,h[1]+i*32,1)[0]
        if not p:continue
        L=[]
        while 1:
            q=W(b,p,1)[0];p+=4
            if not q:continue
            L.append(z(q))
            if L[-1][:1]==b'E':break
        sections[i]=L
    p,n=W(b,h[2],2);poses=[]
    for i in range(n):
        q=struct.unpack_from('<5i4fII',b,p+i*44);pos=[struct.unpack_from('<3f',b,q[9]+12*k) for k in range(q[10])] if q[9] else []
        poses.append(dict(image=q[0],bg=q[1],t0=q[2],t1=q[3],kind=q[4],x=q[5:7],y=q[7:9],places=pos))
    m=max(q['image'] for q in poses)+1
    faces=[[struct.unpack_from('<6i',b,o+k*24) for k in range(m)] if o else None for o in W(b,h[6],3)]
    clips={}
    for m_ in re.finditer(rb'[\w]+\.adx',b):
        o=m_.end()+1;clips[m_.group().decode()]=z(o).decode('latin1')
    return dict(sections=sections,poses=poses,faces=faces,clips=clips)
