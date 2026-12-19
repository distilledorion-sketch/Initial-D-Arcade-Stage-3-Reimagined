#pragma once
#include "original_course_animation.h"
#include "original_course_billboards.h"
#include "original_course_objects.h"
#include "original_course_oil.h"
#include <algorithm>
#include <iterator>
#include <optional>
#include <utility>

namespace idas3 {
// One immutable set of placement sources per loaded scene. Many render frames
// use the same course sample, even though the car and camera keep moving.
class CourseInsertionCache {
public:
    struct Oil {
        unsigned course;
        bool night,wet;
        unsigned opponent;
        bool operator==(const Oil&)const=default;
    };
    CourseInsertionCache()=default;
    CourseInsertionCache(std::optional<OriginalCourseObjects> objects,
                         std::optional<OriginalCourseBillboards> billboards)
        :objects_(std::move(objects)),billboards_(std::move(billboards)){}

    void invalidate(){last_.reset();}
    const std::vector<NativeAssemblyInsertion>& select(const NativeAssembly& base,
            std::size_t path,Vec3 point,const OriginalCourseAnimation& animation,
            const std::optional<original::OriginalFscaTable>& table,std::optional<Oil> oil=std::nullopt){
        // Reverse driving and replay cameras can use different culling points
        // for the same sector. Never approximate or quantize this position.
        const Key key{&base,path,{point.x,point.y,point.z},animation.active()&&table?animation.chunk():0u,oil};
        if(!last_||*last_!=key){
            std::vector<NativeAssemblyInsertion> next;
            const auto count=base.instances.size();
            if(billboards_)next=billboards_->insertionsForPathIndex(path,count);
            if(objects_){
                auto trees=objects_->insertionsForPathIndex(path,point,count);
                next.insert(next.end(),std::make_move_iterator(trees.begin()),std::make_move_iterator(trees.end()));
            }
            if(oil){
                if(auto item=originalCourseOilInsertion(base,oil->course,oil->night,oil->wet,oil->opponent))
                    next.insert(next.begin(),std::move(*item));
            }
            if(key.animatedChunk){
                for(std::size_t i=0;i<count;++i)if(base.instances[i].chunk==key.animatedChunk)
                    next.push_back({i,NativeAssembly{{base.instances[i]}},1});
            }
            std::stable_sort(next.begin(),next.end(),[](const auto& a,const auto& b){
                return a.before==b.before?a.replaceCount<b.replaceCount:a.before<b.before;
            });
            selected_=std::move(next);
            last_=key;
        }
        // Only the animated prop replaces a base instance. Its matrix is
        // written in full from the current phase, including on a cache hit.
        if(key.animatedChunk)for(auto& item:selected_)if(item.replaceCount)
            animation.apply(item.assembly,*table);
        return selected_;
    }
    std::size_t retainedBytes()const{
        std::size_t bytes=selected_.capacity()*sizeof(NativeAssemblyInsertion);
        for(const auto& item:selected_)bytes+=item.assembly.instances.capacity()*sizeof(NativeModelInstance);
        return bytes;
    }
private:
    struct Key {
        const NativeAssembly* base;
        std::size_t path;
        std::array<float,3> point;
        unsigned animatedChunk;
        std::optional<Oil> oil;
        bool operator==(const Key&)const=default;
    };
    std::optional<OriginalCourseObjects> objects_;
    std::optional<OriginalCourseBillboards> billboards_;
    std::optional<Key> last_;
    std::vector<NativeAssemblyInsertion> selected_;
};
}
