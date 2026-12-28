#include "story_hud.h"
#include "story_hud_cells.h"
#include "unity_ui_capture.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
namespace idas3 {
namespace {
using namespace storyhud;
constexpr std::uint32_t plain=0xffffffffu,behind=0xffd01010u;
struct Painter {
    std::span<std::uint32_t> target;int width,height;const NativeTextureBank& bank;
    float fit=std::min(float(width)/640.f,float(height)/480.f),x=1.25f*fit,y=480.f/448.f*fit,left=0,top=0; // left, top: where the disc's 0, 0 is.
    void quad(int piece,const std::array<std::array<float,2>,4>& corner,std::uint32_t color){ // Upper left, lower left, upper right, lower right.
        const auto& c=cells[piece];const auto& sheet=bank.at(c.sheet);const float fine=c.sheet==2?2.f:3.f;OriginalSprite sprite;
        for(unsigned i=0;i<4;++i){
            const float u=(float(c.x)+(i>1?fine*c.w:0.f))/float(sheet.width),v=(float(c.y)+(i&1?fine*c.h:0.f))/float(sheet.height);
            sprite.vertices[i]={left+corner[i][0]*x,top+corner[i][1]*y,0,u,v,color,0};
        }
        compositeOriginalSprite(target,width,height,sheet,sprite,{});
    }
    void at(int piece,float px,float py,float scale=1,std::uint32_t color=plain){ // By the upper left corner.
        const float w=cells[piece].w*scale,h=cells[piece].h*scale;quad(piece,{{{px,py},{px,py+h},{px+w,py},{px+w,py+h}}},color);
    }
    void at2(int piece,float px,float py,float scaleX,float scaleY){ // By the middle, stretched.
        const float w=cells[piece].w*scaleX*.5f,h=cells[piece].h*scaleY*.5f;quad(piece,{{{px-w,py-h},{px-w,py+h},{px+w,py-h},{px+w,py+h}}},plain);
    }
    void middle(int piece,float px,float py,std::uint32_t color=plain){at(piece,px-cells[piece].w*.5f,py-cells[piece].h*.5f,1,color);}
    void time(std::uint32_t ticks6000,float px,float py,bool known=true){ // 0016aac0.
        constexpr std::array<float,9> place{2,13,25,29,42,55,62,75,88};
        const auto ms=std::min<std::uint64_t>(std::uint64_t(ticks6000)*1000/6000,1199999);
        const int minutes=int(ms/60000),seconds=int(ms/1000%60),rest=int(ms%1000);
        std::array<int,9> cell{minutes/10,minutes%10,10,seconds/10,seconds%10,11,rest/100,rest/10%10,rest%10};
        if(!known)cell={0,12,10,12,12,11,12,12,12};
        for(unsigned i=cell[0]?0:1;i<9;++i)at(Digit+cell[i],px+place[i],py);
    }
};
}
void StoryWater::advance(float speed,const std::array<std::uint32_t,5>& cues){
    const auto to=[&](bool right){phase_=right?0.f:180.f;};
    size_=speed<.12f?0:size_+.125f;step_+=.4375f;
    if(cues[4]){size_+=.125f;step_+=.4375f;} // Off the asphalt.
    if((cues[2]||cues[3])&&size_<15){size_=18;step_=6;if(cues[2]?std::abs(phase_)>90:std::abs(phase_)<90)to(cues[2]!=0);} // The tyres let go.
    const float a=std::bit_cast<float>(cues[0]),b=std::bit_cast<float>(cues[1]),hit=std::max(a,b);
    if(hit>0&&size_<20){to(b>=a);size_=hit<.05f?25.f:38.f;step_=hit<.05f?8.f:12.5f;} // A wall, or the other car.
    phase_+=step_;if(phase_>180)phase_-=360;
    const int swing=int(size_*std::sin(phase_*.017453292f));
    if(sprayAge_<8)++sprayAge_;
    if(swing<-26&&phase_<-92){left_=true;sprayAge_=0;}else if(swing>26&&phase_<90){left_=false;sprayAge_=0;}
    size_*=.975f;step_*=.975f;frame_=std::clamp(swing+29,0,59);
}
void StoryHud::cup(std::span<std::uint32_t> argb,int width,int height,const StoryWater& water)const{
    if(!ready())return;
    Painter p{argb,width,height,sheet_};p.top=float(height)-480.f*p.fit;
    p.at2(Cup,68,368,.7875f,.9f);p.at2(CupWater+water.frame(),68,386,1.575f,1.8f);
    if(water.spray()>=0)p.at2((water.sprayLeft()?SprayLeft:SprayRight)+water.spray(),water.sprayLeft()?20.f:116.f,368,1.18125f,1.35f);
}
void StoryHud::paint(std::span<std::uint32_t> argb,int width,int height,const OriginalHudState& s,const StoryHudState& story,const StoryWater& water)const{
    if(!ready()||width<=0||height<=0)return;
    Painter p{argb,width,height,sheet_};
    const float right=float(width)-640.f*p.fit,centre=right*.5f,low=float(height)-480.f*p.fit;
    using Banner=OriginalHudState::FinishBanner;
    if(s.finishBanner!=Banner::none){
        const UnityUiHudScope messages(0);p.left=centre;p.top=low*.5f;
        p.middle(Finish+(s.finishBanner==Banner::win?1:s.finishBanner==Banner::lose?2:s.finishBanner==Banner::timeUp?3:story.cleared?4:story.blown?6:story.retired?7:0),256,224);
        return;
    }
    if(s.timePanel){
        const UnityUiHudScope timer(1);p.left=0;p.top=0;
        float y=24;
        if(!s.noLimit){
            const int left=std::clamp((s.remainingTicks6000+5999)/6000,0,999);
            const auto digit=[&](int value,float x,bool last){p.middle((last&&left<6?TimeRed:Time)+value,x,64);};
            p.at(Plate+2,16,24);
            if(left>=100){digit(left/100,34,false);digit(left/10%10,68,false);digit(left%10,102,true);}
            else if(left>=10){digit(left/10,49,false);digit(left%10,87,true);}
            else digit(left,68,true);
            y=84;
        }
        p.at(Plate+3,16,y);p.time(s.finishTicks6000!=0xffffffffu?s.finishTicks6000:s.elapsedTicks6000,20,y+17);
        if(!s.simpleTime){
            y+=36;p.at(Plate+(story.laps?5:4),16,y);
            std::uint32_t before=0;
            for(unsigned row=0;row<std::min(s.sectionCapacity,4u);++row){
                const float line=y+17.f*float(row+1);const bool done=row<s.sectionCount,now=row==s.sectionCount;
                const auto until=done?s.sectionTimes6000[row]:s.elapsedTicks6000;
                p.at(Row+int(row),14,line);p.time(until>=before?until-before:0,20,line,done||now);
                if(done)before=until;
            }
        }
    }
    if(story.face||story.battle||story.cup){
        const UnityUiHudScope rival(6);p.left=right;p.top=0;
        if(story.battle){ // 0016af90, 0016ca00.
            const float gap=std::max(story.advantage,-9999.9f),size=std::min(std::abs(gap),9999.9f);const int metres=int(size);
            const auto color=gap<-.1f?behind:plain;
            p.at(Plate+6,392,24);
            const std::array<int,4> digits{metres/1000,metres/100%10,metres/10%10,metres%10};
            unsigned first=0;while(first<3&&!digits[first])++first;
            p.at(Digit+(gap>.1f?13:gap<-.1f?12:31),392+13.f*float(first),40,1,color);
            for(unsigned i=first;i<4;++i)p.at(Digit+digits[i],405+13.f*float(i),40,1,color);
            p.at(Digit+26,457,40,1,color);p.at(Digit+int((size-float(metres))*10.f),463,40,1,color);p.at(Digit+27,477,40,1,color);
        }
        if(story.cup){ // 0019b780.
            p.at(CupWindow+water.frame(),392,58);
            if(water.spray()>=0){const auto& c=cells[SprayLeft];const float x=water.sprayLeft()?406.f:502.f;p.at2((water.sprayLeft()?SprayLeft:SprayRight)+water.spray(),x-27.2f*.919f+c.w*.4595f,88-22.4f*1.05f+c.h*.525f,.919f,1.05f);}
        }else if(story.face){
            compositeImage(argb,width,height,*story.face,p.left+392*p.x,58*p.y,float(story.face->width)*p.x,float(story.face->height)*p.y);
            p.at(story.mine?Mine:Theirs,392,118,.5f);
            if(story.name>=0&&story.name<27)p.at(Name+story.name,408,118);
        }
    }
    {
        const UnityUiHudScope instruments(2);p.left=right;p.top=low;
        // Arcade Stage 2's instruments, in its own places: dots of a 640x480 screen round the middle of the dial.
        constexpr float x=430,y=342;constexpr std::array<float,4> top{8000,9000,10000,12000};
        const auto set=[&](int piece,float px,float py){p.middle(piece,x+px*.8f,y+py*(448.f/480.f));};
        const int dial=std::clamp(story.tachType,0,3);
        set(Dial+dial,0,0);
        const float degrees=(std::isfinite(s.rpm)?std::max(s.rpm,0.f):0.f)/top[std::size_t(dial)]*252.f-216.f,a=degrees*.017453292f;
        const float sine=std::sin(a),cosine=std::cos(a);
        const auto turn=[&](float px,float py){return std::array<float,2>{x+(px*cosine-py*sine)*.8f,y+(px*sine+py*cosine)*(448.f/480.f)};};
        p.quad(Needle,{turn(-25,-15),turn(-25,15),turn(75,-15),turn(75,15)},plain);set(Hub,0,0);
        set(SpeedPlate,5,67.5f);set(Kmh,20,78);
        const int speed=std::clamp(int(std::isfinite(s.speedKmh)?std::max(s.speedKmh,0.f):0.f),0,999);
        const std::array<int,3> digits{speed/100,speed/10%10,speed%10};bool shown=false;
        for(int i=0;i<3;++i)if((shown=shown||digits[std::size_t(i)]||i==2))set(Speed+digits[std::size_t(i)],-31+13.f*float(i),73);
        set(s.automatic?Automatic:Manual,49,62);set(Gear+std::clamp(s.gear,1,6)-1,49,72);
    }
    const UnityUiHudScope messages(0);p.left=centre;p.top=low*.5f;
    if(story.failed)p.middle(Finish+5,256,224);
    else if(story.digit>=0&&story.digit<4)p.middle(Count+story.digit,256,192);
    else if(s.timeExtended)p.middle(Extension,264,192);
    else if(story.wrong)p.middle(Wrong,256,165.7f);
}
}
