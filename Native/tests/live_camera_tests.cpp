#include "course.h"
#include "original_battle_metrics.h"
#include "original_live_camera.h"
#include <iostream>
#include <stdexcept>

using namespace idas3;
using namespace idas3::original;

namespace {
void check(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}
bool finite(Vec3 v){
    return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);
}
}

int main(int argc,char** argv)try{
    if(argc!=2&&argc!=3)throw std::runtime_error("Usage: live_camera_tests IDAS3 [camera data root]");
    const std::filesystem::path root=argv[1],bank=argc==3?argv[2]:argv[1];
    constexpr const char* courses[]{"k_ez","s_nm","h_hd","k_df","s_vh","s_uh","n_sy","k_tu","k_df"};
    constexpr int counts[]{26,24,40,30,48,47,70,62,41,45,48,47,70,65,38,33,70,62};
    unsigned samples=0,cuts=0;
    for(unsigned condition=0;condition<18;++condition){
        OriginalLiveCamera camera;
        camera.load(bank,condition);
        check(int(camera.size())==counts[condition],"Unexpected course camera table");
        const auto metrics=OriginalBattleMetrics::load(root,condition);
        const auto road=Course::load(root/"data/courses",courses[condition/2],"",(condition&1)!=0);
        if(condition==6){
            // Measured Akina approach: the next lens looks through a bank
            // until the car comes around the bend. Retain the outgoing shot.
            camera.evaluate(metrics.positionFraction({323,0}),787,road.points[323],2.93f,0,0,road,323);
            check(camera.index()==3,"Wrong Akina approach");
            camera.evaluate(metrics.positionFraction({326,0}),801,{292.0773f,1121.135f,-613.6064f},2.93f,0,0,road,326);
            check(camera.index()==3,"Akina cut into the bank");
            const auto v=camera.evaluate(metrics.positionFraction({329,0}),815,{291.3822f,1120.843f,-619.4792f},2.93f,0,0,road,329);
            check(camera.index()==4,"Akina camera did not clear the bend");
            check(std::abs(camera.sceneryDistance(road,v.eye)-road.project(v.eye).sample.distance)<.001f,
                  "Camera projected into the wrong scenery sector");
        }
        int previous=-1;
        for(std::size_t i=0;i+1<road.points.size();++i){
            const Vec3 car=road.points[i],delta=road.points[i+1]-car;
            const float yaw=std::atan2(delta.x,delta.z);
            const float at=metrics.positionFraction({int(i),0});
            check(std::abs(at-road.cumulative[i]/road.length)<.0001f,"Incorrect direction or distance");
            const double tick=double(road.cumulative[i])*2;
            const auto v=camera.evaluate(at,tick,car,yaw,0,0,road,i);
            check(finite(v.eye)&&finite(v.target)&&finite(v.up)&&v.fov>0&&v.fov<pi,"Invalid view");
            check(length(cross(v.target-v.eye,v.up))>.0001f,"Degenerate view");
            check(camera.index()==previous||camera.index()==previous+1,"Skipped or reversed camera");
            if(camera.index()!=previous)++cuts;
            previous=camera.index();
            const auto repeat=camera.evaluate(at,tick,car,yaw,0,0,road,i);
            check(length(repeat.eye-v.eye)==0&&length(repeat.target-v.target)==0,"Repaint moved the camera");
            ++samples;
        }
        camera.evaluate(1,0,road.points.back(),0,0,0,road,road.points.size()-2);
        check(previous==counts[condition]-1&&camera.index()==previous,"Incomplete camera sequence");
        camera.evaluate(0,1,road.points.front(),0,0,0,road,0);
        check(camera.index()==0,"Camera did not restart on the next lap");
    }
    std::cout<<"18 course directions, "<<cuts<<" intervals, "<<samples<<" road samples passed\n";
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
