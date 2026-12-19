#include "course_insertion_cache.h"
#include "course_scene_catalog.h"
#include "course.h"
#include <chrono>
#include <iostream>
#include <map>
#include <tuple>
using namespace idas3;
using Key=std::tuple<std::size_t,std::uint32_t,std::array<float,16>>;
std::map<Key,unsigned> census(const std::vector<NativeAssemblyInsertion>& groups){
    std::map<Key,unsigned> result;
    for(const auto& group:groups)for(const auto& instance:group.assembly.instances)
        ++result[{group.before,instance.chunk,instance.transform}];
    return result;
}
void checkOrder(const std::vector<NativeAssemblyInsertion>& expected,const std::vector<NativeAssemblyInsertion>& actual){
    if(expected.size()!=actual.size())throw std::runtime_error("Scenery insertion count changed");
    for(std::size_t i=0;i<expected.size();++i){
        const auto& a=expected[i];const auto& b=actual[i];
        if(a.before!=b.before||a.replaceCount!=b.replaceCount||a.assembly.instances.size()!=b.assembly.instances.size())
            throw std::runtime_error("Scenery insertion order changed");
        for(std::size_t j=0;j<a.assembly.instances.size();++j){
            const auto& x=a.assembly.instances[j];const auto& y=b.assembly.instances[j];
            if(x.chunk!=y.chunk||x.billboard!=y.billboard||x.transform!=y.transform)
                throw std::runtime_error("Scenery instance changed");
        }
    }
}
void dynamicInsertions(const std::filesystem::path& root){
    const std::optional table=original::OriginalFscaTable::load(root/"data/original_physics/fsca_table.bin");
    CourseInsertionCache cache;
    NativeAssembly base;
    for(unsigned chunk:{95u,60u,96u,84u})base.instances.push_back({chunk});
    OriginalCourseAnimation animation;
    for(bool night:{false,true}){
        const CourseInsertionCache::Oil oil{7,night,false,0};
        const auto item=originalCourseOilInsertion(base,7,night,false,0);
        checkOrder({item.value()},cache.select(base,0,{},animation,table,oil));
        checkOrder({},cache.select(base,0,{},animation,table,CourseInsertionCache::Oil{7,night,false,31}));
        checkOrder({item.value()},cache.select(base,0,{},animation,table,oil));
        checkOrder({},cache.select(base,0,{},animation,table)); // ending replay omits oil
        animation.reset(2,night,false);
        for(int frame=0;frame<3;++frame){
            const std::size_t i=night?3:1;
            NativeAssembly replacement{{base.instances[i]}};
            animation.apply(replacement,*table);
            checkOrder({{i,replacement,1}},cache.select(base,0,{},animation,table));
            animation.advance();
        }
        animation.reset(0,false,false);
    }
    cache={};
    if(cache.retainedBytes()!=0)throw std::runtime_error("Scenery release retained placement data");
}
int main(int argc,char** argv)try{
    if(argc!=2)throw std::runtime_error("Native root required");const std::filesystem::path root=argv[1];
    dynamicInsertions(root);
    unsigned variants=0,cases=0,expanded=0,maxTrees=0;double selectionMs=0,reuseMs=0;
    for(const std::string id:{"k_ez","s_nm","h_hd","k_df","s_vh","s_uh","n_sy","k_tu","k_df3"})
    for(bool night:{false,true})for(bool reverse:{false,true})for(bool wet:{false,true}){
        auto scene=OriginalCourseScene::load(root,id,night,reverse,wet);
        const auto route=Course::load(root/"data/courses",id=="k_df3"?"k_df":id);
        auto objects=OriginalCourseObjects::load(root,id,night,reverse,wet,scene.model.chunks.size());
        const auto boards=OriginalCourseBillboards::load(root,id,night,reverse,wet,scene.model.chunks.size());
        objects.setMinimumDrawDistance(600);
        CourseInsertionCache cache(objects,boards);
        for(std::size_t i=0;i<route.points.size();i+=97){
            const auto& base=scene.assemblyForPathIndex(i);
            const auto count=base.instances.size();
            objects.setMinimumDrawDistance(0);
            const auto before=census(objects.insertionsForPathIndex(i,route.points[i],count));
            objects.setMinimumDrawDistance(600);
            const auto start=std::chrono::steady_clock::now();
            const auto groups=objects.insertionsForPathIndex(i,route.points[i],count);
            selectionMs+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            const auto verify=[&](Vec3 point,const std::vector<NativeAssemblyInsertion>& trees){
                auto expected=boards.insertionsForPathIndex(i,count);
                expected.insert(expected.end(),trees.begin(),trees.end());
                std::stable_sort(expected.begin(),expected.end(),[](const auto& a,const auto& b){return a.before<b.before;});
                checkOrder(expected,cache.select(base,i,point,{},{}));
                return expected;
            };
            if(i==0){ // same path and assembly, different culling point
                const auto point=route.points[route.points.size()/2];
                verify(point,objects.insertionsForPathIndex(i,point,count));
            }
            const auto expected=verify(route.points[i],groups);
            const auto reuseStart=std::chrono::steady_clock::now();
            const auto& reused=cache.select(base,i,route.points[i],{},{});
            reuseMs+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-reuseStart).count();
            checkOrder(expected,reused);
            const auto after=census(groups);unsigned draws=0;
            for(const auto& [key,n]:before){const auto it=after.find(key);
                if(it==after.end()||it->second<n)throw std::runtime_error(id+" extended distance removed an existing tree");}
            for(const auto& [key,n]:after){
                const auto& m=std::get<2>(key);const auto p=route.points[i];
                const double x=m[3]-p.x,y=m[7]-p.y,z=m[11]-p.z;
                if(!before.contains(key)&&x*x+y*y+z*z>600.01*600.01)throw std::runtime_error("New tree exceeds distance bound");
                if(std::get<1>(key)>=scene.model.chunks.size())throw std::runtime_error("Tree chunk outside bank");draws+=n;
            }
            if(after.size()>before.size())++expanded;
            maxTrees=std::max(maxTrees,draws);++cases;
            objects.setMinimumDrawDistance(0);
            if(before!=census(objects.insertionsForPathIndex(i,route.points[i],count)))throw std::runtime_error("Distance toggle changed authored/source state");
        }
        ++variants;
    }
    if(variants!=72||expanded<100)throw std::runtime_error("Insufficient extended-distance coverage");
    std::cout<<"PASS "<<variants<<" variants, "<<cases<<" path cases, "<<expanded<<" expanded selections; existing trees retained, new trees within600m, source state restored; max draws="<<maxTrees<<", mean tree selection ms="<<selectionMs/cases<<", mean cached selection ms="<<reuseMs/cases<<'\n';
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
