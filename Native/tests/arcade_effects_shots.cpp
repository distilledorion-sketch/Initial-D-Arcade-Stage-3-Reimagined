// Offline look at a race: drives the real game code and draws its published
// scene in software. Diagnostic only, never part of the game.
#include "../src/unity_bridge.cpp"
#include <cstdio>
using namespace idas3;
namespace {
struct Img{int w,h;std::vector<float> c,z;Img(int W,int H):w(W),h(H),c(size_t(W)*H*3),z(size_t(W)*H,0){} };
struct VO{float x,y,z,w,u,v;Color c,o;};
float bits(uint32_t v){return std::bit_cast<float>(v);}
Vec3 rgb(uint32_t w){return {((w>>16)&255)/255.f,((w>>8)&255)/255.f,(w&255)/255.f};}
void light(const uint32_t* W,Color& base,Color& off,Vec3 wp,Vec3 wn,float gloss){
    const float* V=reinterpret_cast<const float*>(W);auto xf=[&](Vec3 p,float t){return Vec3{p.x*V[0]+p.y*V[4]+p.z*V[8]+t*V[12],p.x*V[1]+p.y*V[5]+p.z*V[9]+t*V[13],p.x*V[2]+p.y*V[6]+p.z*V[10]+t*V[14]};};
    Vec3 vp=xf(wp,1),n=normalized(xf(wn,0)),i=normalized(vp),r=i-n*(2*dot(n,i));const uint32_t*g=W+16;Vec3 d{},s{};Vec3 b{base.r,base.g,base.b},of{off.r,off.g,off.b};
    auto mul=[](Vec3 a,Vec3 c){return Vec3{a.x*c.x,a.y*c.y,a.z*c.z};};auto sat=[](float x){return std::clamp(x,0.f,1.f);};
    for(uint32_t k=0;k<W[153];++k){const uint32_t*a=W+24+k*8,*q=a+4;unsigned id=a[1]&15,route=(a[2]>>24)&15;bool ud=g[2]&(1u<<id),us=g[2]&(1u<<(id+16));if(!ud&&!us)continue;
        auto s8=[](uint32_t v){return int(int8_t(v&255));};Vec3 in=-Vec3{float((s8(a[2]>>16)*16)|((a[0]>>16)&15)),float((s8(a[2]>>8)*16)|((a[0]>>4)&15)),float((s8(a[2])*16)|(a[0]&15))}*(1/2047.f);
        Vec3 pos{bits(a[3]),bits(q[0]),bits(q[1])};bool ap=a[0]&(1u<<20);bool par=ap||(length(pos)==0&&!q[2]&&!q[3]);unsigned dm=ap?((a[2]>>28)&3):((a[1]>>5)&7),sm=ap?0:((a[2]>>28)&3);Vec3 col=rgb(a[1]>>8),to;
        if(par)to=normalized(in);else{Vec3 de=pos-vp;float dist=length(de);to=normalized(de);float da=bits(q[2]<<16),db=bits(q[2]&0xffff0000),aa=bits(q[3]<<16),ab=bits(q[3]&0xffff0000);
            if(da!=1||db!=0){float x=(a[2]&(1u<<31))?dist:1/dist;col*=sat(db*x+da);}if(aa!=1||ab!=0)col*=sat((1-std::max(0.f,dot(to,in)))*ab+aa);}
        float f=(route&8)?-2.f:2.f;
        if(ud){float m=f;if(dm==0)m*=std::max(dot(n,to),0.f);else if(dm==1)m*=std::abs(dot(n,to));if(route&4);else if(route&2)s+=mul(col*m,b);else d+=mul(col*m,b);}
        if(us){float m=f;if(sm==0)m*=sat(std::pow(std::max(dot(to,r),0.f),gloss));else if(sm==1)m*=sat(std::pow(std::abs(dot(to,r)),gloss));if(route&4);else if(route&1)s+=mul(col*m,of);else d+=mul(col*m,of);}}
    d+=(g[1]&32)?mul(rgb(g[3]),b):rgb(g[3]);s+=(g[1]&64)?mul(rgb(g[4]),of):rgb(g[4]);base={sat(d.x),sat(d.y),sat(d.z),base.a};off={sat(s.x),sat(s.y),sat(s.z),off.a};
}
bool besideTheCar=false; // that view's matrix turns the other way
void draw(const Idas3SceneFrame& f,const char* path){
    Img im(f.width,f.height);const float*F=f.frameConstants;for(size_t i=0;i<im.z.size();++i){im.c[i*3]=F[20];im.c[i*3+1]=F[21];im.c[i*3+2]=F[22];}
    Vec3 R{F[32],F[33],F[34]},U{F[36],F[37],F[38]};
    for(int list:{0,1,4,2})for(uint32_t ri=0;ri<f.rangeCount;++ri){const auto&r=f.ranges[ri];if(!(r.viewMask&1))continue;bool orig=r.flags&1;int L=orig?(r.pcw>>24)&7:0;if(L!=list)continue;
        bool tex=orig&&(r.pcw&8)&&r.texture<f.textureCount;const uint32_t*W=f.lightConstants+r.lightScope*156;bool lit=orig&&W[152]&&!(r.gmp&512)&&!(r.flags&2);
        const Idas3SceneTexture*T=tex?&f.textures[r.texture]:nullptr;unsigned g8=r.gloss&255;float gl=10*(1<<(g8>>5))/2.f*(1+(g8&31)/32.f);
        for(uint32_t t=0;t+2<r.count;t+=3){VO v[3];for(int k=0;k<3;++k){const auto&s=f.vertices[r.first+t+k];Vec3 p{s.position[0],s.position[1],s.position[2]},n{s.normal[0],s.normal[1],s.normal[2]};
                if(r.flags&4){p=n+R*p.x+U*p.y;n=cross(R,U);}Color c{s.color[0],s.color[1],s.color[2],s.color[3]},o{s.offset[0],s.offset[1],s.offset[2],s.offset[3]};if(lit)light(W,c,o,p,n,gl);
                float u=s.uv[0],vv=s.uv[1];if(r.gmp&(1u<<11)){Vec3 m=normalized(n);u=std::clamp(u+dot(m,R)*.5f+.5f,0.f,1.f);vv=std::clamp(vv+dot(m,U)*.5f+.5f,0.f,1.f);}
                auto q=[&](int j){return p.x*F[j]+p.y*F[4+j]+p.z*F[8+j]+F[12+j];};v[k]={q(0),q(1),q(2),q(3),u,vv,c,o};}
            VO P[4];int n=0;for(int k=0;k<3;++k){auto&a=v[k];auto&b=v[(k+1)%3];float e=.3f;auto mix=[&](float s){VO o;float*x=&o.x;const float*y=&a.x,*z=&b.x;for(unsigned j=0;j<sizeof(VO)/4;++j)x[j]=y[j]+(z[j]-y[j])*s;return o;};if(a.w>e)P[n++]=a;if((a.w>e)!=(b.w>e))P[n++]=mix((e-a.w)/(b.w-a.w));}
            for(int k=0;k<n;++k){P[k].x=(P[k].x/P[k].w*.5f+.5f)*im.w;P[k].y=(.5f-P[k].y/P[k].w*.5f)*im.h;P[k].w=1/P[k].w;}
            for(int k=1;k+1<n;++k){const VO&a=P[0],&b=P[k],&c=P[k+1];float A=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);if(std::abs(A)<1e-6f)continue;if((r.flags&32)&&((r.isp>>27)&3)>=2){bool cw=(A>0)==besideTheCar;if((((r.isp>>27)&3)==3)!=cw)continue;}
                int x0=std::max(0,int(std::min({a.x,b.x,c.x}))),x1=std::min(im.w-1,int(std::max({a.x,b.x,c.x}))+1),y0=std::max(0,int(std::min({a.y,b.y,c.y}))),y1=std::min(im.h-1,int(std::max({a.y,b.y,c.y}))+1);
                for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){float px=x+.5f,py=y+.5f;float l1=((px-a.x)*(c.y-a.y)-(py-a.y)*(c.x-a.x))/A,l2=((b.x-a.x)*(py-a.y)-(b.y-a.y)*(px-a.x))/A,l0=1-l1-l2;if(l0<0||l1<0||l2<0)continue;
                    float iw=l0*a.w+l1*b.w+l2*c.w;auto&z=im.z[size_t(y)*im.w+x];if(iw<z*(L==2?.9999f:1.f))continue;float w0=l0*a.w/iw,w1=l1*b.w/iw,w2=l2*c.w/iw;auto I=[&](float p,float q,float s){return p*w0+q*w1+s*w2;};
                    Color C{I(a.c.r,b.c.r,c.c.r),I(a.c.g,b.c.g,c.c.g),I(a.c.b,b.c.b,c.c.b),I(a.c.a,b.c.a,c.c.a)};if(!(r.tsp&(1u<<20)))C.a=1;Vec3 O{I(a.o.r,b.o.r,c.o.r),I(a.o.g,b.o.g,c.o.g),I(a.o.b,b.o.b,c.o.b)};
                    if(T){float u=I(a.u,b.u,c.u),vv=I(a.v,b.v,c.v);auto wr=[](float q,int s,bool cl,bool fl){if(cl)q=std::clamp(q,0.f,.9999f);else{float fq=std::floor(q);q-=fq;if(fl&&(int(fq)&1))q=1-q;}return std::clamp(int(q*s),0,s-1);};
                        uint32_t tx=T->argb[size_t(wr(vv,T->height,r.tsp&(1u<<15),r.tsp&(1u<<17)))*T->width+wr(u,T->width,r.tsp&(1u<<16),r.tsp&(1u<<18))];float ta=(tx>>24)/255.f;if(r.tsp&(1u<<19))ta=1;Vec3 tc=rgb(tx);
                        switch((r.tsp>>6)&3){case 0:C={tc.x,tc.y,tc.z,ta};break;case 1:C={C.r*tc.x,C.g*tc.y,C.b*tc.z,ta};break;case 2:C={C.r+(tc.x-C.r)*ta,C.g+(tc.y-C.g)*ta,C.b+(tc.z-C.b)*ta,C.a};break;default:C={C.r*tc.x,C.g*tc.y,C.b*tc.z,C.a*ta};}}
                    if(r.pcw&4||!T){C.r+=O.x;C.g+=O.y;C.b+=O.z;}
                    if(L==4&&C.a<.5f)continue;float*D=&im.c[(size_t(y)*im.w+x)*3];float sc[3]={std::min(C.r,1.f),std::min(C.g,1.f),std::min(C.b,1.f)};
                    if(L==2||!orig){auto fac=[&](unsigned m,int j,bool src){switch(m){case 0:return 0.f;case 1:return 1.f;case 2:return src?D[j]:sc[j];case 3:return 1-(src?D[j]:sc[j]);case 4:return C.a;case 5:return 1-C.a;case 6:return 1.f;default:return 0.f;}};
                        unsigned sm=(r.tsp>>29)&7,dm=(r.tsp>>26)&7;for(int j=0;j<3;++j)D[j]=std::clamp(sc[j]*fac(sm,j,true)+D[j]*fac(dm,j,false),0.f,1.f);}else for(int j=0;j<3;++j)D[j]=sc[j];
                    if(L!=2)z=iw;}
            }}}
    FILE*o=fopen(path,"wb");fprintf(o,"P6 %d %d 255\n",im.w,im.h);for(float c:im.c)fputc(int(std::clamp(c,0.f,1.f)*255),o);fclose(o);
}
}
int main(int argc,char**argv)try{
    // root out course night wet rev car frames view shot0 [shot1...]
    char tmp[]="/tmp/shotsXXXXXX";auto dir=fs::path(mkdtemp(tmp));auto saves=dir/"userdata";
    if(!Idas3SceneInitialize(argv[1],saves.c_str(),960,540)){char e[2048]{};Idas3UnityCopyError(e,2048);throw std::runtime_error(e);}
    auto&a=*unityRuntime().app;const std::string out=argv[2];auto n=[&](int i){return atoi(argv[i]);};
    a.validationMode=true;a.replayPlaybackActive=false;a.paused=false;a.frontend.gameMode=original::OriginalGameMode::TimeAttack;
    a.frontend.course=a.courseIndex=n(3);a.frontend.night=a.night=n(4);a.frontend.wet=a.wet=n(5);a.frontend.reverse=a.reverse=n(6);a.frontend.car=n(7);
    if(getenv("BUNTA")){a.frontend.gameMode=original::OriginalGameMode::BuntaChallenge;auto&p=a.frontend.battleProfile;p=original::makeOriginalFreshBattleProfile();
        p.setu(0,2);p.setu(16,unsigned(n(7)));p.setu(72,1000000);for(unsigned i=0;i<8;++i)p.setu(1080+i*4,0);original::selectOriginalBuntaCourse(p,unsigned(n(3)));}
    a.start();a.loadingActive=a.vsActive=a.preRaceDialogueActive=false;if(getenv("VS")){a.validationMode=false;a.beginVsBanner();a.validationMode=true;}a.menu=false;
    if(n(9)==1){a.battleProfile.setu(1180,a.battleProfile.u(1180)|128u);a.setDrivingView(OriginalDrivingView::Chase);}
    const int frames=n(8);unsigned leaf=0,strips=0,refl=0;double worst=0;
    for(int i=0;i<frames;++i){
        DriverInput d;d.automatic=true;
        // Aim at the road a little way ahead.
        const auto&pts=a.course.points;int at=((a.originalCoordinate.index%int(pts.size()))+int(pts.size()))%int(pts.size());auto aim=pts[size_t((at+10+int(std::abs(a.vehicle.speed)*.35f))%int(pts.size()))];auto to=aim-a.vehicle.position;
        float err=wrapAngle(std::atan2(to.x,to.z)-a.vehicle.yaw);d.steer=std::clamp(-err*2.2f*(argc>40?-1:1),-1.f,1.f);if(getenv("FLIP"))d.steer=-d.steer;d.throttle=std::abs(err)>.35f&&std::abs(a.vehicle.speed)>14?.2f:1;d.brake=std::abs(err)>.5f&&std::abs(a.vehicle.speed)>16?1:0;
        if(getenv("SLIDE")&&i>500&&(i/90)%2)d.steer=(i/180)%2?1:-1;
        if(getenv("BRAKE")&&i>400&&i%400>250){d.throttle=0;d.brake=1;}
        if(getenv("VS")&&a.vsActive)a.advanceStartPresentationStep(false);else a.simulate(d);
        Idas3UiBeginFrame(960,540);if(!a.render(1./60))throw std::runtime_error(a.renderer.error);
#ifdef NEWFX
        leaf=std::max(leaf,a.arcadeEffects.leafCount());strips=std::max(strips,a.arcadeSkidMarks.strips());
        unsigned q=0;for(auto&r:a.raceMesh.ranges)q+=r.texture==a.courseReflectionTextureBase&&a.courseReflectionTextureBase!=~0u;refl=std::max(refl,q);
#endif
        if(const char*side=getenv("SIDE");side&&i==atoi(side)){ // A look at a front wheel from beside the car.
            auto f=a.renderer.sceneCapture()->frame();std::vector<float> F(f.frameConstants,f.frameConstants+184);
            const float sg=getenv("LEFT")?-1.f:1.f;const Vec3 fw=forward(a.vehicle.yaw),rt=right(a.vehicle.yaw),wheel=a.playerBodyWorld+rt*(.7f*sg)+fw*1.2f,eye=getenv("WIDE")?a.playerBodyWorld+rt*(5.f*sg)+fw*3.f+Vec3{0,2.6f,0}:wheel+rt*(1.6f*sg)+fw*.2f+Vec3{0,.15f,0};
            const Vec3 to=normalized((getenv("WIDE")?a.playerBodyWorld:wheel)-eye),R=normalized(cross(Vec3{0,1,0},to)),U=cross(to,R);const Vec3 col[4]{R*(1.6f*540/960),U*1.6f,{0,0,0},to};
            for(int j=0;j<4;++j){F[j]=col[j].x;F[4+j]=col[j].y;F[8+j]=col[j].z;F[12+j]=-dot(col[j],eye);}
            F[32]=R.x;F[33]=R.y;F[34]=R.z;F[36]=U.x;F[37]=U.y;F[38]=U.z;f.frameConstants=F.data();besideTheCar=true;draw(f,(out+"_side.ppm").c_str());besideTheCar=false;}
        if(getenv("VS")){const auto&f=a.renderer.sceneCapture()->frame();for(unsigned k=0;k<f.rangeCount;++k)if(f.ranges[k].count==6&&f.ranges[k].texture==~0u&&f.ranges[k].tsp==((4u<<29)|(5u<<26)|(1u<<20)|(2u<<22))){static int best=0;const int w=int(f.vertices[f.ranges[k].first].color[3]*255+.5f);printf("frame %d white %d\n",i,w);if(w>best){best=w;draw(f,(out+"_white.ppm").c_str());}}}
        for(int s=10;s<argc;++s)if(n(s)==i)draw(a.renderer.sceneCapture()->frame(),(out+"_"+argv[s]+".ppm").c_str());
    }
    printf("%s progress %d speed %.1f km/h leaves %u strips %u reflection ranges %u\n",out.c_str(),a.originalCoordinate.index,a.vehicle.speedKmh(),leaf,strips,refl);
#ifdef NEWFX
    if(getenv("ENV")){FILE*o=fopen((out+"_env.ppm").c_str(),"wb");fprintf(o,"P6 64 32 255\n");for(auto p:a.courseReflection.pixels()){fputc(p>>16&255,o);fputc(p>>8&255,o);fputc(p&255,o);}fclose(o);}
#endif
    Idas3SceneShutdown();fs::remove_all(dir);return 0;
}catch(const std::exception&e){fprintf(stderr,"%s\n",e.what());return 1;}
