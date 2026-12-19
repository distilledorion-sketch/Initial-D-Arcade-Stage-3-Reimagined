#pragma once
#include "course.h"
#include <array>
#include <bit>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace idas3::original {
// One cabinet replay camera per authored road interval. The selection input
// is centreline distance in the direction of travel, including the lead-in.
class OriginalLiveCamera {
    struct Shot {
        std::array<std::uint32_t,21> words{};
        float end{};
        unsigned kind()const{return words[0];}
        bool stationaryTracker()const{return kind()==2||kind()==5;}
        float number(unsigned i)const{return std::bit_cast<float>(words[i]);}
        Vec3 vector(unsigned i)const{return {number(i),number(i+1),number(i+2)};}
    };
    std::vector<Shot> shots;
    int selected=-1;
    Vec3 projectedEye{};
    float projectedDistance=-1;
    double lastTick=-1;
    float elapsed=0;
    struct Motion {
        Vec3 offset{};
        float rate=0;
        void step(Vec3 direction,bool active,float acceleration,float floor){
            const float limit=length(direction);
            if(limit==0)return;
            if(active){if(rate<limit)rate+=acceleration;}
            else if(rate>floor)rate=std::max(0.f,rate-acceleration);
            else return;
            offset+=direction*(rate/limit);
        }
    } travel,rotation;
    // A low, fixed lens can be on the far side of a bank as the driver
    // approaches a bend. Check the sightline against the original
    // road edges at handoff only. Elevated shots can see over those edges.
    static float obstruction(const Course& road,std::size_t segment,Vec3 car,Vec3 eye){
        const Vec3 ray=eye-car;
        const float span=std::hypot(ray.x,ray.z);
        if(span<1.f)return 0;
        const Vec3 along{ray.x/span,0,ray.z/span},side{along.z,0,-along.x};
        const auto lens=road.project(eye,segment).segment;
        const auto end=std::max(segment,lens);
        float blocked=0;
        for(auto i=std::min(segment,lens)+1;i<end;++i){
            const float at=dot(road.points[i]-car,along);
            if(at<=0||at>=span||car.y+ray.y*(at/span)>road.points[i].y+2.5f)continue;
            const float a=dot(road.left[i]-car,side),b=dot(road.right[i]-car,side);
            // The road edges include shoulders and tall verge geometry.
            // Reserve clearance across the bend, tapering at both ends
            // so a roadside lens or a car next to the rail is still usable.
            const float t=at/span;
            const float margin=std::min(3.5f,.33f*std::abs(b-a))*4*t*(1-t);
            const float gap=std::min(std::max(a,b),-std::min(a,b));
            blocked=std::max(blocked,margin-gap);
        }
        return blocked;
    }
public:
    struct View {
        Vec3 eye,target,up{0,1,0};
        float fov{};
        bool hideBody=false;
    };
    int index()const{return selected;}
    std::size_t size()const{return shots.size();}
    // Stationary roadside cameras pan without moving. Avoid searching
    // the entire centreline again on each spectator frame.
    float sceneryDistance(const Course& road,Vec3 eye){
        if(projectedDistance<0||eye.x!=projectedEye.x||eye.y!=projectedEye.y||eye.z!=projectedEye.z){
            projectedDistance=road.project(eye).sample.distance;
            projectedEye=eye;
        }
        return projectedDistance;
    }
    void load(const std::filesystem::path& root,unsigned condition){
        // The two snow slots refer to the same Akina tables in the disc selector.
        std::ifstream file(root/"data/original_assets/attract/live_cameras.bin",std::ios::binary);
        auto read=[&](void* out,std::size_t bytes){
            if(!file.read(static_cast<char*>(out),std::streamsize(bytes)))
                throw std::runtime_error("Missing or incomplete live camera data");
        };
        std::array<char,8> magic{};
        std::array<std::uint32_t,18> offsets{};
        read(magic.data(),magic.size());read(offsets.data(),sizeof(offsets));
        if(std::string_view(magic.data(),8)!="IDAS3LC1"||condition>=offsets.size()||offsets[condition]<80)
            throw std::runtime_error("Invalid live camera index");
        file.seekg(offsets[condition]);
        std::uint32_t count;
        read(&count,4);
        if(!count||count>256)throw std::runtime_error("Invalid live camera count");
        std::vector<Shot> table(count);
        constexpr unsigned lengths[]={11,10,17,12,13,18,13,0,17,18,19,20,21,20};
        for(auto& shot:table){
            std::uint32_t bytes;
            read(&bytes,4);
            if(bytes<40||bytes>sizeof(shot.words))throw std::runtime_error("Invalid live camera length");
            read(shot.words.data(),bytes);
            if(shot.kind()>=14||bytes!=4*lengths[shot.kind()])throw std::runtime_error("Unknown live camera record");
            // Orbit step/initial phase and the rail / count-change duration
            // are integer words. A negative orbit step is not a float NaN.
            const unsigned floatsEnd=shot.kind()==6?11:shot.kind()==8?16:shot.kind()==12?20:bytes/4;
            for(unsigned i=3;i<floatsEnd;++i)
                if(!(std::abs(shot.number(i))<100000.f))throw std::runtime_error("Invalid camera parameter");
            if(shot.kind()==4&&shot.number(12)<=0)throw std::runtime_error("Invalid camera zoom size");
        }
        float previous=0;
        for(auto& shot:table){
            float start;read(&shot.end,4);read(&start,4);
            if(start!=previous||!(start<shot.end&&shot.end<=1))throw std::runtime_error("Invalid camera area");
            previous=shot.end;
        }
        if(previous!=1)throw std::runtime_error("Incomplete camera coverage");
        shots=std::move(table);selected=-1;lastTick=-1;projectedDistance=-1;
    }
    View evaluate(float fraction,double tick,Vec3 car,float yaw,float pitch,float roll,
                  const Course& road,std::size_t segment){
        if(shots.empty()||!std::isfinite(fraction)||!std::isfinite(tick))
            throw std::runtime_error("Live camera path unavailable");
        const auto it=std::upper_bound(shots.begin(),shots.end(),fraction,
            [](float at,const Shot& s){return at<s.end;});
        int next=int(it==shots.end()?shots.size()-1:std::size_t(it-shots.begin()));
        // Preserve the previous authored view briefly if the next one
        // points straight into the verge. Never skip a shot or delay a seek.
        if(selected>=0&&next==selected+1&&tick>=lastTick&&tick-lastTick<15&&
           shots[selected].stationaryTracker()&&shots[next].kind()==5&&
           fraction<std::lerp(shots[selected].end,shots[next].end,.25f)&&segment<road.points.size()){
            const Vec3 focus=car+Vec3{0,.5f,0};
            const float bank=obstruction(road,segment,focus,shots[next].vector(3));
            if(bank>0&&bank>obstruction(road,segment,focus,shots[selected].vector(3)))next=selected;
        }
        const auto& s=shots[next];
        const auto kind=s.kind();
        // Motion follows simulation ticks, never the viewer's render rate.
        if(selected!=next||tick<lastTick||tick-lastTick>60){
            selected=next;elapsed=0;travel={};rotation={};
        }else{
            const float before=elapsed;
            elapsed+=float(tick-lastTick);
            if(kind==8||kind==12){
                const unsigned motion=kind==8?10:17;
                for(unsigned i=unsigned(before);i<unsigned(elapsed);++i){
                    const bool moving=i<s.words[motion+(kind==8?6:3)];
                    travel.step(s.vector(motion),moving,.01f,.03f);
                    if(kind==8)rotation.step(s.vector(13),moving,.0002f,.001f);
                }
            }
        }
        lastTick=tick;
        // Original local +Z points back along the car, opposite render heading.
        const Vec3 heading=forward(yaw),lateral=right(yaw),vertical{0,1,0};
        const auto up=vertical*std::cos(pitch)+heading*std::sin(pitch);
        const auto local=[&](Vec3 v){
            return car-lateral*(v.x*std::cos(roll)+v.y*std::sin(roll))
                +up*(v.y*std::cos(roll)-v.x*std::sin(roll))
                -(heading*std::cos(pitch)-vertical*std::sin(pitch))*v.z;
        };
        View v{};
        if(kind==0||kind==6){
            v.fov=s.number(3);
            auto offset=s.vector(5);
            if(kind==6){
                // 0C0A05E0 adds the signed yaw step to the initial phase
                // every simulation tick, wrapping around one turn.
                const auto angle=s.words[12]+s.words[11]*std::uint32_t(elapsed);
                const float phase=float(angle&65535u)*(2*pi/65536.f);
                offset={offset.x*std::cos(phase)+offset.z*std::sin(phase),offset.y,
                        offset.z*std::cos(phase)-offset.x*std::sin(phase)};
            }
            v.eye=local(offset);
            v.target=local(s.vector(8));
            v.hideBody=kind==0;
            if(v.hideBody)v.target=v.eye+(v.eye-v.target);
        }else{
            v.eye=s.vector(3)+travel.offset;
            v.fov=s.number(6);
            if(kind==1||kind==8||kind==11){
                // Fixed and count-change cameras look down authored -Z.
                const auto angles=s.vector(7)+rotation.offset;
                const auto direction=forward(angles.y+pi)*std::cos(angles.x)+vertical*std::sin(angles.x);
                v.target=v.eye+direction;
                v.up=normalized(cross(direction,right(angles.y+pi)))*std::cos(angles.z)
                    +right(angles.y+pi)*std::sin(angles.z);
            }else{
                const bool zoom=kind==3||kind==4;
                if(kind==13)v.eye=local(s.vector(17));
                v.target=local(s.vector(zoom?7:14));
                const float distance=length(v.target-v.eye);
                if(kind==5||kind==9||kind==10){
                    // SizeFix controls the lens by object size and camera distance.
                    v.fov=std::atan2(s.number(17),distance);
                }else if(zoom&&distance>0){
                    const float scale=kind==4?distance/s.number(12):s.number(10);
                    v.eye=v.target+(v.eye-v.target)/std::max(.01f,scale);
                }
            }
        }
        v.fov=std::clamp(v.fov,.02f,pi*.65f);
        if(length(v.target-v.eye)<.001f)v.target=v.eye+heading;
        if(length(cross(normalized(v.target-v.eye),v.up))<.001f)v.up=lateral;
        return v;
    }
};
}
