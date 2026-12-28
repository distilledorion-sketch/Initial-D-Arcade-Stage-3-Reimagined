#pragma once
// Some courses store a solid surface twice in exactly the same place (Irohazaka's tree walls: one bright picture, one
// dark). Which of the two won a dot was left to rounding, so whole patches of trees flickered as the car moved. The one
// that loses by the source's own depth rule is set back four millimetres, away from the side it is seen from.
#include "native_assets.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>
namespace idas3 {
struct CourseDoubles{unsigned triangles=0,pairs=0,moved=0;float area=0;};
inline CourseDoubles partCourseDoubles(NativeModel& model,std::span<const NativeAssembly> assemblies){
    CourseDoubles out;const std::size_t chunks=model.chunks.size(),words=(assemblies.size()+63)/64;
    // Only scenery that is always placed where it was modelled; "together" says in which road sections it is shown.
    std::vector<std::uint8_t> placed(chunks),elsewhere(chunks);std::vector<std::uint64_t> together(chunks*words);std::vector<std::uint32_t> order(chunks);
    constexpr std::array<float,12> home{1,0,0,0,0,1,0,0,0,0,1,0};
    for(std::size_t a=0;a<assemblies.size();++a)for(std::size_t i=0;i<assemblies[a].instances.size();++i){
        const auto& n=assemblies[a].instances[i];if(n.chunk>=chunks)continue;
        if(n.billboard||!std::equal(home.begin(),home.end(),n.transform.begin())){elsewhere[n.chunk]=1;continue;}
        if(!placed[n.chunk]){placed[n.chunk]=1;order[n.chunk]=std::uint32_t(i);}
        together[n.chunk*words+a/64]|=std::uint64_t(1)<<(a&63);
    }
    struct Tri{std::uint32_t chunk,batch,at,rank;std::uint8_t cull,layer;bool laterWins;Vec3 p[3],n,lo,hi;};
    std::vector<Tri> tris;std::vector<std::uint32_t> sorted;
    for(std::uint32_t c=0;c<chunks;++c)if(placed[c]&&!elsewhere[c])sorted.push_back(c);
    std::stable_sort(sorted.begin(),sorted.end(),[&](auto a,auto b){return order[a]<order[b];});
    for(const auto c:sorted)for(std::uint32_t b=0;b<model.chunks[c].batches.size();++b){
        const auto& batch=model.chunks[c].batches[b];const auto isp=batch.ich[1];
        if((batch.ich[0]>>24&7)!=0||(isp>>26&1)||(isp>>29!=4&&isp>>29!=6))continue; // Solid, writes depth, nearer (or equal) wins.
        for(std::uint32_t i=0;i+2<batch.indices.size();i+=3){
            Tri t{c,b,i,std::uint32_t(tris.size()),std::uint8_t(isp>>27&3),0,isp>>29==6,{},{},{},{}};
            for(int k=0;k<3;++k)t.p[k]=batch.vertices[batch.indices[i+k]].position;
            const Vec3 n=cross(t.p[1]-t.p[0],t.p[2]-t.p[0]);const float l=std::sqrt(dot(n,n));if(!(l>.02f))continue;
            t.n=n*((t.cull==2?-1.f:1.f)/l); // Towards the side it is seen from.
            t.lo={std::min({t.p[0].x,t.p[1].x,t.p[2].x}),std::min({t.p[0].y,t.p[1].y,t.p[2].y}),std::min({t.p[0].z,t.p[1].z,t.p[2].z})};
            t.hi={std::max({t.p[0].x,t.p[1].x,t.p[2].x}),std::max({t.p[0].y,t.p[1].y,t.p[2].y}),std::max({t.p[0].z,t.p[1].z,t.p[2].z})};
            tris.push_back(t);
        }
    }
    out.triangles=unsigned(tris.size());constexpr float cell=8,slack=.004f;
    // The part two triangles of one plane share, in square metres.
    const auto shared=[](const Tri& a,const Tri& b){
        Vec3 u=a.p[1]-a.p[0];u=u/std::sqrt(dot(u,u));const Vec3 v=cross(a.n,u);std::array<std::array<float,2>,12> poly{},next{};int many=3;std::array<std::array<float,2>,3> q{};
        for(int k=0;k<3;++k){poly[k]={dot(a.p[k]-a.p[0],u),dot(a.p[k]-a.p[0],v)};q[k]={dot(b.p[k]-a.p[0],u),dot(b.p[k]-a.p[0],v)};}
        if((q[1][0]-q[0][0])*(q[2][1]-q[0][1])-(q[1][1]-q[0][1])*(q[2][0]-q[0][0])<0)std::swap(q[1],q[2]);
        for(int e=0;e<3&&many>2;++e){
            const auto s=q[e],t=q[(e+1)%3];const auto side=[&](const std::array<float,2>& p){return (t[0]-s[0])*(p[1]-s[1])-(t[1]-s[1])*(p[0]-s[0]);};int made=0;
            for(int i=0;i<many;++i){const auto p=poly[i],r=poly[(i+1)%many];const float x=side(p),y=side(r);
                if(x>=0)next[made++]=p;if((x>0&&y<0)||(x<0&&y>0)){const float f=x/(x-y);next[made++]={p[0]+f*(r[0]-p[0]),p[1]+f*(r[1]-p[1])};}}
            poly=next;many=made;
        }
        float area=0;for(int i=0;i<many;++i){const auto &p=poly[i],&r=poly[(i+1)%many];area+=p[0]*r[1]-r[0]*p[1];}return many>2?std::abs(area)*.5f:0.f;
    };
    std::unordered_map<std::uint64_t,std::vector<std::uint32_t>> grid;grid.reserve(tris.size());
    const auto slot=[](float v){return std::int32_t(std::floor(v/cell));};
    struct Pair{std::uint32_t wins,loses;float area;};std::vector<Pair> pairs;
    for(std::uint32_t i=0;i<tris.size();++i){
        const auto& t=tris[i];const int x0=slot(t.lo.x-slack),x1=slot(t.hi.x+slack),z0=slot(t.lo.z-slack),z1=slot(t.hi.z+slack);
        if(std::int64_t(x1-x0+1)*(z1-z0+1)>4096)continue; // The far mountains.
        for(int x=x0;x<=x1;++x)for(int z=z0;z<=z1;++z){
            auto& here=grid[std::uint64_t(std::uint32_t(x))<<32|std::uint32_t(z)];
            for(const auto j:here){
                const auto& e=tris[j];const float d=dot(t.n,e.n);
                if(t.cull<2&&e.cull<2)continue; // Seen from both sides: no side to move it to.
                if((t.cull<2||e.cull<2?std::abs(d):d)<.9999f)continue;
                if(t.lo.x>e.hi.x+slack||e.lo.x>t.hi.x+slack||t.lo.y>e.hi.y+slack||e.lo.y>t.hi.y+slack||t.lo.z>e.hi.z+slack||e.lo.z>t.hi.z+slack)continue;
                // Count a pair once, in the first cell both reach.
                if(x!=std::max(x0,slot(e.lo.x-slack))||z!=std::max(z0,slot(e.lo.z-slack)))continue;
                // How far e lies in front of t, seen from their side. Not quite level: the nearer one wins, as it always did.
                const Vec3 seen=t.cull<2?e.n:t.n;float low=1e9f,high=-1e9f;
                for(const auto& p:e.p){const float q=dot(seen,p-t.p[0]);low=std::min(low,q);high=std::max(high,q);}
                for(const auto& p:t.p){const float q=dot(seen,e.p[0]-p);low=std::min(low,q);high=std::max(high,q);}
                constexpr float even=.0005f;if(low<-slack||high>slack||(low<-even&&high>even))continue;
                const bool later=low<-even?true:high>even?false:t.laterWins;
                bool meet=t.chunk==e.chunk;for(std::size_t w=0;w<words&&!meet;++w)meet=(together[t.chunk*words+w]&together[e.chunk*words+w])!=0;if(!meet)continue;
                const float area=shared(t,e);if(area<.02f)continue;
                ++out.pairs;out.area+=area;pairs.push_back(later?Pair{i,j,area}:Pair{j,i,area});
            }
            here.push_back(i);
        }
    }
    // Road and ground: only a piece that lies wholly under others may sink, or its seam with the next one would open.
    std::vector<float> covered(tris.size());for(const auto& p:pairs)covered[p.loses]+=p.area;
    std::erase_if(pairs,[&](const Pair& p){const auto& t=tris[p.loses];const Vec3 n=cross(t.p[1]-t.p[0],t.p[2]-t.p[0]);return std::abs(t.n.y)>.5f&&covered[p.loses]<.495f*std::sqrt(dot(n,n));});
    for(int pass=0;pass<6;++pass){bool changed=false;for(const auto& p:pairs)if(tris[p.loses].layer<=tris[p.wins].layer&&tris[p.wins].layer<6){tris[p.loses].layer=std::uint8_t(tris[p.wins].layer+1);changed=true;}if(!changed)break;}
    std::vector<Vec3> side(tris.size());for(std::size_t i=0;i<tris.size();++i)side[i]=tris[i].n;
    for(const auto& p:pairs)if(tris[p.loses].cull<2)side[p.loses]=tris[p.wins].n; // Its partner says from where they are seen.
    for(std::size_t i=0;i<tris.size();++i)if(const auto& t=tris[i];t.layer){
        auto& batch=model.chunks[t.chunk].batches[t.batch];++out.moved;
        for(int k=0;k<3;++k){auto v=batch.vertices[batch.indices[t.at+k]];v.position-=side[i]*(.004f*t.layer);batch.indices[t.at+k]=std::uint32_t(batch.vertices.size());batch.vertices.push_back(v);}
    }
    return out;
}
}
