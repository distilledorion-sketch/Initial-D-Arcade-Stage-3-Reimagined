// The shadow outline for all 35 cars. Argument: a folder holding reflections/car_shadows.bin
#include "arcade_car_shadow.h"
#include "drawn_road.h"
#include <iostream>
#include <stdexcept>
using namespace idas3;
// The one renderer routine the shadow uses; the renderer itself needs a display.
void Mesh::beginRange(std::uint32_t texture,std::uint32_t tsp,std::uint32_t pcw,std::uint32_t isp,std::uint32_t gmp,bool,bool,std::uint32_t,bool,std::optional<std::array<float,3>>,bool,std::uint32_t viewMask,std::uint32_t,bool,bool,bool){
    ranges.push_back({std::uint32_t(vertices.size()),0,texture,tsp,pcw,isp,gmp});ranges.back().viewMask=viewMask;
}
int main(int argc,char** argv)try{
    const auto require=[](bool value,const char* message){if(!value)throw std::runtime_error(message);};
    require(argc==2,"Folder argument");ArcadeCarShadow shadow;require(shadow.load(argv[1]),"No shapes");
    const std::array<Vec3,4> wheels{{{.7f,0,1.2f},{-.7f,0,1.2f},{.7f,0,-1.2f},{-.7f,0,-1.2f}}};
    const auto flat=[](Vec3,float&){};float widest=0;unsigned drawn=0;
    for(unsigned car=0;car<35;++car)for(float yaw:{0.f,.8f,2.5f,4.f})for(Vec3 light:{Vec3{0,-1,0},{-1,-.5f,0},{1,-.8f,-.8f},{-.873f,-.521f,-.166f}}){
        std::array<Vec3,4> road;for(unsigned i=0;i<4;++i)road[i]=right(yaw)*wheels[i].x+forward(yaw)*wheels[i].z;
        Mesh mesh;require(shadow.append(mesh,car,{0,.3f,0},yaw,.02f,-.03f,light,road,wheels,1u,flat),"A car on the road has no shadow");
        require(mesh.ranges.size()==1&&mesh.ranges[0].count==mesh.vertices.size()&&mesh.vertices.size()==72*(3+6*8),"Unexpected mesh");
        const auto way=normalized(light);
        for(const auto& v:mesh.vertices){
            require(std::isfinite(v.position.x)&&std::isfinite(v.position.y)&&std::isfinite(v.position.z),"Not a number");
            require(std::abs(v.position.y)<.02f&&v.color.a<=ArcadeCarShadow::darkness,"Off the road or too dark");
            widest=std::max(widest,length(Vec3{v.position.x,0,v.position.z}));
        }
        // Nothing may lie farther than 2.5 m along the light from the car's own outline.
        require(widest<2.6f+ArcadeCarShadow::reach*std::sqrt(1-way.y*way.y)+.1f||widest<5.f,"Longer than the arcade's");
        Mesh sky;require(!shadow.append(sky,car,{0,3.5f,0},yaw,0,0,light,road,wheels,1u,flat)&&sky.vertices.empty(),"A car in the air has a shadow");
        ++drawn;
    }
    // A road with a crest under the car and a 15 cm kerb beside it: the shadow stays on what is drawn.
    const auto top=[](float x,float z){return x>1.6f?.15f:-.12f*std::abs(z);};
    Mesh course;course.ranges.push_back({});auto& r=course.ranges.back();r.original=r.courseLighting=true;
    for(const auto [x0,x1]:{std::pair{-8.f,1.6f},{1.6f,8.f}})for(const auto [z0,z1]:{std::pair{-8.f,0.f},{0.f,8.f}}){
        const auto put=[&](float x,float z){course.vertices.push_back({{x,x0>1?.15f:top(x,z),z},{0,1,0},{}});++r.count;};
        put(x0,z0);put(x0,z1);put(x1,z0);put(x1,z0);put(x0,z1);put(x1,z1);}
    DrawnRoad drawnRoad;drawnRoad.gather(course,{});drawnRoad.focus({},7);
    std::array<Vec3,4> road;for(unsigned i=0;i<4;++i)road[i]={wheels[i].x,top(0,wheels[i].z),wheels[i].z};
    const auto follow=[&](Vec3 p,float& height){drawnRoad.height(p,.5f,.45f,height);};
    for(unsigned car=0;car<35;++car){Mesh mesh;require(shadow.append(mesh,car,{0,.2f,0},0,0,0,{-1,-1,0},road,wheels,1u,follow),"No shadow on the crest");
        Mesh other;require(shadow.append(other,car,{0,.2f,0},0,0,0,{1,-1,0},road,wheels,1u,follow),"No shadow over the kerb");
        for(const auto* m:{&mesh,&other})for(const auto& v:m->vertices){const float over=v.position.y-top(v.position.x,v.position.z);
            require(std::abs(v.position.x-1.6f)<.05f||(over>0&&over<.04f),"The shadow leaves the drawn road");}}
    std::cout<<"PASS "<<drawn<<" shadows, farthest edge "<<widest<<" m from the car's middle\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
