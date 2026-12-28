// imported_road_surface_tests MAPS SLUG_FOLDER…: loads every added track's drawn road and sun, and checks both along its path.
#define NOMINMAX
#include "imported_course.h"
#include "drawn_road.h"
#include <chrono>
#include <iostream>
using namespace idas3;
int main(int count,char** args){
    int bad=0;
    for(int i=2;i<count;++i){
        const auto root=std::filesystem::path(args[1])/args[i];const auto course=ImportedCourse::load(root);const bool night=importedCourseDefinition(course.id).nightOnly;
        const auto began=std::chrono::steady_clock::now();ImportedRoadSurface s;s.load(root,course.slug,importedCourseDefinition(course.id).specialStage,course.center);
        const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-began).count();
        DrawnRoad road;unsigned missing=0,asked=0,suns=0;double worst=0,sum=0;
        for(std::size_t k=0;k<course.center.size();k+=20){const Vec3 p{course.center[k][0],course.center[k][1],course.center[k][2]};++asked;
            const auto t=std::chrono::steady_clock::now();road.gather(s,p);road.focus(p,7);const double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-t).count();worst=std::max(worst,us);sum+=us;
            float y=p.y;if(!road.height(p,.8f,.8f,y)){++missing;std::cout<<k<<" of "<<course.center.size()<<", ";}
            Vec3 way{};if(s.light(int(k),false,course.id>=16,way)&&way.y<-.05f&&std::abs(length(way)-1)<.01f)++suns;}
        const bool good=!s.empty()&&missing*50<=asked&&(night||suns==asked);bad+=!good;
        std::cout<<args[i]<<(good?" ok":" FAILED")<<" triangles "<<s.size()<<" load "<<ms<<" ms, no road at "<<missing<<"/"<<asked<<", sun at "<<suns<<", gather mean "<<sum/asked<<" worst "<<worst<<" us\n";
    }
    return bad!=0;
}
