#include "shared_rims.h"
#include "car_catalog.h"
#include "original_car_color_catalog.h"
#include "original_car_material_rebuild.h"
#include <algorithm>
#include <cmath>
#include <mutex>
#include <stdexcept>

namespace idas3::original {
namespace {
constexpr std::uint32_t untextured=0xffffffffu;
struct Source {unsigned part=0,semantic=0;NativeModelChunk chunk;};
// Looking through the garage goes back and forth over the same few.
constexpr unsigned spoilers=1000; // Their numbers in this list start here.
Source source(const std::filesystem::path& root,unsigned part){
    static std::mutex lock;static std::vector<Source> recent;
    {std::lock_guard hold(lock);for(const auto& one:recent)if(one.part==part)return one;}
    const unsigned car=part>spoilers?sharedSpoilerSources.at(part-spoilers-1).car:sharedRimSources.at(part-1).car;unsigned slot=0;
    if(part>spoilers)slot=40u+sharedSpoilerSources[part-spoilers-1].variant;
    else{OriginalCarAppearanceConfig config(car);applyOriginalCarAppearanceCall(config,0x0c0285c0,sharedRimSources[part-1].value);slot=52+((config.word>>22)&7);}
    const std::string folder(originalCarFolders.at(car));const auto base=root/"data/original_models"/folder;
    const auto chunk=OriginalCarMaterialRebuild::load(base/"material_layout.bin",car).semanticChunks().at(slot);
    auto model=NativeModel::load(base/(folder+".idasmesh"));
    if(chunk<0||std::size_t(chunk)>=model.chunks.size()||model.chunks[std::size_t(chunk)].batches.empty())throw std::runtime_error("Shared part has no model");
    Source out{part,unsigned(chunk),std::move(model.chunks[std::size_t(chunk)])};
    std::lock_guard hold(lock);if(recent.size()>=8)recent.erase(recent.begin());recent.push_back(out);return out;
}
std::vector<std::uint32_t> pictures(const NativeModelChunk& chunk){
    std::vector<std::uint32_t> out;
    for(const auto& batch:chunk.batches)if(batch.material[9]!=untextured)out.push_back(batch.material[9]);
    std::sort(out.begin(),out.end());out.erase(std::unique(out.begin(),out.end()),out.end());return out;
}
// Tyre radius and half width. The inner side is flat; caps may stand out of the outer one.
std::array<float,2> size(const NativeModelChunk& chunk){
    std::array<float,2> out{};
    for(const auto& batch:chunk.batches)for(const auto& v:batch.vertices){
        out[0]=std::max(out[0],std::hypot(v.position.y,v.position.z));out[1]=std::max(out[1],-v.position.x);}
    if(!(out[0]>.1f&&out[1]>.01f))throw std::runtime_error("Shared rim size");
    return out;
}
}
std::vector<unsigned> sharedRimsFor(unsigned car,const std::vector<unsigned>& soldValues){
    std::vector<unsigned> out;const auto& own=ownRimDesigns.at(car);
    for(unsigned design=0;design<sharedRimSources.size();++design)
        if(std::none_of(soldValues.begin(),soldValues.end(),[&](unsigned value){return value<own.size()&&own[value]==design;}))out.push_back(design+1);
    return out;
}
namespace {
// Its own car's materials, for the same weather.
SharedPartModel loadPart(const std::filesystem::path& root,Source from,unsigned car,std::uint32_t rgb,std::uint32_t condition){
    auto materials=OriginalCarMaterialRebuild::load(root/"data/original_models"/std::string(originalCarFolders.at(car))/"material_layout.bin",car);
    OriginalCarAppearanceConfig config(car);config.paintDirty=true;config.customPaintRgb=rgb;materials.rebuild(config,condition);
    const auto& records=materials.chunks().at(from.semantic);
    if(records.batches.size()!=from.chunk.batches.size())throw std::runtime_error("Shared part materials");
    for(std::size_t i=0;i<records.batches.size();++i){from.chunk.batches[i].ich=records.batches[i].words;from.chunk.batches[i].material=records.materials.at(records.batches[i].material).words;}
    SharedPartModel out{std::move(from.chunk),{}};out.textures=pictures(out.chunk);
    for(auto& batch:out.chunk.batches)if(auto& picture=batch.material[9];picture!=untextured)
        picture=std::uint32_t(std::lower_bound(out.textures.begin(),out.textures.end(),picture)-out.textures.begin());
    return out;
}
}
SharedPartModel loadSharedRim(const std::filesystem::path& root,unsigned rim,std::uint32_t condition){
    return loadPart(root,source(root,rim),sharedRimSources.at(rim-1).car,0xffffffffu,condition);
}
SharedPartModel loadSharedSpoiler(const std::filesystem::path& root,const OriginalCarAppearanceConfig& look,std::uint32_t condition){
    const auto rgb=look.customPaintRgb!=0xffffffffu?look.customPaintRgb:originalCarPaintRgb[look.car][originalCarPresentationColor(look.car,(look.word>>25)&7)];
    return loadPart(root,source(root,spoilers+look.sharedSpoiler),sharedSpoilerSources.at(look.sharedSpoiler-1).car,rgb,condition);
}
NativeModelChunk fitSharedSpoiler(const SharedPartModel& part,unsigned spoiler,unsigned car,const NativeModel& model,const std::array<int,212>& semanticChunks,unsigned firstTexture){
    if(!sharedSpoilerFits(car,spoiler))throw std::runtime_error("Shared spoiler does not fit this car");
    const auto& from=sharedSpoilerSources[spoiler-1];const auto& fit=sharedSpoilerPlaces[spoiler-1][car];
    const float width=fit[0]*.001f,shift=fit[1]*.001f,rear=fit[2]*.001f,front=fit[3]*.001f,newRear=fit[4]*.001f,newFront=fit[5]*.001f,middle=(rear+front)*.5f;
    auto out=part.chunk;out.index=std::uint32_t(model.chunks.size());
    for(auto& batch:out.batches){
        if(batch.material[9]!=untextured)batch.material[9]+=firstTexture;
        for(auto& v:batch.vertices){
            // The wing only moves; towards the feet the legs follow this boot's height and slope.
            auto& p=v.position;const float leg=std::clamp(1.f-(p.y-from.low-.03f)/(.55f*(from.high-from.low)),0.f,1.f);
            const float along=std::clamp((p.z-from.rear)/std::max(.01f,from.front-from.rear),-.3f,1.3f);
            const float foot=p.z<from.rear?p.z+newRear-from.rear:p.z>from.front?p.z+newFront-from.front:newRear+(newFront-newRear)*along;
            p={p.x*width,p.y+middle+leg*(rear+(front-rear)*along-middle),p.z+shift+leg*(foot-p.z-shift)};
        }
    }
    if(car<3&&semanticChunks[40]>=0){ // The AE86's and AE85's rear wiper.
        const auto& wiper=model.chunks.at(std::size_t(semanticChunks[40])).batches;out.batches.insert(out.batches.end(),wiper.begin(),wiper.end());
    }
    return out;
}
SharedPartModels SharedPartModels::load(const std::filesystem::path& root,const OriginalCarAppearanceConfig& look,std::uint32_t condition){
    SharedPartModels out;if(look.sharedRim)out.rim=loadSharedRim(root,look.sharedRim,condition);
    if(look.sharedSpoiler){out.spoiler=loadSharedSpoiler(root,look,condition);out.spoilerDesign=look.sharedSpoiler;}return out;
}
void SharedPartModels::place(std::array<int,212>& slots,std::size_t& count)const{
    if(rim)slots[52]=int(count++); // In place of the standard wheel.
    if(spoiler){
        slots[40]=slots[45]=int(count++); // Car 33 keeps a second standard spoiler in 45.
        slots[193]=slots[127]=slots[175]=-1; // The standard one's brake lamp and gloss.
    }
}
void SharedPartModels::append(NativeModel& model,unsigned car,const std::array<int,212>& slots,unsigned firstTexture)const{
    if(rim)model.chunks.push_back(fitSharedRim(*rim,model,slots,firstTexture));
    if(spoiler)model.chunks.push_back(fitSharedSpoiler(*spoiler,spoilerDesign,car,model,slots,firstTexture+unsigned(rim?rim->textures.size():0)));
}
NativeModelChunk fitSharedRim(const SharedPartModel& rim,const NativeModel& car,const std::array<int,212>& semanticChunks,unsigned firstTexture){
    // The first set sold is on the car's usual tyre; a few standard ones are narrower.
    int own=semanticChunks[53];if(own<0||car.chunks.at(std::size_t(own)).batches.empty())own=semanticChunks[52];
    if(own<0)throw std::runtime_error("Car has no wheel to size a shared rim by");
    const auto wanted=size(car.chunks.at(std::size_t(own))),has=size(rim.chunk);const float round=wanted[0]/has[0],wide=wanted[1]/has[1];
    auto out=rim.chunk;out.index=std::uint32_t(car.chunks.size());
    for(auto& batch:out.batches){
        if(batch.material[9]!=untextured)batch.material[9]+=firstTexture;
        for(auto& v:batch.vertices){
            v.position={v.position.x*wide,v.position.y*round,v.position.z*round};
            const Vec3 n{v.normal.x/wide,v.normal.y/round,v.normal.z/round};const float length=std::sqrt(n.x*n.x+n.y*n.y+n.z*n.z);
            if(length>0)v.normal={n.x/length,n.y/length,n.z/length};
        }
    }
    return out;
}
void fitSharedTextures(NativeTextureBank& bank,const std::filesystem::path& root,SharedParts parts){
    std::vector<NativeImage> images;
    const auto add=[&](unsigned part,unsigned car){
        const auto wanted=pictures(source(root,part).chunk);if(wanted.empty())return;
        const auto from=NativeTextureBank::load(root/"data/original_assets/cars"/std::string(originalCarFolders.at(car))/"textures/textures.idastex");
        for(const auto index:wanted)images.push_back(from.at(index));
    };
    if(parts.rim)add(parts.rim,sharedRimSources.at(parts.rim-1).car);
    if(parts.spoiler)add(spoilers+parts.spoiler,sharedSpoilerSources.at(parts.spoiler-1).car);
    bank.fitExtra(std::move(images));
}
}
