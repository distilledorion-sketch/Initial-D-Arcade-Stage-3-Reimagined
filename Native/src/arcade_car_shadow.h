#pragma once
#include "renderer.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

namespace idas3 {
// The arcade's car shadow (1DB280): the car's own shadow shape stretched 2.5 m
// along the light and each wheel by half a metre, a volume in which the graphics chip darkens everything. This
// renderer has no such volumes, so the outline that shape throws is laid on the
// road under the car. It does not climb walls or fall on the other car.
class ArcadeCarShadow {
public:
    static constexpr float reach=2.5f,wheelReach=.5f;
    // The disc's wheel shape is not converted: a plain cylinder stands in for it.
    static constexpr float wheelRadius=.3f,wheelHalfWidth=.09f;
    static constexpr unsigned rays=72,rings=8;
    // How much the chip darkens is a register whose value was not found; half is an estimate.
    static constexpr float darkness=.5f;
    bool loaded()const{return !shapes_[0].empty();}
    bool load(const std::filesystem::path& root){
        if(loaded())return true;
        for(const char* folder:{"data/original_assets/reflections","reflections","../ArcadeAccuracy/reflections"}){
            std::ifstream in(root/folder/"car_shadows.bin",std::ios::binary);if(!in)continue;
            std::array<char,8> magic{};std::uint32_t count=0;
            in.read(magic.data(),8);in.read(reinterpret_cast<char*>(&count),4);
            if(!in||std::memcmp(magic.data(),"ID3SDW1\0",8)!=0||count!=shapes_.size())continue;
            std::array<std::vector<Vec3>,35> shapes;bool good=true;
            for(auto& shape:shapes){std::uint32_t corners=0;in.read(reinterpret_cast<char*>(&corners),4);
                if(!in||!corners||corners%3||corners>3000){good=false;break;}
                shape.resize(corners);
                for(auto& p:shape){std::array<float,3> v{};in.read(reinterpret_cast<char*>(v.data()),12);p={v[0],v[1],v[2]};
                    good=good&&in&&std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
                if(!good)break;
            }
            if(good){shapes_=std::move(shapes);return true;}
        }
        return false;
    }
    // `light` is the way the light goes. `ground` gives the height of the road
    // at a point near the car, close to that point's own height, or leaves its guess alone. `wheels` are the wheel
    // centres as the car sees them.
    template<class Ground> bool append(Mesh& mesh,unsigned car,Vec3 body,float yaw,float pitch,float roll,
            Vec3 light,const std::array<Vec3,4>& road,const std::array<Vec3,4>& wheels,unsigned viewMask,Ground&& ground)const{
        if(car>=shapes_.size()||shapes_[car].empty())return false;
        light=normalized(light);if(!(light.y<-.25f))light={0,-1,0};
        const Vec3 middle=(road[0]+road[1]+road[2]+road[3])*.25f;
        Vec3 up=cross((road[0]-road[2])+(road[1]-road[3]),(road[1]-road[0])+(road[3]-road[2]));
        if(length(up)<.01f)return false;
        up=normalized(up);if(up.y<0)up=-up;
        const Vec3 ahead=normalized(forward(yaw)-up*dot(forward(yaw),up)),side=normalized(cross(up,ahead));
        const float slope=dot(light,up);if(slope>-.2f)return false;
        const float cr=std::cos(roll),sr=std::sin(roll),cp=std::cos(pitch),sp=std::sin(pitch);
        struct Flat {float x,y;};
        flat_.clear();float x0=1e9f,x1=-1e9f,y0=1e9f,y1=-1e9f;
        const auto place=[&](Vec3 p){
            const Vec3 r{cr*p.x-sr*p.y,sr*p.x+cr*p.y,p.z};
            return body+right(yaw)*r.x+Vec3{0,cp*r.y-sp*r.z,0}+forward(yaw)*(sp*r.y+cp*r.z)-middle;};
        // Each volume ends a set way down the light: whatever is farther from
        // the road than that throws nothing, so a car high in the air has none.
        struct Corner {Vec3 at;float way;};
        const auto fall=[&](Vec3 a,Vec3 b,Vec3 c,float limit){
            std::array<Corner,8> now{},next{};unsigned count=0;
            for(const auto& p:{a,b,c})now[count++]={p,-dot(p,up)/slope};
            for(unsigned pass=0;pass<2;++pass){unsigned kept=0;
                const auto inside=[&](const Corner& p){return pass?limit-p.way:p.way;};
                for(unsigned i=0;i<count;++i){const auto &p=now[i],&q=now[(i+1)%count];const float dp=inside(p),dq=inside(q);
                    if(dp>=0)next[kept++]=p;
                    if((dp<0)!=(dq<0)){const float f=dp/(dp-dq);next[kept++]={p.at+(q.at-p.at)*f,p.way+(q.way-p.way)*f};}
                }
                now=next;count=kept;if(count<3)return;
            }
            const auto put=[&](const Corner& p){const Vec3 fallen=p.at+light*p.way;const float x=dot(fallen,side),y=dot(fallen,ahead);
                flat_.push_back(x);flat_.push_back(y);x0=std::min(x0,x);x1=std::max(x1,x);y0=std::min(y0,y);y1=std::max(y1,y);};
            for(unsigned i=1;i+1<count;++i){put(now[0]);put(now[i]);put(now[i+1]);}
        };
        const auto& shape=shapes_[car];
        for(std::size_t i=0;i+2<shape.size();i+=3)fall(place(shape[i]),place(shape[i+1]),place(shape[i+2]),reach);
        if(flat_.empty())return false;
        constexpr unsigned spokes=16;
        for(const auto& wheel:wheels)for(unsigned i=0;i<spokes;++i){
            const auto rim=[&](unsigned k,float x){const float a=2*pi*float(k%spokes)/spokes;return place(wheel+Vec3{x,wheelRadius*std::cos(a),wheelRadius*std::sin(a)});};
            const auto a=rim(i,-wheelHalfWidth),b=rim(i+1,-wheelHalfWidth),c=rim(i,wheelHalfWidth),d=rim(i+1,wheelHalfWidth);
            fall(a,c,b,wheelReach);fall(b,c,d,wheelReach);
            fall(place(wheel+Vec3{-wheelHalfWidth,0,0}),a,b,wheelReach);fall(place(wheel+Vec3{wheelHalfWidth,0,0}),c,d,wheelReach);
        }
        const float strength=darkness;
        const Flat centre{(x0+x1)*.5f,(y0+y1)*.5f};
        // Seen along the light a car is one closed patch around its middle:
        // keep the farthest edge in every direction.
        std::array<float,rays> radius{};
        static const auto way=[]{std::array<Flat,rays> d;for(unsigned i=0;i<rays;++i){const float a=2*pi*float(i)/rays;d[i]={std::cos(a),std::sin(a)};}return d;}();
        const auto edge=[&](Flat a,Flat b){
            const float cross0=a.x*b.y-a.y*b.x;if(std::abs(cross0)<1e-7f)return;
            if(cross0<0)std::swap(a,b);
            const float from=std::atan2(a.y,a.x),step=2*pi/rays;float to=std::atan2(b.y,b.x);if(to<from)to+=2*pi;
            for(int i=int(std::ceil(from/step));float(i)*step<=to;++i){
                const auto& d=way[unsigned((i%int(rays)+int(rays))%int(rays))];
                const Flat e{b.x-a.x,b.y-a.y};const float bottom=d.x*e.y-d.y*e.x;if(std::abs(bottom)<1e-7f)continue;
                auto& r=radius[unsigned((i%int(rays)+int(rays))%int(rays))];r=std::max(r,(a.x*e.y-a.y*e.x)/bottom);
            }
        };
        for(std::size_t i=0;i+5<flat_.size();i+=6){
            const Flat p[3]{{flat_[i]-centre.x,flat_[i+1]-centre.y},{flat_[i+2]-centre.x,flat_[i+3]-centre.y},{flat_[i+4]-centre.x,flat_[i+5]-centre.y}};
            edge(p[0],p[1]);edge(p[1],p[2]);edge(p[2],p[0]);
        }
        for(auto r:radius)if(!(r>.05f&&r<12.f))return false;
        const auto at=[&](float x,float y){return middle+side*(centre.x+x)+ahead*(centre.y+y);};
        // Follow the road outwards from the middle, a small step at a time, so
        // that slopes, crests and kerbs carry the shadow as they do its volume.
        std::array<std::array<float,rays>,rings> rise{};
        const auto follow=[&](Vec3 p,float before){
            float height=p.y+before;ground(Vec3{p.x,height,p.z},height);
            return std::clamp(height-p.y,before-.5f,before+.5f);};
        const float middleRise=follow(at(0,0),0);
        for(unsigned i=0;i<rays;++i){float before=middleRise;
            for(unsigned ring=0;ring<rings;++ring){const float r=radius[i]*float(ring+1)/rings;rise[ring][i]=before=follow(at(way[i].x*r,way[i].y*r),before);}}
        const auto lifted=[&](unsigned ray,unsigned ring,float more=0){
            const float r=radius[ray]*float(ring+1)/rings+more;return at(way[ray].x*r,way[ray].y*r)+Vec3{0,rise[ring][ray],0}+up*.014f;};
        // Translucent, no fog, depth tested, no depth write; one flat black.
        constexpr std::uint32_t tsp=(4u<<29)|(5u<<26)|(1u<<20)|(2u<<22),pcw=(2u<<24)|2u,isp=(6u<<29)|(1u<<26),gmp=512u;
        mesh.beginRange(0xffffffffu,tsp,pcw,isp,gmp,true,false,0,false,std::nullopt,false,viewMask);
        const auto put=[&](Vec3 p,float alpha){mesh.vertices.push_back({p,up,{0,0,0,alpha}});++mesh.ranges.back().count;};
        const auto heart=at(0,0)+Vec3{0,middleRise,0}+up*.014f;
        for(unsigned i=0;i<rays;++i){const unsigned j=(i+1)%rays;
            put(heart,strength);put(lifted(i,0),strength);put(lifted(j,0),strength);
            for(unsigned ring=0;ring<rings;++ring){const bool rim=ring+1==rings;const float outer=rim?0:strength;
                const auto a=lifted(i,ring),b=lifted(j,ring),c=lifted(i,rim?ring:ring+1,rim?.03f:0),d=lifted(j,rim?ring:ring+1,rim?.03f:0);
                put(a,strength);put(c,outer);put(b,strength);put(b,strength);put(c,outer);put(d,outer);}
        }
        return true;
    }
private:
    std::array<std::vector<Vec3>,35> shapes_;
    mutable std::vector<float> flat_;
};
} // namespace idas3
