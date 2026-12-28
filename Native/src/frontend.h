#pragma once
#include "native_assets.h"
#include "imported_course_catalog.h"
#include "time_attack_records.h"
#include <functional>
#include "original_mode_menu.h"
#include "original_mode_menu_transition.h"
#include "original_battle_profile.h"
#include "original_bunta_setup.h"
#include "original_frontend_transition.h"
#include "original_attract.h"
#include "original_gasstand_attract.h"
#include "menu_font.h"
#include "story.h"
#include "story_hud.h"
#include "original_attract_cards.h"
#include "original_demo_data.h"
#include "original_demo_overlays.h"
#include "original_ranking_playback.h"
#include "original_car_menu_transition.h"
#include "original_transmission_menu_transition.h"
#include "original_car_color_selection.h"
#include "original_selection_music.h"
#include "original_name_entry_presentation.h"
#include "original_tuning_course_menu.h"
#include "original_tuning_course_presentation.h"
#include "original_driver_entry_route.h"
#include "original_saved_data.h"
#include <array>
#include <filesystem>
#include <future>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace idas3 {
enum class FrontendStage { Title, SaveSelect, Make, Car, Transmission, Mode, Course, Route, Weather, Time, Rival, Name, TuningCourse, SavedData, Garage, Story, Passes, Replays };

// Original artwork and authored mesh chunks with native selection/navigation.
// Car-strip transforms and confirmation shrink use original 1B5880/1B5B40
// and 12EA64. Native input/navigation owns the remaining stage lifecycle.
// Pictures in story/story.idastex (Tools/special-stage/art.py).
enum StoryArt { StoryHead=0,StoryDetails=1,StoryMap=4,StoryMeterFrame=7,StoryMeterBar=8,StoryMeterDial=9,
    StoryResultTime=11,StoryResultBattle=12,StoryResultWater=13,StoryRankS=14,StoryResultClear=19,StoryResultFailed=20,StoryResultDigits=21,
    StoryThrillFrame=38,StoryTapeFrame=41,StoryJoyFrame=44,StoryRoadMaps=47,StoryGripFrame=55,StoryTileBurning=56,StoryDim=57,StoryArtCount=58 }; // 10 is unused. StoryDim: its own tile, unchosen. // Each meter: frame, bar, dial.
class Frontend {
public:
    struct AttractAudioEvent {unsigned child=0,sourceFrame=0;bool finished=false,startAccepted=false;};
    FrontendStage stage = FrontendStage::Title;
    enum class BattlePage { Closed, Card, SavedCar, Make, Model, Gearbox, Course, Route, Surface, Time, Waiting, Selected, Loading, AcceptChallengers, EnterBattle };
    struct BattleEntry {
        BattlePage page=BattlePage::Closed;
        static bool usesSelectionMusic(BattlePage p){return p>=BattlePage::Course&&p<=BattlePage::Selected;}
        int focus=0,seconds=0,frame=0,make=0,car=0,course=0,flags=0;
        unsigned points=0,wins=0,battles=0,streak=0,level=1;
        std::array<unsigned,36> times{};
        std::array<int,5> courseTiles{};
        unsigned paint=0,fade=0;
        int confirmFrame=-1,tileSlot=2,scroll=0,leadingTile=0,trailingTile=0;
        int modFocus=0;
        std::vector<int> sharedModCourses;
        std::vector<unsigned> driverGlyphs;
        original::OriginalBattleProfile cardProfile;
        std::string driver,musicHint,caption,music;
    } battleEntry;
    const std::vector<std::uint32_t>& paintBattleEntry(int width,int height);
    std::array<Idas3BattleRecord,35> savedBattleRecords{};
    std::vector<std::uint32_t> battleCanvas,battleOutput;
    NativeImage battleLogoBackdrop;
    int make = 6, car = 0, course = 3;
    bool automatic = true, reverse = false, wet = false, night = false;
    bool liveCarPreview = false;
    original::OriginalGameMode gameMode=original::OriginalGameMode::TimeAttack;
    original::OriginalBattleProfile battleProfile=original::makeOriginalFreshBattleProfile();
    // One driver per slot, with a remembered active car. The host fills these
    // in from the slot store; the menu only displays and chooses.
    struct SaveFileSummary {
        bool used=false;
        std::string name,car,grade,lastPlayed;
        std::uint64_t playedSeconds=0;
        unsigned level=0; // Exact battle level used by aura; zero means unavailable.
    };
    std::array<SaveFileSummary,5> saveFiles{};
    // Non-ASCII driver names use the recovered alphabet rather than the UI face.
    std::function<void(std::span<std::uint32_t>,int,int,const std::string&,float,float,float,float)> paintSaveName;
    MenuFont menuFont;
    std::array<MenuFont,2> localizedMenuFonts;
    // In-memory host lookup; menu painting never reads save files.
    std::function<TimeAttackBest(unsigned,unsigned,unsigned)> timeAttackBest;
    std::function<TimeAttackEntry(unsigned,unsigned,unsigned)> importedPersonalBest;
    std::array<std::uint32_t,3> courseRecordTimes()const;
    std::array<unsigned,3> courseRecordCars()const;
    int saveSelected=0;
    bool saveDeleteEnabled=true;
    bool saveDeleteOpen=false,saveDeleteFailed=false;
    int saveDeleteSelected=0; // No is always the initial choice; Yes requires navigation.
    int saveDeleteRequested=-1;
    bool changingSavedCar=false,savedDriverSelected=false;
    bool requestSaveDelete(); // Opens the question for a used slot.
    void cancelSaveChoice(){carConfirmationFrame=-1;} // The host could not open it.
    bool clickSaveMenu(float x,float y);
    bool hoverSaveMenu(float x,float y);
    void finishSaveDeletion(bool success);
    int takeSaveDeleteRequested(){const int result=saveDeleteRequested;saveDeleteRequested=-1;return result;}
    // Set once when a file is confirmed; the host decides whether that means
    // a fresh setup or straight to the mode menu.
    bool takeSaveFileChosen(){const bool result=saveFileChosen;saveFileChosen=false;return result;}
    bool takeSaveCarPreviewReset(){const bool result=saveCarPreviewReset;saveCarPreviewReset=false;return result;}
    int rivalChoice=0;
    original::OriginalBuntaEligibility buntaEligibility()const {return original::originalBuntaEligibility(battleProfile);}
    bool unsupportedModeSelected()const {return stage==FrontendStage::Mode && !garageTile && gameMode==original::OriginalGameMode::BuntaChallenge && buntaEligibility()!=original::OriginalBuntaEligibility::Eligible;}
    static constexpr int hakoneCourse=9,sadamineCourse=10,ennaCourse=11;
    static bool isImportedCourse(int value){return isImportedCourseId(value);}
    void enableHakoneCourse(const std::filesystem::path& root,int id=hakoneCourse);
    // This token belongs to the carousel only. The race always uses a real course ID.
    static constexpr int modsTab=-1,passTab=-2; // Rows of the course selector that are not one road.
    bool passOffered=false; // A save is in use.
    bool passTile=false;                        // Time Attack's Four Passes is chosen there; course keeps the road before it.
    bool passesOffered()const;                  // It needs a save, and its art.
    void drawPassTile(int width,int height,float x,float y,float scale);
    void drawPassPreview(int width,int height);
    std::vector<int> courseChoices()const;
    bool coursePointerActive()const;
    bool scrollModsAt(float x,float y,int delta);
    bool modsPickerOpen()const{return coursePointerActive()&&modsFocus!=ModsFocus::Closed;}
    bool coursePointer(float x,float y,bool click);
    void initialize(const std::filesystem::path& rootPath,bool preloadArtwork=false);
    // A covering lobby keeps Mode's entry fade, artwork and music alive,
    // while its input, profile countdown and exit transition stay suspended.
    void advance(double seconds,bool modeCovered=false);
    void change(int delta);
    void changeColor(int delta);
    unsigned selectedColor()const;
    // Loading another native car profile keeps source per-screen selection
    // state separate from persistent progress and saved appearance.
    void driverProfileLoaded();
    // Full Tune may choose a stock saved car's package without repeating its
    // driver name or transmission setup. Confirmation returns to Mode.
    void selectSavedCarTuningCourse();
    // Continue and Change Car choose transmission without repeating driver
    // setup. The host persists the profile only after the owner completes.
    void selectSavedCarTransmission(bool returnToCar=false);
    void selectSavedData();
    // Renewal selectors edit a draft. The host must save it before showing completion.
    void selectInspectionCompletion();
    void beginCarInspection();
    void cancelCarInspection();
    bool inspectingCar()const{return inspectionActive;}
    bool takeInspectionCommit(){const bool result=inspectionCommitRequested;inspectionCommitRequested=false;return result;}
    bool takeInspectionComplete(){const bool result=inspectionCompleteRequested;inspectionCompleteRequested=false;return result;}
    bool takeInspectionCancel(){const bool result=inspectionCancelRequested;inspectionCancelRequested=false;return result;}
    void nextSavedDataPage(){if(stage==FrontendStage::SavedData&&savedData_)savedData_->nextPage();}
    const original::OriginalSavedData* savedData()const{return savedData_.get();}
    void setNameSteering(float steering);
    const original::OriginalNameEntryState& nameEntryState()const{return nameState;}
    const OriginalNameEntryPresentation& nameEntryPresentation()const{return *namePresentation;}
    const original::OriginalTuningCourseMenu& tuningCourseState()const{return tuningCourseMenu;}
    const OriginalTuningCoursePresentation& tuningCoursePresentation()const{return *tuningPresentation;}
    std::vector<unsigned> takeMenuCueIds(){auto result=std::move(menuCueIds);menuCueIds.clear();return result;}
    bool takeDriverProfileCommit(){const auto result=driverProfileCommit;driverProfileCommit=false;return result;}
    // Distinct from name commit: emitted once only after the source name child
    // exits. The host saves the final profile before marking native setup done.
    bool takeDriverSetupCompleted(){const bool result=driverSetupCompleted;driverSetupCompleted=false;return result;}
    // Garage, opened from Mode with VIEW CHANGE. The host lists the open
    // save's cars, carries out each request and owns every write.
    enum class GaragePage { Menu, Select, Tuning, Delete, Confirm, Parts, PartConfirm };
    enum class GarageRequest { None, SelectCar, CarChosen, TuneUp, BuyPart, NewCar, DeleteCar };
    GaragePage garagePage=GaragePage::Menu;
    bool garageOffered=false,garageExterior=false,garageYes=false;
    bool garageTile=false; // The fourth choice on Select Game Mode.
    // ---- Story (story_page.inl) ----
    bool storyTile=false; // The fifth choice. garageTile is set with it: both sit below the arcade's three.
    StoryChapter story;
    int storyChosen=0,storyRequest=-1;unsigned storyCleared=0;std::array<std::uint8_t,32> storyRanks{};StoryWords storyNote;
    bool storyAvailable();
    // ---- The four-pass run and the replays (extra_page.inl) ----
    int moreTile=0; // The sixth choice: 1 replays. garageTile is set with it. Four Passes is in Time Attack's course selector.
    struct PassBest{std::uint32_t ticks=0;int car=-1;};static constexpr std::size_t passBoardRows=5;
    struct ReplayRow{std::string path,player,opponent,date;int condition=0,weather=0,night=0,car=-1,manual=0,mode=0,opponentCar=-1;std::uint32_t ticks=0;};
    int passChosen=0,passRequest=-1,replayChosen=0,replayRequest=-1,moreNoteFrames=0;std::array<std::vector<PassBest>,2> passBoards;int passNew=-1;std::vector<ReplayRow> replayRows;StoryWords moreNote;
    bool moreAvailable(); // Needs nothing of the story: that comes from the player's own Special Stage disc.
    static std::string passTime(std::uint32_t ticks);static std::string passCar(int car);
    // The added pages: Japanese on the Japanese disc or with Japanese custom menus.
    static int addedLanguage(){return originalUiLanguage()==1?1:customMenuLanguage();}
    bool storyJapanese()const{return addedLanguage()==1;}
    const MenuFont& storyFont()const{return storyJapanese()?storyFontJapanese:menuFont;}
    const StoryHud& storyRaceHud()const{return storyDisplay;} // story/hud.idastex; not ready when an older story folder lacks it.
    const NativeTextureBank& storyArt()const{return storyArts[storyJapanese()?1:0];}
    std::array<bool,2> garageCanFit{}; // Tune Up, Exterior.
    bool garageNewCar=false,garageCourse=false; // Visits that return to the garage.
    int garageItem=1,garageCar=0;
    unsigned garageCurrent=0;
    std::vector<unsigned> garageCars;
    // Tuning > Exterior. The host lists what the current car can wear, by kind:
    // hood, mirrors, spoiler, muffler, wheels, sticker. An empty kind is grey.
    struct GaragePart { unsigned index=0,slot=0,value=0,price=0; int logo=-1,type=-1; bool fitted=false,removes=false; unsigned step=0; std::string name; unsigned rim=0; std::string from; unsigned spoiler=0; }; // Price 0 is free and not asked about.
    static constexpr int garageKinds=6;
    std::array<std::vector<GaragePart>,garageKinds> garageParts;
    bool garageRoof=false;     // The first kind is a roof on this car.
    bool garagePartsOpen=false; // Sold only after the first set of tune ups.
    unsigned garageBalance=0;
    int garageKind=-1,garagePart=0;
    bool choosingGaragePart()const{return stage==FrontendStage::Garage&&garagePage==GaragePage::Parts;}
    const GaragePart* garageShownPart()const{
        if(stage!=FrontendStage::Garage||(garagePage!=GaragePage::Parts&&garagePage!=GaragePage::PartConfirm)||garageKind<0)return nullptr;
        const auto& list=garageParts[std::size_t(garageKind)];
        return garagePart>=0&&garagePart<int(list.size())?&list[std::size_t(garagePart)]:nullptr;
    }
    std::string garageNote,garageCarName,garagePoints;
    std::array<std::string,2> garageInfo; // Tune Up, Exterior.
    bool garageAvailable();
    // As addedLanguage, when its pictures are installed.
    bool garageJapanese()const{return garageJapaneseReady&&addedLanguage()==1;}
    std::string garageWords(std::string_view english)const;
    bool openGarage();
    void openGaragePage(GaragePage page);
    int garageShownCar()const;
    bool choosingGarageColor()const{return stage==FrontendStage::Garage&&garagePage==GaragePage::Select;}
    // Select a Car's gear screen. It returns to the garage either way.
    void selectGarageTransmission();
    bool garageTransmissionOpen()const{return garageTransmission&&stage==FrontendStage::Transmission;}
    GarageRequest takeGarageRequest(){const auto result=garageRequest;garageRequest=GarageRequest::None;return result;}
    const std::vector<std::uint32_t>& paintGarageQuestion();
    void fadeInGarage(){carFrame=0;}
    // The menus' own showroom picture, for the shop when the garage opened it.
    void paintGarageRoom(std::vector<std::uint32_t>& target,int width,int height);
    bool back();
    bool confirm();
    bool takeStartRequest(){const bool result=startRequested;startRequested=false;return result;}
    bool saveFileChosen=false;
    bool saveFadeIn=false;
    bool saveCarPreviewReset=false;
    bool showingGasstand()const{return stage==FrontendStage::Title&&attractChildId==11;}
    void paintMenuMargins(std::span<std::uint32_t> target,int width,int height)const;
    void advanceMenuBackdrop(double seconds);
    unsigned attractChild()const{return attractChildId;}
    enum class LiveAttractPhase { Inactive, Buffer, Ready };
    LiveAttractPhase liveAttractPhase()const;
    void finishLiveAttract();
    // Source gear/view edges, consumed once at the next original60Hz tick.
    void queueRankingInput(original::OriginalRankingPageInput input){
        if(stage==FrontendStage::Title&&attractChildId==12){
            rankingInput.detailPressed|=input.detailPressed;
            rankingInput.nextConditionPressed|=input.nextConditionPressed;
        }
    }
    // Only the private visual diagnostic calls this; ordinary users reach
    // child12 through the original attract sequence and gear/view inputs.
    void prepareRankingAttractFixture(unsigned modelPage);
    unsigned attractFrame()const{return titleFrame;}
    const original::OriginalDemoData& demoData()const{return attractDemo;}
    original::OriginalDemoCursor demoCursor()const{return displayedDemoCursor;}
    const original::OriginalRankingPlayback& rankingState()const{return rankingPlayback;}
    std::optional<original::OriginalRankingRecords> localRanking;
    const original::OriginalRankingRecords& rankingData()const{return localRanking?*localRanking:rankingRecords;}
    std::vector<AttractAudioEvent> takeAttractAudioEvents(){auto result=std::move(attractAudioEvents);attractAudioEvents.clear();return result;}
    std::vector<original::OriginalSelectionMusicCommand> takeSelectionMusicCommands(){auto result=std::move(selectionMusicCommands);selectionMusicCommands.clear();return result;}
    const original::OriginalSelectionMusicState& selectionMusicState()const{return selectionMusic;}
    void endSelectionMusic(std::int32_t scene=4);
    void advanceBattleSelectionMusic(double seconds);
    void paintAttractPrompts(std::span<std::uint32_t>,int width,int height)const;
    void paintLiveAttract(const std::string& name,int level,int announce);
    unsigned attractScript()const{return gasstand.state().script;}
    bool confirmationInProgress()const{return carConfirmationFrame>=0 || garageBackFrame>=0 || (stage==FrontendStage::Name&&nameState.phase588>=2) || (stage==FrontendStage::TuningCourse&&tuningCourseMenu.phase464>=2) || (stage==FrontendStage::Title&&(titleConfirmPending||attractExit.pendingFrames348));}
    bool inputReady()const{return !confirmationInProgress() &&
        (stage!=FrontendStage::SavedData || (savedData_&&savedData_->ready())) &&
        (stage!=FrontendStage::Make || (observedStage==stage&&stageInitialized&&makerTransition.phase448==1)) &&
        (stage!=FrontendStage::Car || (observedStage==stage&&stageInitialized&&carTransition.phase456==1)) &&
        (stage!=FrontendStage::Transmission || (observedStage==stage&&stageInitialized&&transmissionTransition.phase476==1)) &&
        (stage!=FrontendStage::Name || (observedStage==stage&&stageInitialized&&nameState.phase588==1)) &&
        (stage!=FrontendStage::TuningCourse || (observedStage==stage&&stageInitialized&&tuningCourseMenu.phase464==1)) &&
        (stage!=FrontendStage::Mode || (observedStage==stage&&stageInitialized&&modeTransition.phase468==1));}
    std::uint32_t screenFadeArgb()const{return selectionExitFrame>=0?(std::uint32_t(std::min(selectionExitFrame,15)*255/15)<<24):stage==FrontendStage::Title?(titleExitBlack?0xff000000u:attractChildId==11?original::originalGasstandFadeArgb(gasstand.state()):attractChildId>=3&&attractChildId<=5?attractCards.fadeArgb():titleFade):
        stage==FrontendStage::SavedData&&savedData_?savedData_->fadeArgb():
        stage==FrontendStage::Make&&makerTransition.overlayEnabled460?original::originalMakerFadeArgb(makerTransition):
        stage==FrontendStage::Car&&carTransition.overlayEnabled472?original::originalCarMenuFadeArgb(carTransition):
        garageTransmissionOpen()&&garageBackFrame>=0?garageFadeArgb():
        stage==FrontendStage::Transmission&&transmissionTransition.overlayEnabled464?original::originalTransmissionMenuFadeArgb(transmissionTransition):
        stage==FrontendStage::Name&&nameState.fadeEnabled584?original::originalNameEntryFadeArgb(nameState):
        stage==FrontendStage::TuningCourse&&tuningCourseMenu.fadeEnabled480?original::originalTuningCourseFadeArgb(tuningCourseMenu):
        stage==FrontendStage::Mode&&modeTransition.overlayEnabled456?original::originalModeMenuFadeArgb(modeTransition):choiceFadeArgb();}
    const std::vector<std::uint32_t>& paint(int width, int height);
    static int carNameChunk(int originalCarId);
    static int carImageChunk(int originalCarId);
    static std::vector<int> carsForMake(int makeIndex);
private:
    bool storyChecked=false,storyReady=false;
    std::array<NativeTextureBank,2> storyArts;StoryHud storyDisplay;
    MenuFont storyFontJapanese;
    bool openStory();
    bool moreChecked=false,moreReady=false;
    std::array<NativeTextureBank,2> moreArts;
    bool morePage()const{return stage==FrontendStage::Passes||stage==FrontendStage::Replays;}
    void drawMoreArt(std::vector<std::uint32_t>& target,int index,float x,float y,float opacity=1);
    void paintMoreTile();
    void changeMore(int delta);
    void confirmMore();
    bool advanceMorePage();
    const std::vector<std::uint32_t>& paintMore();
    void changeStory(int delta);
    bool storyOpen(int index)const;
    void confirmStory();
    bool advanceStoryPage();
    const std::vector<std::uint32_t>& paintStory();
    void drawStoryArt(std::vector<std::uint32_t>& target,int index,float x,float y,float scale=1,float opacity=1);
    float drawStoryText(std::vector<std::uint32_t>& target,std::string_view text,float x,float y,float size,float room,std::uint32_t color);
    GarageRequest garageRequest=GarageRequest::None;
    NativeTextureBank garageArt,garageArtJapanese;
    MenuFont garageFontJapanese;
    bool garageArtChecked=false,garageArtReady=false,garageJapaneseReady=false;
    const MenuFont& garageFont()const{return garageJapanese()?garageFontJapanese:menuFont;}

    std::vector<std::uint32_t> garageQuestion,garageModeCanvas;
    std::vector<int> garageQuestionKey;
    void changeGarage(int delta);
    void selectGarageKind(int kind);
    void changeGaragePart(int delta);
    void drawGarageParts();
    int garagePaint=-1; // Chosen in Select a Car but not saved yet.
    bool garageTransmission=false;
    unsigned savedColor()const;
    void backGarage();
    void confirmGarage();
    void finishGarageConfirm();
    bool advanceGarage();
    const std::vector<std::uint32_t>& paintGarage();
    int garageBackFrame=-1;
    // These pages are drawn straight on the moving logo pattern.
    bool movingPage()const{return stage==FrontendStage::SaveSelect||stage==FrontendStage::Story||morePage()||(stage==FrontendStage::Garage&&garagePage==GaragePage::Menu);}
    void beginMovingPage();
    const std::vector<std::uint32_t>& paintSaves();
    void chooseGarageTile();
    void changeMode(int delta);
    bool advanceGarageTile();
    // Glow and burning letters go out together for two frames in eight, as the arcade's three do.
    bool modeTileLit()const{return modeConfirmationPhase<.009999999776482582f||modeConfirmationPhase>.5f||(modeState.selectedFrames&6u);}
    float modeTileBurns()const{return modeConfirmationPhase>0&&modeTileLit()?std::min(2.f-2.f*modeConfirmationPhase,1.f):0.f;}
    std::uint32_t garageFadeArgb()const;
    bool garageTileLit()const{return carConfirmationFrame<0||(carConfirmationFrame&6);}
    const std::vector<std::uint32_t>& paintGarageTile(const std::vector<std::uint32_t>& mode);
    void drawGarageArt(std::vector<std::uint32_t>& target,int index,float x,float y,float opacity=1);
    void drawGarageCentered(std::vector<std::uint32_t>& target,int index,float x,float y);
    void drawGarageText(std::vector<std::uint32_t>& target,std::string_view text,float x,float y,float size,float maxWidth);
    std::uint32_t choiceFadeArgb()const;
    std::map<int,NativeTextureBank> importedArtworks;
    static constexpr int visibleModRows=9;
    int firstModRow=0;
    NativeTextureBank& importedArtwork(int id){return importedArtworks[id];}
    const NativeTextureBank& importedArtwork(int id)const{return importedArtworks.at(id);}
    enum class ModsFocus { Closed, Tracks, Direction, Surface, Time, Start };
    ModsFocus modsFocus=ModsFocus::Closed;
    std::vector<int> installedModCourses;
    int lastModCourse=-1;
    int carouselChoice()const;
    void selectModTrack(int id);
    void stepModsFocus(int delta);
    void drawModsPicker(int width,int height,const std::vector<int>& courses);
    void drawModsTile(int width,int height,float x,float y,float scale);
    void drawHakoneBackdrop(int width,int height);
    struct Bank { NativeModel model; NativeTextureBank textures; };
    std::filesystem::path projectRoot,assetRoot;
    std::map<std::string, Bank> banks;
    std::future<std::map<std::string,Bank>> preloadedBanks;
    std::vector<std::uint32_t> pixels;
    std::vector<std::uint32_t> staticPixels;
    std::vector<std::uint32_t> displayPixels;
    std::vector<std::uint32_t> previousModePaintKey;
    const std::vector<std::uint32_t>* displayedCanvas=nullptr;
    std::uint64_t canvasRevision=0,displayedRevision=0;
    std::uint64_t menuBackdropFrame=0,displayedBackdropFrame=0;
    int displayedWidth=0,displayedHeight=0;
    // 196CE0 changes only its selected glow during confirmation. Keep both
    // complete compositions, including their original depth ordering.
    std::array<std::vector<std::uint32_t>,2> rivalPixels;
    std::vector<int> rivalCacheKey;
    std::vector<int> previousKey;
    std::vector<int> previousMotionKey;
    int carouselMake=-1, carouselCar=-1, carouselSlot=0, carouselScroll=0;
    int displayedScroll=0, carConfirmationFrame=-1;
    // Time Attack owner+440 during phase3: AA0 at1, Stop after exceeding15.
    int selectionExitFrame=-1;
    int carouselCourse=-1, courseSlot=0, courseScroll=0, displayedCourseScroll=0;
    int buntaBadgeCourse=-1;
    std::uint32_t buntaBadgeFrame=0;
    std::uint32_t carFrame=0;
    double frameRemainder=0;
    double menuBackdropRemainder=0;
    NativeTextureBank titleExtension,creditTextures;
    NativeSpriteBank creditSprites;
    bool hasTitleExtension=false;
    bool startRequested=false;
    bool savedCarTuningCourse=false;
    bool inspectionActive=false;
    bool inspectionCompleteRequested=false,inspectionCancelRequested=false;
    bool inspectionCommitRequested=false,inspectionAwaitingSave=false;
    bool savedCarTransmission=false,savedTransmissionReturnToCar=false;
    original::OriginalModeMenu modeMenu;
    original::OriginalModeMenuState modeState;
    original::OriginalModeMenuTransition modeTransition;
    bool modeConfirmPending=false;
    float modeConfirmationPhase=0;
    FrontendStage observedStage=FrontendStage::Title;
    bool stageInitialized=false,makerConfirmPending=false;
    original::OriginalMakerTransition makerTransition;
    float makerConfirmationPhase=0;
    original::OriginalAttractExitState attractExit;
    original::OriginalGasstandAttract gasstand;
    original::OriginalAttractCards attractCards;
    original::OriginalAttractTitleState attractTitle;
    original::OriginalDemoData attractDemo;
    original::OriginalDemoOverlays demoOverlays;
    original::OriginalDemoCursor attractDemoCursor,displayedDemoCursor;
    bool attractDemoWrapped=false;
    original::OriginalRankingPlayback rankingPlayback;
    original::OriginalRankingPageInput rankingInput{};
    original::OriginalRankingRecords rankingRecords;
    std::vector<AttractAudioEvent> attractAudioEvents;
    original::OriginalSelectionMusicState selectionMusic;
    std::vector<original::OriginalSelectionMusicCommand> selectionMusicCommands;
    FrontendStage selectionMusicObservedStage=FrontendStage::Title;
    bool selectionMusicStageInitialized=false;
    bool gasstandLoaded=false;
    unsigned attractChildId=3;
    unsigned titleFrame=0,nextAttractScript=0;
    std::uint32_t titleFade=0;
    bool titleConfirmPending=false,titleExitBlack=false;
    bool liveHandoff=false,liveReturnTitle=false;
    original::OriginalCarMenuTransition carTransition;
    bool carConfirmPending=false,carCancelPending=false;
    float carConfirmationPhase=0;
    original::OriginalTransmissionMenuTransition transmissionTransition;
    bool transmissionConfirmPending=false;
    float transmissionConfirmationPhase=0;
    original::OriginalCarColorSelection colorSelection;
    original::OriginalNameEntryTables nameTables;
    original::OriginalNameEntryState nameState;
    original::OriginalNameEntryInput nameInput;
    std::unique_ptr<original::OriginalSavedData> savedData_;
    std::unique_ptr<OriginalNameEntryPresentation> namePresentation;
    std::unique_ptr<original::OriginalTuningData> tuningData;
    std::unique_ptr<OriginalTuningCoursePresentation> tuningPresentation;
    original::OriginalTuningCourseMenu tuningCourseMenu;
    unsigned tuningCourseSelected=0;
    bool tuningCourseConfirmPending=false,nameCommittedForVisit=false,driverSetupCompleted=false;
    std::vector<unsigned> menuCueIds;
    bool driverProfileCommit=false;
    std::uint8_t pendingColorButtons=0;
    int colorSelectionMake=-1;
    void initializeColorSelection();
    void synchronizeStage();
    void synchronizeSelectionMusicStage();
    void appendSelectionMusic(const original::OriginalSelectionMusicCommands&);
    void enterAttractChild(unsigned child);
    void advanceAttractChild();
    Bank& bank(const std::string& name);
    void collectPreloadedArtwork();
    void synchronizeCarousel();
    void drawCarCarousel(int width,int height);
    void drawCarColorIndicator(int width,int height,unsigned paint,unsigned count);
    void drawMakeStrip(int width,int height);
    void synchronizeCourseCarousel();
    void drawCourseCarousel(int width,int height);
    void drawCourseRecords(int width,int height);
    void drawBuntaCourseProgress(int width,int height);
    void drawChoiceMenu(int width,int height,bool movingWidgets);
    void selectRival();
    void selectBuntaCourse();
    void drawRivalMenu(int width,int height);
    const std::vector<std::uint32_t>& paintOriginalCanvas();
    void draw(const std::string& name, int chunk, int width, int height,
              float x=0, float y=0, float multiplier=1, float opacity=1);
};
}
