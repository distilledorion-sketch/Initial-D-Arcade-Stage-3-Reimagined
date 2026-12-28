// 0FB0C0 paints snow only on snowy Akina, over the pictures and under the text.
#include "original_rival_dialog_scene.h"
#include "original_battle_profile.h"
#include <iostream>
#include <stdexcept>
using namespace idas3::original;
int main(int argc,char** argv)try{
    if(argc!=2)throw std::runtime_error("Supply the project root");
    const auto check=[](bool ok,const char* why){if(!ok)throw std::runtime_error(why);};
    for(const unsigned enemy:{0u,17u}){ // Myogi by day, and Miki on snowy Akina
        auto profile=makeOriginalFreshBattleProfile();selectOriginalRival(profile,enemy);
        const bool snowy=profile.u(4)==8;check(snowy==(enemy==17),"Unexpected course for the rival");
        OriginalRivalDialogScene scene;scene.load(argv[1]);
        OriginalRivalDialogSetup setup;setup.enemy=enemy;setup.weather=snowy;setup.playerName=originalRivalDialogPlayerName(profile);
        std::uint32_t seed=1234;scene.beginWithSharedRandom(profile,setup,seed);
        std::vector<std::uint32_t> before(640*480);unsigned moved=0;
        for(unsigned tick=0;tick<200;++tick){
            scene.stepWithSharedRandom(profile,seed);if(tick<150||tick%25)continue;
            const auto paint=[&]{std::vector<std::uint32_t> out(640*480,0xff000000u);scene.paint(out,640,480);return out;};
            const auto shown=paint();auto& particles=scene.state().particles;const auto saved=particles;
            check(shown==paint(),"Painting moved the flakes");
            particles.showSnow=particles.showSpectators=false;const auto clear=paint();particles=saved;
            unsigned flakes=0,below=0;for(unsigned i=0;i<shown.size();++i)if(shown[i]!=clear[i]){++flakes;below+=i>=640*425;}
            check(snowy?flakes>300:flakes==0,"Snow missing, or falling on a dry course");
            check(!below,"Snow covers the text");moved+=shown!=before;before=shown;
        }
        check(!snowy||moved==2,"Snow does not fall");
    }
    std::cout<<"PASS rival talk weather\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
