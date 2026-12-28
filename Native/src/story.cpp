#include "story.h"
#include "unity_ui_capture.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace idas3 {
namespace {
std::vector<std::string> split(const std::string& line,char by){
    std::vector<std::string> out;std::size_t at=0;
    for(;;){const auto end=line.find(by,at);out.push_back(line.substr(at,end-at));if(end==std::string::npos)return out;at=end+1;}
}
int number(std::string_view text){
    int value=0;const auto r=std::from_chars(text.data(),text.data()+text.size(),value);
    if(r.ec!=std::errc{}||r.ptr!=text.data()+text.size())throw std::runtime_error("Bad number in story.txt: "+std::string(text));
    return value;
}
std::vector<int> numbers(std::string text){
    std::erase_if(text,[](char c){return c=='('||c==')'||c==' ';});
    std::vector<int> out;for(const auto& part:split(text,','))out.push_back(number(part));return out;
}
std::array<float,3> triple(const std::string& text){
    const auto v=numbers(text);if(v.size()<2)throw std::runtime_error("Bad place in story.txt: "+text);
    return {float(v[0]),float(v[1]),v.size()>2?float(v[2]):-1.f};
}
NativeImage cut(const NativeImage& image,unsigned x,unsigned y,unsigned w,unsigned h){
    NativeImage out;out.width=std::min(w,image.width-x);out.height=std::min(h,image.height-y);out.argb.resize(std::size_t(out.width)*out.height);
    for(unsigned row=0;row<out.height;++row)std::copy_n(image.argb.begin()+std::ptrdiff_t(std::size_t(row+y)*image.width+x),out.width,out.argb.begin()+std::ptrdiff_t(std::size_t(row)*out.width));
    return out;
}
std::vector<std::string_view> letters(std::string_view text){
    std::vector<std::string_view> out;
    for(std::size_t i=0;i<text.size();){std::size_t n=1;while(i+n<text.size()&&(std::uint8_t(text[i+n])&0xc0)==0x80)++n;out.push_back(text.substr(i,n));i+=n;}
    return out;
}
}
StoryChapter StoryChapter::load(const std::filesystem::path& folder){
    std::ifstream file(folder/"story.txt",std::ios::binary);std::string line;
    if(!std::getline(file,line)||line!="STORY1")throw std::runtime_error("Not a story file");
    StoryChapter out;out.folder=folder;StoryTalk* talk=nullptr;
    const auto stage=[&]()->StoryStage&{if(out.stages.empty())throw std::runtime_error("Story line before its stage");return out.stages.back();};
    const auto speech=[&]()->StoryTalk&{if(!talk)throw std::runtime_error("Story line before its talk");return *talk;};
    const auto path=[&](const std::string& name){ // The disc's line for the rival, where the arcade has no road.
        std::vector<std::array<float,4>> out;if(name.empty())return out;
        std::ifstream points(folder/name);std::array<float,4> p{};while(points>>p[0]>>p[1]>>p[2]>>p[3])out.push_back(p);
        if(out.size()<30||out.size()>3000||!points.eof())throw std::runtime_error("Bad rival line for story.txt");
        return out;
    };
    while(std::getline(file,line)){
        if(line.empty())continue;
        const auto f=split(line,'\t');const auto need=[&](std::size_t n){if(f.size()<n)throw std::runtime_error("Short line in story.txt: "+line);};
        if(f[0]=="H"){need(3);out.name={f[1],f[2]};}
        else if(f[0]=="S"){
            need(12);auto& s=out.stages.emplace_back();talk=nullptr;s.name={f[2],f[3]};s.goal={f[4],f[5]};
            s.rule=f[6]=="water"?StoryStage::Rule::Water:f[6]=="time"?StoryStage::Rule::Time:f[6]=="thrill"?StoryStage::Rule::Thrill:StoryStage::Rule::Battle;
            s.course=number(f[7]);s.downhill=number(f[8])!=0;s.night=number(f[9])!=0;s.enemy=number(f[10]);s.limit6000=unsigned(number(f[11]));
            if(s.course<0||s.course==8||s.course>14||s.enemy>30||(s.rule==StoryStage::Rule::Battle&&s.enemy<0))throw std::runtime_error("Bad stage in story.txt");
        }
        else if(f[0]=="M"){need(3);auto& m=stage().manga;m.pictures=f[1];m.sound=f[2];m.names.assign(f.begin()+3,f.end());}
        else if(f[0]=="C"){need(3);stage().manga.commands.emplace_back(number(f[1]),f[2]);}
        else if(f[0]=="R"){
            need(7);auto& s=stage();s.from=number(f[1]);s.finish=number(f[2]);s.gap=number(f[3]);s.pass6000=unsigned(number(f[4]));s.lead=number(f[5]);s.song=f[6];
            if(s.from<0||s.finish<0||(s.finish&&s.finish<=s.from))throw std::runtime_error("Bad race in story.txt");
        }
        else if(f[0]=="G"){need(5);auto& s=stage();for(unsigned i=0;i<3;++i)s.ranks[i]=number(f[i+1]);s.pace=number(f[4]);if(s.pace<50||s.pace>150)throw std::runtime_error("Bad pace in story.txt");}
        else if(f[0]=="Y"){ // driver, taped, early win from, to, lead (tenths of a metre), meter km/h, drift, gain (per cent).
            need(9);auto& s=stage();s.driver=number(f[1]);s.taped=number(f[2])!=0;s.earlyFrom=number(f[3]);s.earlyTo=number(f[4]);s.earlyLead=float(number(f[5]))*.1f;
            s.thrillKmh=number(f[6]);s.thrillSlip=number(f[7]);s.thrillGain=float(number(f[8]))*.01f;
            if(s.driver<0||s.driver>30)throw std::runtime_error("Bad driver in story.txt");
        }
        else if(f[0]=="U"){ // rain, metres he may lead, engine gives up at, Natsuki's meter, colours of our car and his (-1: his own), the rival's line.
            need(8);auto& s=stage();s.wet=number(f[1])!=0;s.hold=number(f[2]);s.blow=number(f[3]);s.joy=number(f[4])!=0;s.driverPaint=number(f[5]);s.rivalPaint=number(f[6]);
            if(s.hold<0||s.blow<0||s.driverPaint>7||s.rivalPaint>7||(s.blow&&!s.hold)||(s.joy&&(s.rule!=StoryStage::Rule::Thrill||s.enemy<0)))throw std::runtime_error("Bad conditions in story.txt");
            s.rivalLine=path(f[7]);
        }
        else if(f[0]=="W"){ // tuning step, rev limit, rain at, tyres fade after, stay ahead, no pass before, start delay, win, dark, goal of the first run.
            need(12);auto& s=stage();s.tune=number(f[1]);s.revLimit=number(f[2]);s.rainAt=number(f[3]);s.fadeAt=number(f[4]);s.stay=number(f[5]);s.noPassBefore=number(f[6]);s.delay=number(f[7]);
            s.win=number(f[8])!=0;s.dark=number(f[9])!=0;s.firstGoal={f[10],f[11]};
            if(s.tune<0||s.tune>5||s.revLimit<0||(s.revLimit&&s.revLimit<4000)||s.rainAt<0||(s.rainAt&&!s.wet)||s.fadeAt<0||s.stay<0||s.noPassBefore<0||s.delay<0)throw std::runtime_error("Bad special rule in story.txt");
        }
        else if(f[0]=="K"){ // our car's parts (hex), its owner's sticker, the fully tuned sound, the rival's parts.
            need(5);auto& s=stage();
            const auto parts=[&](const auto& text){std::size_t used=0;const auto word=std::stoul(std::string(text),&used,16);if(used!=text.size()||word>0x1ffffffu)throw std::runtime_error("Bad car parts in story.txt");return std::uint32_t(word);};
            s.sticker=number(f[2])!=0;s.raceSound=number(f[3])!=0;
            s.parts=parts(f[1]);s.rivalParts=parts(f[4]);
        }
        else if(f[0]=="Q"){ // One more run: downhill, from, finish, gap, start delay, metres he may lead, stay ahead, win, dark, the rival's line, goal.
            need(13);auto& s=stage();StoryRound r;r.downhill=number(f[1])!=0;r.from=number(f[2]);r.finish=number(f[3]);r.gap=number(f[4]);r.delay=number(f[5]);r.hold=number(f[6]);r.stay=number(f[7]);
            r.win=number(f[8])!=0;r.dark=number(f[9])!=0;r.rivalLine=path(f[10]);r.goal={f[11],f[12]};
            if(r.from<0||r.finish<0||(r.finish&&r.finish<=r.from)||r.delay<0||r.hold<0||r.stay<0||s.enemy<0||s.rounds.size()>3)throw std::runtime_error("Bad round in story.txt");
            s.rounds.push_back(std::move(r));
        }
        else if(f[0]=="F"){need(3);stage().faces=f[1];stage().opponentFaces=f[2]=="-"?std::string{}:std::string(f[2]);if(f.size()>3)stage().lateFace=number(f[3]);}
        else if(f[0]=="L"){
            need(4);auto& list=stage().manga.subtitles;list.push_back({number(f[1]),number(f[2]),f[3]});
            if(list.back().to<=list.back().from||(list.size()>1&&list.back().from<list[list.size()-2].to))throw std::runtime_error("Subtitles overlap in story.txt");
        }
        else if(f[0]=="V"){need(3);stage().clips.push_back({f[1],f[2]});}
        else if(f[0]=="X"){ // id, event, priority, uses, next, clip, sections, then its conditions in pairs.
            need(16);StoryRaceLine line;line.id=number(f[1]);line.event=number(f[2]);line.priority=number(f[3]);line.uses=number(f[4]);line.next=number(f[5]);line.clip=number(f[6]);
            for(unsigned i=0;i<4;++i){line.sections[i]=f[7].size()>i&&f[7][i]=='1';line.when[i]={number(f[8+i*2]),number(f[9+i*2])};}
            if(f.size()>16)line.face=std::clamp(number(f[16]),0,5);
            auto& s=stage();if(line.event<1||line.event>12||line.clip<0||std::size_t(line.clip)>=s.clips.size()||(!s.lines.empty()&&line.event<s.lines.back().event))throw std::runtime_error("Bad race line in story.txt");
            s.lines.push_back(line);
        }
        else if(f[0]=="N"){need(3);stage().manga.cards[f[1]]=f[2];}
        else if(f[0]=="T"){need(4);const int when=number(f[1]);if(when<0||when>2)throw std::runtime_error("Bad talk in story.txt");
            talk=&stage().talks[std::size_t(when)].emplace();talk->pictures=f[2];talk->sound=f[3];}
        else if(f[0]=="Z"){
            need(4);auto& pose=speech().poses[number(f[1])];pose.background=number(f[2]);pose.picture=number(f[3]);
            for(std::size_t i=4;i+3<f.size();i+=4)pose.parts.push_back({f[i][0]=='E',number(std::string_view(f[i]).substr(1)),number(f[i+1]),float(number(f[i+2])),float(number(f[i+3]))});
        }
        else{need(2);StoryEvent e;e.tick=number(f[0]);e.kind=f[1].empty()?0:f[1][0];for(std::size_t i=2;i<f.size()&&i<6;++i)e.text[i-2]=f[i];speech().events.push_back(std::move(e));}
    }
    if(out.stages.empty()||out.stages.size()>32)throw std::runtime_error("Empty story file");
    return out;
}
StoryStage StoryStage::round(std::size_t number)const{
    StoryStage out=*this;if(!firstGoal[0].empty())out.goal=firstGoal;
    if(!number||number>rounds.size())return out;
    const auto& r=rounds[number-1];if(r.course>=0)out.course=r.course;out.goal=r.goal;out.downhill=r.downhill;out.win=r.win;out.dark=r.dark;out.from=r.from;out.finish=r.finish;out.gap=r.gap;
    out.delay=r.delay;out.hold=r.hold;out.stay=r.stay;out.rivalLine=r.rivalLine;return out;
}
const std::array<StoryStage,2>& fourPassRuns(){
    // Street Stage's two entries (visit_crs_sel 006). No ranks: the best times are kept.
    static const auto runs=[]{
        const auto make=[](StoryWords name,std::array<int,4> roads,std::array<StoryWords,4> names){
            StoryStage out;out.name=std::move(name);out.rule=StoryStage::Rule::Time;out.course=roads[0];out.downhill=out.night=out.ownCar=true;out.win=false;out.sticker=false;
            const auto goal=[&](int i){return StoryWords{"Pass "+std::to_string(i+1)+" of 4: *"+names[std::size_t(i)][0]+"*",std::to_string(i+1)+"本目 *"+names[std::size_t(i)][1]+"*"};};
            out.firstGoal=out.goal=goal(0);
            for(int i=1;i<4;++i){StoryRound next;next.course=roads[std::size_t(i)];next.goal=goal(i);next.win=false;out.rounds.push_back(std::move(next));}
            return out;
        };
        return std::array<StoryStage,2>{make({"Advanced","上級"},{0,1,2,3},{{{"Myogi","妙義"},{"Usui","碓氷"},{"Akagi","赤城"},{"Akina","秋名"}}}),
            make({"Expert","超上級"},{5,4,6,7},{{{"Irohazaka","いろは坂"},{"Happogahara","八方ヶ原"},{"Shomaru","正丸"},{"Tsuchisaka","土坂"}}})};
    }();
    return runs;
}
void StoryScene::close(){
    for(auto* list:{&images_,&shadows_})for(const auto& image:*list)unityUiForgetTexture(image);
    for(const auto& image:window_)if(image.width)unityUiForgetTexture(image);
    images_.clear();shadows_.clear();window_={};index_.clear();manga_=nullptr;talk_=nullptr;pose_=nullptr;page_=nullptr;
}
void StoryScene::open(const std::filesystem::path& file,bool panels){
    close();
    const auto bank=NativeTextureBank::load(file);images_.reserve(bank.size());
    for(std::uint32_t i=0;i<bank.size();++i){
        const auto& image=bank.at(i);const bool whole=image.width==512||!panels;
        // The disc leaves out each panel's last column and last two rows.
        images_.push_back(whole?image:cut(image,0,0,image.width-1,image.height-2));
    }
    if(panels){shadows_=images_;for(auto& image:shadows_)for(auto& p:image.argb)p&=0xff000000u;}
    black_={1,1,{0xff000000u}};
    panels_={};pending_={};back_={};current_=order_=0;next_=0;shown_=thinking_=false;pageTick_=mouthTick_=blink_=0;blinkWait_=60;mouth_.clear();
    clock_=0;lastVoice_=-1;stalled_=0;tick_=-1;leaving_=-1;
}
void StoryScene::begin(const StoryChapter& chapter,const StoryManga& manga){
    open(chapter.folder/manga.pictures,true);
    if(images_.size()!=manga.names.size()||manga.commands.empty())throw std::runtime_error("Story pictures do not match the script");
    for(std::size_t i=0;i<manga.names.size();++i)index_[manga.names[i]]=int(i);
    manga_=&manga;end_=manga.commands.back().first;step();
}
void StoryScene::begin(const StoryChapter& chapter,const StoryTalk& talk){
    open(chapter.folder/talk.pictures,false);
    const auto valid=[&](int i){return i>=0&&std::size_t(i)<images_.size();};
    for(const auto& [n,pose]:talk.poses){
        bool good=valid(pose.background)&&valid(pose.picture);
        for(const auto& p:pose.parts)good=good&&valid(p.first)&&valid(p.first+(p.eye?2:5));
        if(!good)throw std::runtime_error("Story portraits do not match the script");
    }
    if(talk.events.empty())throw std::runtime_error("Empty story talk");
    talk_=&talk;end_=talk.events.back().tick;step();
}
void StoryScene::advance(double seconds,double voice){
    if(!active()||finished())return;
    if(leaving_>=0){leaving_+=std::max(1,int(seconds*60+.5));return;}
    seconds=std::clamp(seconds,0.,.25);
    // Follow the voice. When it stands still (silent device, or finished) keep time alone.
    if(voice>=0&&voice!=lastVoice_){lastVoice_=voice;stalled_=0;
        if(voice>clock_+.04)clock_=voice;else if(voice>clock_-.04)clock_+=seconds;} // Ahead of the voice: wait for it.
    else{stalled_+=seconds;if(voice<0||lastVoice_<0||stalled_>.25)clock_+=seconds;}
    while(tick_<int(clock_*60+1e-6)&&leaving_<0)step();
}
std::uint32_t StoryScene::fadeArgb()const{
    const int dark=leaving_>=0?std::min(leaving_+1,fadeFrames):std::max(0,fadeFrames-tick_);
    return std::uint32_t(dark*255/fadeFrames)<<24;
}
void StoryScene::step(){++tick_;if(manga_)stepManga();else stepTalk();if(tick_>=end_&&leaving_<0)leaving_=0;}

// ---- manga: SLPM_652.68 001d4f40 commands, 001d4620 new panel, 001d4080 movement and fades, 001d3bf0 backdrop ----
int StoryScene::find(const std::string& name)const{
    for(int i=0;i<6;++i){const int k=(current_+11-i)%6;if(panels_[std::size_t(k)].state&&panels_[std::size_t(k)].name==name)return k;}
    return -1;
}
void StoryScene::panel(const std::string& name,bool dark){
    const int o=find(name),t=tick_;Panel old;if(o>=0){old=panels_[std::size_t(o)];panels_[std::size_t(o)].state=0;}
    auto& q=panels_[std::size_t(current_)];q={};q.name=name;q.t0=t;q.I=pending_.I;q.O=pending_.O;q.z=order_++;
    q.L=pending_.L<0?-1:pending_.L==0?0x7fffffff:t+pending_.L;
    if(pending_.P){q.x=(*pending_.P)[0];q.y=(*pending_.P)[1];}else if(o>=0){q.x=old.x;q.y=old.y;}
    if(pending_.S&&(*pending_.S)[2]>=0){q.dx=(*pending_.S)[0];q.dy=(*pending_.S)[1];q.sd=int((*pending_.S)[2]);}
    if(pending_.M){q.mx=(*pending_.M)[0];q.my=(*pending_.M)[1];q.md=int((*pending_.M)[2]);}
    if(o<0)q.state=dark?5:1;
    else{
        q.state=4;
        if(pending_.L==0){
            if(pending_.O<0&&!pending_.M){if(old.state==1||(old.state==2&&old.L>=0))q.state=1;}
            else if(old.state==1)q.state=1;
            else if(old.state==2){q.state=old.L<0?3:1;q.L=t;if(old.L<0)q.O=80;}
        }
    }
    pending_={};
    auto& before=panels_[std::size_t((current_+5)%6)];
    if((before.state==1||before.state==4)&&before.L<0){before.L=t;before.state=2;before.O=40;}
    current_=(current_+1)%6;for(int i=0;i<6&&panels_[std::size_t(current_)].state;++i)current_=(current_+1)%6;
}
void StoryScene::command(const std::string& text){
    const int t=tick_;std::string m;
    const auto is=[&](std::string_view k){if(!text.starts_with(k))return false;m=text.substr(k.size());return true;};
    const auto dim=[&](int state,int length){const int k=find(m);if(k>=0){auto& q=panels_[std::size_t(k)];q.state=state;q.L=t;q.O=length;}};
    const auto fade=[&](int& length){const auto v=numbers(m);length=v[0];back_.lo=v.size()>1?float(v[1]):0.f;back_.f0=t;};
    if(is("BORNDARK_"))panel(m,true);
    else if(is("KCLR_")){const int k=find(m);if(k>=0)panels_[std::size_t(k)].state=0;}
    else if(is("KGRAY_"))dim(2,40);
    else if(is("KFADE_"))dim(3,80);
    else if(is("BG_")){back_.name=m;back_.sp=-1;}
    else if(is("BS_")){const auto v=triple(m);back_.sx=v[0];back_.sy=v[1];back_.sp=int(v[2]);back_.t0=t;}
    else if(is("BI_"))fade(back_.fi);
    else if(is("BO_"))fade(back_.fo);
    else if(is("CLR")){for(auto& q:panels_){
        if(q.state==1){q.L=t;q.O=128;q.md=-1;}else if(q.state==2||q.state==4){q.state=3;q.L=t;q.O=80;q.md=-1;}}}
    else if(is("I_"))pending_.I=number(m);
    else if(is("L_"))pending_.L=number(m);
    else if(is("O_"))pending_.O=number(m);
    else if(is("F_"))panel(m,false);
    else if(is("P_"))pending_.P=triple(m);
    else if(is("S_"))pending_.S=triple(m);
    else if(is("M_"))pending_.M=triple(m);
}
void StoryScene::move(Panel& q){
    if(!q.state)return;
    const float t=float(tick_);float x=q.x,y=q.y,f=0;q.shade=q.alpha=128;
    if(q.sd<0){
        if(q.md>=0&&tick_>=q.L){f=q.md?(t-float(q.L))/float(q.md):2.f;if(f>1){q.md=-1;q.state=0;f=1;}x+=q.mx*f;y+=q.my*f;}
    }else{f=q.sd?(float(q.t0+q.sd)-t)/float(q.sd):-1.f;if(f<0){f=0;q.sd=-1;}x+=q.dx*f;y+=q.dy*f;}
    const auto out=[&]{return q.O>0?(float(q.L)+float(q.O)-t)/float(q.O):-1.f;};
    const auto in=[&]{return q.I>0?(t-float(q.t0))/float(q.I):2.f;};
    if(q.state==5){q.shade=64;if(q.I>=0){f=in();if(f>1){q.I=-1;q.state=2;f=1;}q.alpha=f*128;}}
    else if(q.state==4){f=(t-float(q.t0))/45;if(f>1){q.state=1;f=1;}q.shade=64+f*64;}
    else if(q.state==3){q.shade=64;q.alpha=0;if(q.L<0)q.state=0;else{f=out();if(f<0){f=0;q.state=0;q.L=-1;}q.alpha=f*128;}}
    else if(q.state==2){q.shade=64;if(q.L>=0){f=out();if(f<0){f=0;q.L=-1;}q.shade=64+f*64;}}
    else if(q.state==1){
        if(q.I>=0){f=in();if(f>1){q.I=-1;f=1;}q.alpha=f*128;}
        else if(q.O<1||tick_<q.L){if(q.L>=0&&q.L<=tick_){q.state=2;q.O=40;}}
        else{f=out();if(f<0){f=0;q.O=-1;q.state=0;}q.alpha=f*128;}
    }
    q.X=x;q.Y=y;
}
void StoryScene::stepManga(){
    while(next_<manga_->commands.size()&&manga_->commands[next_].first<=tick_)command(manga_->commands[next_++].second);
    if(back_.fi>=0){float f=back_.fi?float(tick_-back_.f0)/float(back_.fi):1.1f;if(f>1){f=1;back_.fi=-1;}back_.v=f*128+(1-f)*back_.lo;}
    if(back_.fo>=0){float f=back_.fo?float(back_.f0+back_.fo-tick_)/float(back_.fo):-.1f;if(f<0){f=0;back_.fo=-1;}back_.v=f*128+(1-f)*back_.lo;}
    for(auto& q:panels_)move(q);
}
// ---- talk ----
// Words in the disc's round brackets are only thought: the mouth stays shut, though the disc moves some.
void StoryScene::stepTalk(){
    while(next_<talk_->events.size()&&talk_->events[next_].tick<=tick_){
        const auto& e=talk_->events[next_++];
        if(e.kind=='P'){const auto found=talk_->poses.find(number(e.text[0]));if(found!=talk_->poses.end())pose_=&found->second;mouth_.clear();}
        else if(e.kind=='T'){page_=&e;pageTick_=tick_;shown_=true;thinking_=e.text[2].starts_with("\xEF\xBC\x88");}
        else if(e.kind=='O'){mouth_=e.text[0];mouthTick_=tick_;}
        else if(e.kind=='K')shown_=false;
    }
    // Eyes: a blink of five steps, three frames each, at random.
    if(blink_>0){if(--blink_==0)blinkWait_=5;}
    else if(blinkWait_>0)--blinkWait_;
    else{random_=random_*1103515245u+12345u;if(((random_>>16)&127u)==0)blink_=15;}
}
// The disc's talk window, stretched from its nine pieces.
void StoryScene::box(std::vector<std::uint32_t>& target,int width,int height,const NativeTextureBank& art,float x,float y,float w,float h)const{
    const float fit=std::min(float(width)/640.f,float(height)/480.f),left=(float(width)-640*fit)*.5f,top=(float(height)-480*fit)*.5f;constexpr float corner=16;
    if(!window_[0].width)for(unsigned i=0;i<9;++i)window_[i]=cut(art.at(windowArt),i%3==0?0:i%3==1?16:48,i/3==0?0:i/3==1?16:48,i%3==1?32:16,i/3==1?32:16);
    for(int i=0;i<9;++i){
        const int c=i%3,r=i/3;const float px=c==0?x:c==1?x+corner:x+w-corner,py=r==0?y:r==1?y+corner:y+h-corner;
        compositeImage(target,width,height,window_[std::size_t(i)],left+px*fit,top+py*fit,(c==1?w-2*corner:corner)*fit,(r==1?h-2*corner:corner)*fit);
    }
}
void StoryScene::paint(std::vector<std::uint32_t>& target,int width,int height,bool japanese,const MenuFont& font,const NativeTextureBank* art)const{
    const float fit=std::min(float(width)/640.f,float(height)/480.f),left=(float(width)-640*fit)*.5f,top=(float(height)-480*fit)*.5f;
    const float sx=fit*640/512,sy=fit*480/448;
    const auto put=[&](const NativeImage& image,float x,float y,float opacity=1.f){
        compositeImage(target,width,height,image,left+x*sx,top+y*sy,float(image.width)*sx,float(image.height)*sy,opacity);};
    const auto dark=[&](float opacity){if(opacity>.002f)compositeImage(target,width,height,black_,left,top,640*fit,480*fit,opacity);};
    if(manga_){
        if(const auto found=index_.find(back_.name);found!=index_.end()){
            const auto& image=images_[std::size_t(found->second)];float x=0,y=0;
            if(back_.sp>0){const float f=float((back_.t0+tick_)%back_.sp)/float(back_.sp);x=back_.sx*f;y=back_.sy*f;}
            for(int i=-1;i<2;++i){const float at=-x+float(i)*float(image.width);if(at<512&&at+float(image.width)>0)put(image,at,-y);}
            dark(1-std::min(1.f,back_.v/128));
            if(const auto card=manga_->cards.find(back_.name);!japanese&&card!=manga_->cards.end()&&font.ready()){
                const float size=17*fit,x=left+320*fit-font.width(card->second,size)*.5f;
                const auto alpha=std::uint32_t(std::clamp(back_.v/128,0.f,1.f)*255)<<24;
                if(alpha)font.paint(target,width,height,card->second,x,top+404*fit,size,alpha|0xffffffu,alpha,1.2f*fit);
            }
        }
        std::array<const Panel*,6> list{};std::size_t count=0;for(const auto& q:panels_)if(q.state)list[count++]=&q;
        std::sort(list.begin(),list.begin()+std::ptrdiff_t(count),[](auto* a,auto* b){return a->z<b->z;});
        for(std::size_t i=0;i<count;++i){
            const auto found=index_.find(list[i]->name);if(found==index_.end())continue;
            const float a=std::clamp(list[i]->alpha/128,0.f,1.f),shade=1-std::min(1.f,list[i]->shade/128);
            if(a>.002f)put(images_[std::size_t(found->second)],list[i]->X,list[i]->Y,a);
            if(a*shade>.002f)put(shadows_[std::size_t(found->second)],list[i]->X,list[i]->Y,a*shade);
        }
        // The disc has no words for these voices; a Japanese player needs none.
        if(!japanese&&font.ready())for(const auto& line:manga_->subtitles)if(tick_>=line.from&&tick_<line.to){
            const auto rows=split(line.words,'|');const float h=20+23*float(rows.size()),y=470-h;
            if(art)box(target,width,height,*art,30,y,580,h);
            for(std::size_t i=0;i<rows.size();++i){
                float size=18*fit;const float full=font.width(rows[i],size);if(full>548*fit)size*=548*fit/full;
                font.paint(target,width,height,rows[i],left+320*fit-font.width(rows[i],size)*.5f,top+(y+9+23*float(i))*fit,size,0xffffffffu,0xff000000u,fit);
            }
        }
    }else if(talk_&&pose_){
        put(images_[std::size_t(pose_->background)],0,0);put(images_[std::size_t(pose_->picture)],0,0);
        const std::size_t spoken=std::size_t(std::max(0,tick_-mouthTick_));
        const int mouth=!thinking_&&spoken<mouth_.size()?std::clamp(mouth_[spoken]-'0',0,5):0;
        static constexpr std::array<int,5> lids{0,1,2,1,0};const int eye=blink_>0?lids[std::size_t((15-blink_)/3)]:0;
        for(const auto& part:pose_->parts)put(images_[std::size_t(part.first+(part.eye?eye:mouth))],part.x,part.y);
        if(shown_&&page_){
            constexpr float x=40,y=352,w=560,h=96;
            if(art)box(target,width,height,*art,x,y,w,h);
            const auto& name=page_->text[japanese?0:1];const auto& words=page_->text[japanese?2:3];
            if(!name.empty())font.paint(target,width,height,name,left+(x+20)*fit,top+(y+9)*fit,15*fit,0xffffd600u,0xff000000u,fit);
            // Letters appear two frames apart in Japanese; a translation takes as long as the original line.
            const auto original=letters(page_->text[2]).size(),total=letters(words).size();
            std::size_t show=total?std::min(total,std::size_t(tick_-pageTick_)*total/std::max<std::size_t>(1,original*2)+1):0;
            const float size=20*fit;float line=top+(y+(name.empty()?20:32))*fit;std::string text;
            const auto flush=[&]{
                // A long line narrows instead of leaving the window.
                float s=size;const float full=font.width(text,s),room=(w-40)*fit;if(full>room)s*=room/full;
                font.paint(target,width,height,text,left+(x+20)*fit,line,s,0xffffffffu,0xff000000u,fit);line+=27*fit;text.clear();};
            for(const auto letter:letters(words)){if(!show)break;--show;if(letter=="|")flush();else text+=letter;}
            if(!text.empty())flush();
        }
    }
    if(art&&tick_<300){const auto& hint=art->at(skipArt);const float blend=tick_>240?float(300-tick_)/60.f:1.f;
        compositeImage(target,width,height,hint,left+(640-12-float(hint.width))*fit,top+10*fit,float(hint.width)*fit,float(hint.height)*fit,std::clamp(blend,0.f,1.f));}
    // Panels slide in from outside the picture; on a wide screen the sides stay black.
    if(left>.5f){compositeImage(target,width,height,black_,0,0,left,float(height));compositeImage(target,width,height,black_,left+640*fit,0,float(width)-left-640*fit,float(height));}
    if(top>.5f){compositeImage(target,width,height,black_,0,0,float(width),top);compositeImage(target,width,height,black_,0,top+480*fit,float(width),float(height)-top-480*fit);}
}
void StoryCup::step(float kmh,bool wall){
    if(wall&&!wall_)level_-=(kmh>80?2.5f:0.f)+(kmh>100?3.f:0.f)+(kmh>140?2.5f:0.f);
    wall_=wall;level_=std::max(0.f,level_);
    if(level_<20){low_=true;if(!timer_)timer_=60;--timer_;}
    shown_+=(level_-shown_)*.1f;
}
void StoryThrill::step(const StoryStage& stage,float kmh,float slip,bool wall){
    rising_=false;
    if(stage.joy){ // Rule 9: a real slide pleases her, ten per cent a second; nothing takes it away.
        if(level_<100&&kmh>float(stage.thrillKmh)&&slip*1000>float(stage.thrillSlip)){level_=std::min(100.f,level_+10.f/60*stage.thrillGain);rising_=true;}
        shown_+=(level_-shown_)*.1f;return;
    }
    if(level_<100){
        if(kmh<=float(stage.thrillKmh)||slip*1000<=float(stage.thrillSlip))level_-=.8f/60;
        else if(!wall){level_+=(kmh-float(stage.thrillKmh))*.2f/60*stage.thrillGain;rising_=true;}
        if(wall&&!wall_)level_-=3;
        level_=std::clamp(level_,0.f,100.f);
    }
    wall_=wall;shown_+=(level_-shown_)*.1f;
}
float StoryCup::pulse()const{return low_?(std::sin(float(timer_)*6.f*3.14159265f/180.f)*63.f+64.f)/128.f:0.f;}
void StoryRaceTalk::reset(const std::vector<StoryRaceLine>& lines){
    const unsigned random=random_;*this={};random_=random*69069u+1u; // Another choice of lines every race.
    last_.fill(-1);said_[6]=said_[7]=1;timer_[6]=timer_[7]=60;timer_[2]=timer_[3]=240;timer_[4]=timer_[5]=300;timer_[10]=180;
    for(const auto& line:lines)uses_.push_back(line.uses);
    used_.assign(lines.size(),false);order_=1000;
}
int StoryRaceTalk::random(int below){random_=random_*1664525u+1013904223u;return int((random_>>16)%unsigned(std::max(1,below)));}
int StoryRaceTalk::wait(int event){ // 0024da70, give or take a second.
    static constexpr std::array<int,13> pause{0,0,480,480,960,960,240,240,0,0,180,0,0};
    return pause[std::size_t(event)]+random(121)-60;
}
bool StoryRaceTalk::allowed(const StoryRaceLine& line,int index,const Race& race){
    if(!uses_[std::size_t(index)]||!line.sections[std::size_t(std::clamp(race.section,0,3))])return false;
    for(const auto& [kind,value]:line.when){
        if(kind==0)break;
        bool ok=false;
        switch(kind){
        case 3:ok=race.place>=value&&race.place<=value+8;break;
        case 4:ok=race.place>=value;break;
        case 5:ok=race.place<=value;break;
        case 6:ok=race.meter>=float(value);break;
        case 8:ok=std::abs(race.gap)<=float(value);break;
        case 11:ok=race.gap>=float(value);break;
        case 12:ok=race.gap<=-float(value);break;
        case 15:ok=race.kmh>=float(value);break;
        case 16:ok=random(std::max(1,value))==0;break;
        case 17:ok=race.kmh<float(value);break;
        case 22:ok=race.won;break;
        case 9:ok=race.gap>=0&&race.gap<=float(value);break;
        case 10:ok=race.gap<=0&&race.gap>=-float(value);break;
        case 13:ok=ahead_&&order_==12;break;  // Just got past.
        case 14:ok=!ahead_&&order_==12;break; // Just been passed.
        case 21:ok=hit_&&race.kmh>=80;break;
        case 23:ok=true;break; // The disc has no such test and lets it pass.
        default:break;       // Not used by the converted stages.
        }
        if(!ok)return false;
    }
    return true;
}
int StoryRaceTalk::step(const std::vector<StoryRaceLine>& lines,const Race& race,bool speaking){
    if(lines.size()!=uses_.size())reset(lines);
    ++ticks_;hit_=race.wall&&!wall_;wall_=race.wall;
    if(race.gap!=0&&(race.gap>0)!=ahead_){ahead_=!ahead_;order_=0;}else ++order_;
    if(ticks_<180)return -1;
    const float apart=std::abs(race.gap);
    const auto count=[&](int event){if(event_==event)return;if(timer_[std::size_t(event)]==0){due_[std::size_t(event)]=true;said_[std::size_t(event)]=0;}else --timer_[std::size_t(event)];};
    if(ticks_==180)due_[1]=true;
    if(apart<=4.3f||apart>=45){for(int e:{2,3}){due_[std::size_t(e)]=false;said_[std::size_t(e)]=0;timer_[std::size_t(e)]=240;}}
    else count(ahead_?2:3);
    if(apart>=60)count(ahead_?4:5);
    else for(int e:{4,5}){due_[std::size_t(e)]=false;said_[std::size_t(e)]=0;timer_[std::size_t(e)]=300;}
    if(race.kmh>race.fast)count(10);else{due_[10]=false;said_[10]=0;timer_[10]=180;}
    for(int e:{6,7}){
        auto& timer=timer_[std::size_t(e)];
        if(timer>60)--timer;
        else if(opened_){
            if(ahead_!=(e==6)){due_[std::size_t(e)]=false;said_[std::size_t(e)]=0;timer=60;}
            else if(apart>=4.3f){if(timer<=0)due_[std::size_t(e)]=true;else --timer;}
        }
    }
    // One candidate for every event that is due, in a random order and none twice before all were heard.
    std::vector<int> candidates;
    for(std::size_t first=0;first<lines.size();){
        const int event=lines[first].event;std::size_t end=first;while(end<lines.size()&&lines[end].event==event)++end;
        if(event==11){for(std::size_t i=first;i<end;++i)if(allowed(lines[i],int(i),race))candidates.push_back(int(i));}
        else if(event<11&&due_[std::size_t(event)]&&!said_[std::size_t(event)]){
            std::vector<int> order;for(std::size_t i=first;i<end;++i)order.push_back(int(i));
            for(std::size_t i=order.size();i>1;--i)std::swap(order[i-1],order[std::size_t(random(int(i)))]);
            const auto choose=[&](bool fresh){for(int i:order)if((!fresh||!used_[std::size_t(i)])&&lines[std::size_t(i)].clip!=lastClip_&&allowed(lines[std::size_t(i)],i,race))return i;return -1;};
            int found=choose(true);
            if(found<0){for(int i:order)used_[std::size_t(i)]=false;found=choose(false);}
            if(found<0&&last_[std::size_t(event)]>=0&&allowed(lines[std::size_t(last_[std::size_t(event)])],last_[std::size_t(event)],race))found=last_[std::size_t(event)];
            if(found>=0)candidates.push_back(found);
        }
        first=end;
    }
    for(std::size_t i=candidates.size();i>1;--i)std::swap(candidates[i-1],candidates[std::size_t(random(int(i)))]);
    int next=-1;for(int i:candidates)if(next<0||lines[std::size_t(next)].priority<lines[std::size_t(i)].priority)next=i;
    if(current_>=0&&!speaking){ // The line is over: a second of quiet, and a while before this event speaks again.
        const auto& done=lines[std::size_t(current_)];const int event=done.event;
        event_=0;over_=over_||(race.won&&event>=11&&done.next<0);lastPriority_=done.priority;quiet_=60;timer_[std::size_t(event)]=wait(event);
        if(!opened_&&(event==1||event==11)){opened_=true;timer_[2]=timer_[3]=240;timer_[4]=timer_[5]=300;next=-1;}
        if(done.next>=0){for(std::size_t i=0;i<lines.size();++i)if(lines[i].id==done.next)next=int(i);quiet_=0;}
        current_=-1;
    }
    if(quiet_>0)--quiet_;
    if(next<0||over_)return -1; // The rival is out and has said so.
    const auto& line=lines[std::size_t(next)];
    if((current_>=0&&lines[std::size_t(current_)].priority>=line.priority)||(quiet_&&lastPriority_>=line.priority))return -1;
    if(current_>=0){const int event=lines[std::size_t(current_)].event;timer_[std::size_t(event)]=wait(event);}
    current_=next;event_=line.event;lastPriority_=line.priority;lastClip_=line.clip;
    if(uses_[std::size_t(next)]>0)--uses_[std::size_t(next)];
    ++said_[std::size_t(line.event)];used_[std::size_t(next)]=true;last_[std::size_t(line.event)]=next;timer_[std::size_t(line.event)]=-1;
    return next;
}
int storyRank(const StoryStage& stage,float water,float seconds){
    int rank=1;
    for(const int limit:stage.ranks){
        if(stage.rule==StoryStage::Rule::Water?water<float(limit):seconds>float(limit))break;
        ++rank;
    }
    return rank;
}
StoryProgress loadStoryProgress(const std::filesystem::path& folder){
    std::ifstream file(folder/"story-v1.txt");std::string word;StoryProgress out;
    if(!(file>>word>>out.cleared)||word!="cleared")return {};
    if(file>>word&&word=="ranks")for(auto& rank:out.ranks){int value=0;if(!(file>>value))break;rank=std::uint8_t(std::clamp(value,0,4));}
    return out;
}
bool saveStoryProgress(const std::filesystem::path& folder,const StoryProgress& progress){
    std::error_code ec;const auto path=folder/"story-v1.txt",fresh=folder/"story-v1.new";
    {std::ofstream file(fresh,std::ios::trunc);file<<"cleared "<<progress.cleared<<"\nranks";for(const auto rank:progress.ranks)file<<' '<<int(rank);file<<'\n';if(!file.flush())return false;}
    std::filesystem::rename(fresh,path,ec);return !ec;
}
}
