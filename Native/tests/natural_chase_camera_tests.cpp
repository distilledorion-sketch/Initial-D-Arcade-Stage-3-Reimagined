#include "natural_chase_camera.h"
#include "race_camera_interpolation.h"
#include "race_camera_clearance.h"
#include <array>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace idas3;
unsigned checks=0;
void require(bool value,const char* text){++checks;if(!value)throw std::runtime_error(text);}
bool close(float a,float b,float tolerance=1e-5f){return std::abs(a-b)<=tolerance;}
bool close(Vec3 a,Vec3 b,float tolerance=1e-5f){return length(a-b)<=tolerance;}
void checkRaceCameraInterpolation(){
    // An independently rounded one-metre target loses orientation precision
    // in a distant corner. Cover fractional frames, both signs of Z, a
    // pitched turn through the yaw wrap and the near-car clearance lift.
    const Vec3 a{8464.35f,140.15f,-7021.27f},b=a+Vec3{.28f,.035f,.79f};
    const auto axis=[](float yaw,float pitch){
        return Vec3{std::sin(yaw)*std::cos(pitch),-std::sin(pitch),std::cos(yaw)*std::cos(pitch)};
    };
    const Vec3 from=axis(pi-.011f,.128f),to=axis(-pi+.021f,.134f);
    const auto pose=[](auto& frame,Vec3 eye,Vec3 z,float sign){
        frame.eye=eye;frame.target=eye+z*sign;
        auto& m=frame.cameraWorld.elements;m[8]=z.x;m[9]=z.y;m[10]=z.z;
    };
    const auto check=[&](auto prior,auto current,float sign){
        pose(prior,a,from,sign);pose(current,b,to,sign);
        float worst=0,legacyWorst=0;
        for(int i=0;i<=64;++i){
            const float alpha=float(i)/64.f;
            Vec3 eye=lerp(a,b,alpha);
            auto target=interpolatedRaceCameraTarget(eye,prior,current,alpha);
            const auto expected=normalized(from*(1.f-alpha)+to*alpha)*sign;
            worst=std::max(worst,length(normalized(target-eye)-expected));
            legacyWorst=std::max(legacyWorst,length(normalized(lerp(prior.target,current.target,alpha)-eye)-expected));
            const RaceCameraBodyBounds bounds{{-1,0,-2},{1,1.5f,2}};
            float nearClip=.2f;
            bounds.protect(eye,target,nearClip,1.07f,2.f,eye,0,0,0);
            require(eye.y>a.y+1.f&&nearClip>0&&close(normalized(target-eye),expected,.000015f),
                    "Car clearance changed the projected direction");
        }
        require(worst<.000015f&&worst*20.f<legacyWorst,"Distant camera direction lost precision");
        pose(current,b,-from,sign);
        const auto eye=lerp(a,b,.5f);
        require(close(normalized(interpolatedRaceCameraTarget(eye,prior,current,.5f)-eye),-from*sign,.000015f),
                "Opposite directions produced an invalid view");
        RaceCameraTurn turn;
        auto step=[&](float x,float y,bool continuous=true){
            pose(prior,a,axis(x,.06f),sign);
            pose(current,b,axis(y,.06f),sign);
            turn.advance(prior,current,continuous);
        };
        step(pi-.006f,pi-.002f);
        require(turn.offset(.5f)==0,"Uninitialized turn history changed the first interval");
        step(pi-.002f,-pi+.008f);
        require(close(turn.offset(.5f),-.00075f,1.e-6f),"Camera lost angular acceleration at the yaw seam");
        require(turn.offset(0)==0&&turn.offset(1)==0,"Source camera endpoint moved");
        step(-pi+.008f,-pi+.018f);
        require(close(turn.offset(.5f),0,1.e-6f),"Constant-speed camera rotation changed");
        for(float yaw:{-.001f,.002f,0.f,.012f,-.02f,.031f}){
            step(0,yaw);
            float last=0;
            for(int i=0;i<=64;++i){
                const float t=i/64.f;
                auto v=normalized(interpolatedRaceCameraTarget({},prior,current,t,turn.offset(t)))*sign;
                float angle=std::atan2(v.x,v.z);
                require(angle>=std::min(0.f,yaw)-1.e-6f&&angle<=std::max(0.f,yaw)+1.e-6f,
                        "Camera overshot during countersteering");
                require((angle-last)*yaw>=-1.e-8f,"Camera reversed between source frames");
                require(std::abs(turn.offset(t))<=.001001f,"Large steering correction");
                last=angle;
            }
        }
        step(0,.04f,false);
        require(!turn.valid&&turn.offset(.5f)==0,"Camera cut retained prior velocity");
        step(0,.01f);step(.01f,pi);
        require(!turn.valid,"Snap turn retained prior velocity");
        step(0,.01f);current.eye=prior.eye+Vec3{0,0,10};
        turn.advance(prior,current,true);
        require(!turn.valid,"Teleport retained prior velocity");
    };
    check(OriginalChaseFrame{},OriginalChaseFrame{},-1.f);
    check(OriginalRearViewFrame{},OriginalRearViewFrame{},1.f);
}
void finite(const NaturalChaseFrame& frame){
    for(float value:{frame.eye.x,frame.eye.y,frame.eye.z,frame.target.x,frame.target.y,frame.target.z,frame.verticalFieldOfView})
        require(std::isfinite(value),"Camera produced a non-finite frame");
    require(close(frame.up,{0,1,0}),"Natural horizon acquired roll");
    require(length(frame.target-frame.eye)>8.f,"Camera look direction collapsed");
    require(frame.verticalFieldOfView>1.f&&frame.verticalFieldOfView<1.11f,"FOV escaped its modest range");
}
void same(const NaturalChaseFrame& a,const NaturalChaseFrame& b,const char* message){
    require(close(a.eye,b.eye)&&close(a.target,b.target)&&close(a.up,b.up)&&close(a.verticalFieldOfView,b.verticalFieldOfView),message);
}
struct Pose {Vec3 car;float yaw,pitch,speed;};
Pose drive(double time){
    // A climbing, turning road that crosses the angular branch cut repeatedly.
    const float t=float(time),angle=2.9f+t*.72f+.13f*std::sin(t*.8f);
    return {{65.f*std::sin(angle),3.f*std::sin(t*.45f),65.f*std::cos(angle)},
            wrapAngle(angle+pi*.5f),.14f*std::sin(t*.45f),160.f+20.f*std::sin(t*.6f)};
}
std::array<NaturalChaseFrame,12> run(unsigned rate){
    NaturalChaseCamera camera;auto pose=drive(0);
    camera.update(pose.car,pose.yaw,pose.pitch,pose.speed,0);
    std::array<NaturalChaseFrame,12> frames;
    for(unsigned i=1;i<=rate*12;++i){
        pose=drive(double(i)/rate);
        const auto frame=camera.update(pose.car,pose.yaw,pose.pitch,pose.speed,1.0/rate);
        finite(frame);
        if(i%rate==0)frames[i/rate-1]=frame;
    }
    return frames;
}
}

int main()try{
    using namespace idas3;
    checkRaceCameraInterpolation();
    NaturalChaseCamera camera;
    require(!camera.ready(),"Camera starts initialized");
    const auto parked=camera.update({10,2,30},0,0,0,0);
    require(camera.ready(),"First zero-time frame did not initialize");finite(parked);
    require(parked.eye.z<30&&parked.target.z>30&&parked.eye.y>2,"Camera is not behind and above the car");
    for(unsigned i=0;i<100;++i)same(camera.update({10,2,30},0,0,0,1.0/60),parked,"Stationary camera drifts");
    same(camera.update({500,80,-500},2,.25f,280,0),parked,"Pause changed the ready camera");
    same(camera.update({500,80,-500},2,.25f,280,-1),parked,"Negative interval advanced camera");
    NaturalChaseCamera fresh;
    const auto teleported=camera.update({500,80,-500},2,.25f,280,1.0/60);
    same(teleported,fresh.update({500,80,-500},2,.25f,280,0),"Teleport retained old camera lag");
    camera.reset();require(!camera.ready(),"Reset retained readiness");
    fresh.reset();same(camera.update({-9,-2,7},-1,-.15f,90,0),fresh.update({-9,-2,7},-1,-.15f,90,0),"Reset differs from fresh camera");
    fresh.reset();same(camera.update({1,2,3},1,.2f,100,2),fresh.update({1,2,3},1,.2f,100,0),"Long frame carried stale camera lag");

    camera.reset();camera.update({},pi-.02f,0,100,0);
    const auto wrapped=camera.update({},-pi+.02f,0,100,1.0/60);
    require(wrapped.eye.z>5.f&&std::abs(wrapped.eye.x)<.3f,"Yaw wrap spun around the long arc");
    camera.reset();camera.update({},0,0,0,0);
    const auto turning=camera.update({},.2f,0,0,1.0/60);
    const float heading=std::atan2(turning.target.x-turning.eye.x,turning.target.z-turning.eye.z);
    require(heading>0&&heading<.1f,"Turn heading is not smoothly eased");
    for(float pitch:{-100.f,100.f}){
        camera.reset();const auto frame=camera.update({},0,pitch,1e6f,0);finite(frame);
        const auto look=normalized(frame.target-frame.eye);
        require(std::abs(look.y)<.4f,"Road pitch tilts the view excessively");
    }

    // High speed must never leave the car far ahead of a delayed camera.
    camera.reset();camera.update({},0,0,300,0);
    for(unsigned i=1;i<=600;++i){
        Vec3 car{0,float(i)*.03f,float(i)*(300.f/3.6f/60.f)};
        const auto frame=camera.update(car,0,.02f,300,1.0/60);finite(frame);
        require(car.z-frame.eye.z>5.f&&car.z-frame.eye.z<7.1f,"High-speed following lag is unbounded");
        require(std::abs(frame.eye.x-car.x)<.001f,"Straight driving introduces lateral sway");
    }
    const auto at30=run(30),at60=run(60),at120=run(120);
    float worst=0;
    for(unsigned i=0;i<at30.size();++i)for(const auto* sample:{&at30[i],&at60[i]}){
        worst=std::max(worst,std::max(length(sample->eye-at120[i].eye),length(sample->target-at120[i].target)));
        require(close(sample->eye,at120[i].eye,.035f)&&close(sample->target,at120[i].target,.035f),"Moving/turning response differs across frame rates");
        require(close(sample->verticalFieldOfView,at120[i].verticalFieldOfView,.0001f),"Speed FOV differs across frame rates");
    }
    const auto beforeInvalid=camera.frame();
    const float nan=std::numeric_limits<float>::quiet_NaN(),inf=std::numeric_limits<float>::infinity();
    for(unsigned field=0;field<7;++field){
        bool rejected=false;
        try{camera.update({field==0?nan:0,field==1?inf:0,field==2?nan:0},field==3?inf:0,field==4?nan:0,field==5?inf:0,field==6?std::numeric_limits<double>::infinity():.016);}
        catch(const std::invalid_argument&){rejected=true;}
        require(rejected,"Non-finite input was accepted");same(camera.frame(),beforeInvalid,"Rejected input corrupted the last valid frame");
    }
    std::cout<<"PASS "<<checks<<" natural camera checks; worst 30/60/120 Hz frame difference "<<worst<<" metres\n";
    return 0;
}catch(const std::exception& error){std::cerr<<"FAIL: "<<error.what()<<'\n';return 1;}
