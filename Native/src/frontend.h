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
enum class FrontendStage { Title, SaveSelect, Make, Car, Transmission, Mode, Course, Route, Weather, Time, Rival, Name, TuningCourse, SavedData };

// Original artwork and authored mesh chunks with native selection/navigation.
// Car-strip transforms and confirmation shrink use original 1B5880/1B5B40
// and 12EA64. Native input/navigation owns the remaining stage lifecycle.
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
    // Set while the host is drawing the highlighted file's own car into the
    // panel's box; the box is then left clear for it.
    bool saveFileCarLive=false;
    // Shared by the menu backing and live showroom camera, in canvas pixels.
    static constexpr std::array<int,4> saveCarViewport{326,181,256,126};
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
    bool saveActionsEnabled=true,saveActionsOpen=false;
    int saveActionSelected=0;
    bool saveDeleteOpen=false,saveDeleteFailed=false;
    int saveDeleteSelected=0; // No is always the initial choice; Yes requires navigation.
    int saveDeleteRequested=-1;
    bool changingSavedCar=false,savedDriverSelected=false;
    bool clickSaveMenu(float x,float y);
    bool hoverSaveMenu(float x,float y);
    void finishSaveDeletion(bool success);
    int takeSaveDeleteRequested(){const int result=saveDeleteRequested;saveDeleteRequested=-1;return result;}
    // Set once when a file is confirmed; the host decides whether that means
    // a fresh setup or straight to the mode menu.
    bool takeSaveFileChosen(){const bool result=saveFileChosen;saveFileChosen=false;return result;}
    bool takeSaveCarChangeRequested(){const bool result=saveCarChangeRequested;saveCarChangeRequested=false;return result;}
    bool takeSaveCarPreviewReset(){const bool result=saveCarPreviewReset;saveCarPreviewReset=false;return result;}
    int rivalChoice=0;
    original::OriginalBuntaEligibility buntaEligibility()const {return original::originalBuntaEligibility(battleProfile);}
    bool unsupportedModeSelected()const {return stage==FrontendStage::Mode && gameMode==original::OriginalGameMode::BuntaChallenge && buntaEligibility()!=original::OriginalBuntaEligibility::Eligible;}
    static constexpr int hakoneCourse=9,sadamineCourse=10,ennaCourse=11;
    static bool isImportedCourse(int value){return isImportedCourseId(value);}
    void enableHakoneCourse(const std::filesystem::path& root,int id=hakoneCourse);
    // This token belongs to the carousel only. The race always uses a real course ID.
    static constexpr int modsTab=-1;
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
    bool back();
    bool confirm();
    bool takeStartRequest(){const bool result=startRequested;startRequested=false;return result;}
    bool saveFileChosen=false;
    bool saveCarChangeRequested=false;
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
    bool confirmationInProgress()const{return carConfirmationFrame>=0 || (stage==FrontendStage::Name&&nameState.phase588>=2) || (stage==FrontendStage::TuningCourse&&tuningCourseMenu.phase464>=2) || (stage==FrontendStage::Title&&(titleConfirmPending||attractExit.pendingFrames348));}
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
        stage==FrontendStage::Transmission&&transmissionTransition.overlayEnabled464?original::originalTransmissionMenuFadeArgb(transmissionTransition):
        stage==FrontendStage::Name&&nameState.fadeEnabled584?original::originalNameEntryFadeArgb(nameState):
        stage==FrontendStage::TuningCourse&&tuningCourseMenu.fadeEnabled480?original::originalTuningCourseFadeArgb(tuningCourseMenu):
        stage==FrontendStage::Mode&&modeTransition.overlayEnabled456?original::originalModeMenuFadeArgb(modeTransition):choiceFadeArgb();}
    const std::vector<std::uint32_t>& paint(int width, int height);
    static int carNameChunk(int originalCarId);
    static int carImageChunk(int originalCarId);
    static std::vector<int> carsForMake(int makeIndex);
private:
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
