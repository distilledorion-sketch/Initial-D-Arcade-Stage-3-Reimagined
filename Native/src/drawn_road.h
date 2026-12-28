#pragma once
#include "imported_road_surface.h"
#include "renderer.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace idas3 {
// The solid course surfaces that are really drawn around one car. The collision
// surface is coarser and can lie well above or below them, so whatever is laid
// on the road has to follow these. Drawing only: no physics reads this.
class DrawnRoad {
public:
    // Call after the course is in `mesh`. Looks through the course again only
    // when the car has moved on or the drawn scenery has changed.
    void gather(const Mesh& mesh,Vec3 car){
        std::uint64_t signature=1469598103934665603ull;
        for(const auto& r:mesh.ranges)if(solid(r))for(std::uint64_t part:{r.geometryId,std::uint64_t(r.count)})signature=(signature^part)*1099511628211ull;
        const float dx=car.x-middle_.x,dz=car.z-middle_.z;
        if(signature==signature_&&dx*dx+dz*dz<step*step)return;
        signature_=signature;middle_=car;wide_.clear();
        for(const auto& r:mesh.ranges)if(solid(r)){
            const Vertex* v=r.borrowedVertices?r.borrowedVertices:mesh.vertices.data()+r.first;
            for(std::uint32_t i=0;i+2<r.count;i+=3)keep(v[i].position,v[i+1].position,v[i+2].position);
        }
    }
    // The same for an added track, which the host draws and `mesh` does not hold.
    void gather(const ImportedRoadSurface& surface,Vec3 car){
        const float dx=car.x-middle_.x,dz=car.z-middle_.z;
        if(signature_==1&&dx*dx+dz*dz<step*step)return;
        signature_=1;middle_=car;wide_.clear();
        surface.around(car,span,[&](const ImportedRoadSurface::Triangle& t){keep(t[0],t[1],t[2]);});
    }
    void forget(){signature_=0;middle_={1e9f,0,1e9f};wide_.clear();near_.clear();}
    // Narrows the search to one shadow.
    void focus(Vec3 at,float reach){
        near_.clear();
        for(const auto& t:wide_)if(t.x0<at.x+reach&&t.x1>at.x-reach&&t.z0<at.z+reach&&t.z1>at.z-reach)near_.push_back(t);
    }
    // The highest surface from `below` under the point to `above` over it.
    bool height(Vec3 p,float below,float above,float& found)const{
        bool any=false;float best=0;
        for(const auto& t:near_){
            if(p.x<t.x0||p.x>t.x1||p.z<t.z0||p.z>t.z1)continue;
            const float x=p.x-t.a.x,z=p.z-t.a.z,u=x*t.ux+z*t.uz,v=x*t.vx+z*t.vz;
            if(u<-.0005f||v<-.0005f||u+v>1.0005f)continue;
            const float y=t.a.y+u*t.by+v*t.cy;
            if(y>=p.y-below&&y<=p.y+above&&(!any||y>best)){best=y;any=true;}
        }
        if(any)found=best;
        return any;
    }
private:
    struct Piece {Vec3 a;float ux,uz,vx,vz,by,cy,x0,x1,z0,z1;};
    static constexpr float step=6,span=16;
    static bool solid(const MeshRange& r){return r.original&&r.courseLighting&&!r.emissive&&!r.billboard&&!r.courseBackground&&((r.pcw>>24)&7)==0;}
    void keep(Vec3 a,Vec3 b,Vec3 c){
        const float x0=std::min({a.x,b.x,c.x}),x1=std::max({a.x,b.x,c.x}),z0=std::min({a.z,b.z,c.z}),z1=std::max({a.z,b.z,c.z});
        if(x0>middle_.x+span||x1<middle_.x-span||z0>middle_.z+span||z1<middle_.z-span)return;
        const Vec3 b1=b-a,c1=c-a,n=cross(b1,c1);const float size=length(n);
        if(!(size>1e-6f)||std::abs(n.y)<size*.5f)return; // walls and rails
        const float d=1/(b1.x*c1.z-c1.x*b1.z);
        wide_.push_back({a,c1.z*d,-c1.x*d,-b1.z*d,b1.x*d,b1.y,c1.y,x0,x1,z0,z1});
    }
    std::vector<Piece> wide_,near_;
    Vec3 middle_{1e9f,0,1e9f};
    std::uint64_t signature_=0;
};
} // namespace idas3
