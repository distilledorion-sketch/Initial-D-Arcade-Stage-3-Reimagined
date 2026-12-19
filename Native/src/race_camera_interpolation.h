#pragma once
#include "original_chase_camera.h"

namespace idas3 {
// The front camera looks down local -Z. The mirror uses local +Z with a
// left-handed projection. Both matrices retain the original unrounded basis.
inline Vec3 raceCameraForward(const OriginalChaseFrame& frame){
    const auto& m=frame.cameraWorld.elements;
    return {-m[8],-m[9],-m[10]};
}
inline Vec3 raceCameraForward(const OriginalRearViewFrame& frame){
    const auto& m=frame.cameraWorld.elements;
    return {m[8],m[9],m[10]};
}
// Estimate turning acceleration from two completed camera intervals. The
// correction vanishes at both ends, so no source pose moves and we don't
// need to wait for a future driving tick. A constant turn stays unchanged.
struct RaceCameraTurn {
    float lastStep=0,acceleration=0;
    bool valid=false;
    void reset(){*this={};}
    template<class Frame> void advance(const Frame& prior,const Frame& current,bool continuous){
        if(!continuous||length(current.eye-prior.eye)>3.f){reset();return;}
        const auto a=raceCameraForward(prior),b=raceCameraForward(current);
        const float along=a.x*b.x+a.z*b.z,across=a.z*b.x-a.x*b.z;
        // Ignore cuts, near-vertical views and corrections too large to be
        // a continuous steering motion. Cross/dot handles the +/-pi seam.
        if(along<.5f||std::abs(across)>.1f*along){reset();return;}
        const float step=std::atan2(across,along);
        // Keep both end velocities in the direction of this interval,
        // including when countersteering. Limit the correction on impacts.
        const float bound=std::min(1.8f*std::abs(step),.008f);
        acceleration=valid?std::clamp(step-lastStep,-bound,bound):0.f;
        valid=true;lastStep=step;
    }
    float offset(float alpha)const{return -.5f*alpha*(1.f-alpha)*acceleration;}
};
inline Vec3 rotateRaceCameraYaw(Vec3 v,float angle){
    if(angle==0.f)return v;
    const float c=std::cos(angle),s=std::sin(angle);
    return {c*v.x+s*v.z,v.y,c*v.z-s*v.x};
}
template<class Frame>
inline Vec3 interpolatedRaceCameraTarget(Vec3 eye,const Frame& prior,const Frame& current,float alpha,float yawOffset=0.f){
    // Lerp in direction space to avoid rounding two one-metre targets at
    // distant world coordinates. Give LookAt enough precision when it
    // subtracts the eye again. This distance affects neither lens nor clip.
    const auto from=raceCameraForward(prior),to=raceCameraForward(current);
    auto direction=lerp(from,to,alpha);
    if(dot(direction,direction)<1.e-6f)direction=alpha<.5f?from:to;
    return eye+rotateRaceCameraYaw(direction,yawOffset)*64.f;
}
}
