// shared_rims_tests <asset root with data/> [folder for pictures' meshes]
#include "car_presentation.h"
#include "car_catalog.h"
#include "original_number_plate.h"
#include "original_tuning.h"
#include "original_tuning_preview.h"
#include "original_result_tuning_visit.h"
#include "renderer.h"
#include <atomic>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <mutex>
#include <set>
#include <stdexcept>
#include <thread>
using namespace idas3;using namespace idas3::original;namespace fs=std::filesystem;
static std::atomic<unsigned> checks=0;
static void check(bool ok,const std::string& why){++checks;if(!ok)throw std::runtime_error(why);}
static OriginalBattleProfile driver(unsigned car){auto p=makeOriginalFreshBattleProfile();p.setu(16,car);p.setu(1180,0xc03);p.setu(72,900000);p.setByte(164,75);return p;}
int main(int argc,char** argv)try{
    if(argc<2)throw std::invalid_argument("shared_rims_tests ROOT");
    const fs::path root=argv[1];const auto data=OriginalTuningData::load(root);const unsigned designs=unsigned(sharedRimSources.size());
    for(unsigned rim=1;rim<=designs;++rim){ // The number in a save, and what a game without this reads there.
        auto p=driver(5);p.setByte(165,1);check(!sharedRim(p),"Starts on its own");setSharedRim(p,rim);
        check(sharedRim(p)==rim&&p.byte(163)<5&&!(p.byte(167)&0x83),"Round trip");
        check(ownedSticker(p)==1&&!stickerDeclined(p),"The sticker is untouched");removeSticker(p);check(sharedRim(p)==rim&&stickerDeclined(p)&&ownedSticker(p)==1,"Sticker off keeps the rim");
        restoreSticker(p);check(sharedRim(p)==rim&&p.byte(165)==1,"Sticker on keeps the rim");
        const auto look=originalPlayerAppearanceConfig(p);check(look.sharedRim==rim&&!((look.word>>22)&7),"Appearance");
        check(ownRimDesigns[sharedRimSources[rim-1].car][sharedRimSources[rim-1].value]==rim-1,"Catalogue");
        setOwnRim(p,2);check(!sharedRim(p)&&p.byte(163)==2&&!originalPlayerAppearanceConfig(p).sharedRim,"Own again");
    }
    for(unsigned high=0;high<32;++high)for(unsigned low=0;low<256;++low){auto p=driver(5);p.setByte(163,std::uint8_t(low));p.setByte(167,std::uint8_t(high<<2));check(sharedRim(p)<=designs,"Any bytes are safe");if(low<7)originalPlayerAppearanceConfig(p);}
    for(unsigned car=0;car<35;++car){ // The arcade's own shop still works on top.
        const auto& optional=data.car(car).optional;std::vector<unsigned> sold;
        for(unsigned i=0;i<optional.size();++i)if(optional[i].words[1]==7){sold.push_back(optional[i].words[0]);
            auto p=driver(car);setSharedRim(p,designs);p.setByte(154,std::uint8_t(i));
            auto look=originalPlayerAppearanceConfig(p);auto q=p;
            for(const auto& c:applyOriginalTuningCommand(q,data,5).carCalls)if(c.address!=0x0c029040)applyOriginalCarAppearanceCall(look,c.address,c.argument5,c.argument6);check(!look.sharedRim,"Trying its own on");
            for(const auto& c:applyOriginalTuningCommand(q,data,6).carCalls)if(c.address!=0x0c029040)applyOriginalCarAppearanceCall(look,c.address,c.argument5,c.argument6);check(look.sharedRim==designs&&sharedRim(q)==designs,"And putting the borrowed ones back");
            applyOriginalTuningCommand(q,data,3);check(!sharedRim(q)&&q.byte(163)==optional[i].words[0]&&q.u(72)==p.u(72)-optional[i].words[3],"Buying its own");}
        const auto rims=sharedRimsFor(car,sold);std::set<unsigned> all(rims.begin(),rims.end());for(auto v:sold)all.insert(ownRimDesigns[car][v]+1u);
        check(all.size()==designs,"Every design can be had by car "+std::to_string(car));
    }
    std::atomic<unsigned> next=0;std::atomic<double> slowest=0;std::string failure;std::mutex lock;std::vector<std::thread> crew;
    for(unsigned worker=0;worker<6;++worker)crew.emplace_back([&]{try{for(unsigned car;(car=next++)<35;){
        const std::string folder(originalCarFolders[car]);const auto model=NativeModel::load(root/"data/original_models"/folder/(folder+".idasmesh"));
        auto bank=NativeTextureBank::load(root/"data/original_assets/cars"/folder/"textures/textures.idastex");const auto own=bank.size();
        auto plain=CarPresentation::loadPlayerProfile(root,driver(car));auto stock=model;plain.applyMaterials(stock);const auto standard=plain.pose({}).instances;
        for(unsigned rim=1;rim<=designs;++rim){
            const auto name="car "+std::to_string(car)+" rim "+std::to_string(rim);auto p=driver(car);setSharedRim(p,rim);
            const auto began=std::chrono::steady_clock::now();
            auto dressed=CarPresentation::loadPlayerProfile(root,p);auto shape=model;dressed.applyMaterials(shape);fitSharedTextures(bank,root,{rim,0});
            const double took=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-began).count();for(auto was=slowest.load();took>was&&!slowest.compare_exchange_weak(was,took););
            check(bank.ownSize()==own&&bank.size()>own,name+": pictures");check(shape.chunks.size()==stock.chunks.size()+1,name+": one more chunk");
            const auto& placed=dressed.pose({}).instances;check(placed.size()==standard.size(),name+": same parts");unsigned wheels=0;
            for(std::size_t i=0;i<placed.size();++i){check(placed[i].transform==standard[i].transform,name+": same places");
                if(placed[i].chunk==stock.chunks.size())++wheels;else check(placed[i].chunk==standard[i].chunk,name+": other parts changed");}
            check(wheels==4,name+": four wheels");
            const auto extent=[&](const NativeModelChunk& c){std::array<float,2> s{};for(const auto& b:c.batches)for(const auto& v:b.vertices){s[0]=std::max(s[0],std::hypot(v.position.y,v.position.z));s[1]=std::max(s[1],std::abs(v.position.x));check(std::isfinite(v.normal.x+v.normal.y+v.normal.z),name+": normal");}return s;};
            std::array<float,2> usual{};for(unsigned v=0;v<7;++v){auto q=driver(car);if(ownRimDesigns[car][v]==255)continue;setOwnRim(q,v);const auto look=originalPlayerAppearanceConfig(q);
                const auto c=OriginalCarMaterialRebuild::load(root/"data/original_models"/folder/"material_layout.bin",car).semanticChunks()[52+((look.word>>22)&7)];const auto s=extent(stock.chunks.at(std::size_t(c)));usual={std::max(usual[0],s[0]),std::max(usual[1],s[1])};if(rim>1)break;}
            const auto s=extent(shape.chunks.back());
            check(s[0]>.26f&&s[0]<.331f&&(rim>1||std::abs(s[0]/usual[0]-1)<.06f)&&s[1]<usual[1]*1.12f,name+": size "+std::to_string(s[0])+" "+std::to_string(s[1]));
            for(const auto& b:shape.chunks.back().batches)check(b.material[9]==0xffffffffu||(b.material[9]>=own&&b.material[9]<bank.size()),name+": picture number");
        }
        fitSharedTextures(bank,root,{});check(bank.size()==own,"Pictures given back");
    }}catch(const std::exception& e){std::lock_guard hold(lock);failure=e.what();next=35;}});
    for(auto& t:crew)t.join();if(!failure.empty())throw std::runtime_error(failure);
    for(unsigned car:{0u,10u,29u})for(unsigned rim:{0u,1u,60u,designs}){ // The shop's own picture of the car after a race.
        auto p=driver(car);if(rim)setSharedRim(p,rim);OriginalTuningPreviewPresentation shop;shop.load(root,p);
        check(shop.appearance().sharedRim==rim,"Shop car");shop.mesh();check((shop.carTextures().size()>shop.carTextures().ownSize())==(rim>0),"Shop pictures");
    }
    // Spoilers: saves, recordings, the shop, and every fit on every car.
    const unsigned wings=unsigned(sharedSpoilerSources.size());std::array<bool,35> tried{};unsigned fits=0;
    for(unsigned car=0;car<35;++car){
        const std::string folder(originalCarFolders[car]);const auto model=NativeModel::load(root/"data/original_models"/folder/(folder+".idasmesh"));
        auto bank=NativeTextureBank::load(root/"data/original_assets/cars"/folder/"textures/textures.idastex");const auto own=bank.size();
        const auto standard=CarPresentation::loadPlayerProfile(root,driver(car)).pose({}).instances;const auto slots=OriginalCarMaterialRebuild::load(root/"data/original_models"/folder/"material_layout.bin",car).semanticChunks();
        for(unsigned one=0;one<256;++one){auto p=driver(car);p.setByte(168,std::uint8_t(one));check(sharedSpoiler(p)==(sharedSpoilerFits(car,one)?one:0),"Any byte is safe");originalPlayerAppearanceConfig(p);}
        for(unsigned one=1;one<=wings;++one){
            const auto name="car "+std::to_string(car)+" spoiler "+std::to_string(one);auto p=driver(car);setOwnSpoiler(p,2);
            if(!sharedSpoilerFits(car,one)){setSharedSpoiler(p,one);check(!sharedSpoiler(p),name+": refused");continue;}
            ++fits;check(!sharedSpoiler(p),name+": own first");setSharedRim(p,7);setSharedSpoiler(p,one);check(sharedSpoiler(p)==one&&sharedRim(p)==7&&!p.byte(161),name+": saved");
            auto kept=makeOriginalFreshBattleProfile();for(auto offset:{152u,156u,160u,164u})kept.setu(offset,recordedProfileWord(p,offset));kept.setu(16,car);kept.setByte(168,3);restoreRecordedProfile(kept);
            check(sharedSpoiler(kept)==one&&sharedRim(kept)==7&&kept.u(152)==p.u(152),name+": recorded");
            auto dressed=CarPresentation::loadPlayerProfile(root,p);auto shape=model;dressed.applyMaterials(shape);fitSharedTextures(bank,root,sharedParts(p));
            const auto& placed=dressed.pose({}).instances;unsigned seen=0;for(const auto& i:placed){check(i.chunk<shape.chunks.size(),name+": chunk");seen+=i.chunk==shape.chunks.size()-1;check(car<3||slots[40]<0||i.chunk!=std::uint32_t(slots[40]),name+": the standard one is gone");}
            check(seen==1,name+": one spoiler");float low=9,high=-9,wide=0,back=9;
            for(const auto& b:shape.chunks.back().batches){check(b.material[9]==0xffffffffu||b.material[9]<bank.size(),name+": picture number");
                for(const auto& v:b.vertices){low=std::min(low,v.position.y);high=std::max(high,v.position.y);wide=std::max(wide,std::abs(v.position.x));back=std::min(back,v.position.z);}}
            check(low>.3f&&high<1.25f&&high-low>.05f&&wide<.95f&&back>-2.6f,name+": place "+std::to_string(low)+" "+std::to_string(high)+" "+std::to_string(back));
            if(!tried[car]){tried[car]=true;OriginalTuningPreviewPresentation shop;shop.load(root,p);check(shop.appearance().sharedSpoiler==one&&shop.appearance().sharedRim==7,name+": shop");shop.mesh();}
        }
        fitSharedTextures(bank,root,{});check(bank.size()==own,"Pictures given back");
        const auto& optional=data.car(car).optional;
        for(unsigned i=0;i<optional.size();++i)if(optional[i].words[1]==5&&tried[car]){unsigned one=1;while(!sharedSpoilerFits(car,one))++one;
            auto p=driver(car);setSharedSpoiler(p,one);p.setByte(154,std::uint8_t(i));auto look=originalPlayerAppearanceConfig(p);
            for(const auto& c:applyOriginalTuningCommand(p,data,5).carCalls)if(c.address!=0x0c029040)applyOriginalCarAppearanceCall(look,c.address,c.argument5,c.argument6);check(!look.sharedSpoiler,"Trying its own on");
            for(const auto& c:applyOriginalTuningCommand(p,data,6).carCalls)if(c.address!=0x0c029040)applyOriginalCarAppearanceCall(look,c.address,c.argument5,c.argument6);check(look.sharedSpoiler==one,"And the borrowed one back");
            applyOriginalTuningCommand(p,data,3);check(!sharedSpoiler(p)&&!p.byte(168)&&p.byte(161)==optional[i].words[0],"Buying its own");}
    }
    std::cout<<"shared spoilers: "<<wings<<" designs, "<<fits<<" fits\n";
    std::cout<<"shared rims: "<<checks<<" checks, "<<designs<<" designs on 35 cars, slowest change "<<slowest<<" ms\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAILED: "<<e.what()<<"\n";return 1;}
