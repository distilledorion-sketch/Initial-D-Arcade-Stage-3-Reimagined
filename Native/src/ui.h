#pragma once
#include "course.h"
#include "physics.h"
#include "race.h"
#include "original_hud.h"
#include "original_water_cup.h"
#include "original_navigation.h"
#include "original_results.h"
#include "original_battle_hud.h"
#include "original_battle_names.h"
#include "story_hud.h"
#include "host_platform.h"
#if defined(IDAS3_PORTABLE_SCENE)
#include "menu_font.h"
#endif
#include <map>
#include <string>
#include <cstdint>

namespace idas3 {
class Frontend;
// Presentation only: an online peer is not a Legend/Bunta battle owner.
struct OnlineBattleHudState {
    bool active=false;
    bool opponentHeadlights=true;
    std::uint32_t playerCar=0,rivalCar=0;
    std::string playerName,rivalName;
    float advantage=0,rivalPositionFraction=0;
    std::int32_t frame=0;
};
struct HudBattlePresentation {
    bool online=false,mirrorEnabled=false,advantageHidden=false;
    float signedAdvantage=0;
    std::uint32_t profileMode=0,game2dCommands=0,portraitCommands=0,playerGlyphs=0,rivalGlyphs=0;
    std::uint32_t localMapMarkers=0,opponentMapMarkers=0,sectionCount=0,sectionCapacity=0,elapsed6000=0;
    std::array<std::uint32_t,4> cumulativeSections{},renderedSectionDurations{};
    std::string playerName,rivalName,playerCarCode,rivalCarCode;
};
struct UiState {
    bool menu=true,paused=false,wet=false,night=false,automatic=true,debug=false,gamepad=false,originalHandling=false;
    bool originalWeatherScenery=true,snow=false;
    bool showControls=false;
    bool suppressPauseOverlay=false;
    bool multiplayer=false;
    OnlineBattleHudState onlineBattleHud;
    bool timeExtended=false,extendedCountdown=false;
    bool rearView=false;
    std::int32_t displayedRemaining6000=0;
    bool useDisplayedRemaining=false;
    bool noTimeLimit=false;
    int tachDial=-1; // A story car's own dial; -1: the saved car's.
    bool battle=false,battleWon=false;
    std::uint32_t battleEnemy=0,battleProfileMode=0,battleRivalCar=0;bool battleNameless=false;const NativeImage* battleFace=nullptr;/* Story: the disc's own window in the portrait's place. */ // A rival the arcade has no name or face for.
    std::int32_t battleHudFrame=0;
    const StoryHud* storyHud=nullptr;StoryHudState story; // Special Stage's own display in the story's races, in place of the arcade's.
    unsigned hudIntroFrame=240; // Source race-owner age; replay/diagnostic default is settled.
    float battleAdvantage=0,battleRivalPositionFraction=0;
    int carProfile=0;
    const Course* course=nullptr;
    const VehicleState* car=nullptr;
    // The opponent, for the course map indicator; null outside a battle.
    const VehicleState* rival=nullptr;
    const RaceClock* race=nullptr;
    // The race-end announcement holds the road view before the results.
    OriginalHudState::FinishBanner finishBanner=OriginalHudState::FinishBanner::none;
    bool originalFinishOwner=false,originalFinishRecord=false;
    std::uint32_t finishNoticeFrame=0;
    const OriginalResultsState* results=nullptr;
    const OriginalBattleResultsState* battleResults=nullptr;
    double bestTime=0;
    float progress=0,fps=0;
    std::string message,musicName;
    Frontend* frontend=nullptr;
};
class Hud {
public:
    ~Hud();
    void loadOriginal(const std::filesystem::path& root);
    void resize(int w,int h);
    void setMapSize(int size){mapSize_=size>=0&&size<=2?size:0;}
    void setLightsOffAdvantage(bool hide){hideLightsOffAdvantage_=hide;}
    void setMapDisplay(int display){mapDisplay_=display>=0&&display<=2?display:0;}
    void prepareMap(std::string_view course){navigation_.find(course);} // Drawn on a loading screen, not on the first frame of the race.
    void resetWaterCup(){waterCup_.reset();storyWater_={};}
    void advanceWaterCup(float movement,const std::array<std::uint32_t,5>& cues){waterCup_.advance(movement,cues);storyWater_.advance(movement*60.f,cues);}
    void setMapZoom(int zoom){mapZoom_=zoom>=0&&zoom<=2?zoom:2;}
    const std::uint32_t* paint(const UiState& s);
    const std::uint32_t* paintResult(const OriginalBattleResultsState&,
        std::span<const std::uint32_t> tuningOverlay,bool paused,bool showControls,bool suppressPauseOverlay=false);
    // Read-only, for the development HUD chunk dump that identifies an
    // element which is not ported yet.
    const OriginalRaceHud& originalBank()const{return originalHud;}
    // The surface key the Unity UI capture identifies this overlay by.
    const std::uint32_t* overlayPixels()const{return pixels;}
    // Submissions from the most recent actual paint, never a diagnostic redraw.
    const HudBattlePresentation& lastBattlePresentation()const{return battlePresentation_;}
private:
    bool hideLightsOffAdvantage_=true;
    friend struct CourseMapTestAccess;
#if defined(IDAS3_PORTABLE_SCENE)
    std::vector<std::uint32_t> scenePixels_;
    MenuFont sceneFont_;
#else
    HDC dc=nullptr;HBITMAP bitmap=nullptr;HGDIOBJ originalBitmap=nullptr;
#endif
    std::uint32_t* pixels=nullptr;int width=0,height=0;
    // Desktop panels use a uniform logical canvas. Original sprite painters
    // retain their own source layout and edge anchors in the actual viewport.
    float sx=1,sy=1,offsetX=0,offsetY=0;
#if !defined(IDAS3_PORTABLE_SCENE)
    std::map<int,HFONT> fonts;
#endif
    OriginalRaceHud originalHud;
    OriginalTimeAttackResults originalResults;
    OriginalBattleResults originalBattleResults;
    OriginalBattleHudAssets originalBattleHud;
    OriginalBattleNames originalBattleNames;
    OriginalBattleHudAnimation battleAnimation,battleFrameAnimation;
    HudBattlePresentation battlePresentation_;
    struct PortraitAssets {NativeModel model;NativeTextureBank textures;};
    std::map<std::string,PortraitAssets> portraits;
    std::int32_t lastBattleFrame=-1;
    std::uint32_t lastBattleEnemy=0xffffffff;
    std::uint32_t lastBattleProfileMode=0xffffffff;
    bool originalHudReady=false;
    void rect(float x,float y,float w,float h,COLORREF c);
    void line(float x,float y,float xx,float yy,COLORREF c,int thick=1);
    void text(float x,float y,const std::string& text,int size,COLORREF c,bool bold=false);
    void label(float x,float y,const std::string& text,int size,COLORREF c,bool bold=false);
    // The source draws a window of the course around the player rather than
    // the whole route: the view turns with the car so the road ahead is always
    // up, the player sits fixed inside the frame, and the opponent appears
    // only while inside that window.
    void map(const Course& course,float x,float y,float w,float h,
        const VehicleState& player,const VehicleState* rival,int cardNavigation=0,
        bool night=false,float progress=-1,float rivalProgress=-1,const StoryHud* disc=nullptr); // disc: its cup, when the cup is chosen; the map stays the arcade's.
    // The whole authored route, for the course-selection panel.
    void routePreview(const Course& course,float x,float y,float w,float h);
    // The map field is see-through in the cabinet artwork, so it writes its
    // own alpha into the overlay rather than going through the solid fill.
    // Device-space map primitives. Unity collects UI triangles rather than
    // reading the pixel buffer, so these carry their own alpha through the
    // same helpers the rest of the HUD uses.
    void mapFill(float x,float y,float w,float h,COLORREF color,unsigned alpha);
    void mapStroke(float x0,float y0,float x1,float y1,COLORREF color,float thickness);
    // The desktop path forces alpha onto everything GDI drew, which would
    // flatten the map's see-through field. The map owns its own alpha, so it
    // records its frame and that pass leaves it alone.
    int mapSize_=0,mapZoom_=2,mapDisplay_=0;
    OriginalWaterCup waterCup_;StoryWater storyWater_;
    OriginalWaterCupArtwork waterCupArtwork_;
    OriginalNavigation navigation_;
    int mapX0_=0,mapY0_=0,mapX1_=0,mapY1_=0;
};
}
