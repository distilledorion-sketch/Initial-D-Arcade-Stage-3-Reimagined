"""Makes the game's story folder from the player's own Special Stage disc.

    ss_story.py --image DISC.iso --output FOLDER [--only 3,7]     (one or more missions; without: everything)

What comes from the disc: the comic and talking pictures, voices, music, the words that the disc shows and the
race display's own pieces. This game's own words, pictures and rules are in ss_tables.py and parts/.
Times are 1/60 s. story.txt is read by Native/src/story.cpp.
"""
import argparse
import hashlib
import math
import struct
import sys
from pathlib import Path

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE));sys.dont_write_bytecode=True
from PIL import Image

from ss_disc import Disc,DiscPath
from ss_formats import *
from ss_tables import *
A=M=V=OUT=None;lines=[]
blank=Image.new('RGBA',(512,448),(0,0,0,255))
def save(name,data):(OUT/name).write_bytes(data)
def w(*a):lines.append('\t'.join(map(str,a)))
def rivalline(s,name,suffix=''):
    if not name:return ''
    wetroad=s==10
    if True:
        # The disc's line for its driver, cut where it ends, with speeds from the bends: 3 up, 15 down. Grip 36 and
        # 150 km/h fit the arcade's own tables to 12 km/h; test drives are slower here than on Akina, so 29 and 135 (rain 17, 115).
        b=(A/('COURSE/CRS_DATA/CRS_DRV_%s.BIN'%name));b=next(f for f in b.parent.iterdir() if f.name.lower()==b.name.lower()).read_bytes()
        P=[struct.unpack_from('<3f',b,12*i) for i in range(len(b)//12)];n=next(i for i in range(1,len(P)) if math.dist(P[i],P[i-1])>60);P=P[:n]
        d=[math.hypot(q[0]-p[0],q[2]-p[2]) for p,q in zip(P,P[1:])];h=[math.atan2(q[0]-p[0],q[2]-p[2]) for p,q in zip(P,P[1:])];S=[]
        for i in range(n):
            a,e=max(1,i-1),min(n-3,i+2);t=(h[e]-h[a-1]+math.pi)%(2*math.pi)-math.pi;S.append(min((115 if wetroad else 135)/3.6,math.sqrt((17 if wetroad else 29)/max(abs(t)/(sum(d[a:e+1]) or 1),1e-4))))
        S[0]=min(S[0],6.) # From a standstill on the grid, like the arcade's own tables.
        for i in range(n-2,-1,-1):S[i]=min(S[i],math.sqrt(S[i+1]**2+30*d[i]))
        for i in range(1,n):S[i]=min(S[i],math.sqrt(S[i-1]**2+6*d[i-1]))
        line='line%02d%s.txt'%(s,suffix);(OUT/line).write_text('\n'.join('%.3f %.3f %.3f %.0f'%(*p,v*3.6) for p,v in zip(P,S)),newline='\n')
    return line
def special(s):
    line=rivalline(s,LINES.get(s,''))
    w('U',*SPECIAL.get(s,(0,0,0,0,-1,-1)),line)
    w('W',*RULES.get(s,(1,0,0,0,0,0,0,1,0,'','')))
    if s in PARTS:w('K',*PARTS[s])
    for i,q in enumerate(ROUNDS.get(s,())):w('Q',*q[:9],rivalline(s,q[9],'_%d'%(i+2)),*q[10:])
def racelines(s):
    """RACEWORDS_STnn: count, then 60 bytes a line: id, event, priority, uses, sections, speaker, face, next id, index, 4 conditions, file."""
    b=(A/'BINARY/WORDS'/('RACEWORDS_ST%02d.BIN'%s)).read_bytes();V=A/'SOUND/RACEVOIC';R=[];C=[]
    files={f.name.lower():f for f in V.iterdir()}
    for i in range(struct.unpack_from('<h',b)[0]):
        r=b[2+60*i:62+60*i];n=r[28:].split(b'\0')[0].decode().lower();k=n[2:-4]
        if n not in files or 'dummy' in n:continue
        if k not in C:
            C.append(k);save('race_%s.adx'%k,files[n].read_bytes());w('V','race_%s.adx'%k,RACE.get(k,'?'))
        x=lambda v:-1 if v==255 else v
        R.append((r[1],i,(r[0],r[1],r[2],x(r[3]),x(r[10]),C.index(k),''.join(str(int(v!=0)) for v in r[4:8]),*struct.unpack_from('<8h',r,12),r[9])))
    for _,_,q in sorted(R):w('X',*q)
def alarm():
    # The disc's own alarm_02 (SYSSE.BIN, the second sample): its loop alone, as ADX.
    b=(A/'SOUND/SYSSE.BIN').read_bytes();n,o1,o2,at=W(b,0,4);a,e=W(b,o1+4,2);rate=round(W(b,o2+4,1)[0]*48000/4096);d=b[at+a:at+e]
    K=[(0,0),(60,0),(115,-52),(98,-55),(122,-60)];p=q=0;x=[];first=0
    for i in range(0,len(d)-15,16):
        s,f,flag=d[i]&15,d[i]>>4,d[i+1]
        if flag==6:first=len(x)
        for by in d[i+2:i+16]:
            for v in(by&15,by>>4):v=max(-32768,min(32767,((v-16 if v>7 else v)<<12>>s)+(p*K[f][0]+q*K[f][1]+32)//64));x.append(v);q,p=p,v
        if flag&1:break
    x=x[first:]
    c=math.sqrt(2)-math.cos(2*math.pi*500/rate);k=math.sqrt(2)-1;r=(c-math.sqrt((c+k)*(c-k)))/k;c1,c2=int(r*8192),int(r*r*-4096);p=q=0
    h=bytearray(0x24+4);h[:20]=struct.pack('>HHBBBBIIHBB',0x8000,len(h)-4,3,18,4,1,rate,len(x),500,3,0);h[-6:]=b'(c)CRI';o=bytes(h)
    for i in range(0,len(x),32):
        B=(x[i:i+32]+[0]*32)[:32];best=None
        top=max(abs(v-((c1*b_+c2*a_)>>12)) for v,b_,a_ in zip(B,[p]+B,[q,p]+B));scale=max(1,top//7)
        while 1:
            P,Q=p,q;N=[];ok=True
            for v in B:
                g=(c1*P+c2*Q)>>12;m=max(-8,min(7,round((v-g)/scale)));y=max(-32768,min(32767,g+m*scale));ok=ok and abs(y-v)<=scale*2;N.append(m&15);Q,P=P,y
            if ok or scale>8000:break
            scale=scale*5//4+1
        p,q=P,Q;o+=struct.pack('>H',scale-1)+bytes(N[j]<<4|N[j+1] for j in range(0,32,2))
    (OUT/'alarm.adx').write_bytes(o)
def faces(s):
    F=pictures(A/('MODEL/TEXTURE/FACE_ST%02d.PAC'%s));L=[gim(F[n]) for n in('DEFAULT00','FACE01','FACE02','FACE03','FACE04','FACE05','DEFAULT01') if n in F];bank(OUT/('face%02d.idastex'%s),L);w('F','face%02d.idastex'%s,OPPONENT[s],*([len(L)-1] if 'DEFAULT01' in F else []))
def backdrop(b,s,n):
    im=gim(b);assert im.size==(256,256)
    if s==2:s=3 # Stages 3 and 4 share theirs.
    top,end,left,right=(BACKDROP.get((s,n),(0,256))+(0,256))[:4];return im.resize((512,448),Image.BICUBIC,(left,top,right,end))
def specks(im,s):
    # A few of the cut-outs carry stray dots of ink far off the figure; without the disc's bars and blur they show.
    if s<4:return im
    from PIL import ImageFilter
    W_,H_=im.size;a=im.getchannel('A').point(lambda v:255 if v>20 else 0);m=bytearray(a.tobytes());dots=[];big=bytearray(W_*H_)
    for q in range(W_*H_):
        if not m[q]:continue
        m[q]=0;C=[q]
        for c in C:
            x,y=c%W_,c//W_
            for v in(y-1,y,y+1):
                for u in(x-1,x,x+1):
                    if 0<=u<W_ and 0<=v<H_ and m[v*W_+u]:m[v*W_+u]=0;C.append(v*W_+u)
        if len(C)<60:dots.append(C)
        else:
            for c in C:big[c]=255
    near=Image.frombytes('L',im.size,bytes(big)).filter(ImageFilter.MaxFilter(11)).tobytes();gone=[C for C in dots if not any(near[c] for c in C)]
    d=bytearray(im.tobytes())
    for C in gone:
        for c in C:
            # The soft rim of a dot goes with it.
            for v in(c//W_-1,c//W_,c//W_+1):
                for u in(c%W_-1,c%W_,c%W_+1):
                    if 0<=u<W_ and 0<=v<H_:d[(v*W_+u)*4+3]=0
    return Image.frombytes('RGBA',im.size,bytes(d))
def stand(im,s,n):
    if (s,n) in BARS:
        a,e,x=BARS[s,n];w=512*(e-a)/448
        def grow(i):return i.convert('RGBa').resize((512,448),Image.BICUBIC,(x,a,x+w,e)).convert('RGBA')
        return grow
    x0,y0,x1,y1=im.getchannel('A').point(lambda v:255 if v>20 else 0).getbbox()
    if x0<=0 and x1>=512 and y1<448:
        w=512*(y1-y0)/448
        def grow(i):return i.convert('RGBa').resize((512,448),Image.BICUBIC,(512-w,y0,512,y1)).convert('RGBA')
        return grow
    y1=ENDS.get((s,n),y1);dx=512-x1 if (s,n) in SIDE else 0
    def down(i):
        o=Image.new('RGBA',i.size);o.paste(i,(dx,448-y1))
        if (s,n) in SPLIT and i is im:
            top=y0+448-y1;row=o.crop((236,top+4,276,top+5));o.paste(row.resize((40,top+4)),(236,0))
        return o
    return down
def linger(E,end):
    """The scene lasts as long as its recording, and words stay until the next picture or line."""
    E=[(max(e[0],round(end*60)),*e[1:]) if e[1]=='E' else e for e in E];o=[]
    for i,e in enumerate(E):
        if e[1]=='K':
            n=next(q for q in E[i+1:] if q[1] in 'PTE');e=(max(e[0],n[0]-(0 if n[1]=='E' else 12)),*e[1:])
        o.append(e)
    return sorted(o,key=lambda e:e[0])
def cuts(E,s,sec):
    o=[(0,'P',OPENING[s,sec])] if (s,sec) in OPENING else []
    for e in E:
        o.append(e)
        if e[1]=='K' and (s,sec,e[0]) in CUTS:o.append((e[0],'P',CUTS[s,sec,e[0]]))
    return o
def speakers(E,s):
    pose=shown=None;o=[]
    for e in E:
        if e[1]=='P':pose=shown=int(e[2])
        elif e[1]=='T' and (s,pose) in SPEAKERS:
            row=SPEAKERS[s,pose].get(e[2]) or SPEAKERS[s,pose].get(e[6]);want=pose*100+int(row[1:])+1 if row else pose
            if want!=shown:o.append((e[0],'P',want));shown=want
        o.append(e[:6] if e[1]=='T' else e)
    return o
def fold(t):
    """Three or four of the disc's short rows on the two there is room for."""
    p=t.split('|')
    if len(p)<3:return t
    return min(('|'.join((''.join(p[:i]),''.join(p[i:]))) for i in range(1,len(p))),key=lambda q:max(map(len,q.split('|'))))
def joined(t):
    """The disc's rows as one sentence, broken where this game has room for it."""
    at=JOIN.get(hashlib.sha1(t.encode()).hexdigest()[:12])
    if at is None:return fold(t)
    t=t.replace('|','')
    for n,mark in reversed(at):t=t[:n]+mark+t[n:]
    return fold(t)
def timeline(L,en,mouths):
    """Command list -> (time,kind,values). Lists wait on the sound with A_ and WF_ (30 a second)."""
    t=0;out=[];buf=[];name='';who=0;both=False;page=0;group=0;ingroup=False;wait=0
    def flush(until):
        nonlocal page,buf,ingroup,group,both
        if not buf:return 0
        ja='|'.join(x.replace('※','！？').replace('＠','－').replace('Ｓ＄','Ｓ１４').replace('Ｓ＝','Ｓ１３').replace('\u3000',' ' if x.strip('\u3000')==x else '\u3000') for x in buf);e=en[page];page+=1;ja=joined(ja)
        assert ja.count('|')<2 and e.count('|')<2,(name,ja,e);out.append((t,'T',name,NAMES.get(name,name),ja,e,who))
        if not ingroup:
            m=mouths.get(group);group+=1
            if m:out.append((t,'O',m))
            if both:group+=1;both=False # Two voices at once have two recorded mouths; ours move together.
        return sum(map(len,buf))
    for c in L:
        s=c.decode('cp932').replace('\a','').strip('\r\n');k=s[:2];n=s[2:]
        if not s:continue
        if k=='P_':out.append((t,'P',n))
        elif k=='A_':t=max(t,int(n)*2)
        elif k=='C_':name='';who=int(n)
        elif k=='F_':name=n
        elif s[:3]=='WF_':flush(0);ingroup=True;buf=[];t=max(t,int(s[3:])*2)
        elif s[:3]=='WD_':t+=int(s[3:])*2
        elif k=='W_':wait=int(n)
        elif k=='K_':out.append((t,'K'))
        elif k=='Q_':pass
        elif k=='U_':both=True
        elif s=='N':
            c_=flush(0)
            if c_:t+=c_*2+(wait or c_*4+40)
            else:t+=wait
            ingroup=False;buf=[];wait=0
        elif s[0]=='E':out.append((t+(int(n) if n else 0),'E'));break
        elif ord(s[0])>127 or s[0] in '!':buf+=s.replace('\r','').split('\n')
        else:raise ValueError(s)
    assert page==len(en),(page,len(en));return out
# Stage 7 waits for frame 354 after 392 and speaks over itself; the recording puts that line at 19.0 s.
# Stage 10's comic scene has a place without its comma, which the disc's reader skips over.
FIX={6:lambda b:b.replace(b'A_354\0',b'A_570\0')}
def chapter(s):
    S=STAGES[s];KS=fpk(M/'MG_KOMAM/KOMABIN.FPK')
    w('S',s,*S);w('R',*RACES[s]);w('G',*RANKS[s]);w('Y',*EXTRAS.get(s,(13,0,0,0,0,100,150,100)));special(s);racelines(s)
    faces(s)
    sc=script(KS['KOMATC%02d.BIN'%s]);sc=[(t,[c.replace('P_(28200)','P_(28,200)') for c in L]) for t,L in sc];komaf=M/('MG_KOMAF/KOMA%02d.FPK'%ART.get(s,s));F=fpk(komaf) if komaf.exists() else {}
    if s==27:sc=[(max(0,t-190),L) for t,L in sc if t] # Only a title, with ten silent seconds; the first three of them go.
    used=[c[k:] for _,L in sc for c in L for k in(2,) if c.startswith('F_')]+[c[9:] for _,L in sc for c in L if c.startswith('BORNDARK_')]
    P=[(n[:-4],tim2(unpack(b))) for n,b in F.items() if n[:-4] in used];want={c[3:] for _,L in sc for c in L if c.startswith('BG_')};have=set()
    for q in sorted((M/'MG_KOMAF').glob('KOMABG*.PAC')):
        for n,k,b in pac(q):
            if n in want-have:P.append((n,gim(b)));have.add(n)
    assert want==have and set(used)=={n for n,_ in P}-have,(want-have,set(used)-{n for n,_ in P})
    bank(OUT/('manga%02d.idastex'%s),[m for _,m in P]);snd0='%02d_00.adx'%(s+1) if (V/('MG_KOMAS/%02d_00.adx'%(s+1))).exists() else ''
    if snd0:save(snd0,(V/('MG_KOMAS/'+snd0)).read_bytes())
    w('M','manga%02d.idastex'%s,snd0,*[n for n,_ in P])
    for t,L in sc:
        for c in L:w('C',t,c)
    for a,e,en in SUBTITLES.get(s,[]):w('L',round(a*60),round(e*60),en)
    for n in sorted(have):
        if n in CARDS:w('N',n,CARDS[n])
    f=M/('MG_OBJ/STR%02d.BIN'%s)
    if f.exists() and (s,0) in EN:
        b=f.read_bytes();T=talk(FIX.get(s,lambda b:b)(b));h=W(b,0,7);z=lambda o:b[o:b.index(0,o)].decode();F=fpk(M/('MG_STR/STORY%02d.FPK'%ART.get(s,s)));P=[];ix={};poses={}
        B={n:(k,d) for n,k,d in pac(M/('MG_BGP/BGSTR%02d.PAC'%ART.get(s,s)))}
        def add(n,m):
            if n not in ix:ix[n]=len(P);P.append((n,m))
            return ix[n]
        for sec in(0,3,4) if (s,4) in EN else (0,3):
            for c in T['sections'][sec]:
                if not c.startswith(b'P_'):continue
                n=int(c[2:]);q=T['poses'][n]
                if n in poses:continue
                assert q['kind']==0 and '%02d.ICP'%q['image'] in F,(n,q)
                sh=tim2(unpack(F['%02d.ICP'%q['image']])).convert('RGBA');g=add('black' if (s,n) in COVERED else 'bg%d'%q['bg'],blank if (s,n) in COVERED else backdrop(B['STR%02d'%q['bg']][1],s,q['bg']))
                own_bg=(s,n) in BOTH
                still=specks(sh.crop((0,0,512,448)),s);move=stand(still,s,n);g=add('bgp%d'%n,move(backdrop(B['STR%02d'%q['bg']][1],s,q['bg']))) if own_bg else g;a=add('p%d'%n,move(still));face=[];rows_=[];kinds=[]
                for r,L in enumerate(T['faces']):
                    if not L or n>=len(L):continue
                    v=L[q['image']]
                    for part,(x,y) in enumerate(((v[0],v[1]),(v[2],v[3]),(v[4],v[5]))):
                        if x<=0:continue
                        top=512+r*256+(128 if part else 0);cells=[(sh.crop(((i+(3 if part==2 else 0))*80,top,(i+(3 if part==2 else 0))*80+80,top+128))) for i in range(3 if part else 6)]
                        box=[c_.getbbox() for c_ in cells];box=[b_ for b_ in box if b_]
                        if not box:continue
                        r_=max(b_[2] for b_ in box),max(b_[3] for b_ in box);first=len(P)
                        L_=[]
                        for c_ in cells:L_.append(Image.new('RGBA',(512,448)));L_[-1].paste(c_.crop((0,0,*r_)),(x,y))
                        rows_.append(L_);kinds.append(('E' if part else 'M')+'%d'%r)
                for at,L_ in enumerate(rows_):
                        grown=move.__name__=='grow'
                        U=[c_.getbbox() for c_ in map(move,L_) if c_.getbbox()]
                        if not U:continue
                        U=min(b_[0] for b_ in U),min(b_[1] for b_ in U),max(b_[2] for b_ in U),max(b_[3] for b_ in U)
                        if grown: # Enlarged with the face around it, so no line shows where the pieces meet.
                            U=(max(0,U[0]-2),max(0,U[1]-2),min(512,U[2]+2),min(448,U[3]+2));whole=[]
                            for c_ in L_:
                                o_=still.copy()
                                for other,M_ in enumerate(rows_):o_.alpha_composite(c_ if other==at else M_[0])
                                whole.append(move(o_))
                            L_=whole
                        else:L_=[move(c_) for c_ in L_]
                        first=len(P)
                        for c_ in L_:P.append(('f',c_.crop(U)))
                        face+=[kinds[at],first,U[0],U[1]]
                poses[n]=[g,a,*face]
                for who,row in SPEAKERS.get((s,n),{}).items(): # The same picture with only this speaker's mouth alive.
                    own=[]
                    for i in range(0,len(face),4):
                        k_,first,x,y=face[i:i+4]
                        if k_[0]=='M' and k_!=row:
                            shut=P[first][1];first=len(P);P.extend(('f',shut) for _ in range(6))
                        own+=[k_,first,x,y]
                    poses[n*100+int(row[1:])+1]=[g,a,*own]
        bank(OUT/('talk%02d.idastex'%s),[m for _,m in P])
        for sec,when in((0,0),(3,1),(4,2)) if (s,4) in EN else ((0,0),(3,1)):
            p,n=W(b,h[4]+sec*8,2);mouths={}
            for i in range(n):
                t,c,q=W(b,p+i*12,3)
                if q:mouths[t]=z(W(b,q,3)[2])
            snd='%02d_%02d.adx'%(s+1,when+1);save(snd,(V/('MG_KOMAS/'+snd)).read_bytes());w('T',when,'talk%02d.idastex'%s,snd)
            for n in poses:w('Z',n,*poses[n])
            for e in speakers(cuts(linger(timeline(T['sections'][sec],EN[s,sec],mouths),SPOKEN[snd[:5]]),s,sec),s):w(*e)
def convert(image,output,only=None):
    global A,M,V,OUT,lines
    OUT=Path(output)
    with Disc(image) as disc:
        A=DiscPath(disc,'CDVD/DATA');M=A/'MANGA';V=A/'MANGAV'
        for s in range(len(STAGES)) if only is None else only:
            lines=[];chapter(s);(OUT/('story%02d.part'%s)).write_text('\n'.join(lines),encoding='utf-8',newline='\n')
        if only is None or 0 in only:alarm()
        if only is None:import ss_menus;ss_menus.menus(A,OUT);ss_menus.display(A,OUT)
def finish(output):
    """The missions' parts as one story.txt."""
    P=[Path(output)/('story%02d.part'%s) for s in range(len(STAGES))]
    text='\n'.join(['STORY1','H\t'+'\t'.join(CHAPTER),*(p.read_text(encoding='utf-8') for p in P)])+'\n'
    (Path(output)/'story.txt').write_text(text,encoding='utf-8',newline='\n')
    for p in P:p.unlink()
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--image',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--only')
    a=p.parse_args();only=[int(v) for v in a.only.split(',')] if a.only else None
    convert(a.image,a.output,only)
    if only is None:finish(a.output)
