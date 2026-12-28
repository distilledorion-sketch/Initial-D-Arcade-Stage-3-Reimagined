#pragma once
#include "renderer.h"
#include <array>
#include <fstream>

namespace idas3 {
// The original hilight owner is separate from popup lamp meshes and the road
// beam. All state here is presentation-only: no new collision queries, random
// draws, or simulation timers. Each camera gets its own billboard and mask.
class HeadlightGlare {
public:
    NativeTextureBank textures;
    void load(const std::filesystem::path& root){
        if(!model_.chunks.empty())return;
        const auto path=root/"data/original_assets/effects/hilight";
        auto model=NativeModel::load(path/"hilight.idasmesh");
        auto bank=NativeTextureBank::load(path/"textures/textures.idastex");
        std::ifstream file(path/"anchors.bin",std::ios::binary);
        std::array<char,8> magic{};file.read(magic.data(),magic.size());
        const auto read=[&](auto& value){file.read(reinterpret_cast<char*>(&value),sizeof value);};
        unsigned count=0;read(count);
        if(magic!=std::array<char,8>{'I','D','3','H','L','G','1',0}||count!=35||model.chunks.size()!=4||bank.size()!=4)
            throw std::runtime_error("Invalid original headlight glare assets");
        for(auto& car:cars_){read(car.count);read(car.style);
            if(car.count<2||car.count>4||car.style>=model.chunks.size())throw std::runtime_error("Invalid lamp anchors");
            for(unsigned i=0;i<car.count;++i){read(car.positions[i]);const auto p=car.positions[i];
                if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z))throw std::runtime_error("Invalid lamp position");}
        }
        if(!file||file.peek()!=std::char_traits<char>::eof())throw std::runtime_error("Incomplete lamp anchors");
        model_=std::move(model);textures=std::move(bank);
    }
    static float strength(Vec3 lamp,Vec3 forward,Vec3 eye){
        const auto delta=eye-lamp;
        //0D3818:100m horizontal range;0D3A28: quantized sixth-power facing.
        if(delta.x*delta.x+delta.z*delta.z>10000.f||dot(delta,delta)<.0001f)return 0;
        const float facing=std::clamp(dot(normalized(delta),forward),0.f,1.f);
        const float square=facing*facing;
        return float(unsigned(square*square*square*255.f))/255.f;
    }
    unsigned append(Mesh& mesh,unsigned car,Vec3 body,float yaw,float pitch,float roll,
                    bool lightsOn,float opening,Vec3 eye,Vec3 target,Vec3 cameraUp,
                    unsigned textureBase,unsigned viewMask)const{
        if(!lightsOn||opening<=0||car>=cars_.size()||model_.chunks.empty())return 0;
        const auto rotate=[&](Vec3 p){
            const float cr=std::cos(roll),sr=std::sin(roll),cp=std::cos(pitch),sp=std::sin(pitch);
            const Vec3 r{cr*p.x-sr*p.y,sr*p.x+cr*p.y,p.z};
            return right(yaw)*r.x+Vec3{0,cp*r.y-sp*r.z,0}+forward(yaw)*(sp*r.y+cp*r.z);
        };
        const auto view=normalized(target-eye),across=normalized(cross(view,cameraUp)),up=normalized(cross(across,view));
        unsigned submitted=0;const auto& lamps=cars_[car];
        for(unsigned i=0;i<lamps.count;++i){
            // Keep the optical sprite attached to the authored lamp. The
            // cabinet's 0.3m forward offset floats visibly ahead of the body
            // in the host's freely positioned cameras. A small camera-facing
            // bias prevents z-fighting without moving the light into the road.
            const auto lens=body+rotate(lamps.positions[i]);
            const auto center=lens+normalized(eye-lens)*.015f;
            if(dot(center-eye,view)<=0)continue;
            const float alpha=strength(center,rotate({0,0,1}),eye)*std::clamp(opening,0.f,1.f);
            if(alpha<=0)continue;
            for(const auto& batch:model_.chunks[lamps.style].batches){
                // 0D40E8..0D40F6 supplies the visibility owner's ARGB opacity.
                // The stored texture-alpha-only material ignores vertex alpha;
                // enable it and modulate texture RGBA by the owner's fade.
                // Keep source blend factors/UVs and depth-test against scenery.
                const auto isp=(batch.ich[1]&~(3u<<27))|(1u<<26);
                const auto tsp=batch.ich[2]|(1u<<20)|(3u<<6);
                mesh.beginRange(textureBase+batch.material[9],tsp,batch.ich[0],isp,
                    batch.material[2],true,true,0,false,std::nullopt,false,viewMask);
                for(auto index:batch.indices){const auto& v=batch.vertices[index];
                    //0D40DC scales the source one-unit sprite to1.5m.
                    mesh.vertices.push_back({center+across*(v.position.x*1.5f)+up*(v.position.y*1.5f),
                        -view,{1,1,1,alpha},v.u,v.v});++mesh.ranges.back().count;
                }
            }++submitted;
        }return submitted;
    }
    // 0D36A0/0D3B80: looking almost straight into a lamp from close by lays a
    // white sheet over the picture. Returns its opacity, 0..143.
    unsigned whiteout(unsigned car,Vec3 body,float yaw,float pitch,float roll,bool lightsOn,float opening,
            Vec3 eye,Vec3 target,const Vec3* carBetween)const{
        if(!lightsOn||opening<=0||car>=cars_.size())return 0;
        const auto rotate=[&](Vec3 p){
            const float cr=std::cos(roll),sr=std::sin(roll),cp=std::cos(pitch),sp=std::sin(pitch);
            const Vec3 r{cr*p.x-sr*p.y,sr*p.x+cr*p.y,p.z};
            return right(yaw)*r.x+Vec3{0,cp*r.y-sp*r.z,0}+forward(yaw)*(sp*r.y+cp*r.z);
        };
        const auto ahead=rotate({0,0,1});int white=0;const auto& lamps=cars_[car];
        for(unsigned i=0;i<lamps.count;++i){
            const auto lamp=body+rotate(lamps.positions[i]),toEye=eye-lamp;const float distance=length(toEye);
            if(distance<.01f||distance>=60.f||dot(lamp-eye,target-eye)<=0)continue;
            if(carBetween){const auto side=cross(*carBetween-eye,toEye);if(dot(side,side)<2.25f*distance*distance)continue;}
            const float facing=dot(ahead,toEye)*(1.f/distance);if(facing<=0)continue;
            const float square=facing*facing,brightness=square*square*square*255.f;
            if(brightness>230.f)white=std::min(143,white+int((brightness-230.f)*5.f*(1.5f-.025f*distance)));
        }
        return unsigned(white);
    }
    static void appendWhiteout(Mesh& mesh,unsigned opacity,Vec3 eye,Vec3 target,Vec3 cameraUp){
        if(!opacity)return;
        const auto view=normalized(target-eye),across=normalized(cross(view,cameraUp)),up=normalized(cross(across,view));
        constexpr unsigned tsp=(4u<<29)|(5u<<26)|(1u<<20)|(2u<<22),isp=(6u<<29)|(1u<<26),pcw=(2u<<24)|2u;
        mesh.beginRange(0xffffffffu,tsp,pcw,isp,0,true,true,0,false,std::nullopt,false,1);
        const auto at=[&](float x,float y){mesh.vertices.push_back({eye+view*.6f+across*(x*3.f)+up*(y*3.f),-view,
            {1,1,1,float(opacity)/255.f},0,0});++mesh.ranges.back().count;};
        at(-1,-1);at(1,-1);at(-1,1);at(-1,1);at(1,-1);at(1,1);
    }
private:
    struct Car {unsigned count=0,style=0;std::array<Vec3,4> positions{};};
    std::array<Car,35> cars_{};
    NativeModel model_;
};
}
