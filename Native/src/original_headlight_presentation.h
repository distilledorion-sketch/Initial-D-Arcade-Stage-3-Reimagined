#pragma once
#include "original_headlight_projection.h"
#include <algorithm>
#include <fstream>
#include <cmath>
#include <stdexcept>

namespace idas3 {
// One projector always owns the same validated 12-vertex strip. Keep its
// previous publication separate from the nine *working* road-query records.
class HeadlightMeshInterpolation {
    std::array<NativeModelVertex,12> prior_{};
    NativeModel scratch_;
    const NativeModel* source_=nullptr;
    bool valid_=false,pair_=false;
public:
    void initialize(const NativeModel& model){scratch_=model;reset();}
    void reset(){valid_=pair_=false;source_=nullptr;}
    void beforePublish(const NativeModel& current,bool complete){
        pair_=valid_&&complete&&source_==&current;
        source_=&current;valid_=complete;
        if(pair_){
            const auto& vertices=current.chunks[0].batches[0].vertices;
            std::copy_n(vertices.begin(),prior_.size(),prior_.begin());
        }
    }
    const NativeModel& sample(const NativeModel& current,float alpha){
        if(!pair_||source_!=&current||!(alpha>=0.f&&alpha<1.f))return current;
        const auto& vertices=current.chunks[0].batches[0].vertices;
        auto& output=scratch_.chunks[0].batches[0].vertices;
        for(unsigned i=0;i<prior_.size();++i){
            const auto& a=prior_[i];const auto& b=vertices[i];
            const auto delta=b.position-a.position;
            // A valid sample can cross the road's 0x8000 shading boundary.
            // Keep the current tint; changing it need not snap the geometry.
            // Missing road samples already invalidate the pair at publication.
            // Beside the road's edge the picture moves along with the point.
            if(std::abs(a.u-b.u)>.3f||std::abs(a.v-b.v)>.1f||
               !(dot(delta,delta)<=4.f&&std::abs(delta.y)<=.5f))return current;
            output[i]=b;
            output[i].position=alpha==0.f?a.position:lerp(a.position,b.position,alpha);
            output[i].u=a.u+(b.u-a.u)*alpha;output[i].v=a.v+(b.v-a.v)*alpha;
        }
        return scratch_;
    }
};

// One ACar's independently retained projected geometry and road-query state.
// Drawing never advances source state or modifies the published model.
class OriginalHeadlightPresentation {
public:
    void load(const std::filesystem::path& root){
        projection_.load(root);interpolation_.initialize(projection_.model());loaded_=true;reset();
    }
    void reset(){
        if(loaded_)projection_.reset();
        enabled_=false;trace_={};surface_={};interpolation_.reset();complete_=false;
    }
    bool loaded()const{return loaded_;}
    bool enabled()const{return enabled_;}
    void evenLight(bool on){projection_.evenLight=on;}
    void request(bool on,const original::OriginalCollisionData& collision,
                 const original::OriginalCollisionQuery& bodyQuery,
                 const std::array<float,3>& actorPosition){
        if(on==enabled_)return;
        interpolation_.reset();complete_=false;
        if(on){
            if(!loaded_)throw std::logic_error("Projected headlight assets are not loaded");
            //035160 refreshes ACar+AA0 at the attached actor before0D5320
            // copies all64 bytes. Keep presentation queries out of the solver.
            auto binding=bodyQuery;
            for(unsigned i=0;i<3;++i){binding.setf(32+4*i,actorPosition[i]);binding.setf(44+4*i,actorPosition[i]);}
            original::queryOriginalCollisionSurface(collision,binding,trace_,surface_);
            projection_.bindRoad(binding);
        }
        enabled_=on;
    }
    void publish(){
        if(!enabled_)return;
        interpolation_.beforePublish(projection_.model(),complete_);
        projection_.publish();complete_=false;
    }
    void advance(const original::OriginalCollisionData& collision,
                 const original::OriginalHeadlightProjection::Matrix& matrix){
        if(!enabled_)return;
        complete_=true;
        projection_.advance(matrix,[&](auto& query){
            const bool hit=original::queryOriginalCollisionSurface(collision,query,trace_,surface_);
            if(!hit)complete_=false; // A miss can also skip the rest of its row.
            return hit;
        });
#if defined(IDAS3_RIM_PREVIEW)||defined(IDAS3_STORY_TEST)
        if(const char* file=std::getenv("HEADLIGHT_LOG")){std::ofstream o(file,std::ios::app);o<<projection_.leavesRoad()<<" "<<this;for(const auto& r:projection_.records())o<<" ("<<std::bit_cast<float>(r[1])-matrix[12]<<','<<std::bit_cast<float>(r[2])-matrix[13]<<','<<std::bit_cast<float>(r[3])-matrix[14]<<' '<<(r[6]&255)<<')';o<<"\n";}
        if(std::getenv("HEADLIGHT_OLD"))return;
#endif
        if(projection_.leavesRoad())complete_=projection_.endAtRoadEdge(matrix,[&](auto& query){
            return original::queryOriginalCollisionSurface(collision,query,trace_,surface_);});
#if defined(IDAS3_RIM_PREVIEW)||defined(IDAS3_STORY_TEST)
        if(const char* file=std::getenv("HEADLIGHT_LOG")){std::ofstream o(file,std::ios::app);o<<"U "<<this<<" "<<complete_;for(const auto& r:projection_.records())o<<" "<<std::bit_cast<float>(r[1])<<","<<std::bit_cast<float>(r[2])<<","<<std::bit_cast<float>(r[3])<<","<<(r[6]>>16&255);o<<"\n";}
#endif
    }
    const NativeModel& renderModel(float alpha){return interpolation_.sample(projection_.model(),alpha);}
    const NativeModel& model()const{return projection_.model();}
    const original::OriginalHeadlightProjection& projection()const{return projection_;}
private:
    original::OriginalHeadlightProjection projection_;
    original::OriginalTriangleSearchTrace trace_{};
    original::OriginalSurfaceScratch surface_{};
    HeadlightMeshInterpolation interpolation_;
    bool loaded_=false,enabled_=false,complete_=false;
};
}
