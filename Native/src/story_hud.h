#pragma once
#include "native_assets.h"
#include "original_hud.h"
#include <array>
#include <span>
namespace idas3 {
// What the disc's window at the right shows: who is speaking, or the rival (or passenger) while nobody is.
struct StoryHudState {
    const NativeImage* face=nullptr;
    int name=-1;                // rview_rname00-26.
    bool mine=false;            // A green lamp: the driver or somebody riding along. Red: the rival.
    bool battle=false,laps=false,cleared=false,failed=false;
    bool cup=false;             // The water cup has the window while nobody speaks.
    bool wrong=false,retired=false,blown=false; // Going the wrong way; the rival gave up; our engine did.
    float advantage=0;          // Metres; + in front.
    int digit=-1;               // 3, 2, 1, 0 = GO!, -1 = none.
    int tachType=0;
};
// The disc's paper cup (00159030): the water swings on a wave that driving, sliding and hitting things make larger.
class StoryWater {
public:
    void advance(float metresPerSecond,const std::array<std::uint32_t,5>& cues);
    int frame()const{return frame_;}            // 0-59; 29 is level.
    int spray()const{return sprayAge_<8?sprayAge_/2:-1;} // 0-3 while some of it flies out.
    bool sprayLeft()const{return left_;}
private:
    float phase_=0,size_=0,step_=0;int frame_=29,sprayAge_=8;bool left_=false;
};
// Special Stage's own race display (SLPM_652.68 00169a50, 00158660, 0016c4f0, 0016ca00), from story/hud.idastex.
class StoryHud {
public:
    void load(const std::filesystem::path& file){sheet_=NativeTextureBank::load(file);if(sheet_.size()!=3)sheet_={};}
    bool ready()const{return sheet_.size()==3;}
    // Everything but the map, the mirror and the story's own meters. The disc's 512 x 448 screen fills 640 x 480 here;
    // its left and right halves keep to the edges of a wider one.
    void paint(std::span<std::uint32_t> argb,int width,int height,const OriginalHudState& race,const StoryHudState& story,const StoryWater& water)const;
    // The cup the map can be swapped for (00158e30), at the map's place.
    void cup(std::span<std::uint32_t> argb,int width,int height,const StoryWater& water)const;
private:
    NativeTextureBank sheet_;
};
}
