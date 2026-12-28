// garage_tests <asset root with data/ and garage/> <new scratch folder>
#include "frontend.h"
#include "local_driver_profiles.h"
#include "local_driver_setup.h"
#include "local_save_slots.h"
#include "original_result_tuning_visit.h"
#include "original_tuning_ui.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace idas3;using namespace idas3::original;namespace fs=std::filesystem;
static unsigned checks=0;
static void check(bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);}
int main(int argc,char** argv)try{
    if(argc!=3)throw std::invalid_argument("garage_tests ROOT NEW-FOLDER");
    const fs::path root=argv[1],work=argv[2];check(!fs::exists(work),"The scratch folder must be new");
    {   // Deleting one car: files are kept aside, neighbours are untouched.
        LocalSaveSlots slots(work/"saves");LocalSaveSlots::Slot file;file.used=true;file.car=0;check(slots.write(0,file),"write");
        const LocalDriverProfiles store(slots.profileDirectory(0));const LocalDriverSetup setup(slots.profileDirectory(0));
        for(unsigned car:{0u,1u,10u}){auto p=store.load(car).profile;p.setu(72,1000+car);check(store.save(car,p)&&store.save(car,p)&&setup.markComplete(car),"seed car");}
        check(!slots.removeCar(0,0),"The current car must stay");check(!slots.removeCar(0,7),"A car that is not there");
        check(!slots.removeCar(0,35)&&!slots.removeCar(1,1)&&!slots.removeCar(9,1),"Bad slot or car");
        check(slots.removeCar(0,1),"Delete car 1");
        check(store.load(1).origin==LocalDriverProfiles::Origin::Fresh&&setup.load(1).status!=LocalDriverSetup::Status::Complete,"Car 1 must be gone");
        check(store.load(0).profile.u(72)==1000&&store.load(10).profile.u(72)==1010&&setup.load(10).status==LocalDriverSetup::Status::Complete,"Neighbours changed");
        fs::path kept;for(const auto& e:fs::directory_iterator(work/"saves/slot_1/deleted_cars"))kept=e.path();
        check(LocalDriverProfiles(kept).load(1).profile.u(72)==1001,"The deleted car must be recoverable");
        check(slots.erase(0),"A save with deleted cars can still be erased");
    }
    const auto data=OriginalTuningData::load(root);unsigned upgrades=0,parts=0;
    const auto run=[&](OriginalBattleProfile& p,OriginalGarageTuning kind){ // Accept everything offered.
        std::vector<std::uint8_t> offers;std::uint32_t seed=1;unsigned fitted=0;
        for(int visits=0;visits<400;++visits){
            OriginalResultTuningVisit v;const auto before=p.u(72);
            beginOriginalResultTuningVisit(v,p,data,seed,{0,before,false},&offers,kind);
            check(p.u(72)==before,"Opening the shop changed the points");
            if(v.tuning.kind==OriginalTuningChildKind::none)return fitted;
            check((v.tuning.kind==OriginalTuningChildKind::optionalPart)==(kind==OriginalGarageTuning::Exterior),"Wrong kind of part");
            for(int i=0;i<4000&&!v.animation.complete;++i){
                const auto was=p.u(72);const auto f=advanceOriginalResultTuningVisit(v,p,data,{i%20==0,0.f});
                check(was-p.u(72)==f.mutation.pointsSpent,"Points and price differ");if(f.mutation.profileChanged)++fitted;
            }
            check(v.animation.complete,"The visit never ended");
        }
        throw std::runtime_error("The visits never ended");
    };
    for(unsigned car=0;car<35;++car){
        auto fresh=makeOriginalFreshBattleProfile();fresh.setu(16,car);fresh.setu(1180,1);
        auto poor=fresh;check(run(poor,OriginalGarageTuning::TuneUp)==0&&run(poor,OriginalGarageTuning::Exterior)==0,"Nothing is free");
        auto p=fresh;p.setu(72,999999);
        check(run(p,OriginalGarageTuning::Exterior)==0,"Exterior must wait for the first tune ups");
        upgrades+=run(p,OriginalGarageTuning::TuneUp);
        check((p.u(1180)&0xc00)==0xc00&&p.u(72)==999999,"Tune Up must finish the car without spending");
        const auto wallet=p.u(72);const auto n=run(p,OriginalGarageTuning::Exterior);parts+=n;
        check(data.car(car).optional.empty()?n==0:(n>0&&p.u(72)<wallet),"Exterior parts must cost points");
    }
    Frontend f;f.initialize(root,false);
    check(f.garageAvailable(),"garage.idastex is missing or does not match");
    {   // Japanese follows the custom menu language and leaves English as it was.
        const auto japanese=[](const std::string& s){for(unsigned char c:s)if(c>=0xe3)return true;return false;};
        check(!f.garageJapanese()&&f.garageWords("STICKER")=="STICKER","English by default");
        setCustomMenuLanguage(2);check(!f.garageJapanese(),"There is no Chinese garage");
        setCustomMenuLanguage(1);check(f.garageJapanese(),"garage-ja.idastex or its font is missing");
        for(const char* s:{"You need 120 more points.","It costs 300 of your 9000 points.","The next part comes at *500 POINTS*.","The cheapest part costs *700 POINTS*.",
            "*This part is already fitted.*","*FITTED NOW*","*CHOSEN NOW*","PRICE  *450*","PRICE  *FREE*","YOUR POINTS  *12*","CAR 2 / 11","AE86 was deleted.","NO STICKER is now fitted."}){
            const auto t=f.garageWords(s);check(t!=s&&japanese(t)&&t.find('%')==std::string::npos,s);check(f.garageWords(t)==t,"Translated once only");}
        const auto cost=f.garageWords("It costs 300 of your 9000 points.");check(cost.find("9000")<cost.find("300 "),"The numbers changed places");
        check(f.garageWords("YOUR POINTS  *12*").find("*12*")!=std::string::npos&&f.garageWords("CAR 2 / 11").find("2 / 11")!=std::string::npos,"Numbers kept");
        for(const char* s:{"TRUENO GT-APEX (AE86)","C-WEST","","*","**"})check(f.garageWords(s)==s,"Names stay as they are");
        using P=Frontend::GaragePage;const auto was=f.stage;f.stage=FrontendStage::Garage;f.garageCars={0,5};
        f.garageParts[0].push_back({});f.garageParts[0][0].name="HOOD";f.garageParts[0][0].price=100;f.garageKind=0,f.garagePart=0;
        for(P page:{P::Menu,P::Select,P::Tuning,P::Parts,P::Delete}){
            f.garagePage=page;setCustomMenuLanguage(0);const auto english=f.paint(640,480);setCustomMenuLanguage(1);const auto other=f.paint(640,480);
            setCustomMenuLanguage(0);check(english!=other&&f.paint(640,480)==english,"The page follows the language and back");}
        f.garagePage=P::PartConfirm;const auto question=f.paintGarageQuestion();setCustomMenuLanguage(1);check(f.paintGarageQuestion()!=question,"The question follows the language");
        f.paintGarageQuestion();const auto asked=f.paintGarageQuestion();setCustomMenuLanguage(0);
        // The Japanese disc makes the added pages Japanese whatever the custom menus say.
        for(int custom:{0,2}){setOriginalUiLanguage(1);setCustomMenuLanguage(custom);check(f.garageJapanese()&&f.storyJapanese()&&f.paintGarageQuestion()==asked,"The disc's language leads");}
        f.stage=FrontendStage::SaveSelect;const auto discSaves=f.paint(640,480);setOriginalUiLanguage(0);setCustomMenuLanguage(1);check(f.paint(640,480)==discSaves,"Saves as in Japanese menus");
        setCustomMenuLanguage(0);check(!f.garageJapanese()&&!f.storyJapanese()&&f.paint(640,480)!=discSaves,"English again");
        f.garageParts[0].clear();f.garageCars.clear();f.garagePage=P::Menu;f.stage=was;f.garageKind=-1;
    }
    using Page=Frontend::GaragePage;using Request=Frontend::GarageRequest;
    const auto song=[&]{int cue=-1;for(const auto& c:f.takeSelectionMusicCommands())if(c.operation==OriginalSelectionMusicOperation::Load)cue=int(c.cue);return cue;};
    f.stage=FrontendStage::SaveSelect;f.advance(2);const int saveSong=song();
    f.stage=FrontendStage::Mode;f.advance(2);const int modeSong=song();check(saveSong>=0&&modeSong>=0&&saveSong!=modeSong,"Two songs");check(!f.openGarage(),"Closed without a save");
    f.garageOffered=true;f.advance(0);f.advance(2);check(f.openGarage()&&!f.openGarage(),"Opens once");f.advance(3);check(f.stage==FrontendStage::Garage,"Open");f.advance(1);check(song()==saveSong,"The garage plays the save screen's song");
    const auto back=[&]{f.back();f.advance(1);};
    f.garageCurrent=0;f.garageCars={0,5,9};
    const auto ok=[&]{f.confirm();f.advance(1);};const auto page=[&](int item){while(f.garagePage!=Page::Menu)back();while(f.garageItem!=item)f.change(1);ok();};
    page(1);check(f.garagePage==Page::Select&&f.garageShownCar()==0,"Select opens on the current car");
    f.change(-1);check(f.garageShownCar()==9,"Wraps");f.change(1);check(f.garageShownCar()==0,"Wraps on");
    f.change(1);{   // Color, then the arcade's gear screen. Nothing changes until both are chosen.
        f.car=5;const auto paint=f.battleProfile.u(64);
        f.changeColor(-1);check(f.selectedColor()==(paint+92)%93&&f.garageShownCar()==5,"Down paints the shown car");
        f.changeColor(1);check(f.selectedColor()==paint,"Up paints it back");for(int i=0;i<4;++i)f.changeColor(1);
        const auto chosen=f.selectedColor();check(chosen==(paint+4)%93&&f.battleProfile.u(64)==paint,"The color is only shown");
        f.paint(640,480);const auto gears=[&]{f.confirm();for(int i=0;i<23;++i)f.advance(1./60);check(f.screenFadeArgb()>>24==255,"Black before the gears");f.advance(1./60);
            check(f.takeGarageRequest()==Request::SelectCar&&f.takeGarageRequest()==Request::None,"One request");
            f.selectGarageTransmission();check(f.stage==FrontendStage::Transmission&&f.garageTransmissionOpen()&&f.screenFadeArgb()>>24==255,"The gears fade in from black");
            f.advance(2);check(f.inputReady()&&f.selectedColor()==chosen,"The gears keep the new color");};
        gears();f.back();check(f.garageTransmissionOpen(),"Back fades first");f.advance(1);
        check(f.stage==FrontendStage::Garage&&f.garagePage==Page::Select&&f.garageShownCar()==5&&f.selectedColor()==chosen&&f.battleProfile.u(64)==paint&&!f.takeDriverProfileCommit()&&f.takeGarageRequest()==Request::None,"Back keeps the car and color, and saves nothing");
        gears();const auto gear=f.battleProfile.u(68);f.change(1);f.confirm();for(int i=0;i<600&&f.stage==FrontendStage::Transmission;++i)f.advance(1./60);
        check(f.stage==FrontendStage::Garage&&f.battleProfile.u(64)==chosen&&f.battleProfile.u(68)!=gear&&f.takeDriverProfileCommit(),"Both are saved");
        check(f.takeGarageRequest()==Request::CarChosen&&f.takeGarageRequest()==Request::None,"The host is told once");f.advance(1);
        f.changeColor(1);check(f.selectedColor()!=chosen,"Paint again");f.change(1);f.change(-1);check(f.selectedColor()==chosen,"Another car drops an unsaved color");
    }
    page(0);ok();check(f.takeGarageRequest()==Request::TuneUp,"Tune Up");f.change(1);
    { // Exterior: six kinds of part, with the ones this car lacks greyed out.
        using Part=Frontend::GaragePart;
        const auto part=[](unsigned index,unsigned slot,unsigned value,unsigned price,bool fitted){Part p;p.index=index;p.slot=slot;p.value=value;p.price=price;p.fitted=fitted;p.name="PART";return p;};
        for(auto& list:f.garageParts)list.clear();
        f.confirm();for(int i=0;i<23;++i)f.advance(1./60);check(f.garagePage==Page::Tuning&&f.screenFadeArgb()>>24==255,"Tuning fades out");
        f.advance(1./60);check(f.garagePage==Page::Parts&&!f.garageShownPart()&&f.screenFadeArgb()>>24>200,"Opens from black even when every kind is grey");f.advance(1);check(!f.screenFadeArgb(),"And is lit");
        f.change(1);f.changeColor(1);f.changeColor(-1);ok();check(f.garagePage==Page::Parts&&f.garageKind==-1&&!f.garageNote.empty()&&f.takeGarageRequest()==Request::None,"A car without parts sells nothing");
        f.paint(640,480);back();check(f.garagePage==Page::Tuning&&f.garageExterior,"Back to Tuning, still on Exterior");
        f.garageParts[2]={part(0,5,1,60000,false),part(1,5,2,60000,true),part(2,5,3,60000,false)};f.garageParts[4]={part(3,7,1,15000,false)};
        f.garageBalance=20000;f.garagePartsOpen=false;
        ok();check(f.garageKind==2&&f.garagePart==1&&f.garageShownPart()->fitted,"Opens on the first real kind and the part being worn");
        ok();check(f.garagePage==Page::Parts&&!f.garageNote.empty(),"A fitted part is not sold twice");
        f.change(1);check(f.garageKind==4&&f.garagePart==0&&f.garageNote.empty(),"Grey kinds are stepped over");
        f.change(1);check(f.garageKind==2,"Round past the grey ends");f.change(-1);check(f.garageKind==4,"And back");
        ok();check(f.garagePage==Page::Parts&&!f.garageNote.empty(),"Not sold before the first tune ups");f.garagePartsOpen=true;
        f.change(1);f.changeColor(-1);check(f.garagePart==2,"Down is the next part");f.changeColor(-1);check(f.garagePart==0,"Parts wrap");f.changeColor(1);check(f.garagePart==2,"Up is the one before");
        ok();check(f.garagePage==Page::Parts&&!f.garageNote.empty()&&f.takeGarageRequest()==Request::None,"Too dear");
        f.change(1);ok();check(f.garagePage==Page::PartConfirm&&!f.garageYes&&f.garageShownPart()->index==3,"Asks, on No");
        ok();check(f.garagePage==Page::Parts&&f.garageKind==4&&f.takeGarageRequest()==Request::None,"No buys nothing");
        ok();f.back();check(f.garagePage==Page::Parts&&f.takeGarageRequest()==Request::None,"Back buys nothing");
        ok();f.change(1);ok();check(f.takeGarageRequest()==Request::BuyPart&&f.takeGarageRequest()==Request::None&&f.garageShownPart()->index==3,"Yes asks once, for the shown part");
        // Every car's real parts belong to a kind, and their badges can be drawn.
        for(unsigned car=0;car<35;++car)for(const auto& row:data.car(car).optional){
            const auto slot=row.words[1];check(slot==1||slot==2||slot==5||slot==6||slot==7||slot==9,"A part without a kind");check(row.words[3]>0,"A free part");
            f.garageParts[4][0].index=car*64+row.words[2];f.garageParts[4][0].logo=row.words[2]<=41?int(row.words[2])+8:-1;f.garageParts[4][0].type=OriginalTuningUi::extraPicture(row.words[5]);f.paint(640,480);
        }
        // Free choices are not asked about.
        f.garageParts[4]={part(3,7,1,0,false)};f.garageBalance=0;f.openGaragePage(Page::Tuning);f.openGaragePage(Page::Parts);f.change(-1);while(f.garageKind!=4)f.change(1);
        ok();check(f.garagePage==Page::Parts&&f.takeGarageRequest()==Request::BuyPart,"Free is done at once");
        back();
    }
    for(unsigned car=0;car<35;++car){ // A sticker taken off is never offered again; everything else still is.
        const auto& optional=data.car(car).optional;unsigned stickers=0;for(const auto& row:optional)stickers+=row.words[1]==9;
        auto p=makeOriginalFreshBattleProfile();p.setu(16,car);p.setu(1180,0xc03);p.setu(72,900000);p.setByte(164,75);
        const auto offers=[&](OriginalBattleProfile base,unsigned slot){
            unsigned found=0;for(std::uint32_t seed=1;seed<400;++seed){auto q=base;q.setByte(155,2);auto rng=seed*7919;
                const auto setup=prepareOriginalResultTuning(q,data,rng);
                if(setup.kind==OriginalTuningChildKind::optionalPart&&optional.at(q.byte(154)).words[1]==slot)++found;}
            return found;};
        check(!stickerDeclined(p)&&(offers(p,9)>0)==(stickers>0),"Races offer a missing sticker");
        const auto wheels=offers(p,7);removeSticker(p);
        check(stickerDeclined(p)&&!ownedSticker(p)&&!offers(p,9),"Declined without owning one");check((offers(p,7)>0)==(wheels>0),"Other parts are still offered");
        std::vector<std::uint8_t> seen;OriginalBattleProfile full=p;std::uint32_t rng=1;
        for(unsigned i=0;i<optional.size()+2;++i){OriginalResultTuningVisit v;beginOriginalResultTuningVisit(v,full,data,rng,{0,full.u(72),false},&seen);
            check(v.tuning.kind==OriginalTuningChildKind::none||optional.at(full.byte(154)).words[1]!=9,"Full Tune leaves it out too");}
        for(std::uint8_t worn:{std::uint8_t(1),std::uint8_t(3)}){
            p.setByte(165,worn);check(!stickerDeclined(p)&&ownedSticker(p)==worn,"A new sticker counts");
            removeSticker(p);check(!p.byte(165)&&ownedSticker(p)==worn&&!offers(p,9),"Off, and remembered");removeSticker(p);check(ownedSticker(p)==worn,"Twice changes nothing");
            restoreSticker(p);check(p.byte(165)==worn&&!p.byte(167),"Back on");
        }
    }
    page(3);while(f.garageShownCar()!=0)f.change(1);ok();check(f.garagePage==Page::Delete&&!f.garageNote.empty(),"The current car is refused");
    f.change(1);ok();check(f.garagePage==Page::Confirm&&!f.garageYes,"Opens on No");
    ok();check(f.garagePage==Page::Delete&&f.takeGarageRequest()==Request::None,"No deletes nothing");
    ok();f.back();check(f.garagePage==Page::Delete&&f.takeGarageRequest()==Request::None,"Back deletes nothing");
    ok();f.change(1);f.confirm();f.back();f.advance(1);check(f.takeGarageRequest()==Request::DeleteCar&&f.garageShownCar()==5,"Yes asks once");
    for(int size:{640,1440})for(int p=0;p<7;++p){f.openGaragePage(Page(p));f.paint(size,size*3/4);if(p==4||p==6)f.paintGarageQuestion();}
    f.openGaragePage(Page::Menu);f.back();check(f.stage==FrontendStage::Garage&&f.screenFadeArgb(),"Fades before leaving");f.advance(1);
    check(f.stage==FrontendStage::Mode&&f.garageTile,"Back to the mode screen, on the Garage tile");f.takeSelectionMusicCommands();f.advance(2);
    using Mode=OriginalGameMode;const bool story=f.storyAvailable(); // The Story tile follows Garage when its files are there.
    if(story){
        f.change(1);check(f.garageTile&&f.storyTile,"Story is below Garage");f.paint(640,480);f.confirm();for(int i=0;i<136;++i)f.advance(1./60);
        check(f.stage==FrontendStage::Story,"The tile opens the story");f.advance(1);f.storyCleared=0;f.storyChosen=1;f.confirm();f.advance(1);
        check(f.storyRequest<0&&!f.storyNote[0].empty(),"A locked stage is refused");f.change(-1);check(f.storyChosen==0,"Up to the first stage");
        for(int size:{640,1440})f.paint(size,size*3/4);
        f.confirm();f.advance(1);check(f.storyRequest==0,"An open stage is asked for");f.storyRequest=-1;
        f.back();f.advance(1);check(f.stage==FrontendStage::Mode&&f.storyTile,"Back on the Story tile");f.takeSelectionMusicCommands();f.advance(2);
    }
    const bool more=f.moreAvailable(); // Then the four-pass run and the replays, when their art is there.
    check(more||!std::getenv("NEED_MORE"),"Four Passes and Replays need no story");check(story==!std::getenv("NO_STORY"),"The story is there only with its files");
    if(more){
        const auto both=[&](const char* name){ // Each page in both languages; MORE_PICTURES keeps them to look at.
            const auto english=f.paint(640,480);setCustomMenuLanguage(1);const auto japanese=f.paint(640,480);check(english!=japanese,"The page is not translated");
            if(const char* folder=std::getenv("MORE_PICTURES")){std::ofstream(std::filesystem::path(folder)/(std::string(name)+"-en.raw"),std::ios::binary).write(reinterpret_cast<const char*>(english.data()),std::streamsize(english.size()*4));std::ofstream file(std::filesystem::path(folder)/(std::string(name)+".raw"),std::ios::binary);file.write(reinterpret_cast<const char*>(japanese.data()),std::streamsize(japanese.size()*4));}
            setCustomMenuLanguage(0);f.paint(640,480);
        };
        const auto enter=[&]{f.confirm();for(int i=0;i<136;++i){f.advance(1./60);f.paint(640,480);}f.advance(1);};
        const auto settle=[&]{for(int i=0;i<20;++i)f.advance(1./60);};
        // Four Passes is a place in Time Attack's course selector, after the arcade's nine roads.
        f.change(-1);f.passOffered=true;f.gameMode=Mode::TimeAttack;f.stage=FrontendStage::Course;f.course=0;settle();
        check(f.courseChoices()==std::vector<int>{0,1,2,3,5,8,4,6,7,Frontend::passTab},"Four Passes follows the nine roads");
        const auto roads=f.paint(640,480);f.change(-1);settle();check(f.passTile&&f.course==0,"Left of the first road");both("course");check(f.paint(640,480)!=roads,"Its own preview");
        f.change(1);settle();check(!f.passTile&&f.course==0,"Back on the first road");f.change(-1);settle();f.change(-1);check(!f.passTile&&f.course==7,"The ninth road before it");f.change(1);settle();check(f.passTile&&f.course==7,"Right of the ninth");enter();
        check(f.stage==FrontendStage::Passes,"The tile opens the four-pass page");f.passChosen=0;f.change(1);check(f.passChosen==1,"Down to Expert");f.passBoards[1]={{4123456,0},{4177208,5},{4300000,33}};both("passes");
        f.confirm();f.advance(1);check(f.passRequest==1,"The run is asked for");f.passRequest=-1;f.change(1);check(f.passChosen==0,"Two runs");
        f.back();f.advance(1);check(f.stage==FrontendStage::Course&&f.passTile,"Back on its place in the selector");settle();check(!(f.screenFadeArgb()>>24),"The selector is lit again");both("course2");
        f.gameMode=Mode::BuntaChallenge;check(f.courseChoices().size()==8,"Only in Time Attack");f.gameMode=Mode::TimeAttack;
        f.garageOffered=false;{const auto before=f.paint(640,480);for(int i=0;i<90;++i){f.advance(1./60);f.paint(640,480);}check(f.passTile&&f.paint(640,480)==before,"The music list does not move it");}f.garageOffered=true;
        f.passOffered=false;check(f.courseChoices().size()==9,"Not without a save");f.passOffered=true;
        f.change(1);settle();f.confirm();for(int i=0;i<40;++i)f.advance(1./60);check(f.stage==FrontendStage::Route&&f.course==0,"A road still leads to its route");
        f.stage=story?FrontendStage::Story:FrontendStage::Garage;f.openGaragePage(Page::Menu);f.advance(1);f.back();f.advance(1);check(f.stage==FrontendStage::Mode&&f.garageTile&&f.storyTile==story,"On the tile before it");f.advance(2);
        f.change(1);check(f.garageTile&&!f.storyTile&&f.moreTile==1,"Replay is last");both("tile2");enter();
        check(f.stage==FrontendStage::Replays,"The tile opens the replays");f.replayRows.clear();f.replayChosen=0;both("replay0");f.confirm();f.advance(1);check(f.replayRequest<0,"Nothing to open");
        for(int i=0;i<6;++i){Frontend::ReplayRow row;row.path="r"+std::to_string(i);row.condition=i*6+(i&1);row.car=i;row.ticks=1000000u+unsigned(i);row.player="CHRIS";row.date="2026-01-02 03:04";row.mode=i%3;row.night=i&1;if(i%3){row.opponent="RIVAL";row.opponentCar=20;}f.replayRows.push_back(row);}
        f.change(-1);check(f.replayChosen==5,"The list wraps");both("replay1");f.confirm();f.advance(1);check(f.replayRequest==5&&f.stage==FrontendStage::Replays,"The replay is asked for, on its page");f.replayRequest=-1;
        f.back();f.advance(1);check(f.stage==FrontendStage::Mode&&f.moreTile==1,"Back on the Replay tile");f.takeSelectionMusicCommands();f.advance(2);
    }
    f.change(1);check(!f.garageTile&&!f.moreTile&&f.gameMode==Mode::LegendOfTheStreets,"Wraps to Legend");
    if(more){f.change(-1);check(f.moreTile==1,"Wraps to Replay");}
    if(story){f.change(-1);check(f.storyTile,"Wraps to Story");}
    f.change(-1);check(f.garageTile,"Wraps to Garage");f.change(-1);check(!f.garageTile&&f.gameMode==Mode::BuntaChallenge,"Up to Bunta");
    f.change(1);for(int i=0;i<60;++i)f.advance(1);check(f.stage==FrontendStage::Mode&&f.garageTile,"The countdown never chooses for the garage tile");
    const auto rows=[&](int from,int to){const auto& p=f.paint(640,480);unsigned most=0;for(int y=from;y<to;++y)for(int x=0;x<590;++x)for(int s:{0,8,16})most=std::max(most,p[std::size_t(y)*640+x]>>s&255u);return most;};
    check(rows(100,270)>60,"The other modes wait dimly");f.confirm();for(int i=0;i<62;++i){f.advance(1./60);f.paint(640,480);}
    check(f.stage==FrontendStage::Mode&&rows(100,270)<12&&rows(280,370)==255&&!(f.screenFadeArgb()>>24),"The others are black halfway, as for the arcade's modes");
    for(int i=62;i<135;++i){f.advance(1./60);f.paint(640,480);}check(f.stage==FrontendStage::Mode&&f.screenFadeArgb()>>24==255,"Black before the garage");
    f.advance(1./60);check(f.stage==FrontendStage::Garage,"The tile opens the garage");
    f.back();f.advance(1);f.advance(2);f.garageOffered=false;f.advance(.1);check(!f.garageTile,"No tile without a save");
    for(int i=0;i<4;++i){f.change(1);check(!f.garageTile,"Three modes without a save");}f.garageOffered=true;
    f.garageNewCar=f.changingSavedCar=true;f.stage=FrontendStage::Make;f.advance(2);f.back();
    check(f.stage==FrontendStage::Garage&&!f.changingSavedCar&&!f.garageNewCar,"New Car returns to the garage");
    std::cout<<"PASS "<<checks<<" garage checks; "<<upgrades<<" tune ups and "<<parts<<" exterior parts over 35 cars\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL after "<<checks<<": "<<e.what()<<'\n';return 1;}
