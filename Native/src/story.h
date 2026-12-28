#pragma once
// The PS2 game's story, one chapter at a time. A chapter is story.txt plus its
// pictures and voices, written by Tools/special-stage/convert.py; nothing here
// knows which chapter it is. Times are 60ths of a second, places are the
// disc's own 512x448 screen.
#include "menu_font.h"
#include "native_assets.h"
#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace idas3 {
using StoryWords=std::array<std::string,2>; // English, Japanese.
struct StoryPose{int background=0,picture=0;struct Part{bool eye=false;int row=0,first=0;float x=0,y=0;};std::vector<Part> parts;};
struct StoryEvent{int tick=0;char kind=0;std::array<std::string,4> text;}; // P pose, T page (name ja/en, words ja/en), O mouth, K hide, E end
struct StoryTalk{std::string pictures,sound;std::map<int,StoryPose> poses;std::vector<StoryEvent> events;};
struct StorySubtitle{int from=0,to=0;std::string words;}; // English for the recorded voices; '|' = new line.
struct StoryManga{std::string pictures,sound;std::vector<std::string> names;std::map<std::string,std::string> cards;std::vector<std::pair<int,std::string>> commands;std::vector<StorySubtitle> subtitles;};
// One line somebody says while racing (RACEWORDS_STnn.BIN). Its event: 1 the start, 2 the player ahead, 3 behind,
// 4 far ahead, 5 far behind, 6 gets past, 7 is passed, 10 going fast, 11 only its conditions, 12 only after another line.
struct StoryRaceLine{int id=0,event=0,priority=0,uses=-1,next=-1,clip=0,face=0;std::array<bool,4> sections{};std::array<std::array<int,2>,4> when{};};
struct StoryRaceClip{std::string sound,words;}; // words: English subtitle; '|' = new line.
// One run of a stage that has several: the stage's own fields, replaced for the second run on.
struct StoryRound{int course=-1;StoryWords goal;bool downhill=true,win=true,dark=false;int from=0,finish=0,gap=0,delay=0,hold=0,stay=0;std::vector<std::array<float,4>> rivalLine;};
struct StoryStage{
    enum class Rule{Water,Time,Battle,Thrill};
    StoryWords name,goal;Rule rule=Rule::Battle;
    int course=0,enemy=-1;bool downhill=false,night=false;unsigned limit6000=0;
    // The disc starts a race on the move: a driver brings the car to road point
    // `from` and holds it there through 3-2-1. Road points count from the grid.
    int from=0,finish=0,gap=0,lead=0,pace=100;unsigned pass6000=0; // Metres behind the rival; metres ahead to win; time to get past.
    int driver=13;                                     // Whose car the player drives: a rival number, 13 = Takumi.
    bool taped=false;                                  // The hand taped to the wheel: half the lock at full throttle.
    int earlyFrom=0,earlyTo=0;float earlyLead=0;       // Ahead by so much between these road points: the rival is beaten there.
    int thrillKmh=100,thrillSlip=150;float thrillGain=1; // Passenger meter: above this speed and drift (thousandths of 90 degrees).
    bool wet=false,joy=false;                          // Rain; the meter is Natsuki's: it only fills, and the race must be won too.
    int hold=0,blow=0;                                 // Metres he may be ahead at most, and the road point where our engine gives up: that ends the race.
    int tune=1,revLimit=0,rainAt=0,fadeAt=0;           // The car's tuning step; where our rev counter's needle stops; the road point where rain begins; seconds until our tyres fade.
    int stay=0,noPassBefore=0,delay=0;                 // He must not get this far ahead (tenths of a metre); not to be passed before this road point; frames he starts after us.
    bool win=true,dark=false;                          // The race must be won; our lamps go out close behind him.
    bool ownCar=false;                                 // The driver's own car as it is, not one the disc gives.
    StoryWords firstGoal;std::vector<StoryRound> rounds; // What to do in the first of several runs, and the runs after it.
    int driverPaint=-1,rivalPaint=-1;                  // A factory colour instead of the owner's own car; such a rival has no name in the arcade.
    std::uint32_t parts=0,rivalParts=0;bool sticker=true,raceSound=false; // Our car's body as the disc has it (the arcade's appearance word; 0: the owner's); its fully tuned sound. The rival's body likewise.
    std::vector<std::array<float,4>> rivalLine;        // Where the arcade has no road: the disc's line for the rival, and km/h.
    std::string faces;                                 // Who is speaking: pictures 0-5 by the line's own number.
    int lateFace=0;                                   // The calm one once two sections are behind them (DEFAULT01); 0 = the same one.
    std::string opponentFaces;                         // Which of them sit in the rival's car, as digits; the first is the calm one.
    std::array<int,3> ranks{};                         // Limits for B, A and S: water left, or seconds.
    std::string song;                                  // Id in music_catalog.h.
    std::vector<StoryRaceClip> clips;std::vector<StoryRaceLine> lines; // Lines in order of event.
    StoryManga manga;std::array<std::optional<StoryTalk>,3> talks; // Before the race, after a win, after a loss.
    StoryStage round(std::size_t number)const; // 0: the first run.
};
// The four-pass runs: Advanced and Expert, four roads each, for the best total time.
const std::array<StoryStage,2>& fourPassRuns();
struct StoryChapter{
    std::filesystem::path folder;StoryWords name;std::vector<StoryStage> stages;
    static StoryChapter load(const std::filesystem::path& folder); // Throws on anything malformed.
};
// Plays one manga scene or one talking scene. The voice leads the clock.
class StoryScene{
public:
    StoryScene()=default;StoryScene(const StoryScene&)=delete;StoryScene& operator=(const StoryScene&)=delete;
    ~StoryScene(){close();}
    void begin(const StoryChapter& chapter,const StoryManga& manga);
    void begin(const StoryChapter& chapter,const StoryTalk& talk);
    void close();
    // voice: seconds into the recording, or negative when it is over or silent.
    void advance(double seconds,double voice);
    void skip(){if(leaving_<0)leaving_=0;}
    bool finished()const{return leaving_>=fadeFrames;}
    bool active()const{return manga_||talk_;}
    int tick()const{return tick_;}
    std::uint32_t fadeArgb()const;
    void paint(std::vector<std::uint32_t>& target,int width,int height,bool japanese,const MenuFont& font,const NativeTextureBank* art)const;
    static constexpr int fadeFrames=15;
    static constexpr int windowArt=5,skipArt=6; // In story.idastex.
private:
    struct Panel{int state=0;std::string name;int t0=0,I=-1,L=-1,O=-1,z=0;float x=0,y=0,dx=0,dy=0,mx=0,my=0;int sd=-1,md=-1;float X=0,Y=0,shade=128,alpha=0;};
    struct Pending{int I=-1,L=-1,O=-1;std::optional<std::array<float,3>> P,M,S;};
    struct Backdrop{std::string name;float sx=0,sy=0;int sp=-1,t0=0,fi=-1,fo=-1,f0=0;float lo=0,v=128;};
    void step();
    void stepManga();void command(const std::string& text);void panel(const std::string& name,bool dark);void move(Panel&);int find(const std::string& name)const;
    void stepTalk();
    void box(std::vector<std::uint32_t>& target,int width,int height,const NativeTextureBank& art,float x,float y,float w,float h)const;
    void open(const std::filesystem::path& file,bool panels);
    const StoryManga* manga_=nullptr;const StoryTalk* talk_=nullptr;
    std::vector<NativeImage> images_,shadows_;NativeImage black_;mutable std::array<NativeImage,9> window_;
    std::map<std::string,int> index_;
    std::array<Panel,6> panels_;Pending pending_;Backdrop back_;int current_=0,order_=0;std::size_t next_=0;
    const StoryPose* pose_=nullptr;const StoryEvent* page_=nullptr;bool shown_=false,thinking_=false;int pageTick_=0,mouthTick_=0,blink_=0,blinkWait_=60;std::string mouth_;unsigned random_=1;
    double clock_=0,lastVoice_=-1,stalled_=0;int tick_=-1,end_=0,leaving_=-1;
};
// The PS2 game's WATER meter (SLPM_652.68 0019a670, rule 7): a wall hit spills
// 2.5% above 80 km/h, 5.5% above 100 and 8% above 140; nothing else spills.
// The bar glides to the new level, and pulses red once under 20%.
class StoryCup{
public:
    void reset(){*this={};}
    void step(float kmh,bool wall);
    float level()const{return level_;} // Percent.
    float shown()const{return shown_;}
    float pulse()const; // Added to red and taken from green and blue, 0 to 1.
private:
    float level_=100,shown_=100;bool wall_=false,low_=false;int timer_=0;
};
// The PS2 game's IKETANI meter (0019a670, rule 8): drifting fast fills it, faster the higher the speed; anything
// else lets it sink by 0.8% a second and a wall costs 3%. Full, he faints.
class StoryThrill{
public:
    void reset(){*this={};}
    void step(const StoryStage& stage,float kmh,float slip,bool wall); // slip: share of 90 degrees.
    float level()const{return level_;}
    float shown()const{return shown_;}
    bool rising()const{return rising_;}
    int face(bool joy=false)const{return level_>=100?3:level_>=(joy?40:41)?2:level_>=(joy?10:11)?1:0;}
private:
    float level_=0,shown_=0;bool wall_=false,rising_=false;
};
// The disc's rank for a cleared stage (SLPM_652.68 0019b3e0): 1 C, 2 B, 3 A, 4 S.
int storyRank(const StoryStage& stage,float water,float seconds);
// Picks what is said during a race (SLPM_652.68 0016d5c0, 0016e550). One step is one 60th of a second after GO.
class StoryRaceTalk{
public:
    struct Race{int section=0,place=0;float gap=0,kmh=0;bool wall=false,won=false;float meter=0,fast=120;}; // place: road point; gap: metres, the player ahead is positive; won: the rival is out.
    void reset(const std::vector<StoryRaceLine>& lines);
    // speaking: the last line is still heard. Returns a line to start, or -1.
    int step(const std::vector<StoryRaceLine>& lines,const Race& race,bool speaking);
private:
    int random(int below);int wait(int event);
    bool allowed(const StoryRaceLine& line,int index,const Race& race);
    std::array<int,13> timer_{},last_{},said_{};std::array<bool,13> due_{};
    std::vector<int> uses_;std::vector<bool> used_;
    int ticks_=0,current_=-1,event_=0,lastPriority_=-1,quiet_=0,lastClip_=-1,order_=0;bool ahead_=false,wall_=false,hit_=false,opened_=false,over_=false;unsigned random_=1;
};
// Cleared stages of one save, one bit each, and the best rank of every stage (0 = none yet).
struct StoryProgress{unsigned cleared=0;std::array<std::uint8_t,32> ranks{};};
StoryProgress loadStoryProgress(const std::filesystem::path& saveFolder);
bool saveStoryProgress(const std::filesystem::path& saveFolder,const StoryProgress& progress);
}
