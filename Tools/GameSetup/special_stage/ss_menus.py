"""The story's menu pictures and race display, from the player's own Special Stage disc and this game's own pieces in parts/.
story.idastex and story-ja.idastex: order = enum StoryArt in Native/src/frontend.h.
hud.idastex: places = Native/src/story_hud_cells.h, which Setup/build_parts.py copies into parts/hud.json."""
import json
import struct
from pathlib import Path

from PIL import Image,ImageChops,ImageDraw,ImageFilter,ImageStat

from ss_formats import *

PARTS=Path(__file__).resolve().parent/'parts';N=Image.NEAREST;A=None
own=lambda name:Image.open(PARTS/(name+'.png'))
race=lambda name:pictures(A/('MODEL/TEXTURE/'+name+'.PAC'))
def solid(c,m):
    i=Image.new('RGBA',m.size,c+(0,));i.putalpha(m);return i
def low(i):return i.convert('RGB').point(lambda v:(v>>3)*255//31).convert('RGBA')
RAMP=[(0,(0,0,0)),(40,(24,0,0)),(90,(107,12,0)),(140,(190,60,4)),(180,(247,117,8)),(215,(255,200,120)),(255,(255,255,255))]
def ramp(v):
    for (a,x),(c,y) in zip(RAMP,RAMP[1:]):
        if v<=c:t=(v-a)/(c-a);return tuple(round(p+(q-p)*t) for p,q in zip(x,y))
def burning(lit,o,x,y):
    """the chosen tile as the arcade shows it when confirmed: its orange layer (v3sS11mode 10, 12, 14) added on top.
    o is the name with its outline, drawn at x,y. Its green is its letters, its opacity letters and outline."""
    def low_(m,blur,k):
        q=Image.new('L',(640,96),0);q.paste(m,(x,y));return q.resize((160,24),Image.BOX).filter(ImageFilter.GaussianBlur(blur)).point(lambda v:min(255,int(v*k))).resize((640,96),N)
    edge=o.getchannel('A');full=Image.new('L',(640,96),0);full.paste(edge,(x,y));inner=Image.new('L',(640,96),0);inner.paste(ImageChops.multiply(o.getchannel('G'),edge),(x,y))
    halo=low_(edge,1.3,2.0);c=Image.merge('RGB',[halo.point(lambda v,k=k:int(v*k)) for k in(.80,.42,.05)])
    c.paste((206,112,20),(0,0),full);c.paste((255,255,255),(0,0),inner);return ImageChops.add(lit.convert('RGB'),c).convert('RGBA')
panel=lambda s,n:tim2(unpack(fpk(A/('MANGA/MG_KOMAF/KOMA%02d.FPK'%s))[n+'.ICP']))
def cut(im,box,w):
    im=im.crop(box);b=Image.new('RGBA',im.size,(0,0,0,255));b.alpha_composite(im);return b.resize((w,round(b.height*w/b.width)),Image.BICUBIC)
def tint(im):# the arcade's tiles are dark photographs: ink on warm grey, not white paper
    L=im.convert('L');return Image.merge('RGB',[L.point(lambda v,k=k:int((v/255)**1.25*k)) for k in(176,170,164)])
def strip():
    s=Image.new('RGB',(640,96),(8,8,12))
    parts=[(cut(panel(0,'00_01'),(6,8,250,180),250),-6,(-24)),(cut(panel(0,'00_14'),(14,66,250,190),260),400,-20)]
    for im,x,y in parts:
        m=Image.new('L',(640,96),0);t=Image.new('RGB',(640,96));t.paste(tint(im),(x,y));d=ImageDraw.Draw(m);d.polygon([(x+(0 if x<0 else 34),0),(x+im.width-6,0),(x+im.width-(40 if x<200 else 6),96),(x,96)],fill=255);s.paste(t,(0,0),m.filter(ImageFilter.GaussianBlur(5)))
    d=ImageDraw.Draw(s,'RGBA')
    for y in range(96):
        e=min(y,95-y)
        if e<14:d.line((0,y,640,y),fill=(0,0,0,int(170*(1-e/14))))
    return s.convert('RGBA')
def tile(o,edge,glow,hot=False):
    t=strip();l,a,r,d=o.getchannel('A').getbbox();x,y=320-(l+r)//2,48-(a+d)//2
    if glow:
        m=Image.new('L',(640,96),0);m.paste(edge,(x,y));q=m.resize((160,24),Image.BOX).filter(ImageFilter.GaussianBlur(1.6)).point(lambda v:min(255,int(v*2.1)))
        g=Image.new('RGB',q.size);g.putdata([ramp(v) for v in q.tobytes()]);t=ImageChops.add(t.convert('RGB'),g.resize((640,96),N)).convert('RGBA')
    c=Image.new('RGBA',(640,96),(0,0,0,0));c.paste(o,(x,y));t.alpha_composite(c);return low(burning(t,o,x,y) if hot else t)
def dim(strip_,o,x=300):
    s=strip_.convert('RGB').point(lambda v:int(v*.3)).convert('RGBA');o=o.resize((round(o.width*.7),round(o.height*.7)),N);r=o.convert('RGB').point(lambda v:v//2).convert('RGBA');r.putalpha(o.getchannel('A'));s.alpha_composite(r,(x-o.width//2,48-o.height//2));return low(s)
def route():
    """the whole road out of the disc's four partial maps: white wherever any of them lights it"""
    w=None;T={n:b for n,_,b in pac(A/'TSDATA/TSDATA/STYTTEX0.PAC')}
    for i in range(4):
        im=gim(T['tag_tbg%02d'%i]);g=Image.new('RGBA',im.size,(0,0,0,255));g.alpha_composite(im);r,q,b,_=g.split();m=ImageChops.darker(ImageChops.darker(r,q),b).point(lambda v:max(0,min(255,(v-150)*3)));w=m if w is None else ImageChops.lighter(w,m)
    w.paste(0,(328,196,w.width,w.height));w=w.crop((40,66,400,376));o=Image.new('RGBA',w.size,(0,0,0,0));sh=w.filter(ImageFilter.MaxFilter(5));o.alpha_composite(solid((0,0,0),sh));o.alpha_composite(solid((255,255,255),w.filter(ImageFilter.MaxFilter(3))));return o
def results():
    # The disc's Result sheets, ranks and digits (RESULT.PAC).
    R=race('RESULT');g=lambda n:gim(R[n]);n=g('res_num');k=g('res_rank');m=g('res_storymes')
    A=[g('res_STsheet'+s).crop((0,0,331,314)) for s in('S','SA','SW')]+[k.crop((i*40,0,i*40+40,32)) for i in range(5)]+[m.crop((107,i*19+2,256,i*19+21)) for i in(0,1)]
    c=lambda x,y,w=14,h=16:n.crop((x,y,x+w,y+h))
    return A+[c(i%5*14,i//5*16) for i in range(10)]+[c(0,48,8),c(14,48,8),c(28,48,15),c(14,32),c(28,32),c(42,32),c(0,32,8)]
ROADS=('USUI','MYOUGI','AKAGI','IROHA','SHOMARU','HAPPOU','SHIONA','MOMIJI')
def roadmap(n):
    # The disc has no menu map of these roads: drawn from its own road points, in the look of Akina's.
    b=(A/('COURSE/CRS_DATA/CRS_ROAD_%s.BIN'%n)).read_bytes();c=struct.unpack_from('<i',b)[0];P=[struct.unpack_from('<3f',b,8+12*i) for i in range(c)]
    if P[0][1]<P[-1][1]:P=P[::-1]
    X=[p[0] for p in P];Z=[p[2] for p in P];k=min(330/(max(X)-min(X)),280/(max(Z)-min(Z)));W4,H4=360*4,310*4
    x0=(360-(max(X)-min(X))*k)/2;y0=(310-(max(Z)-min(Z))*k)/2;Q=[((x0+(p[0]-min(X))*k)*4,(y0+(p[2]-min(Z))*k)*4) for p in P]
    m=Image.new('L',(W4,H4));ImageDraw.Draw(m).line(Q,fill=255,width=17,joint='curve');m=m.resize((360,310),Image.LANCZOS);o=Image.new('RGBA',m.size,(0,0,0,0))
    o.alpha_composite(solid((0,0,0),m.filter(ImageFilter.MaxFilter(5))));o.alpha_composite(solid((255,255,255),m));return o
def race_meters(ja):
    # Mission 5's own IKETANI meter; for the taped hand, which has none on the disc, one made from the GRIP meter's plate.
    Q=race('METER');A=[gim(Q['MTR_ST04_'+n]) for n in('FRM','BAR','DIAL')];f=gim(Q['MTR_ST27_FRM']);plate=f.getpixel((8,20))
    ImageDraw.Draw(f).rectangle((6,14,74,28),fill=plate);f.paste((255,255,255,255),(12,15) if ja else (5,16),own('steering-ja' if ja else 'steering'))
    return A+[f,gim(Q['MTR_ST27_BAR']),gim(Q['MTR_ST00_DIAL'])]+[gim(Q['MTR_ST12_'+n]) for n in('FRM','BAR','DIAL')]+[roadmap(n) for n in ROADS]+[gim(Q['MTR_ST27_FRM'])]
def menus(root,output):
    global A
    A=root;road=route();sheets=results();P={n:b for n,_,b in pac(A/'MANGA/MGCOMMON/MGPARTS.PAC')};Q=race('METER')
    for ja in('','-ja'):
        name,edge=own('name'+ja),own('edge'+ja)
        L=[own('head'+ja),own('details'+ja),tile(name,edge,True),tile(name,edge,False),road,gim(P['TALKWIN']),own('skip'+ja),*(gim(Q['MTR_ST00_'+n]) for n in('FRM','BAR','DIAL')),
           Image.new('RGBA',(1,1)),*sheets,*race_meters(bool(ja)),tile(name,edge,True,True),dim(strip(),name)]
        bank(Path(output)/('story%s.idastex'%ja),L)
def slide(im,lean,k,tall): # Every row moved sideways by its height times the lean.
    o=Image.new(im.mode,im.size);h=im.height
    for y in range(h):o.paste(im.crop((0,y,im.width,y+1)),(round(lean*(y/tall)*k),y))
    return o
def crisp(im,k,amount=140):
    out=[]
    for c in im.split():
        size=max(3,k//2|1);lo,hi=c.filter(ImageFilter.MinFilter(size)),c.filter(ImageFilter.MaxFilter(size))
        out.append(ImageChops.darker(ImageChops.lighter(c.filter(ImageFilter.UnsharpMask(k*.4,amount,0)),lo),hi))
    return Image.merge('RGBa',[ImageChops.darker(c,out[3]) for c in out[:3]]+[out[3]])
def enlarge(im,lean,k=8,amount=140,along=0): # k times as large, RGBA.
    w=Image.new('RGBa',(im.width+4,im.height+4));z=im.convert('RGBa')
    for x in(0,4,1,3,2):
        for y in(0,4,1,3,2):w.paste(z,(x,y)) # The edge goes on outside, so that pictures that meet still do.
    q=w.resize((w.width*k,w.height),Image.BICUBIC);extra=int(lean*w.height*k)+k
    p=Image.new('RGBa',(q.width+extra,q.height));p.paste(q,(0,0));p=slide(p,lean,k,1).resize((p.width,p.height*k),Image.BICUBIC)
    if along:p=p.filter(ImageFilter.GaussianBlur((0,along*k))) # Only along the lean: evens the steps, softens nothing sideways.
    # Row y of the enlarged picture is source row (y+.5)/k-.5.
    o=Image.new('RGBa',p.size)
    for y in range(p.height):o.paste(p.crop((0,y,p.width,y+1)),(-round(lean*((y+.5)/k-.5)*k),y))
    return crisp(o,k,amount).crop((2*k,2*k,2*k+im.width*k,2*k+im.height*k)).convert('RGBA')
grid=lambda im,w,h,n,cols:[im.crop((i%cols*w,i//cols*h,i%cols*w+w,i//cols*h+h)) for i in range(n)]
def display_pieces(root):
    """Special Stage's own pieces of the race display: name, picture, and how it is enlarged."""
    global A
    A=root;R,F,C,Q=race('RACEVIEW'),race('FINISH'),race('CUP'),race('SCUP')
    o=[('Digit%d'%i,im,(.22,.3)) for i,im in enumerate(grid(gim(R['rview_lapdig']),13,16,32,8))]
    o+=[('Mine0',gim(R['rview_mycar']),None),('Theirs0',gim(R['rview_enemy']),None),('Name26',gim(R['rview_rname26']),(.2,.25))]
    o+=[('Finish%d'%(4+i),gim(F['fin_'+n]).crop((40,0,472,64)),(.25,.5)) for i,n in enumerate(('clear','failed','brow','retire'))]
    o+=[('Cup0',gim(C['CUP']).crop((1,1,127,127)),None)]+[('CupWater%d'%i,gim(C['W%02d'%i]),None) for i in range(60)]
    o+=[('CupWindow%d'%i,gim(Q['W%02d'%i]).crop((0,0,102,60)),None) for i in range(60)]
    return o+[('Spray%s%d'%(s,i),im,None) for s,k in(('Left','L'),('Right','R')) for i,im in enumerate(grid(gim(C['CUP_SPRAY_'+k]),32,32,4,4))]
def placed(im,lean,k):
    """One piece at k times the disc's size, with two of its dots free around it."""
    q=Image.new('RGBa',((im.width+4)*k,(im.height+4)*k))
    if lean:
        q.paste(enlarge(im,lean[0],6,260,lean[1]).convert('RGBa').resize((im.width*k,im.height*k),Image.LANCZOS),(2*k,2*k));return q.convert('RGBA')
    w=Image.new('RGBa',(im.width+4,im.height+4));w.paste(im.convert('RGBa'),(2,2));return w.resize(q.size,Image.LANCZOS).convert('RGBA')
def display(root,output):
    """The sheets as this game ships them, with the disc's pieces put in their places."""
    places=json.loads((PARTS/'hud.json').read_text());sheets=[own(n).convert('RGBA') if n else Image.new('RGBA',tuple(size)) for n,size in places['sheets']]
    for name,im,lean in display_pieces(root):
        x,y,sheet,k=places['pieces'][name];sheets[sheet].paste(placed(im,lean,k),(x-2*k,y-2*k))
    bank(Path(output)/'hud.idastex',sheets)
