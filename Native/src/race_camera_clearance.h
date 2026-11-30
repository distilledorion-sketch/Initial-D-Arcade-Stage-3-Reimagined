#pragma once
#include "math_types.h"

namespace idas3 {
// Bounds are measured with the selected rival body kit posed at the origin.
struct RaceCameraBodyBounds {
    Vec3 low{},high{};
    void include(Vec3 p){
        low={std::min(low.x,p.x),std::min(low.y,p.y),std::min(low.z,p.z)};
        high={std::max(high.x,p.x),std::max(high.y,p.y),std::max(high.z,p.z)};
    }
    void protect(Vec3& eye,Vec3& target,float& nearClip,float fov,float aspect,
                 Vec3 body,float yaw,float pitch,float roll)const{
        const Vec3 offset=eye-body;
        const float aperture=std::tan(fov*.5f);
        const float corner=std::sqrt(1.f+aperture*aperture*(1.f+aspect*aspect));
        const float radius=nearClip*corner;
        // Same RY * RX * RZ basis as the submitted body, including banked roads.
        const Vec3 lateral=right(yaw),heading=forward(yaw),worldUp{0,1,0};
        const float cp=std::cos(pitch),sp=std::sin(pitch),cr=std::cos(roll),sr=std::sin(roll);
        const Vec3 pitchedUp=worldUp*cp+heading*sp,up=pitchedUp*cr-lateral*sr;
        const float x=dot(offset,lateral*cr+pitchedUp*sr),y=dot(offset,up),z=dot(offset,heading*cp-worldUp*sp);
        const float dx=std::max({low.x-x,x-high.x,0.f}),dz=std::max({low.z-z,z-high.z,0.f});
        const float sideGap=std::sqrt(dx*dx+dz*dz);
        constexpr float clearance=.10f,approach=.45f;
        if(sideGap>=std::max(radius,clearance+approach)||y-high.y>=radius)return;
        float verticalGap=std::max(y-high.y,low.y-y);
        if(y>=low.y-clearance){
            // During an overlap take the eye over the roof. Ease into that
            // position from the side or rear, with no change to the race pose.
            const float t=std::clamp((clearance+approach-sideGap)/approach,0.f,1.f);
            const float lift=std::max(high.y+clearance-y,0.f)*t*t*(3.f-2.f*t);
            eye+=up*lift;target+=up*lift;
            verticalGap=y+lift-high.y;
        }
        // Keep the whole near rectangle outside the body, including its wide
        // corners. A car on another level can pass above the eye normally.
        nearClip=std::min(nearClip,.98f*std::max(sideGap,verticalGap)/corner);
    }
};
}
