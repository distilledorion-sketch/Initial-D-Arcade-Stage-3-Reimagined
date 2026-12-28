// story_tests STORY_FOLDER EMPTY_FOLDER: the converted chapter loads, every
// scene plays to its end with and without a voice, and the water meter follows
// the PS2 game's rule.
#include "scene_skip_gate.h"
#include "story.h"
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace idas3;
namespace {
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
int play(StoryScene& scene,double voiceLength){
    int frames=0;std::vector<std::uint32_t> canvas(640*480);const MenuFont none;
    for(;!scene.finished()&&frames<60*600;++frames){
        const double at=frames/60.;scene.advance(1/60.,at<voiceLength?at:-1.);
        if(frames%97==0)scene.paint(canvas,640,480,frames%2!=0,none,nullptr);
    }
    check(scene.finished(),"A scene never ended");scene.close();return frames;
}
void skipGate(){
    SceneSkipGate gate;gate.begin();
    // Pressed at once and never let go: nothing is skipped.
    for(int i=0;i<300;++i)check(!gate.held(1/60.,true),"A held Start skips");
    check(!gate.held(1/60.,false)&&gate.held(1/60.,true),"A new press after a second does not skip");
    // Tapped again and again through the first second.
    gate.begin();int first=-1;
    for(int i=0;i<200&&first<0;++i)if(gate.held(1/60.,i%6<3))first=i;
    check(first>=59&&first<=70,"The wait is not one second");
    // One long loading frame does not use the second up.
    gate.begin();gate.advance(5);check(!gate.ready(),"Loading used up the wait");
    for(int i=0;i<950;++i)gate.advance(.001);check(gate.ready(),"The wait never ends");
    gate.begin();check(!gate.ready(),"The next scene does not wait");
}
}
int main(int argc,char** argv)try{
    if(argc!=3)throw std::runtime_error("Story folder and empty folder required");
    skipGate();
    const auto chapter=StoryChapter::load(argv[1]);check(!chapter.stages.empty(),"No stages");
    unsigned scenes=0,frames=0;
    for(const auto& stage:chapter.stages){
        for(unsigned i=0;i<2;++i)check(!stage.name[i].empty()&&!stage.goal[i].empty(),"Missing words");
        check(stage.rule!=StoryStage::Rule::Battle||stage.enemy>=0,"A battle needs a rival");
        check(stage.night&&stage.from>=0&&!stage.song.empty(),"A race is not set up like the disc's");
        check(!stage.lines.empty(),"Nobody speaks during a race");
        for(const auto& clip:stage.clips)check(std::filesystem::is_regular_file(chapter.folder/clip.sound),"Missing race line");
        check((!stage.pass6000||stage.lead>0)&&(!stage.lead||stage.enemy>=0),"A pass needs a rival and a lead");
        check(stage.from==0?stage.gap==0:(stage.gap!=0)==(stage.enemy>=0),"A rival needs his distance");
        check((stage.earlyLead>0)==(stage.earlyFrom>0),"An early win needs its place");
        check(stage.faces.empty()||std::filesystem::is_regular_file(chapter.folder/stage.faces),"Missing faces");
        check(stage.enemy<0||!stage.opponentFaces.empty(),"Every rival has the disc's face");
        check(!stage.faces.empty()&&stage.lateFace>=0&&stage.lateFace<6,"Every mission has its faces");
        for(const auto& line:stage.lines)check(line.clip>=0&&line.clip<int(stage.clips.size())&&line.face>=0&&line.face<6,"A line without a voice or face");
        check(stage.manga.sound.empty()||!stage.manga.subtitles.empty()||stage.enemy==30,"Missing subtitles"); // Nobody speaks before the last one.
        {int last=0;for(const auto& s:stage.manga.subtitles){check(s.from>=last&&s.to>s.from&&!s.words.empty(),"Subtitles overlap");last=s.to;}}
        check(stage.manga.sound.empty()||std::filesystem::is_regular_file(chapter.folder/stage.manga.sound),"Missing recording");
        StoryScene scene;scene.begin(chapter,stage.manga);frames+=play(scene,0);scene.begin(chapter,stage.manga);frames+=play(scene,60);scenes+=2;
        scene.begin(chapter,stage.manga);scene.skip();check(play(scene,0)<=StoryScene::fadeFrames+1,"Skip is slow");
        for(const auto& talk:stage.talks)if(talk){
            check(std::filesystem::is_regular_file(chapter.folder/talk->sound),"Missing recording");
            scene.begin(chapter,*talk);frames+=play(scene,0);scene.begin(chapter,*talk);frames+=play(scene,30);scenes+=2;
        }
    }
    const auto hit=[](float kmh){StoryCup cup;cup.step(kmh,false);cup.step(kmh,true);cup.step(kmh,true);return cup.level();};
    check(hit(80)==100&&hit(81)==97.5f&&hit(101)==94.5f&&hit(141)==92.f,"Water spills by the wrong amount");
    StoryCup cup;for(int i=0;i<200;++i)cup.step(150,i%2!=0);
    check(cup.level()==0&&cup.shown()<20&&cup.pulse()>=0,"An empty cup is not empty");
    cup.reset();check(cup.level()==100&&cup.shown()==100&&cup.pulse()==0,"Restart does not refill the cup");
    const std::filesystem::path save=argv[2];std::filesystem::create_directories(save);
    check(loadStoryProgress(save/"nothing").cleared==0,"Progress from nowhere");
    StoryProgress kept;kept.cleared=5;kept.ranks[0]=4;kept.ranks[2]=1;
    check(saveStoryProgress(save,kept)&&loadStoryProgress(save).cleared==5&&loadStoryProgress(save).ranks==kept.ranks,"Progress is not kept");
    {std::ofstream old(save/"story-v1.txt");old<<"cleared 3\n";}
    check(loadStoryProgress(save).cleared==3&&loadStoryProgress(save).ranks==StoryProgress{}.ranks,"An older save is not read");
    { // The four-pass runs: four different arcade roads each, in the driver's own car, against the clock alone.
        std::array<int,8> seen{};
        for(const auto& run:fourPassRuns()){
            check(run.ownCar&&run.rounds.size()==3&&run.enemy<0&&!run.win&&run.song.empty()&&!run.ranks[0]&&!run.ranks[2],"A four-pass run is set up wrongly");
            for(std::size_t i=0;i<4;++i){const auto pass=run.round(i);check(pass.course>=0&&pass.course<8&&pass.ownCar&&!pass.win&&pass.night&&pass.goal[0].find("Pass "+std::to_string(i+1))==0,"A pass is wrong");if(pass.course>=0&&pass.course<8)++seen[std::size_t(pass.course)];}
        }
        for(const int count:seen)check(count==1,"A road is missing from the four-pass runs");
    }
    const auto& water=chapter.stages.at(0);const auto& timed=chapter.stages.at(1);
    check(storyRank(water,69,0)==1&&storyRank(water,70,0)==2&&storyRank(water,90,0)==3&&storyRank(water,100,0)==4,"Water earns the wrong rank");
    check(storyRank(timed,0,201)==1&&storyRank(timed,0,199)==2&&storyRank(timed,0,180)==3&&storyRank(timed,0,170)==4,"Time earns the wrong rank");
    if(chapter.stages.size()>4){ // The passenger: only a fast slide counts, a wall and time take it back, and full stays full.
        check(std::filesystem::is_regular_file(chapter.folder/"alarm.adx"),"Missing meter sound");
        const auto& ride=chapter.stages[4];check(ride.rule==StoryStage::Rule::Thrill&&ride.driver==13&&chapter.stages[7].taped,"The special rules are not set");
        StoryThrill meter;for(int i=0;i<600;++i){meter.step(ride,150,.14f,false);meter.step(ride,99,.4f,false);}
        check(meter.level()==0&&!meter.rising()&&meter.face()==0,"The meter fills without a fast slide");
        for(int i=0;i<120;++i)meter.step(ride,140,.3f,false);
        const float full=meter.level();check(full>25&&full<45&&meter.rising()&&meter.face()==1,"A slide fills the meter wrongly");
        meter.step(ride,140,.3f,true);meter.step(ride,140,.3f,true);check(std::abs(meter.level()-(full-3))<.05f&&!meter.rising(),"A wall costs the wrong amount");
        for(int i=0;i<6000&&meter.level()<100;++i)meter.step(ride,140,.3f,false);
        check(meter.level()==100&&meter.face()==3,"He never faints");meter.step(ride,0,0,true);check(meter.level()==100,"He wakes up again");
        meter.reset();check(meter.level()==0&&meter.shown()==0,"Restart does not empty the meter");
        for(const std::size_t stage:{std::size_t(6),std::size_t(7)}){ // The rival is out: his last words come, and nobody else's after them.
            const auto& lines=chapter.stages[stage].lines;int spoken=0;
            for(int seed=0;seed<20;++seed){
                static StoryRaceTalk talk;talk.reset(lines);StoryRaceTalk::Race race;race.place=3500;race.section=3;race.gap=20;race.kmh=90;race.won=true;int speaking=0;
                for(int tick=0;tick<1200;++tick){const int line=talk.step(lines,race,speaking>0);if(speaking>0)--speaking;if(line>=0){++spoken;speaking=60;}}
            }
            check(spoken>=20,"The rival goes without a word");
        }
    }
    if(chapter.stages.size()>9){ // The second half: two roads with a rival's line of their own, the rain, Natsuki and the engine.
        for(std::size_t stage=0;stage<chapter.stages.size();++stage){
            const auto& s=chapter.stages[stage];const bool own=s.course>=9;
            check(s.rivalLine.empty()!=own&&s.wet==(stage==10||stage==20)&&s.joy==(stage==12)&&(s.hold>0)==(stage==13||stage==15||stage==29)&&(s.blow>0)==(stage==13),"A special rule is on the wrong stage");
            if(!own)continue;
            check(s.rivalLine.size()>300&&s.rivalLine.front()[3]<=30,"The rival does not start from a standstill");
            for(std::size_t i=1;i<s.rivalLine.size();++i){const auto& a=s.rivalLine[i-1];const auto& c=s.rivalLine[i];
                check(std::hypot(a[0]-c[0],a[1]-c[1],a[2]-c[2])<40&&c[3]>10&&c[3]<=150,"The rival's line jumps");}
        }
        const auto& ride=chapter.stages[12];StoryThrill meter;
        for(int i=0;i<600;++i){meter.step(ride,150,.19f,false);meter.step(ride,80,.4f,false);}
        check(meter.level()==0&&meter.face(true)==0,"Natsuki is easily pleased");
        for(int i=0;i<480;++i)meter.step(ride,140,.3f,false);
        const float full=meter.level();check(full>19&&full<21&&meter.face(true)==1,"A slide thrills Natsuki wrongly");
        for(int i=0;i<600;++i)meter.step(ride,60,0,false);
        check(meter.level()==full,"Natsuki's meter falls");
        for(int i=0;i<6000&&meter.level()<100;++i)meter.step(ride,140,.3f,false);
        check(meter.level()==100&&meter.face(true)==3,"Natsuki's meter never fills");
    }
    if(chapter.stages.size()>30){ // The last seventeen: runs, limits, rain on the way, tyres that fade, and whose car it is.
        for(std::size_t stage=0;stage<chapter.stages.size();++stage){
            const auto& s=chapter.stages[stage];
            check(s.rounds.size()==(stage==15?2u:stage==29?1u:0u)&&(s.revLimit>0)==(stage==14||stage==26)&&(s.rainAt>0)==(stage==20)&&(s.fadeAt>0)==(stage==27),"A last rule is on the wrong stage");
            check((s.stay>0)==(stage==16||stage==19||stage==23||stage==26)&&(s.noPassBefore>0)==(stage==20)&&s.noPassBefore==s.rainAt,"He may get past on the wrong stage");
            const bool keisuke=stage==19||stage==20||stage==21||stage==23||stage==25||stage==28;
            if(stage>=14)check(s.driver==(keisuke?8:stage==22?12:stage==26||stage==27||stage>=29?29:13),"The wrong car");
            // The disc's body parts, and its fully tuned sound where the car's step is still the first (002a3770, 00189b00).
            check(s.parts==(stage==12?0x0c80001u:stage==19?0x14d0000u:stage==25||stage==28?0x0490001u:0u)&&s.sticker==(stage!=25&&stage!=28)&&s.raceSound==(stage>=19&&s.tune==1)&&s.rivalParts==(stage==2||stage==3?0x14d0000u:0u),"The disc's parts are not on the car");
        }
        const auto& three=chapter.stages[15].rounds;const auto& two=chapter.stages[29].rounds;
        check(three[0].win&&three[0].stay>0&&three[1].win&&two[0].dark&&two[0].win&&!two[0].downhill&&two[0].from>0,"A second run has lost its rule");
    }
    // Race lines: a wall hit, the start, a pass, no line twice in a row, and the follow-on line.
    {
        StoryRaceTalk talk;StoryRaceTalk::Race race;race.kmh=79;const auto& lines=water.lines;talk.reset(lines);
        for(int i=0;i<200;++i)check(talk.step(lines,race,false)<0,"A line without a reason");
        race.wall=true;check(talk.step(lines,race,false)<0,"A slow touch gets a line");race.wall=false;talk.step(lines,race,false);
        race.kmh=80;race.wall=true;check(talk.step(lines,race,false)>=0&&talk.step(lines,race,true)<0,"A hard hit gets no line");
    }
    {
        const auto& lines=chapter.stages.at(3).lines;int passes=0,lost=0,start=0,follow=0,total=0;
        for(int seed=0;seed<40;++seed){
            static StoryRaceTalk talk;talk.reset(lines);StoryRaceTalk::Race race;race.gap=-60;race.kmh=110;int speaking=0,last=-1;
            for(int tick=1;tick<60*90;++tick){
                race.gap=tick<1500?-60+tick*.036f:tick<2400?20.f:tick<3200?-20.f:tick<4000?80.f:30.f;race.place=1910+tick/3;race.section=tick<2700?2:3;
                const int line=talk.step(lines,race,speaking>0);if(speaking>0)--speaking;
                if(line<0)continue;
                const auto& said=lines[std::size_t(line)];check(tick>=180&&(said.event==11||said.event==12||said.clip!=last),"A line at the wrong time");
                if(said.event==1){check(tick==180,"The start line is late");++start;}
                if(said.event==6){check(race.gap>0,"He is not behind");++passes;}
                if(said.event==7){check(race.gap<0,"He is not in front");++lost;}
                if(said.event==4)check(race.gap>=60,"Not far ahead");
                if(said.event==12)++follow;
                last=said.clip;speaking=150;++total;
            }
        }
        check(start==40&&passes>=40&&lost>=30&&follow>0&&total>200&&total<1200,"Race lines come too often or too seldom");
        std::cout<<"Race lines: "<<total/40.<<" a race, "<<passes<<" passes, "<<lost<<" passed, "<<follow<<" follow-ons\n";
    }
    std::cout<<"Story: "<<chapter.stages.size()<<" stages, "<<scenes<<" scenes, "<<frames<<" frames played\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
