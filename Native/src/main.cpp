#include "course_doubles.h"
#include "scene_skip_gate.h"
#include "file_warmer.h"
#include "original_rival_appearance_catalog.h"
#include "renderer.h"
#include "wet_weather.h"
#include "online_car_selection.h"
#include "online_result_reward.h"
#include "online_result_screen.h"
#include "unity_ui_capture.h"
#include "imported_course.h"
#include "native_multiplayer.h"
#include "native_load_keepalive.h"
#include "original_feedback_presentation.h"
#include "multiplayer_battle_record.h"
#include "ui.h"
#include "audio.h"
#include "race_music_selection.h"
#include "time_attack_ghost.h"
#include "time_attack_season.h"
#include "frontend.h"
#include "garage_words_ja.h"
#include "local_card_plays.h"
#include "original_legend_menu.h"
#include "car_catalog.h"
#include "original_car_color_catalog.h"
#include "akina_scene.h"
#include "akina_background.h"
#include "original_driving_session.h"
#include "original_driving_clock.h"
#include "native_platform_clock.h"
#include "online_race_link.h"
#include "online_replay_recording.h"
#include "original_host_input.h"
#include "host_steering_smoothing.h"
#include "original_start_camera.h"
#include "original_live_camera.h"
#include "original_start_grid.h"
#include "original_race_start.h"
#include "original_offline_finish_presentation.h"
#include "chase_camera.h"
#include "original_chase_camera.h"
#include "race_camera_interpolation.h"
#include "race_camera_clearance.h"
#include "car_shadow.h"
#include "driving_effects.h"
#include "roadside_dust_presentation.h"
#include "original_rain_presentation.h"
#include "original_snow_presentation.h"
#include "original_ending_lamp_trails.h"
#include "original_ending_backfire.h"
#include "original_ending_lens_flare.h"
#include "car_smoke_state.h"
#include "replay_roadside_dust_playback.h"
#include "replay_car_smoke_playback.h"
#include "backfire_presentation.h"
#include "environment_presentation.h"
#include "original_ending_leaves.h"
#include "race_arcade_effects.h"
#include "arcade_car_shadow.h"
#include "drawn_road.h"
#include "original_ending_tire_marks.h"
#include "headlight_glare.h"
#include "original_ending_headlight_glare.h"
#include "hud_drift_indicator.h"
#include "hud_analog_presentation.h"
#include "car_presentation.h"
#include "car_pose_interpolation.h"
#include "imported_road_presentation.h"
#include "online_visual_correction.h"
#include "original_number_plate.h"
#include "original_car_dimensions.h"
#include "original_car_body_position.h"
#include "original_battle_profile.h"
#include "course_insertion_cache.h"
#include "original_battle_metrics.h"
#include "original_legend_progress.h"
#include "original_bunta_setup.h"
#include "original_bunta_results.h"
#include "original_bunta_visit.h"
#include "original_time_attack_visit.h"
#include "original_battle_result_animation.h"
#include "original_tuning.h"
#include "original_result_tuning_visit.h"
#include "original_legend_visit.h"
#include "original_ending.h"
#include "original_session_exit.h"
#include "original_math.h"
#include "ending_replay.h"
#include "original_replay_car_smoke_system.h"
#include "original_time_attack_points.h"
#include "original_tuning_presentation.h"
#include "original_tuning_preview.h"
#include "original_tuning_candidate.h"
#include "local_driver_profiles.h"
#include "local_driver_setup.h"
#include "local_save_slots.h"
#include "original_loading_screen.h"
#include "original_loading_selection.h"
#include "original_race_overlay_resources.h"
#include "original_vs_banner.h"
#include "original_aura.h"
#include "car_catalog.h"
#include <cctype>
#include "original_name_entry.h"
#include "original_driver_entry_route.h"
#include "course_scene_catalog.h"
#include "original_course_crows.h"
#include "original_course_light_path.h"
#include "original_headlight_presentation.h"
#include "original_rival_light_request.h"
#include "original_car_lighting.h"
#include "original_car_light_gain.h"
#include "original_race_rules.h"
#include "original_race_feedback.h"
#include "original_race_path.h"
#include "original_record_rules.h"
#include "time_attack_records.h"
#include "original_showroom.h"
#include "original_showroom_details.h"
#include "original_showroom_lighting.h"
#include "original_demo_presentation.h"
#include "original_ranking_presentation.h"
#include "host_platform.h"
#if !defined(IDAS3_PORTABLE_SCENE)
#include <shellapi.h>
#include <windowsx.h>
#endif
#include <chrono>
#include "native_load_profile.h"
#include <set>
#include <tuple>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include "unity_ui_capture.h"
#include <array>
#include <optional>
#include <stdexcept>
#include <sstream>

namespace fs=std::filesystem;
using namespace idas3;
namespace {
const std::array<const char*,9> courseIds={"k_ez","s_nm","h_hd","k_df","s_vh","s_uh","n_sy","k_tu","k_df"};
const std::array<const char*,9> courseNames={"Myogi","Usui","Akagi","Akina","Happogahara","Irohazaka","Shomaru","Tsuchisaka","Akina Snow"};
struct HostInput {
    std::uint8_t requestedGear=0;
    bool cabinetStartHeld=false,standaloneStartReleaseBlocked=false; // Start is not Pause/accelerator.
    void sampleStandaloneCabinetStart(bool focused,bool held){
        if(!focused)standaloneStartReleaseBlocked=true;
        else if(!held)standaloneStartReleaseBlocked=false;
        cabinetStartHeld=focused&&!standaloneStartReleaseBlocked&&held;
    }
    // Replay label from the Unity mapper: 0 none, 1 keyboard, 2 D-pad,
    // 3 analog stick, 4 wheel. Standalone polling leaves it unknown (0).
    std::uint8_t steeringSource=0;
    std::array<bool,256> down{},pressed{};
    XINPUT_STATE pad{};WORD oldButtons=0,pressedButtons=0;bool connected=false;
    int originalThrottleAnalog=-1,originalBrakeAnalog=-1;
#if !defined(IDAS3_PORTABLE_SCENE)
    void poll(bool active){
        originalThrottleAnalog=originalBrakeAnalog=-1;
        for(int i=0;i<256;i++){bool next=active&&(GetAsyncKeyState(i)&0x8000)!=0;pressed[i]=next&&!down[i];down[i]=next;}
        XINPUT_STATE next{};connected=active&&XInputGetState(0,&next)==ERROR_SUCCESS;
        pad=connected?next:XINPUT_STATE{};sampleStandaloneCabinetStart(active,down[VK_RETURN]||(pad.Gamepad.wButtons&XINPUT_GAMEPAD_START));pressedButtons=pad.Gamepad.wButtons&~oldButtons;oldButtons=pad.Gamepad.wButtons;
    }
#endif
    bool key(int code)const{return pressed[code];}
    bool button(WORD b)const{return (pressedButtons&b)!=0;}
};
struct App {
    std::filesystem::path importedCourseRoot,sadamineCourseRoot,ennaCourseRoot,tsubakiCourseRoot,gunsaiCourseRoot,odawaraCourseRoot;
    std::array<std::filesystem::path,3> specialStageCourseRoots;
    std::map<int,std::filesystem::path> userCourseRoots;
    std::filesystem::path& importedRoot(int id){if(isUserCourseId(unsigned(id)))return userCourseRoots[id];return id==17?odawaraCourseRoot:id==16?gunsaiCourseRoot:id==15?tsubakiCourseRoot:id>=12?specialStageCourseRoots.at(unsigned(id-12)):id==Frontend::ennaCourse?ennaCourseRoot:id==Frontend::sadamineCourse?sadamineCourseRoot:importedCourseRoot;}
    std::optional<ImportedCourse> importedCourse;
    struct MultiplayerState {
        std::string localName="PLAYER",remoteName="OPPONENT";
        bool active=false,waiting=false,received=false,disconnected=false;
        int finishWinner=-2; // -2 pending; protocol -1 both time-up,0/1 winning slot,2 draw
        int rewardSelection=-1;
        int rewardWinner=-3;
        std::optional<OnlineResultReward::Plan> rewardPlan;
        std::uint32_t pointsEarned=0;
        Idas3MultiplayerConfig config{};
        std::array<Idas3BattleRecord,2> records{{{0,0,1,0},{0,0,1,0}}};
        std::array<std::uint32_t,2> auraRanges{};
        double auraSeconds=0;
        float hudLocalMetres=0,hudRemoteMetres=0;
        Idas3MultiplayerSnapshot remote{};
        std::array<std::uint32_t,42> remoteActor{};
        std::uint64_t sequence=0;
        original::OriginalBattleProfile savedProfile{},savedBattleProfile{},remoteProfile{};
        original::OriginalGameMode savedMode=original::OriginalGameMode::TimeAttack;
        int savedCar=0,savedMake=0,savedCourse=0,savedFrontendCourse=0,savedProfileCar=-1,savedProfileKind=0;
        bool savedReverse=false,savedWet=false,savedNight=false,savedAutomatic=true;
    } multiplayer;
    WetWeather wetWeather;
    RaceArcadeEffects arcadeEffects;
    RaceSkidMarks arcadeSkidMarks;
    original::OriginalTunnelLight tunnelLight;
    unsigned arcadeWeatherCount=0;
    ArcadeCarShadow arcadeCarShadow;std::array<DrawnRoad,2> drawnRoad;ImportedRoadSurface importedRoadSurface;unsigned importedRoadSurfaceCourse=0;
    CourseReflection courseReflection;
    NativeTextureBank courseReflectionTexture; // One only: Unity takes a single picture that changes during a race.
    std::uint32_t courseReflectionTextureBase=0xffffffffu;
    std::uint64_t courseReflectionShown=0;
    DrivingEffects drivingEffects;
    RoadsideDustPresentation roadsideDust;
    CarSmokeState carSmoke;
    ReplayRoadsideDustPlayback replayDust;
    ReplayCarSmokePlayback replaySmoke;
    BackfirePresentation backfire;
    unsigned backfireTextureBase=0;
    EnvironmentPresentation environment;
    unsigned leafTextureBase=0,flareTextureBase=0;
    HeadlightGlare headlightGlare;
    unsigned headlightGlareTextureBase=0;
    HudDriftIndicator hudDrift;
    original::OriginalCollisionQuery hudDriftRoadQuery{};
    original::OriginalTriangleSearchTrace hudDriftRoadTrace{};
    original::OriginalSurfaceScratch hudDriftRoadScratch{};
    Vec3 hudDriftLastPosition{};
    bool hudDriftPoseKnown=false;
    std::array<std::array<original::OriginalCollisionQuery,4>,2> effectRoadQueries{};
    bool validationHideDrivingEffects=false;
    NativeTextureBank smokeTextures;
    std::uint32_t smokeTextureBase=0;
    int performanceRainDetail=0;
    bool sunGlareEnabled=true;
    int aiDifficulty=0;
    WeatherShelter weatherShelter;
    NativeTextureBank rainTextures,rainmarkTextures;
    std::uint32_t rainTextureBase=0,rainmarkTextureBase=0;
    fs::path root;
    // Unity supplies an explicit isolated save directory. The standalone
    // executable keeps its original root/userdata default.
    fs::path saveRoot;
    fs::path userdataRoot()const{return saveRoot.empty()?root/"userdata":saveRoot;}
    int selectedRaceMusic=-1;
    AutomaticRaceMusic automaticRaceMusic{std::uint32_t(std::chrono::steady_clock::now().time_since_epoch().count())};
    bool extraModeVisitActive()const{return buntaVisitActive||timeAttackVisitActive||endingActive||storyVisitActive||sessionExit.active();}
    bool raceMusicSelectionVisible()const{
        const bool selection=frontend.stage==FrontendStage::Course||frontend.stage==FrontendStage::Route||
            frontend.stage==FrontendStage::Weather||frontend.stage==FrontendStage::Time||frontend.stage==FrontendStage::Rival;
        return menu&&!multiplayer.active&&!loadingActive&&!preRaceDialogueActive&&!legendVisitActive&&!extraModeVisitActive()&&!vsActive&&
            selection;
    }
    bool raceMusicOpponentEligible()const{
        // The hint stays through intermediate confirmation animations, while
        // the picker accepts input only when the current selection is idle.
        return raceMusicSelectionVisible()&&!frontend.confirmationInProgress();
    }
    void selectRaceMusic(int index,int context){
        if(!validRaceMusicSelection(index)||context<0||context>1)
            throw std::invalid_argument("Invalid race music selection");
        if(multiplayer.active||loadingActive||preRaceDialogueActive||legendVisitActive||extraModeVisitActive()||vsActive||
            (context==0&&!raceMusicOpponentEligible())||
            (menu&&frontend.confirmationInProgress()))
            throw std::logic_error("Choose race music before starting the race");
        // Context1 is a managed idle lobby, which may cover an offline race.
        // Queue only: changing the active track here would restart its stream.
        saveRaceMusicSelection(userdataRoot(),index);
        selectedRaceMusic=index;
    }
    Frontend frontend;NativeModel originalModel;NativeAssembly originalAssembly;NativeTextureBank originalTextures;
    CarPresentation carPresentation;CarWheelPose wheelPose,previousWheelPose;
    OriginalNumberPlate numberPlate;
    original::OriginalBattleProfile battleProfile=original::makeOriginalFreshBattleProfile();
    NativeModel rivalModel;NativeTextureBank rivalTextures;CarPresentation rivalPresentation;
    OriginalNumberPlate rivalPlate;int loadedRivalCar=-1,loadedRivalEnemy=-1;bool rivalVisible=false;
    RaceCameraBodyBounds rivalCameraBounds;
    VehicleState rivalVehicle{},previousRival{};CarWheelPose rivalWheels{},previousRivalWheels{};
    float rivalPitch=0,rivalRoll=0,previousRivalPitch=0,previousRivalRoll=0;
    OriginalCarBodyPosition playerBody,rivalBody,replayCameraBody;
    ImportedRoadPresentation importedRoadPresentation;
    Vec3 previousImportedActor{};
    // Local presentation only. Keep the transform actually submitted for the car.
    std::array<float,6> presentedCarPose{},presentedRivalPose{};
    Vec3 playerBodyWorld{},previousPlayerBodyWorld{},rivalBodyWorld{},previousRivalBodyWorld{};
    original::OriginalDrivingSession originalSession;
    NativePlatformClock platformClock;
    bool platformClockWriteWarning=false;
    idas3ffb::OriginalFeedbackPresentation originalFeedback;
#include "online_race_app.inl"
#include "online_result_screen_app.inl"
    original::OriginalRaceRules originalRace;
    original::OriginalRaceStart originalRaceStart;
    bool originalRaceCountdownInitPending=false;
    std::uint32_t originalRaceOwnerFrame=0;
    OriginalRaceFeedback raceFeedback;
    OriginalRearViewFrame rearCameraFrame{},previousRearCameraFrame{};
    original::OriginalRacePath originalPath;
    original::OriginalPathCoordinate originalCoordinate;
    original::OriginalPathCoordinate rivalCoordinate;
    original::OriginalBattleMetrics battleMetrics;
    bool battle=false,bunta=false;
    LocalDriverProfiles profiles{fs::path{}};
    LocalDriverSetup driverSetup{fs::path{}};
    struct InspectionVisit {int slot;unsigned car;original::OriginalBattleProfile snapshot;bool committed=false;};
    std::optional<InspectionVisit> inspectionVisit;
    // Five save files. The chosen one scopes the per-car profile and setup
    // stores, so a file's car, parts, balance and progress belong to it alone.
    LocalSaveSlots saveSlots{fs::path{}};
    std::array<unsigned,35> saveCarLevels{};
    void refreshSaveCarLevels(const uint32_t* levels){
        std::copy_n(levels,saveCarLevels.size(),saveCarLevels.begin());
        for(unsigned slot=0;slot<LocalSaveSlots::count;++slot){
            auto& summary=frontend.saveFiles[slot];
            summary.level=summary.used?saveCarLevels.at(saveSlots.at(slot).car):0;
        }
    }
    int activeSaveSlot=-1;
    bool saveFilesShown=false;
    double saveSlotSeconds=0;
    original::OriginalNameEntryTables nameTables;
    bool nameTablesLoaded=false;
    std::array<std::optional<original::OriginalBattleProfile>,35> pendingProfiles;
    std::array<bool,35> pendingSetupCompletion{};
    int loadedProfileCar=-1;
    unsigned savedDriverTransmission=0;
    bool battleProgressApplied=false;
    // Explicit card-entry sessions, shared by Continue and online rematches.
    std::set<std::pair<int,unsigned>> acceptedCards;
    original::OriginalLegendResult battleResult=original::OriginalLegendResult::NotLegend;
    original::OriginalLegendPoints battlePoints{};float settledBattleAdvantage=0;
    original::OriginalBuntaPoints buntaPoints{};
    original::OriginalTimeAttackPoints timeAttackPoints{};
    OriginalBattleResultsState battleResults;FixedClock battleResultsClock;
    original::OriginalResultTuningVisit resultVisit;
    std::optional<original::OriginalBattleResultAnimationSetup> pendingResultSetup;
    std::optional<original::OriginalTuningData> tuningTables;
    std::unique_ptr<OriginalTuningPresentation> tuningPresentation;
    std::unique_ptr<original::OriginalTuningPreviewPresentation> tuningPreview;
    std::vector<std::uint32_t> tuningPixels;
    bool tuningTexturesLoaded=false;
    std::uint64_t loadedTuningTextureRevision=0;
    float resultSelectionAxis=.5f;
    original::OriginalBattleResultAnimationFrame resultAnimationFrame;
    bool resultConfirmPending=false;
    bool fullTuneActive=false,fullTuneSelecting=false;
    std::uint32_t fullTuneRandomSeed=1;
    std::vector<std::uint8_t> fullTuneOffers;
    original::OriginalGarageTuning garageTuning=original::OriginalGarageTuning::None;
    bool garageShown=false,garagePartsShown=false;
    original::OriginalTuningPreviewState garagePartView;
    std::vector<std::uint32_t> garageRoom;
    int garageRoomWidth=0,garageRoomHeight=0;
    // Source A_VISIT post-result owner: rival dialogue, continue and next-rival
    // choices, then the destination it hands back.
    original::OriginalLegendVisit legendVisit;
    // The screen between a chosen course and the race. The course load runs
    // behind it rather than in front of it, which is the whole point of it.
    OriginalLoadingScreen loadingScreen;
    std::vector<std::uint32_t> loadingPixels;
    double loadingSeconds=0;
    std::uint32_t loadingSequence=0;
    // Per-race prepared resource state. These values never act as a reusable
    // loading token; only the explicit start argument avoids a duplicate entry.
    std::optional<std::uint32_t> originalLoadingArtwork;
    std::optional<original::OriginalRaceOverlayResources> originalRaceOverlayResources;
    bool loadingActive=false,loadingStarted=false;
    static constexpr double loadingMinimumSeconds=3.0;
    static constexpr double loadingFadeSeconds=.5,loadingBlackSeconds=2.0;
    // Neutral driving continues during the showcase; race clocks wait.
    OriginalVsBanner vsBanner;
    std::array<original::OriginalAura,2> multiplayerAura;
    std::vector<std::uint32_t> vsPixels;
    bool vsBannerLoaded=false,vsActive=false;
    // Local presentation only. The managed player arms this after validating
    // the selected showcase clip. D3's original shared cue remains the fallback.
    unsigned externalShowcaseMask=0;
    bool externalShowcaseSound=false;
    double vsSeconds=0;
    std::uint32_t vsPhase=0,vsFrame=0,vsShot=0;
    original::OriginalStartShowcaseCamera startShowcaseCamera;
    void loadStartPresentation(){
        if(OriginalLoadingScreen::available(root))loadingScreen.load(root);
        bindDriverNames();
        for(auto& aura:multiplayerAura)aura.load(root);
        // The save screen opens these the moment it appears.
        const auto art=root/"data/original_assets";
        fileWarmer.add({art/"saved_data",art/"name_entry/select",art/"name_entry/select0302",art/"menus/v3/v3sS00common",art/"tuning_course/v3sS07tune",art/"hud/shift",
            root/"data/original_audio/music"});
    }
    FixedClock legendVisitClock;
    original::OriginalEnding ending;
    FixedClock endingClock;
    bool endingActive=false,endingSkipArmed=false,endingSkipPending=false;
    original::OriginalSessionExit sessionExit;
    FixedClock sessionExitClock;
    EndingReplay endingReplay;
    OriginalEndingCamera endingCamera;
    bool endingTexturesLoaded=false;
    std::array<CarPresentation,2> endingCars;
    std::optional<original::OriginalCourseLighting> endingCourseLighting;
    std::optional<original::OriginalRaceLightingSets> endingLightSets;
    std::optional<original::OriginalRaceLightingSets> endingDrawLightSets;
    std::array<original::OriginalPathCoordinate,2> endingLightCoordinates{};
    OriginalCourseAnimation endingCourseAnimation;
    std::array<OriginalHeadlightPresentation,2> endingProjectedHeadlights;
    std::array<OriginalCarBodyPosition,2> endingHeadlightBodies;
    unsigned endingProjectedHeadlightTextureBase=0;
    original::OriginalReplayCarSmokeSystem endingSmoke;
    RoadsideDustPresentation endingSmokePresentation;
    unsigned endingSmokeTextureBase=0;
    OriginalRainPresentation endingRain;
    unsigned endingRainTextureBase=0;
    OriginalSnowPresentation endingSnow;
    unsigned endingSnowTextureBase=0;
    OriginalEndingLampTrails endingLampTrails;
    unsigned endingLampTrailTextureBase=0;
    OriginalEndingBackfire endingBackfire;
    unsigned endingBackfireTextureBase=0;
    OriginalEndingLensFlare endingFlare;
    unsigned endingFlareTextureBase=0;
    OriginalEndingLeaves endingLeaves;
    OriginalEndingTireMarks endingTireMarks;
    unsigned endingLeafTextureBase=0;
    OriginalEndingHeadlightGlare endingHeadlightGlare;
    unsigned endingHeadlightGlareTextureBase=0;
    std::vector<std::uint32_t> legendVisitPixels;
    bool legendVisitLoaded=false,legendVisitActive=false,legendVisitSmoke=false;
    bool legendConfirmPending=false,legendPreviousPending=false,legendNextPending=false;
    // The rival's challenge before a race chosen from the menu. Continuing to
    // the next opponent already plays this through the Legend owner.
    original::OriginalRivalDialogScene preRaceDialogue;
    FixedClock preRaceDialogueClock;
    std::vector<std::uint32_t> preRaceDialoguePixels;
    bool preRaceDialogueLoaded=false,preRaceDialogueActive=false;
    bool preRaceDialogueSmoke=false;
    original::OriginalBuntaVisit buntaVisit;
    original::OriginalTimeAttackVisit timeAttackVisit;
    original::OriginalTimeAttackDrivingTrace timeAttackTrace;
    original::OriginalTimeAttackTelemetry timeAttackTelemetry;
    original::OriginalTimeAttackTelemetrySnapshot timeAttackSnapshot;
    original::OriginalTimeAttackAnalysisInput timeAttackAnalysisInput;
    original::OriginalTimeAttackAnalysis timeAttackAnalysis;
    bool timeAttackAnalysisPrepared=false;
    std::unique_ptr<original::OriginalTuningPreviewPresentation> timeAttackRankingPreview;
    bool timeAttackRankingTexturesLoaded=false;
    original::OriginalTimeAttackVisit::Stage timeAttackBackdropStage=original::OriginalTimeAttackVisit::Stage::Inactive;
    FixedClock modeVisitClock,timeSummaryClock;
    std::vector<std::uint32_t> modeVisitPixels;
    bool storyVisitActive=false;
    bool buntaVisitActive=false,timeAttackVisitActive=false,timeAttackLectureDone=false,timeSummaryDone=false;
    bool timeAttackCourseRankingQualified=false;
    bool timeAttackPersonalRegistered=false;
    unsigned timeSummaryTicks=0;
    int modeVisitSoundSet=1;
    // A completed solo Time Attack switches directly from FINISH to its
    // record panel after two seconds. Battle/time-up outcomes retain their
    // separate announcement and outgoing transition.
    unsigned finishBannerTicks=0,finishFadeTicks=0;bool finishBannerDone=false,finishAudioSkipped=false;
    // Host retire is an extension. Source race+64C is challengerflag, not
    // retirement (05C0D8 and debug literal0C2436BC). Preserve its existing
    // delayed engine-stop policy separately from the ordinary source owner.
    bool hostRetireWaitForStop=false;
    original::OriginalOfflineFinishPresentation offlineFinish;
    original::OriginalCabinetStartEdge cabinetStartEdge;
    original::OriginalCabinetButtonCounters cabinetButtons;
    //Explicit exported-host operator boundary: normal code0. No menu setting
    //or original device-config snapshot is inferred from the Saved Data option.
    static constexpr std::uint32_t cabinetConfigWord12=0;
    unsigned offlineFinishParentStep=0; //0 race,1 close,2 result Init,3 handed off
    static constexpr unsigned finishBannerSwap=120,finishBannerOutcome=180;
    // The start button the dialogue advertises: held, it skips the scripted pages.
    bool legendSkipHeld=false;
    SceneSkipGate sceneSkip;bool legendTalkOpen=false; // One scene plays at a time.
    // Set once a run has beaten the last rival and the owner reported Ending.
    bool legendRunCompleted=false;
    TimeAttackRecords records,importedPersonalRecords,sharedRecords;
    std::array<std::optional<original::OriginalBattleProfile>,35> personalRecordProfiles;
    mutable TimeAttackRecords personalDisplayRecords;
    mutable bool personalRecordsDirty=true;
    mutable TimeAttackRecords combinedDisplayRecords;
    mutable bool combinedRecordsDirty=true;
    bool sharedRecordsEnabled=false;
    // Playback publishes recorded poses without stepping physics, rewards or saves.
    bool replayPlaybackActive=false,liveAttractPlayback=false;
    original::OriginalLiveCamera liveCamera;
    bool diagnosticCaptureOff=false;
    bool replayDetailed=false,replayLights=false;
    ReplayDetail replayFrameData{};
    std::array<int,2> replayBackfireFrames{-1,-1};
    original::OriginalBattleProfile replayRivalProfile{};
    int replayInitialRemaining=0;
    int replayCameraMode=0;
    float replayOrbit=0;
    Vec3 replayFreeEye{},replayFreeTarget{0,0,1};
    double replayLastTick=-1;
    std::string sharedFinishJson;
    unsigned replayRecordingFlags=9; // Time Attack + sharing; optional battle recording is opt-in.
    bool archiveThisRace=false,archivePublished=false,replayOpponent=false,replayRivalLights=false;
    int archiveMode=0,archiveRivalCar=-1,archiveRivalEnemy=-1;
    bool archiveOpponentAutomatic=false;
    float replayAdvantage=0;
    Replay rivalRecording;
    std::string localReplayJson;
    std::vector<std::uint8_t> localReplayPlayer,localReplayRival,localReplayTelemetry;
    // Shift buttons of the inputs given to the solver this tick, for IDT1:
    // press edges (0x10 down, 0x20 up) and held buttons (1 down, 2 up).
    std::uint8_t replayShiftEdges=0,replayShiftHeld=0;
    // Per-race steering source tick counts (HostInput::steeringSource order)
    // and the steering settings in force at the first recorded frame.
    std::array<std::uint32_t,5> replaySteeringTicks{};
    struct ReplaySteeringSettings{int response=0;float deadzone=0,smoothing=0;
        bool operator==(const ReplaySteeringSettings&) const=default;};
    ReplaySteeringSettings replaySteeringSettings;bool replaySteeringSettingsChanged=false;
    ReplaySteeringSettings currentSteeringSettings() const{
        return {int(controllerResponse),original::effectiveSteeringDeadzone(controllerResponse,steeringDeadzone),steeringSmoothing.amount()};
    }
    void setSharedRecords(TimeAttackRecords next,bool enabled){
        sharedRecords=std::move(next);sharedRecordsEnabled=enabled;combinedRecordsDirty=true;
    }
    bool installationOnly=false;
    std::optional<TimeAttackRecords> installationBoard;
    static void appendCardTimes(std::vector<TimeAttackEntry>& personal,const original::OriginalBattleProfile& p,unsigned car){
        for(unsigned condition=0;condition<18;++condition)for(unsigned weather=0;weather<2;++weather){
            if(condition>=16&&!weather)continue;
            const auto saved=original::originalPersonalTimeAttackRecord(p,original::originalRecordPartition(condition,weather!=0));
            if(!saved.ticks6000||saved.ticks6000>=10800000||saved.night>1)continue;
            TimeAttackEntry e{condition,weather,car,saved.ticks6000};e.night=saved.night!=0;e.metadataUnknown=true;
            for(unsigned n=0;n<5;++n){const auto glyph=p.u(44+n*4);e.nameGlyphs[n]=glyph<=221?std::uint8_t(glyph):221;}
            personal.push_back(e);
        }
    }
    const TimeAttackRecords& localInstallationRecords(){
        if(installationBoard)return *installationBoard;
        // Cabinet history contains actual finishes from every slot. A restored card
        // can also have a best that predates (or survived the loss of) that CSV.
        std::vector<TimeAttackEntry> saved;
        for(int slot=-1;slot<int(LocalSaveSlots::count);++slot){
            const auto directory=slot<0?userdataRoot()/"driver_profiles_v1":saveSlots.profileDirectory(unsigned(slot));
            if(!fs::is_directory(directory))continue;
            LocalDriverProfiles cards(directory);
            for(unsigned car=0;car<35;++car){
                const auto card=cards.load(car);
                if(card.origin==LocalDriverProfiles::Origin::Saved||card.origin==LocalDriverProfiles::Origin::Backup)
                    appendCardTimes(saved,card.profile,car);
            }
            TimeAttackRecords imported;
            if(imported.load(directory/"hakone_personal_v1.csv"))
                for(const auto& row:imported.entries())if(row.condition>=18)saved.push_back(row);
        }
        const auto key=[](const TimeAttackEntry& e){return std::make_tuple(e.condition,e.weather,e.car,e.ticks6000,e.nameGlyphs);};
        std::set<decltype(key(TimeAttackEntry{}))> seen;
        for(const auto& e:records.entries())seen.insert(key(e));
        std::erase_if(saved,[&](const auto& e){return !seen.insert(key(e)).second;});
        auto board=records;board.recordBatch(saved);installationBoard=std::move(board);
        return *installationBoard;
    }
    void useInstallationRankings(bool local){
        if(local==installationOnly)return;
        if(local){
            const auto& board=localInstallationRecords();
            frontend.localRanking=original::OriginalRankingRecords::fromTimes(board.entries());
            setSharedRecords({},false);
            if(!menu&&!battle&&!multiplayer.active&&!replayPlaybackActive&&results.suppliedRecordTargets&&!resultsReady){
                const auto best=board.best(results.condition,unsigned(wet),results.carId);
                results.bestTimes6000[0]=best.course;results.bestTimes6000[1]=best.model;
                recording.priorRecords=results.bestTimes6000;
                if(importedCourse)importedCoursePreviousBest=board.personalBest(results.condition,unsigned(wet),best.courseCar);
            }
        }else frontend.localRanking.reset();
        installationOnly=local;
        if(local&&timeAttackVisitActive)timeAttackVisit.replaceRankingRecords(boardForCurrentVisit());
    }
    std::vector<TimeAttackEntry> boardForCurrentVisit()const{
        auto rows=displayedTimeAttackRecords().entries();
        if(!race.timeUp){
            TimeAttackEntry e{results.condition,unsigned(wet),results.carId,race.elapsed6000};
            for(unsigned i=0;i<5;++i)e.nameGlyphs[i]=i<battleProfile.u(76)?std::uint8_t(battleProfile.u(44+i*4)):221;
            e.manual=!automatic;e.night=night;
            if(std::none_of(rows.begin(),rows.end(),[&](const auto& row){return row.condition==e.condition&&row.weather==e.weather&&row.car==e.car&&row.ticks6000==e.ticks6000&&row.nameGlyphs==e.nameGlyphs;}))rows.push_back(e);
        }
        return rows;
    }
    const TimeAttackRecords& displayedTimeAttackRecords()const{
        if(installationOnly)return installationBoard.value();
        if(personalRecordsDirty){
            std::vector<TimeAttackEntry> personal;
            personal.reserve(importedPersonalRecords.entries().size()+36u*std::count_if(
                personalRecordProfiles.begin(),personalRecordProfiles.end(),[](const auto& p){return p.has_value();}));
            // The selected card supplies personal times when sharing is enabled,
            // including the fallback while a live snapshot is unavailable.
            for(unsigned car=0;car<personalRecordProfiles.size();++car)if(personalRecordProfiles[car]){
                const auto& p=*personalRecordProfiles[car];
                appendCardTimes(personal,p,car);
            }
            for(const auto& e:importedPersonalRecords.entries())if(e.condition>=18)personal.push_back(e);
            TimeAttackRecords next;next.recordBatch(personal);personalDisplayRecords=std::move(next);
            personalRecordsDirty=false;
            combinedRecordsDirty=true;
        }
        if(sharedRecordsEnabled){
            if(combinedRecordsDirty){
                // A published personal best is one ranking row. Prefer the
                // remote copy's complete metadata when both sources contain it.
                // Index identities once instead of rescanning the full remote
                // board for every saved result. This index never reorders the
                // ranking itself or changes which equal-time row wins.
                std::vector<const TimeAttackEntry*> published;
                published.reserve(sharedRecords.entries().size());
                for(const auto& e:sharedRecords.entries())published.push_back(&e);
                const auto identityLess=[](const TimeAttackEntry* a,const TimeAttackEntry* b){
                    return std::tie(a->condition,a->weather,a->car,a->ticks6000,a->nameGlyphs)<
                           std::tie(b->condition,b->weather,b->car,b->ticks6000,b->nameGlyphs);
                };
                std::sort(published.begin(),published.end(),identityLess);
                std::vector<TimeAttackEntry> unpublished;unpublished.reserve(personalDisplayRecords.entries().size());
                for(const auto& own:personalDisplayRecords.entries()){
                    if(!std::binary_search(published.begin(),published.end(),&own,identityLess))unpublished.push_back(own);
                }
                auto next=sharedRecords;next.recordBatch(unpublished);combinedDisplayRecords=std::move(next);
                combinedRecordsDirty=false;
            }
            return combinedDisplayRecords;
        }
        return personalDisplayRecords;
    }
    TimeAttackEntry importedPreviousBest,importedCoursePreviousBest;
    fs::path importedPersonalPath;OriginalResultsState results;bool resultsReady=false;
    original::OriginalHostInputState originalInput;
    original::OriginalHostInputState showcaseInput;
    OriginalTransmissionState showcaseTransmission;
    OriginalTransmissionGlobals showcaseTransmissionGlobals;
    CarWheelPose showcaseWheels;
    bool originalHandling=false;
    int loadedCar=-1,loadedColor=-1;bool texturesPending=false,menuTexturesLoaded=false;
    std::uint32_t loadedAppearanceWord=0,loadedProfileCondition=0;
    std::array<std::uint32_t,6> loadedDriverName{};
    NativeModel originalCourseModel;NativeTextureBank originalCourseTextures;std::array<NativeAssembly,30> originalCourseSectors;
    OriginalCourseScene courseScene;
    original::OriginalCourseFog raceFog=original::originalBootstrapFog();
    std::optional<original::OriginalCourseLighting> raceLighting;
    original::OriginalCarLighting playerCarLight,rivalCarLight;
    original::OriginalLightVector raceCarAmbient{};
    std::optional<original::OriginalRaceLightingSets> raceLightSets;
    std::optional<original::OriginalRaceLightingSets> presentedRaceLightSets;
    original::OriginalCarLightGain carLightGain;
    original::OriginalPathCoordinate playerLightCoordinate,rivalLightCoordinate;
    std::optional<original::OriginalFscaTable> courseLightFsca;
    int courseLightPathIndex=0;
    OriginalHeadlightPresentation playerProjectedHeadlight,rivalProjectedHeadlight;
    NativeTextureBank projectedHeadlightTextures;
    std::uint32_t projectedHeadlightTextureBase=0;
    original::OriginalRivalLightState rivalLightState;
    float projectedLightPriorAdvantage=0;
    CourseMeshCache courseMeshCache;
    std::optional<OriginalCourseCrows> courseCrows;
    CourseInsertionCache courseInsertions;
    OriginalCourseAnimation courseAnimation;
    std::uint32_t crowTextureBase=0;
    Mesh raceMesh;
    NativeModel originalBackgroundModel;NativeTextureBank originalBackgroundTextures;
    bool courseModelLoaded=false,hasOriginalScenery=false,loadedNight=false,loadedReverse=false,loadedWet=false,catalogScenery=false,sceneWet=false;
    int loadedCourse=-1;
    Course course;VehicleConfig config;VehicleState vehicle{},previous{};
    mutable HudAnalogPresentation hudAnalogPresentation;
    RaceClock race;Replay recording,best;TimeAttackGhost personalGhost;OriginalDrivingClock clock;Renderer renderer;Hud hud;EngineAudio audio;HostInput input;
    struct FinishSaveResult {
        const char* error=nullptr;
        std::shared_ptr<Replay> bestRun;
        double seconds=0;
    };
    std::future<FinishSaveResult> finishWrite;
    int courseIndex=3,profile=0;bool reverse=false,wet=false,night=false,automatic=true;
    bool menu=true,paused=false,active=true,debug=false,showControls=false,running=true,finishedSaved=false,validationMode=false;
    bool challengerNotice=false;
    bool offerChallengers=false;
    bool managedPauseOverlay=false;
    original::ControllerResponse controllerResponse=original::ControllerResponse::FlycastGamepad;
    float steeringDeadzone=-1.f;
    HostSteeringSmoothing steeringSmoothing;
    HostSteeringSource steeringSource;
    bool steeringControllerConnected=false,hostDrivingControlsBlocked=false;
    bool resizePending=false,mouseStart=false;int pendingWidth=1280,pendingHeight=720;
    int menuDirection=0;double menuRepeatWait=0,colorRepeatWait=0;
    float steering=0,progress=0,trackStart=2.f,trackFinish=0,renderFps=60.f;
    std::size_t segment=0;double bestTime=0;std::string message;float messageSeconds=0;
    Vec3 camera{};bool cameraReady=false;
    ChaseCamera chaseCamera;
    float chaseBlend=0,previousChaseBlend=0; // Fallback camera for the host driving model.
    RaceCameraBodyBounds playerCameraBounds;
    OriginalChaseCamera originalCamera;
    OriginalChaseFrame previousCameraFrame;
    OriginalChaseCamera bumperCamera;
    OriginalChaseFrame previousBumperFrame;
    RaceCameraTurn frontTurn,rearTurn;
    OriginalDrivingView drivingView=OriginalDrivingView::Bumper;
    int cameraFovPercent=100;
    void setDrivingView(OriginalDrivingView view){
        if(drivingView==view)return;
        frontTurn.reset();
        drivingView=view;
        if(originalHandling){
            auto& selected=view==OriginalDrivingView::Chase?originalCamera:bumperCamera;
            selected.settleProfile();
            (view==OriginalDrivingView::Chase?previousCameraFrame:previousBumperFrame)=selected.frame();
        }
        previousChaseBlend=chaseBlend=view==OriginalDrivingView::Chase?1.f:0.f;
    }
    void cycleDrivingView(){
        frontTurn.reset();
        const bool toChase=drivingView==OriginalDrivingView::Bumper;
        if(originalHandling){
            auto& next=toChase?originalCamera:bumperCamera;
            next.transitionFrom(toChase?bumperCamera:originalCamera);
            (toChase?previousCameraFrame:previousBumperFrame)=toChase?previousBumperFrame:previousCameraFrame;
        }
        drivingView=toChase?OriginalDrivingView::Chase:OriginalDrivingView::Bumper;
    }
    void advanceDrivingView(bool initialized){
        const float target=drivingView==OriginalDrivingView::Chase?1.f:0.f;
        previousChaseBlend=chaseBlend;
        if(!initialized){previousChaseBlend=chaseBlend=target;return;}
        // Advance with the chase camera's 60 Hz position response (09C960).
        chaseBlend+=(target-chaseBlend)*(2.f/31.f);
        if(std::abs(target-chaseBlend)<.001f)chaseBlend=target;
    }
    OriginalShowroom showroom;FixedClock menuClock;FrontendStage showroomStage=FrontendStage::Title;
    std::array<std::vector<std::uint32_t>,6> nameLayers;
    std::uint32_t namePaintFrame=~0u;int namePaintWidth=0,namePaintHeight=0;
    std::vector<std::uint32_t> tuningCourseBackground;
    std::vector<std::uint32_t> menuBackdropPixels;
    std::vector<OriginalTuningCourseOverlay> tuningCourseLayers;
    std::uint32_t tuningCoursePaintFrame=~0u;int tuningCoursePaintWidth=0,tuningCoursePaintHeight=0;
    NativeModel tuningCoursePreviewModel;
    NativeTextureBank tuningCoursePreviewEnvironment;
    bool tuningCoursePreviewEnvironmentLoaded=false;
    CarPresentation tuningCoursePreviewCar;
    std::optional<original::OriginalCarAppearanceConfig> tuningCoursePreviewAppearance;
    int tuningCoursePreviewCarId=-1,tuningCoursePreviewPackage=-1;
    std::uint32_t tuningCoursePreviewCondition=0,tuningCoursePreviewCarState=0;
    std::array<std::uint32_t,6> tuningCoursePreviewName{};
    std::uint64_t tuningCoursePreviewRevision=0;
    bool tuningCoursePreviewActive=false;
    NativeModel driverEntryPreviewModel;
    CarPresentation driverEntryPreviewCar;
    std::optional<original::OriginalCarAppearanceConfig> driverEntryPreviewAppearance;
    std::array<std::uint32_t,6> driverEntryPreviewName{};
    std::uint32_t driverEntryPreviewCondition=0;
    std::uint64_t driverEntryPreviewRevision=0;
    bool driverEntryPreviewActive=false;
    NativeModel showroomShadow;original::OriginalFscaTable showroomFsca;bool showroomDetailsLoaded=false;
    OriginalShowroomLighting showroomLighting;
    unsigned garageShopTicks=0;
    int garageLeaveTicks=-1;
    std::future<std::unique_ptr<OriginalDemoPresentation>> demoPreparation;
    std::unique_ptr<OriginalDemoPresentation> demoPresentation;
    original::OriginalRankingPresentation rankingPresentation;
    bool demoPreparationStarted=false,rankingPresentationLoaded=false;
    unsigned lastAttractRendered=~0u;
    std::uint64_t rankingTexturesRevision=~0ull;
    std::vector<std::uint32_t> rankingOverlay;
    float bodyPitch=0,bodyRoll=0,previousPitch=0,previousRoll=0;
    std::vector<std::pair<Vec3,Vec3>> skids;
    HWND window=nullptr;
    bool supportsOriginalHandling()const{return courseIndex>=0&&courseIndex<9;}
    std::string sceneId()const{return courseIndex==8?"k_df3":course.id;}
    std::string runKey()const {return std::string(supportsOriginalHandling()?"original_race_v3_":"development_v01_")+sceneId()+(reverse?"_rev":"_fwd")+(wet?"_wet":"_dry")+"_car"+std::to_string(frontend.car)+(automatic?"_at":"_mt");}
    CourseProjection projectRacePosition(Vec3 position)const{
        // Renderer/diagnostic distance only. Race timing uses original096200.
        if(originalHandling&&course.closed&&(segment<100||segment+100>=course.points.size()-1))return course.project(position);
        return course.project(position,segment);
    }
    original::OriginalPathCoordinate pathCoordinate(const CourseProjection& projection)const{
        const auto i=projection.segment;const float fraction=(projection.sample.distance-course.cumulative[i])/(course.cumulative[i+1]-course.cumulative[i]);
        return {std::int32_t(i),std::clamp(fraction,0.f,1.f)};
    }
    CourseSample sampleRaceDistance(float distance)const{
        if(course.closed){distance=std::fmod(distance,course.length);if(distance<0)distance+=course.length;}
        return course.sample(distance);
    }
    fs::path ghostPath()const{return TimeAttackGhost::telemetryPath(userdataRoot(),runKey(),importedCourse?importedCourse->id:unsigned(courseIndex));}
    fs::path personalGhostPath()const{
        const auto directory=activeSaveSlot<0?userdataRoot()/"driver_profiles_v1":saveSlots.profileDirectory(unsigned(activeSaveSlot));
        return TimeAttackGhost::path(directory,importedCourse?importedCourse->id:unsigned(courseIndex),reverse,wet);
    }
    bool personalGhostContext()const{
        return !menu&&!loadingActive&&!battle&&!multiplayer.active&&!replayPlaybackActive&&!extraModeVisitActive()&&
            !legendVisitActive&&!preRaceDialogueActive&&frontend.gameMode==original::OriginalGameMode::TimeAttack;
    }
    void applyFinishSave(FinishSaveResult result){
        if(result.bestRun){best=std::move(*result.bestRun);bestTime=result.seconds;}
        if(result.error)status(result.error);
        else if(result.bestRun)status("Best run saved with replay telemetry");
    }
    void finishPendingRaceSave(bool wait){
        if(!finishWrite.valid())return;
        if(!wait&&finishWrite.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
        try{applyFinishSave(finishWrite.get());}
        catch(const std::exception& e){std::cerr<<"Race save: "<<e.what()<<'\n';status("Could not save completed race");}
    }
    void queueRaceSave(bool writeGhost,bool newBest){
        finishPendingRaceSave(true);
        // Keep the finish clock/placements immediately available to the results
        // screen. Only immutable snapshots and resolved paths reach the writer.
        auto save=[run=std::make_shared<Replay>(recording),board=resultsReady?std::optional{records}:std::nullopt,
            root=userdataRoot(),ghost=writeGhost?personalGhostPath():fs::path{},
            bestFile=newBest?ghostPath().string():std::string{},car=unsigned(frontend.car),seconds=race.seconds()]{
            FinishSaveResult result;
            if(!ghost.empty()&&TimeAttackGhost::saveBest(ghost,*run,car)==TimeAttackGhost::Saved::Failed)
                result.error="Could not save personal-best ghost";
            if(board&&!board->save(root/"time_attack_records_v1.csv"))result.error="Could not save Time Attack records";
            const auto saved=run->saveCopies((root/"last_run.csv").string(),bestFile);
            if(!saved[0])result.error="Could not save complete run telemetry";
            if(!bestFile.empty()){
                if(saved[1]){result.bestRun=run;result.seconds=seconds;}
                else result.error="Could not save best-run replay";
            }
            return result;
        };
        try{finishWrite=std::async(std::launch::async,save);}
        catch(const std::system_error&){applyFinishSave(save());}
    }
    float racePresentationAlpha()const{
        if(replayPlaybackActive)return clock.alpha();
        return clock.presentationAlpha(paused||multiplayer.waiting||authorityStalled||multiplayerDisconnected());
    }
    double personalGhostTick()const{
        return std::max(0.,double(race.ticks)-(paused||race.phase!=RacePhase::Running?0.:1.-racePresentationAlpha()));
    }
    void status(std::string s){message=std::move(s);messageSeconds=5;}
    void configureCar(){
        config=VehicleConfig{};
        if(profile==1){config.name="Research FF";config.drive=DriveLayout::Front;config.mass=1020;config.maxTorque=185;config.frontWeight=.61f;config.wheelbase=2.57f;config.yawInertia=1520;}
        if(profile==2){config.name="Research 4WD";config.drive=DriveLayout::All;config.mass=1380;config.maxTorque=330;config.frontWeight=.59f;config.wheelbase=2.51f;config.yawInertia=2010;config.redlineRpm=7600;config.gearCount=6;}
    }
    // The borrowed parts' pictures behind the car's own: those of the parts it wears, or in the garage of those being looked at.
    original::SharedParts fittedParts,loadedParts;
    void fitParts(original::SharedParts parts){
        if(parts==fittedParts)return;
        original::fitSharedTextures(originalTextures,root,parts);fittedParts=parts;texturesPending=true;menuTexturesLoaded=false;
    }
    void loadSelectedCar(bool preview=false){
        if(!replayPlaybackActive)loadSelectedProfile();
        const auto color=frontend.selectedColor();
        auto appearanceProfile=frontend.battleProfile;appearanceProfile.setu(16,unsigned(frontend.car));appearanceProfile.setu(64,color);
#if defined(IDAS3_RIM_PREVIEW)
        if(const char* rim=std::getenv("RIM_FORCE"))original::setSharedRim(appearanceProfile,unsigned(std::atoi(rim)));
        if(const char* paint=std::getenv("PAINT_FORCE"))appearanceProfile.setu(64,unsigned(std::atoi(paint)));
        if(const char* wing=std::getenv("SPOILER_FORCE"))original::setSharedSpoiler(appearanceProfile,unsigned(std::atoi(wing)));
#endif
        const auto appearance=original::originalPlayerAppearanceConfig(appearanceProfile);
        std::array<std::uint32_t,6> name{appearanceProfile.u(76)};for(unsigned i=0;i<5;++i)name[i+1]=appearanceProfile.u(44+4*i);
        if(loadedCar==frontend.car&&loadedColor==int(color)&&loadedAppearanceWord==appearance.word&&loadedParts==original::sharedParts(appearance)&&loadedProfileCondition==appearanceProfile.u(32)&&loadedDriverName==name){if(!preview)fitParts(original::sharedParts(appearance));return;}
        const bool differentCar=loadedCar!=frontend.car;
        auto folder=std::string(originalCarFolders.at(frontend.car));auto modelDir=root/"data/original_models"/folder;
        originalModel=NativeModel::load(modelDir/(folder+".idasmesh"));
        originalAssembly=NativeAssembly::load(modelDir/"assembly"/(folder+"_default.idasasm"),originalModel.chunks.size());
        carPresentation=CarPresentation::loadPlayerProfile(root,appearanceProfile);
        carPresentation.applyMaterials(originalModel);
        numberPlate=OriginalNumberPlate::load(root,unsigned(frontend.car),original::originalCarPresentationColor(unsigned(frontend.car),color));
        numberPlate.setPlayerProfile(appearanceProfile);
        // Cache the selected body kit and plate envelope once per appearance.
        Mesh body;
        body.originalCar(originalModel,carPresentation.pose({},false,false),{},0);
        body.originalCar(numberPlate.model,carPresentation.profilePlateAssembly(),{},0);
        playerCameraBounds={};
        for(const auto& range:body.ranges)if(!range.billboard)
            for(unsigned i=range.first;i<range.first+range.count;++i)
                playerCameraBounds.include(body.vertices[i].position);
        if(differentCar){originalTextures=NativeTextureBank::load(root/"data/original_assets/cars"/folder/"textures/textures.idastex");fittedParts={};texturesPending=true;menuTexturesLoaded=false;}
        if(!preview)fitParts(original::sharedParts(appearance));
        loadedParts=original::sharedParts(appearance);loadedCar=frontend.car;loadedColor=int(color);loadedAppearanceWord=appearance.word;loadedProfileCondition=appearanceProfile.u(32);loadedDriverName=name;
    }
    // Points the per-car stores at one save file. -1 is the no-file state used
    // before a file is chosen, which keeps the legacy shared directory so an
    // existing install still reads its old profiles.
    // The panel box on the file screen, in source-canvas pixels. frontend.cpp
    // draws its frame at the same place.
    int browsedSaveSlot=-2;
    bool legacyDriversChecked=false;
    bool browsingSaveFiles=false;
    void loadLocalTimeAttackRecords(TimeAttackRecords& store,const fs::path& path){
        if(store.load(path)&&store.needsMigration()&&!store.save(path))
            status("Could not archive old Gunsai/Odawara records; original file retained");
    }
    void migrateLocalTimeAttackHistory(){
        finishPendingRaceSave(true);
        // Migrate the cabinet file and every save up front, including slots the
        // player does not select this session. Loading restored older CSVs later
        // still filters their retired revisions before any ranking can use them.
        loadLocalTimeAttackRecords(records,userdataRoot()/"time_attack_records_v1.csv");
        for(int slot=-1;slot<int(LocalSaveSlots::count);++slot){
            const auto directory=slot<0?userdataRoot()/"driver_profiles_v1":saveSlots.profileDirectory(unsigned(slot));
            TimeAttackRecords personal;loadLocalTimeAttackRecords(personal,directory/"hakone_personal_v1.csv");
        }
        if(!TimeAttackGhost::removeRetiredOdawaraGhosts(userdataRoot()))status("Some old Odawara ghosts could not be removed; they will not be used");
    }
    void useSaveSlot(int slot){
        activeSaveSlot=slot;saveSlotSeconds=0;
        const auto directory=slot<0?userdataRoot()/"driver_profiles_v1"
                                   :saveSlots.profileDirectory(unsigned(slot));
        importedPersonalPath=directory/"hakone_personal_v1.csv";
        importedPersonalRecords=TimeAttackRecords{};loadLocalTimeAttackRecords(importedPersonalRecords,importedPersonalPath);
        profiles=LocalDriverProfiles(directory);
        driverSetup=LocalDriverSetup(directory);
        pendingProfiles={};loadedProfileCar=-1;
        personalRecordProfiles={};personalRecordsDirty=true;
        for(unsigned car=0;car<personalRecordProfiles.size();++car){
            const auto saved=profiles.load(car);
            if(saved.origin==LocalDriverProfiles::Origin::Saved||saved.origin==LocalDriverProfiles::Origin::Backup)personalRecordProfiles[car]=saved.profile;
        }
    }
    static int originalCarMake(unsigned car){
        for(int make=0;make<7;++make){
            const auto roster=Frontend::carsForMake(make);
            if(std::find(roster.begin(),roster.end(),int(car))!=roster.end())return make;
        }
        return 0;
    }
    static std::string originalCarName(unsigned car){
        return std::string(originalCarNames.at(car));
    }
    static std::string originalCarGrade(unsigned car){
        return std::string(originalCarGrades.at(car));
    }
    // An install made before save files existed keeps its drivers in one shared
    // directory. Give each finished driver there its own file, by COPYING: the
    // shared directory is left exactly as it was, so nothing a driver saved is
    // moved, rewritten or removed by this.
    void adoptLegacyDrivers(){
        if(legacyDriversChecked)return;
        legacyDriversChecked=true;
        const auto legacy=userdataRoot()/"driver_profiles_v1";
        std::error_code ec;
        if(saveSlots.used()||fs::exists(userdataRoot()/"saves"/".no-legacy-import",ec)||!fs::exists(legacy,ec))return;
        const LocalDriverProfiles old(legacy);
        const LocalDriverSetup oldSetup(legacy);
        unsigned slot=0,adopted=0;
        for(unsigned car=0;car<35&&slot<LocalSaveSlots::count;++car){
            if(oldSetup.load(car).status!=LocalDriverSetup::Status::Complete)continue;
            const auto loaded=old.load(car);
            if(loaded.origin!=LocalDriverProfiles::Origin::Saved&&
               loaded.origin!=LocalDriverProfiles::Origin::Backup)continue;
            const auto destination=saveSlots.profileDirectory(slot);
            fs::create_directories(destination,ec);
            if(ec)return;
            const LocalDriverProfiles copied(destination);
            const LocalDriverSetup copiedSetup(destination);
            bool ok=true;
            for(const auto& [from,to]:{std::pair{old.path(car),copied.path(car)},
                                      {oldSetup.path(car),copiedSetup.path(car)}}){
                fs::copy_file(from,to,fs::copy_options::overwrite_existing,ec);
                if(ec){ok=false;break;}
            }
            if(!ok)continue;
            auto profile=loaded.profile;profile.setu(16,car);
            if(!saveSlots.adopt(slot,profile))continue;
            ++slot;++adopted;
        }
        if(adopted)status(std::to_string(adopted)+(adopted==1?" existing driver was":" existing drivers were")+
                          " copied into save files; the original save is untouched.");
    }
    void bindDriverNames(){
        if(!vsBannerLoaded&&OriginalVsBanner::available(root)){vsBanner.load(root);vsBannerLoaded=true;}
        frontend.paintSaveName=[this](std::span<std::uint32_t> pixels,int width,int height,
                const std::string& name,float x,float y,float size,float maxWidth){
            vsBanner.paintDisplayName(pixels,width,height,name,x,y,size,maxWidth);
        };
    }
    void refreshSaveFiles(){
        if(!nameTablesLoaded){nameTables=original::OriginalNameEntryTables::load(root);nameTablesLoaded=true;}
        bindDriverNames();
        adoptLegacyDrivers();
        saveSlots.reload();
        for(unsigned i=0;i<LocalSaveSlots::count;++i){
            const auto& slot=saveSlots.at(i);
            auto& summary=frontend.saveFiles[i];
            summary={};
            summary.used=slot.used;
            if(!slot.used)continue;
            summary.playedSeconds=slot.playedSeconds;summary.level=saveCarLevels.at(slot.car);summary.lastPlayed=slot.lastPlayed;
            // Reuse the VS decoder so full-width Latin letters and digits
            // keep their real values. Non-ASCII names use the source glyph
            // bank through paintSaveName, leaving stored names untouched.
            auto nameProfile=original::makeOriginalFreshBattleProfile();
            nameProfile.setu(76,slot.nameLength);
            for(unsigned glyph=0;glyph<5;++glyph)nameProfile.setu(44+4*glyph,slot.nameGlyphs[glyph]);
            summary.name=slot.nameLength?vsBanner.profileDisplayName(nameProfile):std::string{};
            if(summary.name.empty())summary.name="NO NAME";
            summary.car=originalCarName(slot.car);
            summary.grade=originalCarGrade(slot.car);
        }
    }
    // A chosen file either starts a driver's setup or resumes one already made.
    bool rememberSaveCar(int slot,unsigned car){
        if(slot<0||slot>=int(LocalSaveSlots::count)||car>=35)return false;
        auto file=saveSlots.at(unsigned(slot));
        if(!file.used)return false;
        if(file.car==car&&file.lastPlayed==LocalSaveSlots::today())return true;
        file.car=car;file.lastPlayed=LocalSaveSlots::today();
        if(!saveSlots.write(unsigned(slot),file)){
            status("The last-used car could not be saved.");return false;
        }
        saveFilesShown=false;return true;
    }
    void openSaveFile(int slot){
        if(inspectionVisit||!flushPendingDriverWrites())return;
        if(!fullTuneSelecting)acceptedCards.clear();
        if(!fullTuneSelecting&&openCarInspection(slot))return;
        browsingSaveFiles=false;useSaveSlot(slot);
        const auto& file=saveSlots.at(unsigned(slot));
        frontend.saveDeleteOpen=false;frontend.saveDeleteFailed=false;frontend.saveDeleteRequested=-1;
        frontend.savedDriverSelected=file.used&&!fullTuneSelecting;
        frontend.changingSavedCar=false;
        frontend.garageNewCar=frontend.garageCourse=false;
        if(!file.used){
            frontend.stage=FrontendStage::Make;
            return;
        }
        frontend.car=int(file.car);
        frontend.make=originalCarMake(file.car);
        savedDriverTransmission=0;
        loadSelectedProfile();
        savedDriverTransmission=frontend.battleProfile.u(68);
        frontend.automatic=savedDriverTransmission==0;
        if(fullTuneSelecting)frontend.stage=FrontendStage::Make;
        else {
            // The arcade performs its story-cycle rollover on card read.
            // Save-list previews and online profile lookups stay read-only.
            const auto before=frontend.battleProfile.words;
            original::refreshOriginalLegendCardProgress(frontend.battleProfile);
            if(frontend.battleProfile.words!=before){
                pendingProfiles.at(unsigned(frontend.car))=frontend.battleProfile;
                flushProfiles();
            }
            if(!ensureSelectedCardAccepted())return;
            frontend.selectSavedData();
        }
    }
    // Read-only previews never call this. Save the decrement before acknowledging
    // acceptance so a failed write/retry cannot consume or grant extra uses.
    void acceptCardUse(int slot,unsigned car,original::OriginalBattleProfile& selected){
        // Legacy/guest online selections have no issued save-slot card or
        // renewal entry. Only actual driver cards participate in this system.
        if(slot<0)return;
        if(acceptedCards.contains({slot,car}))return;
        const auto directory=slot<0?userdataRoot()/"driver_profiles_v1":saveSlots.profileDirectory(unsigned(slot));
        const LocalDriverProfiles store(directory);const auto loaded=store.load(car);
        if(loaded.origin==LocalDriverProfiles::Origin::Unreadable)
            throw std::runtime_error("Card could not be read; existing files were preserved");
        auto accepted=loaded.profile;
        if(!consumeCardPlay(accepted))
            throw std::runtime_error("Card renewal required. Open this car in Saved Data before racing online.");
        const auto saved=store.saveExpected(car,loaded.profile,accepted);
        if(saved!=LocalDriverProfiles::ConditionalSave::Saved&&saved!=LocalDriverProfiles::ConditionalSave::AlreadySaved)
            throw std::runtime_error("Card use could not be saved. Please try again.");
        selected.setu(1140,accepted.u(1140));acceptedCards.emplace(slot,car);
        if(slot==activeSaveSlot){
            if(loadedProfileCar==int(car))frontend.battleProfile.setu(1140,accepted.u(1140));
            personalRecordProfiles[car]=accepted;personalRecordsDirty=true;
        }
    }
    bool ensureSelectedCardAccepted(){
        if(validationMode||replayPlaybackActive||fullTuneSelecting||fullTuneActive||activeSaveSlot<0||
           original::originalDriverSetupRequested(frontend.battleProfile))return true;
        const auto car=unsigned(frontend.car);
        if(acceptedCards.contains({activeSaveSlot,car}))return true;
        if(!flushPendingDriverWrites())return false;
        if(openCarInspection(activeSaveSlot,car))return false;
        try{acceptCardUse(activeSaveSlot,car,frontend.battleProfile);return true;}
        catch(const std::exception& e){
            frontend.cancelCarInspection();frontend.saveSelected=activeSaveSlot;
            menu=true;loadingActive=preRaceDialogueActive=legendVisitActive=buntaVisitActive=timeAttackVisitActive=false;
            status(e.what());return false;
        }
    }
    // Returns true if a due card was handled, including a failed save. A
    // failure must not fall through into ordinary Continue or start a race.
    bool openCarInspection(int slot,unsigned selectedCar=35){
        if(inspectionVisit||fullTuneSelecting||multiplayer.active||validationMode||replayPlaybackActive||
           slot<0||slot>=int(LocalSaveSlots::count))return false;
        const auto& file=saveSlots.at(unsigned(slot));
        if(!file.used)return false;
        const auto car=selectedCar<35?selectedCar:file.car;
        const auto failed=[&](const char* error){
            frontend.cancelCarInspection();frontend.saveSelected=slot;
            menu=true;paused=false;loadingActive=preRaceDialogueActive=legendVisitActive=false;
            buntaVisitActive=timeAttackVisitActive=false;saveFilesShown=false;browsedSaveSlot=-2;
            status(error);return true;
        };
        // Never rebind a store while it still owns unsaved race/setup progress.
        if(!flushPendingDriverWrites()){
            return failed("SAVE FAILED - PLEASE RETRY");
        }
        const auto directory=saveSlots.profileDirectory(unsigned(slot));
        const LocalDriverProfiles store(directory);
        const auto loaded=store.load(car);
        if(!cardRenewalDue(loaded.profile))return false;
        if((loaded.origin!=LocalDriverProfiles::Origin::Saved&&loaded.origin!=LocalDriverProfiles::Origin::Backup)||
           LocalDriverSetup(directory).load(car).status!=LocalDriverSetup::Status::Complete||
           original::originalDriverSetupRequested(loaded.profile)){
            return failed("SAVED CAR IS NOT READY");
        }
        if(!tuningTables)tuningTables=original::OriginalTuningData::load(root);
        if(loaded.profile.u(68)>1||loaded.profile.byte(152)>=tuningTables->car(car).packages.size()){
            return failed("SAVED CAR IS NOT READY");
        }
        // Selectors work on a draft; cancellation leaves the expired card intact.
        useSaveSlot(slot);browsingSaveFiles=false;
        menu=true;paused=false;loadingActive=preRaceDialogueActive=legendVisitActive=false;
        buntaVisitActive=timeAttackVisitActive=false;pendingResultSetup.reset();resultVisit={};
        message.clear();messageSeconds=0;
        inspectionVisit.emplace(InspectionVisit{slot,car,loaded.profile});
        frontend.saveSelected=slot;frontend.car=int(car);frontend.make=originalCarMake(car);
        frontend.battleProfile=inspectionVisit->snapshot;
        frontend.automatic=frontend.battleProfile.u(68)==0;loadedProfileCar=frontend.car;
        frontend.takeDriverProfileCommit();frontend.takeDriverSetupCompleted();
        frontend.beginCarInspection();loadedCar=-1;menuTexturesLoaded=false;
        return true;
    }
    void closeCarInspection(std::string error={},bool completed=false){
        if(!inspectionVisit)return;
        const auto slot=inspectionVisit->slot;const auto car=inspectionVisit->car;
        const auto loaded=LocalDriverProfiles(saveSlots.profileDirectory(unsigned(slot))).load(car);
        const auto restored=(loaded.origin==LocalDriverProfiles::Origin::Saved||loaded.origin==LocalDriverProfiles::Origin::Backup)
            ?loaded.profile:inspectionVisit->snapshot;
        inspectionVisit.reset();
        frontend.battleProfile=restored;frontend.car=int(car);frontend.make=originalCarMake(car);
        frontend.automatic=restored.u(68)==0;battleProfile=restored;loadedProfileCar=int(car);
        frontend.takeDriverProfileCommit();frontend.takeDriverSetupCompleted();
        frontend.saveSelected=slot;
        if(!completed)frontend.cancelCarInspection();
        if(!error.empty())status(std::move(error));
        browsingSaveFiles=!completed;browsedSaveSlot=slot;saveFilesShown=false;
        personalRecordProfiles[car]=restored;personalRecordsDirty=true;
        loadedCar=-1;menuTexturesLoaded=false;
    }
    void advanceCarInspection(){
        if(!inspectionVisit)return;
        frontend.takeDriverProfileCommit();frontend.takeDriverSetupCompleted();
        if(frontend.takeInspectionCancel()){
            const bool committed=inspectionVisit->committed;
            if(committed){frontend.cancelCarInspection();frontend.stage=FrontendStage::Mode;}
            closeCarInspection({},committed);return;
        }
        if(frontend.takeInspectionCommit()){
            const auto& visit=*inspectionVisit;
            auto renewed=visit.snapshot;
            // Retain the source owner's transmission, package and exact reset
            // results. Its menu timer/setup routing flags are not saved data.
            renewed.setu(68,frontend.battleProfile.u(68));
            for(unsigned offset=152;offset<=165;++offset)renewed.setByte(offset,frontend.battleProfile.byte(offset));
            renewed.setu(1180,(renewed.u(1180)&~0xc00u)|(frontend.battleProfile.u(1180)&0xc00u));
            renewed.setu(1140,renewedCardPlays);
            const LocalDriverProfiles store(saveSlots.profileDirectory(unsigned(visit.slot)));
            const auto saved=store.saveExpected(visit.car,visit.snapshot,renewed);
            if(saved!=LocalDriverProfiles::ConditionalSave::Saved&&saved!=LocalDriverProfiles::ConditionalSave::AlreadySaved){
                closeCarInspection("RENEWAL NOT SAVED - PLEASE RETRY");return;
            }
            inspectionVisit->committed=true;
            acceptedCards.emplace(visit.slot,visit.car);
            frontend.battleProfile=battleProfile=renewed;
            personalRecordProfiles[visit.car]=renewed;personalRecordsDirty=true;
            frontend.selectInspectionCompletion();
        }
        if(frontend.takeInspectionComplete())closeCarInspection({},true);
    }
    void applySaveDriverName(original::OriginalBattleProfile& profile)const{
        if(activeSaveSlot<0)return;
        const auto& file=saveSlots.at(unsigned(activeSaveSlot));
        profile.setu(76,file.nameLength);
        for(unsigned i=0;i<5;++i)profile.setu(44+4*i,i<file.nameLength?file.nameGlyphs[i]:220);
    }
    void deleteSaveFile(int slot){
        if(frontend.stage!=FrontendStage::SaveSelect||fullTuneSelecting||slot<0||
           slot>=int(LocalSaveSlots::count)||slot!=frontend.saveSelected)return;
        finishPendingRaceSave(true);
        const bool erased=saveSlots.erase(unsigned(slot));
        frontend.finishSaveDeletion(erased);
        if(!erased)return;
        // Release every pending write and preview reference before the empty
        // slot can be opened again; old car data must never recreate the save.
        pendingSetupCompletion={};useSaveSlot(-1);
        browsingSaveFiles=false;browsedSaveSlot=-2;
        frontend.battleProfile=original::makeOriginalFreshBattleProfile();
        battleProfile=frontend.battleProfile;loadedCar=-1;menuTexturesLoaded=false;
        refreshSaveFiles();
    }
    bool finishSavedCarSelection(){
        if(!frontend.changingSavedCar||activeSaveSlot<0)return false;
        auto& selected=frontend.battleProfile;
        applySaveDriverName(selected);
        original::finishOriginalDriverSetupFlag(selected);
        selected.setByte(1192,0);
        const auto car=unsigned(frontend.car);
        original::refreshOriginalLegendCardProgress(selected);
        // Keep an unsuccessful choice in this selection session rather than
        // queueing it in a store that may be rebound when the player backs out.
        if(!profiles.save(car,selected)||!driverSetup.markComplete(car)){
            status("The selected car could not be saved. Please try again.");return false;
        }
        if(!saveSlots.adopt(unsigned(activeSaveSlot),selected)){
            status("The selected car could not be saved. Please try again.");return false;
        }
        personalRecordProfiles[car]=selected;personalRecordsDirty=true;
        frontend.automatic=selected.u(68)==0;
        frontend.changingSavedCar=false;
        frontend.stage=frontend.garageNewCar?FrontendStage::Garage:FrontendStage::Mode;
        frontend.garageNewCar=false;
        return true;
    }
    void advanceSavedCarSelection(FrontendStage previousStage){
        if(frontend.changingSavedCar&&previousStage==FrontendStage::Car&&frontend.stage==FrontendStage::Transmission){
            // Keep the candidate as a preview until its transmission is
            // confirmed. Cancelling here must not create or replace a car.
            frontend.selectSavedCarTransmission(true);
        }
        if(frontend.changingSavedCar&&previousStage==FrontendStage::Transmission&&frontend.stage==FrontendStage::Mode&&needsFullTuneCourseSelection()){
            frontend.takeDriverProfileCommit();
            frontend.selectSavedCarTuningCourse();
        }
        if(frontend.changingSavedCar&&(previousStage==FrontendStage::Transmission||previousStage==FrontendStage::TuningCourse)&&frontend.stage==FrontendStage::Mode){
            // Every model remains available, with its own saved parts and
            // progress. New models stay stock until earned or requested tuning.
            // This path owns the write; do not enqueue a duplicate commit.
            frontend.takeDriverProfileCommit();
            if(!finishSavedCarSelection()){
                loadedProfileCar=-1;frontend.stage=FrontendStage::Car;
                loadSelectedProfile();
            }
        }
    }
    void loadSelectedProfile(){
        if(inspectionVisit||multiplayer.active||validationMode||loadedProfileCar==frontend.car)return;
        const auto car=unsigned(frontend.car);
        bool hasStoredProfile=false;
        if(pendingProfiles.at(car)){frontend.battleProfile=*pendingProfiles[car];hasStoredProfile=true;}
        else {
            const auto saved=profiles.load(car);frontend.battleProfile=saved.profile;
            hasStoredProfile=saved.origin==LocalDriverProfiles::Origin::Saved||saved.origin==LocalDriverProfiles::Origin::Backup;
            // Source issuance starts at 51; accepting its first session below
            // leaves 50. Do not pre-decrement while merely previewing a new car.
            if(saved.origin==LocalDriverProfiles::Origin::Backup)status("Driver profile recovered from its previous save.");
            else if(saved.origin==LocalDriverProfiles::Origin::Unreadable)status("Driver save unreadable; preserved for recovery. Using a fresh profile.");
        }
        loadedProfileCar=frontend.car;
        const auto loadedWords=frontend.battleProfile.words;
        // A native per-car driver profile replaces an accepted physical card.
        // Preserve the source flag, earned balance and profile contents.
        if(!(frontend.battleProfile.u(1180)&1u)){
            original::applyOriginalAcceptedCardFlag(frontend.battleProfile);
        }
        // Setup readiness is explicit native metadata. Old autosaved profiles
        // still visit setup once; a nonempty name chooses the source import
        // editor only, and never substitutes for a completion marker.
        const auto setup=driverSetup.load(car);
        const bool selectedProfileReady=hasStoredProfile&&setup.status==LocalDriverSetup::Status::Complete&&!original::originalDriverSetupRequested(frontend.battleProfile);
        if(selectedProfileReady){
            original::finishOriginalDriverSetupFlag(frontend.battleProfile);
            frontend.battleProfile.setByte(1192,0);
        }else{
            original::requestOriginalDriverSetup(frontend.battleProfile);
            const auto length=frontend.battleProfile.u(76);bool validName=length>0&&length<=5;
            if(validName)for(unsigned i=0;i<length;++i)validName=validName&&frontend.battleProfile.u(44+4*i)<=220;
            frontend.battleProfile.setByte(1192,validName?2:0);
        }
        // Persist an unfinished replacement before a stale completion marker
        // can be observed on another launch. A marker alone cannot make a
        // missing/corrupt driver's fresh fallback into an established driver.
        if(frontend.changingSavedCar){
            applySaveDriverName(frontend.battleProfile);
            if(!hasStoredProfile)frontend.battleProfile.setu(68,savedDriverTransmission);
        }
        else if(frontend.battleProfile.words!=loadedWords){pendingProfiles[car]=frontend.battleProfile;flushProfiles();}
        frontend.driverProfileLoaded();
    }
    void loadDriverEntryEnvironment(){
        if(!tuningCoursePreviewEnvironmentLoaded){
            tuningCoursePreviewEnvironment=NativeTextureBank::load(root/"data/original_assets/tuning/environment/textures.idastex");
            tuningCoursePreviewEnvironmentLoaded=true;menuTexturesLoaded=false;
        }
    }
    void loadDriverEntryPreview(){
        if(!driverEntryPreviewActive)menuTexturesLoaded=false;
        loadDriverEntryEnvironment();
        auto profile=frontend.battleProfile;profile.setu(16,unsigned(frontend.car));profile.setu(64,frontend.selectedColor());
        // Exterior only tries the part on; the save changes when it is bought.
        if(const auto* part=frontend.garageShownPart();part&&!part->fitted){
            wearGaragePart(profile,*part);
        }
        const auto appearance=original::originalPlayerAppearanceConfig(profile,frontend.stage==FrontendStage::Car?1u:0u);
        fitParts(original::sharedParts(appearance));
        std::array<std::uint32_t,6> name{profile.u(76)};for(unsigned i=0;i<5;++i)name[i+1]=profile.u(44+4*i);
        if(driverEntryPreviewActive&&driverEntryPreviewAppearance&&driverEntryPreviewAppearance->car==appearance.car&&
            driverEntryPreviewAppearance->word==appearance.word&&original::sharedParts(*driverEntryPreviewAppearance)==original::sharedParts(appearance)&&driverEntryPreviewAppearance->customPaintRgb==appearance.customPaintRgb&&driverEntryPreviewAppearance->materialVariant==appearance.materialVariant&&
            driverEntryPreviewCondition==profile.u(32)&&driverEntryPreviewName==name)return;
        const auto folder=std::string(originalCarFolders.at(frontend.car));
        auto model=NativeModel::load(root/"data/original_models"/folder/(folder+".idasmesh"));
        //11D720/12E4A0 use selector1 + material variant1 in Car selection.
        //11E260 uses selector3 + variant0 in Transmission/Name. Both selectors
        // alias j_env_select128_b; both retain layer2 on the borrowed car.
        auto presentation=CarPresentation::loadConfiguredAppearance(root,profile,appearance,2,
            unsigned(originalTextures.size()+numberPlate.textures.size()));
        presentation.applyMaterials(model);
        driverEntryPreviewModel=std::move(model);driverEntryPreviewCar=std::move(presentation);
        driverEntryPreviewAppearance=appearance;driverEntryPreviewName=name;driverEntryPreviewCondition=profile.u(32);
        driverEntryPreviewActive=true;++driverEntryPreviewRevision;
    }
    void loadTuningCoursePreview(){
        const auto& menuState=frontend.tuningCourseState();
        if(!tuningCoursePreviewActive)menuTexturesLoaded=false;
        if(!tuningTables)tuningTables=original::OriginalTuningData::load(root);
        loadDriverEntryEnvironment();
        auto profile=frontend.battleProfile;profile.setu(16,unsigned(frontend.car));profile.setu(64,frontend.selectedColor());
        auto appearance=original::originalPlayerAppearanceConfig(profile);
        const auto candidate=original::originalTuningCandidateAppearance(*tuningTables,unsigned(frontend.car),menuState.selected496);
        original::applyOriginalTuningCandidateAppearance(appearance,candidate);
        std::array<std::uint32_t,6> name{profile.u(76)};for(unsigned i=0;i<5;++i)name[i+1]=profile.u(44+4*i);
        if(tuningCoursePreviewActive&&tuningCoursePreviewCarId==frontend.car&&tuningCoursePreviewPackage==int(menuState.selected496)&&
            tuningCoursePreviewAppearance&&tuningCoursePreviewAppearance->word==appearance.word&&original::sharedParts(*tuningCoursePreviewAppearance)==original::sharedParts(appearance)&&tuningCoursePreviewAppearance->customPaintRgb==appearance.customPaintRgb&&
            tuningCoursePreviewAppearance->materialVariant==appearance.materialVariant&&tuningCoursePreviewCondition==profile.u(32)&&tuningCoursePreviewName==name)return;
        const auto folder=std::string(originalCarFolders.at(frontend.car));
        auto model=NativeModel::load(root/"data/original_models"/folder/(folder+".idasmesh"));
        //11E4FC..11E532 gives this borrowed showroom car selector3's menu
        // environment and layer mask2;12B520 preserves those resource bindings.
        auto presentation=CarPresentation::loadConfiguredAppearance(root,profile,appearance,candidate.carState224,
            unsigned(originalTextures.size()+numberPlate.textures.size()));
        presentation.applyMaterials(model);
        tuningCoursePreviewModel=std::move(model);tuningCoursePreviewCar=std::move(presentation);
        tuningCoursePreviewAppearance=appearance;tuningCoursePreviewCarId=frontend.car;tuningCoursePreviewPackage=int(menuState.selected496);
        tuningCoursePreviewCondition=profile.u(32);tuningCoursePreviewName=name;tuningCoursePreviewCarState=candidate.carState224;
        tuningCoursePreviewActive=true;++tuningCoursePreviewRevision;
    }
    void flushProfiles(){
        if(multiplayer.active||validationMode)return;
        for(unsigned car=0;car<pendingProfiles.size();++car){
            if(pendingProfiles[car]){
                personalRecordProfiles[car]=*pendingProfiles[car];personalRecordsDirty=true;
                if(profiles.save(car,*pendingProfiles[car]))pendingProfiles[car].reset();
                else status("Driver progress could not be saved. It is retained for another save attempt.");
            }
            if(pendingSetupCompletion[car]&&!pendingProfiles[car]){
                if(driverSetup.markComplete(car))pendingSetupCompletion[car]=false;
                else status("Driver setup could not be saved. It is retained for another save attempt.");
            }
        }
    }
    bool flushPendingDriverWrites(){
        flushProfiles();
        return std::none_of(pendingProfiles.begin(),pendingProfiles.end(),[](const auto& p){return p.has_value();})&&
            std::none_of(pendingSetupCompletion.begin(),pendingSetupCompletion.end(),[](bool pending){return pending;});
    }
    // Read an exact slot/car profile without changing offline selection or saves.
    // Primary-slot aliases0..4 and legacy5..39 remain supported;40..214
    // enumerate every car stored inside each of the five save directories.
    int onlineCarProfile(int selection,original::OriginalBattleProfile& result){
        const auto selected=decodeOnlineCarSelection(selection);
        unsigned car;fs::path directory;bool current=false;
        if(selected.slot>=0){
            const LocalSaveSlots slots(userdataRoot()/"saves");
            if(!slots.at(unsigned(selected.slot)).used)return 0;
            car=selected.car<0?slots.at(unsigned(selected.slot)).car:unsigned(selected.car);
            directory=slots.profileDirectory(unsigned(selected.slot));
            current=activeSaveSlot==selected.slot;
        }else{car=unsigned(selected.car);directory=userdataRoot()/"driver_profiles_v1";current=activeSaveSlot<0;}
        if(current&&loadedProfileCar==int(car)){
            if(inspectionVisit&&inspectionVisit->car==car){result=inspectionVisit->snapshot;return 1;}
            result=multiplayer.active?multiplayer.savedProfile:frontend.battleProfile;return 1;
        }
        if(current&&pendingProfiles.at(car)){result=*pendingProfiles[car];return 1;}
        const auto saved=LocalDriverProfiles(directory).load(car);result=saved.profile;
        if(saved.origin==LocalDriverProfiles::Origin::Saved||saved.origin==LocalDriverProfiles::Origin::Backup)return 1;
        if(selected.slot>=0||saved.origin==LocalDriverProfiles::Origin::Unreadable)return 0;
        return 2;
    }
    void startMultiplayer(const Idas3MultiplayerConfig& request,
                          const original::OriginalBattleProfile* local=nullptr,
                          const original::OriginalBattleProfile* remote=nullptr){
        if(inspectionVisit)throw std::logic_error("Finish or cancel Car Inspection before joining a battle");
        validateMultiplayerConfig(request);
        if(Frontend::isImportedCourse(request.course)&&importedRoot(request.course).empty())throw std::logic_error("Selected online course pack is not installed");
        if(importedCourse)returnToCourseSelection(true);
        if(multiplayer.active)leaveMultiplayer();
        multiplayer={};auto& mp=multiplayer;
        mp.savedProfile=frontend.battleProfile;mp.savedBattleProfile=battleProfile;mp.savedMode=frontend.gameMode;
        mp.savedCar=frontend.car;mp.savedMake=frontend.make;mp.savedCourse=courseIndex;mp.savedProfileCar=loadedProfileCar;mp.savedProfileKind=profile;
        mp.savedFrontendCourse=frontend.course;
        mp.savedReverse=reverse;mp.savedWet=wet;mp.savedNight=night;mp.savedAutomatic=automatic;
        mp.config=request;mp.active=true;mp.waiting=true;
        for(auto& aura:multiplayerAura)aura.configure(1,0);
        // Race-owned copies retain saved tuning/paint/parts. The verified
        // result commits only tuning points back to the selected garage car.
        frontend.battleProfile=local?*local:original::makeOriginalFreshBattleProfile();
        mp.remoteProfile=remote?*remote:original::makeOriginalFreshBattleProfile();
        mp.remoteProfile.setu(16,request.remoteCar);
        frontend.car=int(request.localCar);frontend.make=originalCarMake(request.localCar);
        frontend.stage=FrontendStage::Course;frontend.gameMode=original::OriginalGameMode::TimeAttack;
        frontend.course=courseIndex=int(request.course);frontend.reverse=reverse=request.reverse!=0;
        frontend.wet=wet=request.wet!=0;frontend.night=night=request.night!=0;frontend.automatic=automatic=request.automatic!=0;
        loadingActive=preRaceDialogueActive=legendVisitActive=vsActive=buntaVisitActive=timeAttackVisitActive=false;
        input={};steering=0;steeringSource.reset();clock.reset();
        try{
            start(true);
            if(!originalHandling||presentedSession().rivalActive())throw std::logic_error("Multiplayer requires source local physics without AI");
            clock.reset();status("Waiting for the other driver");
        }catch(...){leaveMultiplayer();throw;}
    }
    void cacheRivalCameraBounds(const NativeAssembly& plate){
        Mesh body;
        body.originalCar(rivalModel,rivalPresentation.pose({},false,false),{},0);
        body.originalCar(rivalPlate.model,plate,{},0);
        rivalCameraBounds={};
        for(const auto& range:body.ranges)if(!range.billboard)
            for(unsigned i=range.first;i<range.first+range.count;++i)rivalCameraBounds.include(body.vertices[i].position);
    }
    void initializeMultiplayerRemote(unsigned condition){
        const unsigned car=multiplayer.config.remoteCar;
        auto profile=multiplayer.remoteProfile;profile.setu(16,car);profile.setu(32,wet?1u:0u);
        const auto folder=std::string(originalCarFolders.at(car));
        rivalModel=NativeModel::load(root/"data/original_models"/folder/(folder+".idasmesh"));
        rivalTextures=NativeTextureBank::load(root/"data/original_assets/cars"/folder/"textures/textures.idastex");
        original::fitSharedTextures(rivalTextures,root,original::sharedParts(profile));
        rivalPresentation=CarPresentation::loadPlayerProfile(root,profile);rivalPresentation.applyMaterials(rivalModel);
        rivalPlate=OriginalNumberPlate::load(root,car);rivalPlate.setPlayerProfile(profile);
        cacheRivalCameraBounds(rivalPresentation.profilePlateAssembly());
        loadedRivalCar=int(car);loadedRivalEnemy=-2;texturesPending=true;
        const auto spawn=importedCourse?importedCourse->onlineSpawn(reverse,1u-multiplayer.config.localSlot):original::originalStartPose(condition,1u-multiplayer.config.localSlot);
        auto& s=multiplayer.remote;s={sizeof(s),1};s.flags=Idas3MpActive|Idas3MpWaiting|(night?Idas3MpHeadlights:0);s.car=car;
        for(unsigned i=0;i<3;++i)s.actorPosition[i]=spawn.position[i];
        const auto body=rivalBody.update(presentedSession().collision(),car,{s.actorPosition[0],s.actorPosition[1],s.actorPosition[2]});
        s.bodyPosition[0]=body.x;s.bodyPosition[1]=body.y;s.bodyPosition[2]=body.z;
        s.yaw=wrapAngle(spawn.angles[1]+pi);s.pitch=-spawn.angles[0];s.roll=-spawn.angles[2];s.headlightCounter=-1;
    }
    void projectMultiplayerRemote(){
        const auto& s=multiplayer.remote;rivalVisible=true;
        rivalVehicle.position={s.actorPosition[0],s.actorPosition[1],s.actorPosition[2]};rivalVehicle.yaw=s.yaw;
        rivalVehicle.speed=s.speed;rivalVehicle.rpm=s.rpm;rivalVehicle.brake=(s.flags&Idas3MpBrake)?1.f:0.f;
        rivalPitch=s.pitch;rivalRoll=s.roll;rivalWheels.steeringRadians=s.steering;
        for(unsigned i=0;i<4;++i){rivalWheels.suspensionY[i]=s.suspension[i];rivalWheels.rotationRadians[i]=s.wheelRotation[i];}
        // The transmitted body is authoritative. This private read-only query
        // only supplies the remote projected lamp's road surface; no RNG/AI.
        rivalBody.update(presentedSession().collision(),s.car,rivalVehicle.position);
        rivalBodyWorld={s.bodyPosition[0],s.bodyPosition[1],s.bodyPosition[2]};
        auto& actor=multiplayer.remoteActor;actor={};
        const auto set=[&](unsigned offset,float value){actor[offset/4]=std::bit_cast<std::uint32_t>(value);};
        for(unsigned i=0;i<3;++i)set(i*4,s.actorPosition[i]);
        set(24,-s.pitch);set(28,wrapAngle(s.yaw-pi));set(32,-s.roll);set(60,s.steering);
        for(unsigned i=0;i<4;++i){set(64+i*4,s.suspension[i]);set(96+i*4,s.wheelRotation[i]);}
        actor[92/4]=(s.flags&Idas3MpBrake)?1u:0u;
        // Shared-input races already own the exact local motor state. Only
        // legacy pose packets need their partial lamp fields reconstructed.
        if(!authorityRace){auto light=rivalPresentation.headlightState();
            light.counter=s.headlightCounter;light.phase=std::min(s.headlightPhase,light.maximumPhase);
            light.visible=s.headlightVisible!=0;light.fraction=std::max(0,light.counter)/40.f;rivalPresentation.restoreHeadlightState(light);}
        // C# supplies the interpolated network presentation. Do not introduce
        // another local-physics interpolation delay or advance remote wheels.
        previousRival=rivalVehicle;previousRivalBodyWorld=rivalBodyWorld;previousRivalWheels=rivalWheels;
        previousRivalPitch=rivalPitch;previousRivalRoll=rivalRoll;
    }
    const std::array<std::uint32_t,42>& renderedRivalActor()const{
        if(storyCrash.active())return storyCrash.actor;
        return multiplayer.active?multiplayer.remoteActor:presentedSession().publishedActors().secondary0C8FF430;
    }
    void applyMultiplayerSnapshot(const Idas3MultiplayerSnapshot& incoming){
        if(multiplayer.disconnected)throw std::logic_error("The disconnected race is finished");
        if(!multiplayer.active)throw std::logic_error("No multiplayer race");
        auto next=sanitizeMultiplayerSnapshot(incoming,multiplayer.config.remoteCar);
        if(multiplayer.received&&next.sequence<multiplayer.remote.sequence)return;
        multiplayer.remote=next;multiplayer.received=true;projectMultiplayerRemote();
    }
    Idas3MultiplayerSnapshot multiplayerSnapshot(){
        if(!multiplayer.active||!presentedSession().ready())throw std::logic_error("No multiplayer race");
        Idas3MultiplayerSnapshot s{sizeof(s),1};s.sequence=++multiplayer.sequence;s.raceTicks=race.ticks;s.car=unsigned(frontend.car);
        s.flags=Idas3MpActive|(multiplayer.waiting?Idas3MpWaiting:0)|(paused?Idas3MpPaused:0)|
            (race.phase==RacePhase::Finished?Idas3MpFinished:0)|(race.timeUp?Idas3MpTimeUp:0)|
            (playerProjectedHeadlight.enabled()?Idas3MpHeadlights:0)|(vehicle.brake>.05f?Idas3MpBrake:0);
        s.bodyPosition[0]=playerBodyWorld.x;s.bodyPosition[1]=playerBodyWorld.y;s.bodyPosition[2]=playerBodyWorld.z;
        s.actorPosition[0]=vehicle.position.x;s.actorPosition[1]=vehicle.position.y;s.actorPosition[2]=vehicle.position.z;
        s.yaw=vehicle.yaw;s.pitch=bodyPitch;s.roll=bodyRoll;s.steering=wheelPose.steeringRadians;
        for(unsigned i=0;i<4;++i){s.suspension[i]=wheelPose.suspensionY[i];s.wheelRotation[i]=wheelPose.rotationRadians[i];}
        s.speed=vehicle.speed;s.rpm=vehicle.rpm;s.progress=race.progress;
        const auto& light=carPresentation.headlightState();s.headlightPhase=light.phase;s.headlightCounter=light.counter;s.headlightVisible=light.visible?1:0;
        return s;
    }
    void setMultiplayerGo(bool released){
        if(multiplayer.disconnected)throw std::logic_error("The disconnected race is finished");
        if(!multiplayer.active)throw std::logic_error("No multiplayer race");
        if(multiplayer.waiting==!released)return;
        multiplayer.waiting=!released;clock.reset();
        if(released){paused=false;message.clear();messageSeconds=0;beginVsBanner();}
    }
    bool multiplayerDisconnected()const{return multiplayer.active&&multiplayer.disconnected;}
    const std::optional<OnlineResultReward::Plan>& prepareMultiplayerResult(int winner){
        if(winner < -1||winner > 2)throw std::invalid_argument("Invalid multiplayer result");
        if(!multiplayer.active||multiplayer.disconnected||
           (authorityRace?authorityWinner()!=winner:race.phase!=RacePhase::Finished))
            throw std::logic_error("A connected finished race is required for its result");
        if(multiplayer.rewardWinner!=-3){
            if(multiplayer.rewardWinner!=winner)throw std::logic_error("Multiplayer reward is already planned");
            return multiplayer.rewardPlan;
        }
        if(multiplayer.rewardSelection>=0){
            original::OriginalBattleProfile selected;
            if(!onlineCarProfile(multiplayer.rewardSelection,selected))
                throw std::runtime_error("Selected online car could not be read for its points");
            multiplayer.rewardPlan=OnlineResultReward(userdataRoot()).prepare(multiplayer.rewardSelection,selected,
                winner==int(multiplayer.config.localSlot),winner>=0);
        }
        multiplayer.rewardWinner=winner;
        return multiplayer.rewardPlan;
    }
    void setMultiplayerResult(int winner){
        const auto& reward=prepareMultiplayerResult(winner);
        if(multiplayer.finishWinner!=-2){
            if(multiplayer.finishWinner!=winner)throw std::logic_error("Multiplayer result is already settled");
            return;
        }
        // Online participation earns1,000 tuning points, plus1,000 for a
        // win. Double timeout/disconnect earns none. Persist only the actual
        // selected garage car; never copy the race's normalized physics card.
        if(reward){
            // The prepared absolute update is repeatable after a partial result
            // save. Never recalculate an addition from an already credited car.
            OnlineResultReward(userdataRoot()).apply(*reward);
            const auto& earned=reward->after;
            const auto selected=decodeOnlineCarSelection(reward->selection);
            multiplayer.pointsEarned=reward->points;
            if(selected.slot==activeSaveSlot){
                pendingProfiles.at(multiplayer.config.localCar).reset();
                if(multiplayer.savedProfileCar==int(multiplayer.config.localCar)){
                    for(unsigned offset:{72u,1140u}){multiplayer.savedProfile.setu(offset,earned.u(offset));multiplayer.savedBattleProfile.setu(offset,earned.u(offset));}
                }
            }
            for(unsigned offset:{72u,1140u}){battleProfile.setu(offset,earned.u(offset));frontend.battleProfile.setu(offset,earned.u(offset));}
        }
        multiplayer.finishWinner=winner;race.phase=RacePhase::Finished;
        try{
            beginOnlineResult();race.originalStartDigit=-1;updateAudioScene();
        }catch(...){
            // The absolute reward may already be on disk. Keep its plan for
            // retry, but do not acknowledge a partially initialized screen.
            multiplayer.finishWinner=-2;resetOnlineResult();throw;
        }
    }
    void updateAudioScene(bool forcePause=false){
        if(sessionExit.active())audio.scene(false,true,paused||forcePause,false,false,true,EngineAudio::FinishOutcome::Pending);
        else if(multiplayerDisconnected())audio.scene(true,false,true,false);
        else {
            // render() ends the VS hold after this frame's physics opportunity.
            // Release the selected stream on the first source countdown tick,
            // when the source 3 is visible, rather than that preceding frame.
            const bool held=!menu&&(loadingActive||vsActive||(multiplayer.active&&multiplayer.waiting)||
                (originalHandling&&race.phase==RacePhase::Countdown&&originalRaceOwnerFrame==0));
            const bool carsHidden=menu||loadingActive||preRaceDialogueActive||legendVisitActive||extraModeVisitActive();
            auto outcome=battle&&battleResult!=original::OriginalLegendResult::Win?
                EngineAudio::FinishOutcome::Loss:EngineAudio::FinishOutcome::Win;
            if(storyBlown())outcome=EngineAudio::FinishOutcome::Draw; // The engine is gone: neither tune plays.
            if(multiplayer.active){
                outcome=multiplayer.finishWinner==-2?EngineAudio::FinishOutcome::Pending:
                    multiplayer.finishWinner==2?EngineAudio::FinishOutcome::Draw:
                    multiplayer.finishWinner==int(multiplayer.config.localSlot)?EngineAudio::FinishOutcome::Win:EngineAudio::FinishOutcome::Loss;
            }
            audio.scene(menu&&!legendVisitActive&&!preRaceDialogueActive&&!extraModeVisitActive(),race.phase==RacePhase::Finished,paused||forcePause,race.timeUp,held,carsHidden,outcome);
        }
    }
    void disconnectMultiplayer(){
        if(!multiplayer.active)throw std::logic_error("No multiplayer race");
        if(multiplayer.disconnected)return;
        // Terminal presentation only: do not tick finish rules, score points,
        // publish a win/loss, or release the multiplayer save barrier.
        multiplayer.disconnected=true;multiplayer.waiting=false;
        resetOnlineResult();
        authorityRemoteBackfireFrames=0;
        input={};paused=false;clock.reset();
        loadingActive=preRaceDialogueActive=legendVisitActive=vsActive=buntaVisitActive=timeAttackVisitActive=false;
        vsSeconds=0;vsPhase=vsFrame=vsShot=0;
        race.phase=RacePhase::Finished;race.timeUp=false;
        race.originalStartDigit=-1;raceFeedback.extensionTicks=0;
        finishBannerTicks=finishFadeTicks=0;finishBannerDone=finishAudioSkipped=false;
        resultVisit={};pendingResultSetup.reset();resultsReady=false;
        battleProgressApplied=false;battle=bunta=false;
        originalSession.setEngineOutput({});
        audio.resetRaceEffects();audio.endResultMusic();updateAudioScene();
        message.clear();messageSeconds=0;renderer.screenFadeArgb=0;
    }
    void leaveMultiplayer(){
        publishLocalReplay();
        if(!multiplayer.active)return;
        clearAuthority();
        // Restore while the write barrier remains active. load() can load
        // native menu assets, but cannot flush or migrate the user's profile.
        const auto saved=multiplayer;
        resetOnlineResult();
        audio.resetRaceEffects();audio.endResultMusic();audio.useDevelopmentEngine();
        originalSession.setEngineOutput({});rivalVisible=false;loadedRivalCar=loadedRivalEnemy=-1;
        playerProjectedHeadlight.reset();rivalProjectedHeadlight.reset();
        resultVisit={};pendingResultSetup.reset();battleProgressApplied=false;resultsReady=false;battle=bunta=false;
        legendVisitActive=loadingActive=preRaceDialogueActive=vsActive=buntaVisitActive=timeAttackVisitActive=false;
        frontend.battleProfile=saved.savedProfile;battleProfile=saved.savedBattleProfile;frontend.gameMode=saved.savedMode;
        frontend.car=saved.savedCar;frontend.make=saved.savedMake;loadedProfileCar=saved.savedProfileCar;profile=saved.savedProfileKind;
        importedCourse.reset();renderer.farClip=5000;
        frontend.course=saved.savedFrontendCourse;courseIndex=saved.savedCourse;frontend.reverse=reverse=saved.savedReverse;frontend.wet=wet=saved.savedWet;
        frontend.night=night=saved.savedNight;frontend.automatic=automatic=saved.savedAutomatic;
        frontend.stage=FrontendStage::Mode;menu=true;paused=false;input={};clock.reset();
        raceFog=original::originalBootstrapFog();raceLighting.reset();raceLightSets.reset();
        renderer.courseFog=nullptr;renderer.courseLighting=nullptr;renderer.playerLighting=nullptr;renderer.rivalLighting=nullptr;
        renderer.screenFadeArgb=0;menuTexturesLoaded=false;texturesPending=true;tuningPreview.reset();tuningTexturesLoaded=false;
        if(tuningPresentation)tuningPresentation->clear();
        try{load();}catch(...){multiplayer={};throw;}
        // Initialize Mode before the managed lobby refreshes its full saved-car
        // snapshot. The source owner seeds the profile's menu countdown here.
        frontend.advance(0);
        multiplayer={};message.clear();messageSeconds=0;
    }
    void loadRivalCar(unsigned carId,unsigned enemy){
        if(loadedRivalCar==int(carId)&&loadedRivalEnemy==int(enemy))return;
        const auto folder=std::string(originalCarFolders.at(carId));
        rivalModel=NativeModel::load(root/"data/original_models"/folder/(folder+".idasmesh"));
        rivalTextures=NativeTextureBank::load(root/"data/original_assets/cars"/folder/"textures/textures.idastex");
        rivalPresentation=CarPresentation::loadRival(root,carId,enemy,rivalModel.chunks.size());
        rivalPresentation.applyMaterials(rivalModel);
        rivalPlate=OriginalNumberPlate::loadRival(root,carId,enemy);
        cacheRivalCameraBounds(rivalPlate.assembly());
        loadedRivalCar=int(carId);loadedRivalEnemy=int(enemy);texturesPending=true;
    }
    void projectRivalPose(bool advance){
        if(multiplayer.active){projectMultiplayerRemote();return;}
        rivalVisible=originalSession.rivalInitialized()&&presentedSession().rivalActive();
        if(!rivalVisible)return;
        const auto& published=presentedSession().publishedActors().secondary0C8FF430;
        const auto field=[&](unsigned offset){return std::bit_cast<float>(published.at(offset/4));};
        if(advance){previousRival=rivalVehicle;previousRivalPitch=rivalPitch;previousRivalRoll=rivalRoll;previousRivalWheels=rivalWheels;previousRivalBodyWorld=rivalBodyWorld;}
        rivalVehicle.position={field(0),field(4),field(8)};rivalVehicle.yaw=wrapAngle(field(28)+pi);
        rivalPitch=-field(24);rivalRoll=-field(32);rivalWheels.steeringRadians=field(60);
        for(unsigned i=0;i<4;++i){rivalWheels.suspensionY[i]=field(64+i*4);rivalWheels.rotationRadians[i]=field(96+i*4);}
        if(!advance){
            //15AE00 seeds the internal grid pose but intentionally leaves the
            // public angle/wheel fields until15B0A0. The native countdown
            // precedes that first simulation frame; display the seeded pose.
            const auto& actor=presentedSession().rivalActor();
            rivalVehicle.position={actor.f(200),actor.f(204),actor.f(208)};
            rivalVehicle.yaw=wrapAngle(actor.f(228)+pi);rivalPitch=-actor.f(224);rivalRoll=-actor.f(232);rivalWheels={};
        }
        rivalBodyWorld=rivalBody.update(presentedSession().collision(),unsigned(loadedRivalCar),rivalVehicle.position);
        if(advance)stepStoryCrash();
        if(!advance){previousRival=rivalVehicle;previousRivalPitch=rivalPitch;previousRivalRoll=rivalRoll;previousRivalWheels=rivalWheels;previousRivalBodyWorld=rivalBodyWorld;}
    }
    std::size_t originalSceneryDataBytes()const{
        std::size_t bytes=courseMeshCache.retainedBytes()+courseInsertions.retainedBytes();
        for(const auto* model:{&originalCourseModel,&originalBackgroundModel}){
            bytes+=model->chunks.capacity()*sizeof(NativeModelChunk);
            for(const auto& chunk:model->chunks){bytes+=chunk.batches.capacity()*sizeof(NativeModelBatch);
                for(const auto& batch:chunk.batches)bytes+=batch.vertices.capacity()*sizeof(NativeModelVertex)+batch.indices.capacity()*sizeof(std::uint32_t);}
        }
        for(const auto* bank:{&originalCourseTextures,&originalBackgroundTextures})
            for(std::size_t i=0;i<bank->size();++i)bytes+=bank->at(unsigned(i)).argb.capacity()*sizeof(std::uint32_t);
        for(const auto& assembly:originalCourseSectors)bytes+=assembly.instances.capacity()*sizeof(NativeModelInstance);
        for(const auto& assembly:courseScene.assemblies())bytes+=assembly.instances.capacity()*sizeof(NativeModelInstance);
        return bytes;
    }
    void releaseOriginalScenery(){
        // Published scene snapshots own their vertices. Drop unpublished
        // borrowed ranges before releasing the source cache they refer to.
        raceMesh.ranges.clear();courseMeshCache.clear();courseInsertions={};
        originalCourseModel={};originalBackgroundModel={};
        originalCourseTextures={};originalBackgroundTextures={};
        originalCourseSectors={};courseScene={};
        courseCrows.reset();
        weatherShelter={};courseAnimation={};
        courseModelLoaded=hasOriginalScenery=catalogScenery=false;loadedCourse=-1;
        texturesPending=true;
    }
    void load(bool prepareScenery=true){
        finishPendingRaceSave(true);
        NativeLoadProfile trace("app.load");
        prepareScenery=prepareScenery||NativeLoadProfile::legacySceneryLifecycle();
        idas3::serviceLoadKeepAlive();
        if(importedCourse){
            if(trace.enabled())trace.bytes("originalData.before-import",originalSceneryDataBytes());
            if(!NativeLoadProfile::legacySceneryLifecycle())releaseOriginalScenery();
            if(trace.enabled())trace.bytes("originalData.after-import",originalSceneryDataBytes());
            course=importedCourse->course(reverse);
            hasOriginalScenery=catalogScenery=false;sceneWet=wet;courseInsertions={};courseCrows.reset();
            trackStart=2;trackFinish=course.length;bodyPitch=bodyRoll=previousPitch=previousRoll=0;
            chaseCamera.reset();originalCamera.reset();bumperCamera.reset();configureCar();
            auto spawn=course.sample(trackStart);reset(vehicle,config,spawn.center,std::atan2(spawn.tangent.x,spawn.tangent.z));
            previous=vehicle;segment=0;progress=trackStart;steering=0;steeringSource.reset();cameraReady=false;clock.reset();best=Replay{};bestTime=0;
            loadSelectedCar();idas3::serviceLoadKeepAlive();texturesPending=true;return;
        }
        if(courseIndex==8)wet=true;
        if(prepareScenery){
          if(OriginalCourseCrows::availableFor(unsigned(courseIndex),night,wet)){
            if(!courseCrows){courseCrows=OriginalCourseCrows::load(root);texturesPending=true;}
          }else if(courseCrows){courseCrows.reset();texturesPending=true;}
        }
        course=Course::load(root/"data"/"courses",courseIds[courseIndex],courseNames[courseIndex],reverse);
        trace.mark("course.path");
        if(prepareScenery){
        const bool wantWetScene=wet&&OriginalCourseScene::available(root,sceneId(),night,reverse,true);
        const bool wantCatalog=OriginalCourseScene::available(root,sceneId(),night,reverse,wantWetScene);
        const bool wantOriginalScenery=(course.id=="k_df"&&courseIndex!=8)||wantCatalog;
        trace.mark("course.availability");
        if(hasOriginalScenery!=wantOriginalScenery){hasOriginalScenery=wantOriginalScenery;texturesPending=true;}
        if(hasOriginalScenery&&(!courseModelLoaded||loadedCourse!=courseIndex||loadedNight!=night||loadedReverse!=reverse||loadedWet!=wet||catalogScenery!=wantCatalog||sceneWet!=wantWetScene)){
          // Sector arrays can retain their addresses across a scene reload.
          courseMeshCache.invalidate();courseInsertions={};
          if(wantCatalog){
            courseScene=OriginalCourseScene::load(root,sceneId(),night,reverse,wantWetScene);
            if(courseIndex==7)weatherShelter.build(courseScene.model,courseScene.assemblies());
            else weatherShelter.clear();
            originalCourseModel=std::move(courseScene.model);originalCourseTextures=std::move(courseScene.textures);
            originalBackgroundModel=std::move(courseScene.backgroundModel);originalBackgroundTextures=std::move(courseScene.backgroundTextures);
          }else{
            const auto directory=root/"data/original_models/courses/k_df";
            originalCourseModel=NativeModel::load(directory/(night?"night/k_df_night.idasmesh":"k_df.idasmesh"));
            originalCourseTextures=NativeTextureBank::load(root/"data/original_assets/courses/k_df/textures/textures.idastex");
            originalBackgroundModel=NativeModel::load(night?directory/"night/background.idasmesh":root/originalAkinaBackgroundModel);
            originalBackgroundTextures=NativeTextureBank::load(night?root/"data/original_assets/courses/k_df/night/background/textures.idastex":root/originalAkinaBackgroundTextures);
            for(int i=0;i<30;i++){std::string name="sector_"+(i<10?std::string("0"):std::string())+std::to_string(i)+".idasasm";originalCourseSectors[i]=NativeAssembly::load(directory/"assembly"/name,originalCourseModel.chunks.size());}
          }
            {[[maybe_unused]] const auto doublesFrom=std::chrono::steady_clock::now();[[maybe_unused]] const auto doubles=wantCatalog?partCourseDoubles(originalCourseModel,courseScene.assemblies()):partCourseDoubles(originalCourseModel,originalCourseSectors);
            trace.mark("course.doubles");
#if defined(IDAS3_RIM_PREVIEW)
            if(const char* file=std::getenv("DOUBLES_LOG")){std::ofstream o(file,std::ios::app);o<<courseIndex<<(night?" night":" day")<<(wet?" wet ":" dry ")<<doubles.triangles<<" triangles "<<doubles.pairs<<" pairs "<<doubles.moved<<" moved "<<doubles.area<<" m2 "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-doublesFrom).count()<<" ms\n";}
#endif
            }
            std::optional<OriginalCourseObjects> courseObjects;
            std::optional<OriginalCourseBillboards> courseBillboards;
            if(wantCatalog&&OriginalCourseObjects::available(root,sceneId(),night,reverse,wantWetScene))
                courseObjects=OriginalCourseObjects::load(root,sceneId(),night,reverse,wantWetScene,originalCourseModel.chunks.size());
            if(courseObjects)courseObjects->setMinimumDrawDistance(600.f);
            if(wantCatalog&&OriginalCourseBillboards::available(root,sceneId(),night,reverse,wantWetScene))
                courseBillboards=OriginalCourseBillboards::load(root,sceneId(),night,reverse,wantWetScene,originalCourseModel.chunks.size());
            courseInsertions=CourseInsertionCache(std::move(courseObjects),std::move(courseBillboards));
            courseModelLoaded=true;loadedCourse=courseIndex;loadedNight=night;loadedReverse=reverse;loadedWet=wet;catalogScenery=wantCatalog;sceneWet=wantWetScene;texturesPending=true;
        }
        courseAnimation.reset(unsigned(courseIndex),night,wantWetScene);
        }
        trace.mark("course.scenery");
        trackStart=2.f;trackFinish=course.length;bodyPitch=bodyRoll=previousPitch=previousRoll=0;chaseCamera.reset();originalCamera.reset();bumperCamera.reset();
        configureCar();auto spawn=course.sample(trackStart);reset(vehicle,config,spawn.center,std::atan2(spawn.tangent.x,spawn.tangent.z));previous=vehicle;segment=spawn.segmentIndex;progress=trackStart;steering=0;steeringSource.reset();cameraReady=false;clock.reset();
        best=Replay{};bestTime=0;if(!multiplayer.active&&best.load(ghostPath().string())&&!best.frames.empty())bestTime=best.finishTicks6000?double(best.finishTicks6000)/6000:double(best.frames.back().tick)/60;
        trace.mark("course.vehicle-and-ghost");
        loadSelectedCar();idas3::serviceLoadKeepAlive();
        trace.mark("course.car");
    }
    void resetHudDrift(){
        hudDrift.reset();hudDriftPoseKnown=false;
        original::clearOriginalCollisionQuery(hudDriftRoadQuery);
    }
    void advanceHudDrift(){
        HudDriftIndicator::Input sample;
        sample.active=!menu&&!loadingActive&&!legendVisitActive&&!preRaceDialogueActive&&!extraModeVisitActive()&&
            !replayPlaybackActive&&race.phase==RacePhase::Running&&!multiplayerDisconnected();
        sample.paused=paused&&!multiplayer.active;
        if(!sample.active){resetHudDrift();return;}
        Vec3 position=vehicle.position;
        sample.velocity=vehicle.velocity;sample.yaw=vehicle.yaw;sample.wallContact=vehicle.wallContact;
        if(originalHandling&&presentedSession().ready()){
            const auto& d=presentedSession().vehicle().drive;
            position={d.f(0),d.f(4),d.f(8)};
            // EB64..EC0A stores forward travel before wall/body pushes. Reading
            // it avoids steering-weight proxies and online visual corrections.
            sample.velocity={d.f(0x22C)/physicsDt,0,d.f(0x230)/physicsDt};
            sample.yaw=d.f(0x10)+pi;
            sample.wallContact=d.u(0x150)!=0||std::abs(d.f(0x258))+std::abs(d.f(0x25C))+
                std::abs(d.f(0x260))+std::abs(d.f(0x264))>.01f;
            auto& q=hudDriftRoadQuery;q.setf(32,position.x);q.setf(36,position.y);q.setf(40,position.z);
            sample.grounded=original::queryOriginalCollisionSurface(presentedSession().collision(),q,hudDriftRoadTrace,hudDriftRoadScratch)&&
                q.f(4)>.2f&&std::abs(position.y-q.f(16))<.3f;
        }else{
            const auto road=projectRacePosition(position);
            sample.grounded=std::abs(position.y-road.sample.center.y)<.3f;
        }
        sample.discontinuity=hudDriftPoseKnown&&length(position-hudDriftLastPosition)>8.f;
        if(!sample.paused){hudDriftLastPosition=position;hudDriftPoseKnown=true;}
        hudDrift.advance(physicsDt,sample);
    }
    bool feedbackDriving()const {
        return originalHandling&&presentedSession().ready()&&!menu&&!paused&&active&&
            !legendVisitActive&&!preRaceDialogueActive&&!loadingActive&&!extraModeVisitActive()&&
            !replayPlaybackActive&&!vsActive&&race.phase==RacePhase::Running&&
            !multiplayerDisconnected()&&!multiplayer.waiting&&!authorityStalled;
    }
    void advanceOriginalFeedback(bool advance){
        if(!advance||!feedbackDriving()){originalFeedback.stop();return;}
        const auto& session=presentedSession();
        originalFeedback.advance(idas3ffb::feedbackInput(session.vehicle(),session.selection().physics.vehicleIndex,
            session.selection().physics.conditionCode,std::min<unsigned>(frontend.battleProfile.byte(1187),8)),vehicle.tick);
    }
    bool originalActorLightFeedbackActive()const{
        // Imported handling also reports supportsOriginalHandling(). Its
        // presentation is an extension, not this recovered ACar owner.
        return originalHandling&&!importedCourse&&courseIndex>=0&&courseIndex<9&&
            !multiplayer.active&&!authorityRace&&!authorityLink&&!replayPlaybackActive&&originalSession.ready();
    }
    void feedbackOriginalActorHeadlights(bool rival){
        if(!originalActorLightFeedbackActive())return;
        if(rival&&!originalSession.rivalInitialized())return;
        originalSession.feedbackActorHeadlights(rival,
            rival?rivalProjectedHeadlight.enabled():playerProjectedHeadlight.enabled());
    }
    void projectOriginalPose(bool advance){
        const auto& source=presentedSession().vehicle();const auto& d=source.drive;
        const auto oldPosition=vehicle.position;
        vehicle.position={d.f(0),d.f(4),d.f(8)};
        if(authorityRace)vehicle.position=vehicle.position+authorityVisualOffset[multiplayer.config.localSlot];
        if(advance)previousPlayerBodyWorld=playerBodyWorld;
        playerBodyWorld=playerBody.update(presentedSession().collision(),unsigned(frontend.car),vehicle.position);
        // Original motion is(-sin(yaw),-cos(yaw)); host camera/car forward is
        // (+sin(yaw),+cos(yaw)). Apply the half-turn only at presentation.
        vehicle.yaw=wrapAngle(d.f(0x10)+pi+(authorityRace?authorityYawOffset[multiplayer.config.localSlot]:0.f));
        bodyPitch=-d.f(0x0C);bodyRoll=-d.f(0x14);
        if(importedCourse&&!importedCourseDefinition(importedCourse->id).specialStage){
            if(advance)previousImportedActor=importedRoadPresentation.position();
            const auto& road=playerBody.query();
            if(importedCourse->id==10)
                importedRoadPresentation.anchor(vehicle.position,bodyPitch,bodyRoll,road.f(16),
                    {road.f(0),road.f(4),road.f(8)},vehicle.yaw,playerBody.surfaceFound(),advance?physicsDt:0);
            else importedRoadPresentation.update(vehicle.position,bodyPitch,bodyRoll,road.f(16),
                playerBody.surfaceFound()&&road.f(4)>.6f,advance?physicsDt:0);
            if(importedCourse->id==10&&importedRoadPresentation.ready())
                playerBodyWorld=Vec3{vehicle.position.x,road.f(16),vehicle.position.z}+
                    Vec3{road.f(0),road.f(4),road.f(8)}*originalCarRideHeight(unsigned(frontend.car));
            else playerBodyWorld.y+=importedRoadPresentation.position().y-vehicle.position.y;
            bodyPitch=importedRoadPresentation.pitch();bodyRoll=importedRoadPresentation.roll();
            if(!advance)previousImportedActor=importedRoadPresentation.position();
        }else importedRoadPresentation.reset();
        if(!advance)previousPlayerBodyWorld=playerBodyWorld;
        const auto& actor=presentedSession().actor();wheelPose.steeringRadians=actor.f(0x3C);
        for(std::size_t i=0;i<4;++i){wheelPose.suspensionY[i]=actor.f(0x40+i*4);wheelPose.rotationRadians[i]=actor.f(0x60+i*4);}
        vehicle.velocity=advance?(vehicle.position-oldPosition)/physicsDt:Vec3{};
        vehicle.speed=d.f(0x238);vehicle.previousSpeed=d.f(0x23C);vehicle.velocityDelta=d.f(0x234);
        vehicle.rpm=source.transmission.tach1c;if(advance)stepStoryTach(source.transmission.filtered18);vehicle.previousGear=vehicle.gear;vehicle.gear=int(source.transmission.gear00);
        vehicle.steering=d.f(0x1CC);vehicle.throttle=d.f(0x1B8);vehicle.brake=d.f(0x1C4);
        vehicle.slip=d.f(0x27C);vehicle.yawRate=d.f(0xDC)/physicsDt;
        vehicle.yawContribution=d.f(0xD8);vehicle.yawFrameVelocity=d.f(0xDC);vehicle.yawUnwrapped=d.f(0x110)+pi;
        vehicle.accelProxy=d.f(0x24C);vehicle.steeringDelta=d.f(0x1E8);vehicle.previousSteering=d.f(0x1EC);
        for(std::size_t i=0;i<6;++i)vehicle.steeringBasis[i]=d.f(0x1CC+i*4);
        vehicle.wallContact=d.u(0x150)!=0;vehicle.wallImpactSpeed=presentedSession().roadContact().impact0C900E60;
        if(advance){vehicle.travel+=length(vehicle.position-oldPosition);++vehicle.tick;vehicle.simulatedSeconds+=physicsDt;}
        advanceOriginalFeedback(advance);
        if(advance){
            advanceHudDrift();
            hud.advanceWaterCup(length(vehicle.velocity)*physicsDt,presentedSession().contactCompletion().cues0C900E5C);
        }else{resetHudDrift();hud.resetWaterCup();}
        //06338C: player ACar feedback follows pose/publication. It does not
        //overwrite the already-published actor used by this frame's readers.
        feedbackOriginalActorHeadlights(false);
    }
    int presenceCourseCondition()const{
        return menu?frontend.course*2+int(frontend.reverse):int(importedCourse?importedCourse->id:courseIndex)*2+int(reverse);
    }
    const OriginalChaseFrame& replayBumperFrame(const VehicleState& drawCar){
        Vec3 actor=drawCar.position;
        if(importedCourse&&replayDetailed&&!importedCourseDefinition(importedCourse->id).specialStage){
            // IDR2 stores the displayed body after road smoothing, not the
            // camera anchor. The body is raised along the contact normal and
            // its model origin is 2 cm below the actor. Undo that exact height
            // conversion; subtracting a flat ride height reintroduces slope
            // motion and loses the 2 cm offset. Keep this query separate from
            // the live solver/body cache, including during backward seeks.
            replayCameraBody.update(presentedSession().collision(),unsigned(frontend.car),actor);
            if(replayCameraBody.surfaceFound())
                actor.y=playerBodyWorld.y-replayCameraBody.query().f(4)*originalCarRideHeight(unsigned(frontend.car))+.02f;
        }
        // The recovered bumper transform has no temporal angle filter, so
        // seeking can evaluate the recorded pose directly.
        bumperCamera.settleProfile();
        return bumperCamera.update(actor,{-bodyPitch,wrapAngle(drawCar.yaw-pi),-bodyRoll});
    }
    void advanceOriginalCamera(){
        const auto& d=presentedSession().vehicle().drive;
        const Vec3 cameraOffset=authorityRace?authorityVisualOffset[multiplayer.config.localSlot]:Vec3{};
        const float cameraYaw=authorityRace?authorityYawOffset[multiplayer.config.localSlot]:0;
        const Vec3 cameraPosition=importedRoadPresentation.ready()?importedRoadPresentation.position():Vec3{d.f(0),d.f(4),d.f(8)}+cameraOffset;
        const Vec3 cameraAngles{importedRoadPresentation.ready()?-bodyPitch:d.f(0x0C),d.f(0x10)+cameraYaw,importedRoadPresentation.ready()?-bodyRoll:d.f(0x14)};
        const bool initialized=originalCamera.ready();
        if(initialized)previousRearCameraFrame=rearCameraFrame;
        rearCameraFrame=originalCamera.rearView(cameraPosition,cameraAngles);
        if(!initialized)previousRearCameraFrame=rearCameraFrame;
        if(initialized)previousCameraFrame=originalCamera.frame();
        const auto& frame=originalCamera.update(cameraPosition,cameraAngles);
        if(!initialized)previousCameraFrame=frame;
        const bool bumperInitialized=bumperCamera.ready();
        if(bumperInitialized)previousBumperFrame=bumperCamera.frame();
        const auto& bumper=bumperCamera.update(cameraPosition,cameraAngles);
        if(!bumperInitialized)previousBumperFrame=bumper;
        const bool driving=race.phase==RacePhase::Running&&!vsActive&&!replayPlaybackActive;
        if(drivingView==OriginalDrivingView::Chase)
            frontTurn.advance(previousCameraFrame,frame,driving&&initialized);
        else frontTurn.advance(previousBumperFrame,bumper,driving&&bumperInitialized);
        rearTurn.advance(previousRearCameraFrame,rearCameraFrame,driving&&initialized);
    }
    HudAnalogSample presentedHudAnalog()const {
        const bool interpolate=active&&!menu&&!paused&&!loadingActive&&!legendVisitActive&&
            !preRaceDialogueActive&&!extraModeVisitActive()&&!vsActive&&!replayPlaybackActive&&
            !multiplayerDisconnected()&&!multiplayer.waiting&&!authorityStalled&&
            (race.phase==RacePhase::Countdown||race.phase==RacePhase::Running);
        auto sample=hudAnalogPresentation.sample({previous.tick,previous.speed,previous.rpm},
            {vehicle.tick,vehicle.speed,vehicle.rpm},racePresentationAlpha(),interpolate);
        sample.rpm=storyNeedle(sample.rpm);return sample;
    }
    std::uint32_t ornamentPresentationFlags()const {
        if(menu||loadingActive||legendVisitActive||preRaceDialogueActive||extraModeVisitActive()||multiplayerDisconnected())return 0;
        return 1u|((replayPlaybackActive||paused||!active||race.phase!=RacePhase::Running||multiplayer.waiting||authorityStalled)?2u:0u);
    }
    std::optional<std::uint32_t> prepareOriginalRaceLoading(bool networkStart=false){
        originalLoadingArtwork.reset();
        const bool timeAttack=frontend.gameMode==original::OriginalGameMode::TimeAttack;
        // start() imports only Time Attack destinations. A prior imported
        // scene must not suppress the new Legend/Bunta source owner.
        if(networkStart||multiplayer.active||replayPlaybackActive||
           (timeAttack&&Frontend::isImportedCourse(frontend.course)))return {};
        const auto selectedCourse=timeAttack?std::uint32_t(courseIndex):frontend.battleProfile.u(4);
        if(selectedCourse>=9)return {};
        // Both Legend08D284 and HBunta184D64 register CourseLoad(Visit).
        const auto owner=timeAttack?original::OriginalLoadingOwner::TimeAttack:
            original::OriginalLoadingOwner::Visit;
        originalSession.withSharedRandom([&](std::uint32_t& seed){
            originalLoadingArtwork=original::selectOriginalLoadingArtwork(owner,
                frontend.battleProfile.u(0),frontend.battleProfile.u(24),seed);
        });
        return originalLoadingArtwork;
    }
    void start(bool networkStart=false,bool loadingPrepared=false){
        if(inspectionVisit){status("Finish or cancel Car Inspection before starting a race");return;}
        sessionExit.stage=original::OriginalSessionExit::Stage::Inactive;
        replayCameraBody.reset();
        if(endingActive){endingActive=false;audio.applyLegendStreamCommand({original::OriginalLegendReturnCommand::StreamStop});}
        hudAnalogPresentation.reset();
        resetHudDrift();
        previousChaseBlend=chaseBlend=drivingView==OriginalDrivingView::Chase?1.f:0.f;
        fullTuneActive=fullTuneSelecting=false;fullTuneOffers.clear();garageTuning=original::OriginalGarageTuning::None;
        if(multiplayer.active&&!networkStart)throw std::logic_error("Online races cannot restart locally");
        if(Frontend::isImportedCourse(frontend.course)&&(frontend.gameMode==original::OriginalGameMode::TimeAttack||storyRace())){
            if(importedRoot(frontend.course).empty())throw std::logic_error("Hakone course pack is not registered");
            if(!importedCourse||importedCourse->id!=unsigned(frontend.course))importedCourse=ImportedCourse::load(importedRoot(frontend.course),frontend.course);
            if(importedRoadSurfaceCourse!=importedCourse->id){
                importedRoadSurfaceCourse=importedCourse->id;for(auto& r:drawnRoad)r.forget();
                importedRoadSurface.load(importedCourse->root,importedCourse->slug,importedCourseDefinition(importedCourse->id).specialStage,importedCourse->center);
            }
            courseIndex=3;
            // These PS2 courses only supply authored night scenery.
            if(importedCourseDefinition(importedCourse->id).nightOnly)night=frontend.night=true;
        }else importedCourse.reset();
        steeringSmoothing.reset();steeringSource.reset();
        buntaVisitActive=timeAttackVisitActive=timeAttackLectureDone=timeSummaryDone=false;
        timeSummaryTicks=0;timeAttackCourseRankingQualified=false;timeAttackPersonalRegistered=false;timeSummaryClock.reset();modeVisitClock.reset();timeAttackTrace.clear();
        timeAttackTelemetry.reset();timeAttackSnapshot={};timeAttackAnalysisInput={};timeAttackAnalysis={};timeAttackAnalysisPrepared=false;
        timeAttackRankingPreview.reset();timeAttackRankingTexturesLoaded=false;
        timeAttackBackdropStage=original::OriginalTimeAttackVisit::Stage::Inactive;
        vsActive=false;vsSeconds=0;vsPhase=vsFrame=vsShot=0;
        loadSelectedProfile();
        if(!networkStart&&!ensureSelectedCardAccepted())return;
        battleProgressApplied=false;battleResult=original::OriginalLegendResult::NotLegend;battlePoints={};buntaPoints={};timeAttackPoints={};settledBattleAdvantage=0;battleResults={};battleResultsClock.reset();
        hostRetireWaitForStop=false;offlineFinish={};offlineFinishParentStep=0;
        cabinetStartEdge.previous=input.cabinetStartHeld;
        resultVisit={};pendingResultSetup.reset();resultAnimationFrame={};resultConfirmPending=false;resultSelectionAxis=.5f;
        finishBannerTicks=finishFadeTicks=0;finishBannerDone=finishAudioSkipped=false;
        tuningTexturesLoaded=false;
        if(tuningPresentation)tuningPresentation->clear();tuningPreview.reset();
        frontend.battleProfile.setu(16,unsigned(frontend.car));frontend.battleProfile.setu(68,frontend.automatic?0u:1u);
        if(frontend.gameMode==original::OriginalGameMode::TimeAttack){
            // Keep the native quick-start path and the ordinary selection path
            // on the same source profile mode and chosen race conditions.
            frontend.battleProfile.setu(0,1);frontend.battleProfile.setu(4,unsigned(courseIndex));
            frontend.battleProfile.setu(8,unsigned(night));frontend.battleProfile.setu(12,unsigned(reverse));
            frontend.battleProfile.setu(32,unsigned(wet||courseIndex==8));
        }
        battleProfile=frontend.battleProfile;
        if(!multiplayer.active&&!validationMode){pendingProfiles.at(unsigned(frontend.car))=frontend.battleProfile;flushProfiles();}
        bunta=frontend.gameMode==original::OriginalGameMode::BuntaChallenge;
        battle=frontend.gameMode==original::OriginalGameMode::LegendOfTheStreets||bunta;
        if(battle){
            battleProfile=frontend.battleProfile;
            const auto selected=original::originalBattleSelection(battleProfile);
            courseIndex=int(selected.course);reverse=selected.direction!=0;wet=selected.weather!=0;night=selected.night!=0;
        }
        // Loading choice belongs to the accepted race request, before
        // course/player construction, even when no loading artwork is drawn.
        // renderLoading passes the one-call preparation fact; direct starts
        // (including Legend CourseLoad and diagnostics) enter it here once.
        if(!loadingPrepared)prepareOriginalRaceLoading(networkStart);
        originalRaceOverlayResources.reset();
        // Dialogue music owns the same resource slot as selection music.
        // Release it before PACK23 is registered for the race.
        audio.endResultMusic();
        if(const int song=storySong();song>=0)audio.musicTrack=song;
        else audio.musicTrack=automaticRaceMusic.select(selectedRaceMusic,battleProfile.byte(1184)==2);
        // Release the outgoing score before race setup reuses its resource
        // slot2 for PACK23. A late menu unload would remove the new race bank.
        frontend.endSelectionMusic();
        for(const auto& command:frontend.takeSelectionMusicCommands())audio.selection(command);
        load();try{hud.prepareMap(course.id);}catch(const std::exception&){} // The HUD reports a broken map itself.
        originalHandling=supportsOriginalHandling();originalInput={};raceLightSets.reset();rivalVisible=false;playerBody.reset();rivalBody.reset();importedRoadPresentation.reset();carPresentation.resetHeadlights();
        // Course activation owns these registers. Menu asset preloads must
        // preserve the retained fog table; Happo changes only density/color.
        if(courseIndex==4)original::applyHappoFogRegisters(raceFog,night,wet);
        else raceFog=original::originalCourseFog(unsigned(courseIndex),night,wet);
        raceLighting=original::originalCourseLighting(unsigned(courseIndex),night,wet);
        if(!courseLightFsca)courseLightFsca=original::OriginalFscaTable::load(root/"data/original_physics/fsca_table.bin");
        courseLightPathIndex=0;
        if(originalHandling){
            original::OriginalDrivingSelection selection;
            // Preserve the online surface policy in initial and legacy races;
            // the shared version2 owner applies the same explicit override.
            if(multiplayer.active)selection.roadModeOverride=0;
            selection.bodyContactEnabled=battle;
            selection.physics=original::makeOriginalFreshTimeAttackSelection(std::uint32_t(frontend.car),importedCourse?importedCourse->handlingCondition(reverse):std::uint32_t(courseIndex*2+int(reverse)),wet?original::OriginalWeather::Wet:original::OriginalWeather::Dry);
            //159720 reads tuning from the loaded driver profile. The chosen
            //weather is a race-owner input, including a quick-run override.
            auto physicsProfile=battle?battleProfile:frontend.battleProfile;
            physicsProfile.setu(16,unsigned(frontend.car));physicsProfile.setu(32,wet?1u:0u);
            original::applyOriginalProfilePhysicsSelection(selection.physics,physicsProfile);
            if(storyRacingEngine())selection.physics.overrideMode0C9015F4=1;
            selection.collisionVariant=reverse?1u:0u;
            if(battle){
                original::OriginalDrivingRivalSetup rival;
                rival.aiDifficulty=multiplayer.active||bunta||storyBunta()?0u:unsigned(storyDifficulty());
                if(bunta){
                    const auto setup=original::makeOriginalBuntaRaceSetup(battleProfile,2);
                    rival.control=setup.ordinaryRivalControl;rival.geometryCar0C9015F8=setup.geometryCar0C9015F8;
                    rival.profileMode0C901648=setup.profileMode0C901648;rival.enemyId0C9015E0=setup.enemyId0C9015E0;rival.level0C9015D0=setup.level0C9015D0;
                    rival.opponentProgress0C901644=setup.opponentProgress0C901644;rival.progress0C901604=setup.progress0C901604;
                    // The saved 16 marker means 15+ cleared. The original
                    // pace lookup masks to four bits, which would wrap it to
                    // the easiest opponent. Keep the saved badge and cap only
                    // the host's input to the authored highest pace tier.
                    for(auto& progress:rival.progress0C901604)progress=std::min(progress,15u);
                }else{
                    rival.control=std::bit_cast<std::int32_t>(battleProfile.u(20));rival.geometryCar0C9015F8=battleProfile.u(20);
                    rival.profileMode0C901648=battleProfile.u(0);rival.enemyId0C9015E0=battleProfile.u(24);rival.level0C9015D0=battleProfile.u(148);
                    rival.opponentProgress0C901644=battleProfile.byte(116+battleProfile.u(24));
                    for(unsigned i=0;i<8;++i)rival.progress0C901604[i]=battleProfile.u(1080+i*4);
                    if(storyBunta()){ // Bunta's own pace at 5, 10 or 15 stars, by the difficulty setting.
                        rival.profileMode0C901648=2;rival.progress0C901604.fill(5u*unsigned(std::clamp(storyDifficulty(),0,2)+1));
                        rival.level0C9015D0=0;rival.opponentProgress0C901644=0;
                    }
                }
                const auto pose=importedCourse?importedCourse->onlineSpawn(reverse,1):original::originalStartPose(selection.physics.conditionCode,1);
                rival.position=pose.position;rival.angles=pose.angles;selection.rival=rival;
                loadRivalCar(battleProfile.u(20),battleProfile.u(24));dressStoryRival();
                rivalPresentation.resetHeadlights();
            }
            const unsigned numericMode=battle?0:2;
            const auto condition=std::uint32_t(courseIndex*2+int(reverse));
            // ACar binds the authored path before its first pose publication.
            // Driving rules use the same immutable path after startup.
            originalPath=importedCourse?importedCourse->racePath(reverse):original::OriginalRacePath::load(root,condition);
            const auto spawn=importedCourse?(multiplayer.active?importedCourse->onlineSpawn(reverse,multiplayer.config.localSlot):battle?importedCourse->onlineSpawn(reverse,0):importedCourse->spawn(reverse)):original::originalStartPose(selection.physics.conditionCode,multiplayer.active?multiplayer.config.localSlot:original::originalSoloStartGridSlot(numericMode));
            //061B00 calls062480 (synchronous course construction) before
            //0625E0/159720 (player setup). Myogi dry/day consumes19 shared
            //draws in041D20/042440 before the player's21C draw.
            if(courseCrows){
                if(multiplayer.active){
                    //The online simulation owns separate agreed RNG states.
                    //Its visual flock cannot consume an unnegotiated draw.
                    courseCrows->resetBeforeDrivingSeed(presentedSession().ready()?presentedSession().contactCompletion().randomSeed0C37C778:1u);
                }else originalSession.withSharedRandom([&](auto& seed){courseCrows->reset(seed);});
            }
            auto importedRoad=importedCourse?std::optional(importedCourse->drivingRoad(reverse)):std::nullopt;
            if(importedRoad&&battle)importedRoad->rivalPath=storyRivalPath();
            const auto resetEffects=originalSession.reset(root,selection,spawn.position,spawn.angles,importedRoad?&*importedRoad:nullptr);
            // Preserve the App/session's inherited global latch, including
            // across races. Warmup062100 has no recorder190D00 call.
            originalSession.useRecordingProgress(numericMode==2&&!multiplayer.active&&!importedCourse&&
                !replayPlaybackActive&&!authorityRace&&!authorityLink);
            if(multiplayer.active)initializeMultiplayerRemote(condition);
            originalRaceStart.reset(numericMode);originalRaceOwnerFrame=0;originalRaceCountdownInitPending=false;
            if(resetEffects.resetPlatformDigitalInput)originalInput={};
            const auto held=driver(false);
            const original::OriginalHostControls frozenControls{held.steer,held.throttle,held.brake,held.shiftDown,held.shiftUp,0,-1,held.originalThrottleAnalog,held.originalBrakeAnalog};
            auto frozenInputs=original::adaptOriginalHostInput(originalInput,frozenControls,frontend.automatic,false,0);
            //ARace construction05DBC0 sets the raw-throttle gate before
            //061B00's60 warmups. Keep accepted ADCs intact;15CF76 applies it.
            if(!importedCourse&&!multiplayer.active&&!authorityRace&&!authorityLink&&!replayPlaybackActive)
                frozenInputs.suppressRawThrottle0C2F4BC8=1;
            originalSession.setProgressCorrection(0.f,0);
            // The newly constructed source ACar has byte81 cleared before
            //061C08's first pose. A preceding race's lamp state cannot leak.
            if(originalActorLightFeedbackActive()){
                playerProjectedHeadlight.reset();rivalProjectedHeadlight.reset();
            }
            projectOriginalPose(false);projectRivalPose(false);
            initializeRaceCarLighting(condition);
            initializeProjectedHeadlights();
            if(!networkStart&&!multiplayer.active&&!replayPlaybackActive&&!importedCourse){
                // 061B00 constructs the HUD after player/effects, before its
                // sixty solver+pose warmups. 16B640 selects semantic resources
                // here; its non-VS Interrupt02 branch performs a real rand
                // even though the authored banner number is fixed at02.
                originalSession.withSharedRandom([&](std::uint32_t& seed){
                    originalRaceOverlayResources=original::prepareOriginalRaceOverlayResources(
                        battleProfile.u(0),seed);
                });
            }
            original::warmupOriginalRaceSession(originalSession,frozenInputs,originalSession.platformFrame(),0,
                [this](const auto&){
                    projectOriginalPose(false);projectRivalPose(true);
                    //062100 invokes063CE0 during warmup, but no scene draw.
                    //Its HUD gap and accumulated progress are both exact0.
                    publishProjectedHeadlights(0.f,0);
                });
            if(storyRace())audio.selectOriginalEngine(root,engineSoundProfile());else audio.selectOriginalEngine(root,physicsProfile);
            originalSession.setEngineOutput([this](const original::OriginalContactCompletionEffects& effect,std::uint32_t& seed){
                original::OriginalEngineControlInput input;input.rpm=effect.engineValue;input.throttle=effect.throttle;
                input.gear=std::bit_cast<std::int32_t>(effect.gear);input.suppressShiftRelease=originalSession.raceAutomaticBrakeByte()!=0;
                for(unsigned i=0;i<4;++i)input.wheelSurface[i]=std::uint8_t(presentedSession().actor().u(116)>>(8*i));
                audio.stepOriginalEngine(input,seed);
            },[this](unsigned cue){audio.playRaceCue(2,cue);});
            previousRival=rivalVehicle;previousRivalPitch=rivalPitch;previousRivalRoll=rivalRoll;previousRivalWheels=rivalWheels;previousRivalBodyWorld=rivalBodyWorld;
            config.gearCount=int(presentedSession().parameters().transmission.maximumGear);
            previous=vehicle;previousPitch=bodyPitch;previousRoll=bodyRoll;previousWheelPose=wheelPose;
            advanceOriginalCamera();
            const auto startProjection=course.project(vehicle.position);trackStart=startProjection.sample.distance;
            segment=startProjection.segment;progress=trackStart;
            originalCoordinate={importedCourse?importedCourse->rules(reverse).startIndex:original::originalRaceRuleRow(original::originalRaceRuleRowIndex(condition,numericMode)).startIndex,0};
            // The showcase draws before the first driving tick can publish
            // this index. Use the actual grid's course cell from the outset;
            // zero can select scenery beyond the road (Akagi uphill starts266).
            courseLightPathIndex=originalCoordinate.index;
            rivalCoordinate=originalCoordinate;
            if(battle&&importedCourse)importedCourse->resetRules(originalRace,reverse,spawn.position,true);
            else if(battle){
                if(bunta)originalRace.resetBunta(root,{condition,2,wet?1u:0u},originalCoordinate,spawn.position);
                else originalRace.resetLegend(root,{condition,battleProfile.u(24),2,battleProfile.byte(116+battleProfile.u(24))},originalCoordinate,spawn.position);
            }
            else if(importedCourse)importedCourse->resetRules(originalRace,reverse,spawn.position);
            else originalRace.reset(root,{condition,2,wet?1u:0u},originalCoordinate,spawn.position);
            if(battle||multiplayer.active||liveAttractPlayback)battleMetrics=importedCourse?importedCourse->battleMetrics(reverse):original::OriginalBattleMetrics::load(root,condition);
        }
        if(!originalHandling)audio.useDevelopmentEngine();
        texturesPending=true;
        menu=false;paused=false;wetWeather.reset();arcadeEffects.reset();arcadeSkidMarks.reset();tunnelLight={};courseReflection.reset();drivingEffects.reset();roadsideDust.reset();carSmoke.reset(wet?1u:0u,courseIndex==8);environment.reset();for(auto& car:effectRoadQueries)for(auto& q:car)original::clearOriginalCollisionQuery(q);audio.resetRaceEffects();race.start(originalHandling?float(originalRace.rules().goalIndex):trackFinish-trackStart);
        if(originalOfflineFinishContext()){
            auto flags=battleProfile.u(1180);
            original::resetOriginalCabinetButtons(cabinetButtons,flags);
            battleProfile.setu(1180,flags);
        }else cabinetButtons={};
        race.originalTiming=originalHandling;if(originalHandling){race.remaining6000=std::bit_cast<std::int32_t>(originalRace.state().remaining.value);
            race.sectionCapacity=1;for(auto index:originalRace.rules().sectionIndices)if(index>=0)++race.sectionCapacity;race.sectionCapacity=std::min(race.sectionCapacity,4u);}
        raceFeedback.reset(race.remaining6000);
        recording.beginCapture(originalHandling);clearEndingPresentation();
        finishedSaved=false;skids.clear();resultsReady=false;results={};
        personalGhost=TimeAttackGhost{};
        resetStoryRace();
        dressStoryCar();
        if(!storyRace()&&!battle&&!multiplayer.active&&!replayPlaybackActive&&frontend.gameMode==original::OriginalGameMode::TimeAttack){
            finishPendingRaceSave(true);
            personalGhost.load(personalGhostPath());
        }
        archiveMode=multiplayer.active?1:battle?2:0;
        archiveThisRace=!replayPlaybackActive&&((archiveMode==0&&(replayRecordingFlags&9))||(archiveMode==1&&(replayRecordingFlags&2))||(archiveMode==2&&!bunta&&(replayRecordingFlags&4)));
        archivePublished=false;
        replayBackfireFrames={-1,-1};
        if(archiveThisRace&&originalHandling)recording.beginBackfireCapture();
        replayDust.clear();replaySmoke.clear();
        if(archiveThisRace&&originalHandling&&!importedCourse){
            if(!multiplayer.active||multiplayer.config.version==2)recording.beginSmokeCapture();
            else if(courseIndex==7&&!night&&!wet)recording.beginDustCapture();
        }
        if(archiveThisRace&&archiveMode!=0){rivalRecording.beginCapture(true);rivalRecording.beginBackfireCapture();}
        else rivalRecording=Replay{};
        archiveRivalCar=(battle||multiplayer.active)?loadedRivalCar:-1;
        archiveRivalEnemy=battle?int(battleProfile.u(24)):-1;
        if(multiplayer.active)for(unsigned i=0;i<replayProfileOffsets.size();++i)rivalRecording.profile[i]=original::recordedProfileWord(multiplayer.remoteProfile,replayProfileOffsets[i]);
        recording.detailed=originalHandling;
        for(unsigned i=0;i<replayProfileOffsets.size();++i)recording.profile[i]=original::recordedProfileWord(frontend.battleProfile,replayProfileOffsets[i]);
        if(originalHandling&&!battle&&!multiplayer.active){
            results.carId=unsigned(frontend.car);results.condition=unsigned((importedCourse?int(importedCourse->id):courseIndex)*2+reverse);
            const auto saved=displayedTimeAttackRecords().best(results.condition,unsigned(wet),results.carId);
            if(importedCourse){
                importedPreviousBest=importedPersonalRecords.personalBest(results.condition,unsigned(wet),results.carId);
                importedCoursePreviousBest={};for(const auto& entry:displayedTimeAttackRecords().entries())if(entry.condition==results.condition&&entry.weather==unsigned(wet)&&entry.ticks6000==saved.course){importedCoursePreviousBest=entry;break;}
                results.bestTimes6000={saved.course,saved.model,importedPreviousBest.ticks6000};
            }else{
            const auto personal=original::originalPersonalTimeAttackRecord(battleProfile,original::originalRecordPartition(results.condition,wet));
            results.bestTimes6000={saved.course,saved.model,personal.ticks6000};
            }
            results.modelBestAvailable=true;results.edgeAnchored=true;results.suppliedRecordTargets=true;
        }
        recording.priorRecords=results.bestTimes6000;
        if(!validationMode&&!originalHandling)status("Development handling - original contact not available for this selection");
        approachStoryStart();
        if(!loadingActive&&!multiplayer.active&&(!importedCourse||battle))beginVsBanner();
        updateAudioScene();
        if(!multiplayer.active&&!validationMode&&!replayPlaybackActive&&activeSaveSlot>=0)
            rememberSaveCar(activeSaveSlot,unsigned(frontend.car));
    }
    void activatePlatformClock(std::uint64_t milliseconds){
        const bool first=!platformClock.active();
        const auto seed=platformClock.activate(userdataRoot(),milliseconds);
        if(first)originalSession.withSharedRandom([&](auto& value){value=seed;});
    }
    void injectPlatformClock(std::uint32_t retained,std::uint64_t milliseconds){
        const bool first=!platformClock.active();
        const auto seed=platformClock.activateInjected(retained,milliseconds);
        if(first)originalSession.withSharedRandom([&](auto& value){value=seed;});
    }
    void saveSettings(){if(multiplayer.active)return;flushProfiles();std::ofstream out(userdataRoot()/"settings.txt");out<<courseIndex<<' '<<profile<<' '<<reverse<<' '<<wet<<' '<<night<<' '<<automatic<<' '<<audio.enabled<<' '<<audio.musicTrack<<'\n';std::ofstream native(userdataRoot()/"native_selection.txt");native<<frontend.make<<' '<<frontend.car<<'\n';}
    void settings(){fs::create_directories(userdataRoot());saveSlots=LocalSaveSlots(userdataRoot()/"saves");
        //AMiddleSeq seeds once before menu consumers. Standalone numerical
        //diagnostics retain their explicit seed unless they inject a clock.
        if(!validationMode)activatePlatformClock(NativePlatformClock::hostMilliseconds());
        if(!migrateTimeAttackSeason(userdataRoot()).complete)
            throw std::runtime_error("Season 2 Time Attack records could not be prepared. Close other copies of the game and check that your save folder is writable, then retry.");
        migrateLocalTimeAttackHistory();useSaveSlot(-1);frontend.timeAttackBest=[this](unsigned condition,unsigned weather,unsigned car){return displayedTimeAttackRecords().best(condition,weather,car);};frontend.importedPersonalBest=[this](unsigned condition,unsigned weather,unsigned car){return importedPersonalRecords.personalBest(condition,weather,car);};std::ifstream in(userdataRoot()/"settings.txt");int ci,p,r,w,n,a,s,music;if(in>>ci>>p>>r>>w>>n>>a>>s){courseIndex=std::clamp(ci,0,8);profile=std::clamp(p,0,2);reverse=r==1;wet=w==1||courseIndex==8;night=n==1||courseIndex==8;automatic=a==1;audio.enabled=s==1;if(in>>music)audio.musicTrack=clampMusicTrack(music);}
        selectedRaceMusic=loadRaceMusicSelection(userdataRoot(),audio.musicTrack);
    }
    void commands(double dt){
        const auto hostMilliseconds=std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        commands(dt,std::uint64_t(hostMilliseconds));
    }
    void commands(double dt,std::uint64_t hostMilliseconds){
        //Platform maintenance precedes scene dispatch, including menus/pause.
        //It never advances or reseeds an online simulation's agreed RNG.
        if(!platformClock.advanceTo(hostMilliseconds)&&!platformClockWriteWarning){
            platformClockWriteWarning=true;
            std::clog<<"Platform clock persistence unavailable; continuing with the in-memory clock. Car saves are unaffected.\n";
        }
        updateSteeringSmoothingLifecycle();
        // Host overlays/focus/pause are extensions. Discard their interrupted
        // cabinet holds without synthesizing a delayed View action on resume.
        // This does not advance the source counter owner or clear its marker.
        if(originalOfflineCabinetContext()&&(!active||paused||hostDrivingControlsBlocked))cabinetButtons={};
        if(multiplayerDisconnected())return;
        // A peer race has no local pause state, even if a stale host flag or
        // unfocused window tries to leave one behind. Options remain local.
        if(multiplayer.active)paused=false;
        // These screen owners consume their own input. In particular, Start
        // skips a rival intro without also backing out of the hidden menu.
        if(legendVisitActive||preRaceDialogueActive||loadingActive||extraModeVisitActive())return;
        if(!menu&&!paused&&!replayPlaybackActive&&(vsActive||race.phase==RacePhase::Running||race.phase==RacePhase::Countdown)&&originalHandling&&input.key('H')){
            const auto& actor=presentedSession().actor();
            const bool on=!playerProjectedHeadlight.enabled();
            playerProjectedHeadlight.request(on,presentedSession().collision(),playerBody.query(),{actor.f(0),actor.f(4),actor.f(8)});
            composeRaceCarLights();status(on?"Headlights on":"Headlights off");
        }
        if(multiplayer.active){
            // Network host owns leave/restart/room input; native commands may
            // not launch a single-player race or a post-result owner here.
            // GO's0683C0 owns view changes; Finish05C4A0 draws the active
            // camera but never invokes that toggle owner.
            if(race.phase!=RacePhase::Finished&&(input.key('C')||input.button(XINPUT_GAMEPAD_Y)))cycleDrivingView();
            if(input.key(VK_F2))audio.enabled=!audio.enabled;
            return;
        }
        if(input.key(VK_F1)){if(menu)showControls=!showControls;else debug=!debug;}
        if(input.key(VK_F2)){audio.enabled=!audio.enabled;status(audio.enabled?"Audio enabled":"Audio muted");}
        if(!originalOfflineCabinetContext()&&!menu&&!paused&&!replayPlaybackActive&&!bunta&&battleProfile.byte(1189)==1&&
            (input.down[VK_ESCAPE]||(input.pad.Gamepad.wButtons&XINPUT_GAMEPAD_START))&&
            (input.down['C']||(input.pad.Gamepad.wButtons&XINPUT_GAMEPAD_Y))&&retireCardRace())return;
        if(menu){
            // Attract model pages use the source gear signal; VIEW CHANGE
            // advances the ranking condition. These edges do not act as START.
            if(frontend.stage==FrontendStage::Title&&frontend.attractChild()==12)
                frontend.queueRankingInput({input.key('Q')||input.key('E')||input.button(XINPUT_GAMEPAD_LEFT_SHOULDER)||input.button(XINPUT_GAMEPAD_RIGHT_SHOULDER),
                    input.key('C')||input.button(XINPUT_GAMEPAD_Y)});
            // The original gear-up/down signals cycle factory paint in Car.
            // Keyboard and controller buttons are the native device mapping.
            if(frontend.stage==FrontendStage::SavedData&&(input.key('C')||input.button(XINPUT_GAMEPAD_Y)))frontend.nextSavedDataPage();
            const bool verticalList=frontend.stage==FrontendStage::Mode||frontend.stage==FrontendStage::Garage||frontend.stage==FrontendStage::Story||frontend.stage==FrontendStage::Passes||frontend.stage==FrontendStage::Replays||frontend.stage==FrontendStage::SaveSelect; // Stepped below, with the menu's sound.
            if(verticalList){}
            else if(input.key('E')||input.key(VK_UP)||(frontend.stage!=FrontendStage::SavedData&&input.button(XINPUT_GAMEPAD_Y))||input.button(XINPUT_GAMEPAD_DPAD_UP))frontend.changeColor(1);
            if(!verticalList)if(input.key('Q')||input.key(VK_DOWN)||input.button(XINPUT_GAMEPAD_X)||input.button(XINPUT_GAMEPAD_DPAD_DOWN))frontend.changeColor(-1);
            if(frontend.stage==FrontendStage::SaveSelect&&(input.key('C')||input.button(XINPUT_GAMEPAD_Y))&&frontend.requestSaveDelete())
                audio.playMenuCue(OriginalMenuCue::Confirm);
            // VIEW CHANGE is unused on the arcade's mode screen; here it opens the garage.
            if(frontend.stage==FrontendStage::Mode&&(input.key('C')||input.button(XINPUT_GAMEPAD_Y))&&frontend.openGarage())
                audio.playMenuCue(OriginalMenuCue::Confirm);
            auto change=[&](int direction,bool color=false){
                auto selection=[&]{return std::array<int,26>{int(frontend.passTile),frontend.moreTile,frontend.passChosen,frontend.replayChosen,frontend.storyChosen,int(frontend.storyTile),frontend.garageKind,frontend.garagePart,int(frontend.selectedColor()),frontend.saveSelected,frontend.saveDeleteSelected,int(frontend.garageTile),frontend.garageItem,frontend.garageCar,int(frontend.garageExterior),int(frontend.garageYes),frontend.make,frontend.car,frontend.course,int(frontend.automatic),int(frontend.reverse),int(frontend.wet),int(frontend.night),int(frontend.gameMode),int(frontend.stage),frontend.rivalChoice};};
                const auto before=selection();if(color)frontend.changeColor(direction);else frontend.change(direction);
                if(selection()!=before)audio.playMenuCue(OriginalMenuCue::Change);
            };
            if(frontend.choosingGarageColor()||frontend.choosingGaragePart()){
                // Gear up and down paint the car, as on the arcade's Select a Model. Holding runs through them.
                const bool up=input.key('E')||input.key(VK_UP)||input.button(XINPUT_GAMEPAD_Y)||input.button(XINPUT_GAMEPAD_DPAD_UP);
                const bool down=input.key('Q')||input.key(VK_DOWN)||input.button(XINPUT_GAMEPAD_X)||input.button(XINPUT_GAMEPAD_DPAD_DOWN);
                const int held=int(input.down[VK_UP]||(input.pad.Gamepad.wButtons&XINPUT_GAMEPAD_DPAD_UP))-int(input.down[VK_DOWN]||(input.pad.Gamepad.wButtons&XINPUT_GAMEPAD_DPAD_DOWN));
                if(up||down){change(up?1:-1,true);colorRepeatWait=.4;}
                else if(held){colorRepeatWait-=std::min(dt,.1);if(colorRepeatWait<=0){change(held,true);colorRepeatWait+=.15;}}
            }else if(verticalList){
                if(input.key(VK_UP)||input.button(XINPUT_GAMEPAD_DPAD_UP))change(-1);
                if(input.key(VK_DOWN)||input.button(XINPUT_GAMEPAD_DPAD_DOWN))change(1);
            }
            const bool left=input.down[VK_LEFT]||input.down['A']||(input.pad.Gamepad.wButtons&XINPUT_GAMEPAD_DPAD_LEFT)||input.pad.Gamepad.sThumbLX< -16000;
            const bool right=input.down[VK_RIGHT]||input.down['D']||(input.pad.Gamepad.wButtons&XINPUT_GAMEPAD_DPAD_RIGHT)||input.pad.Gamepad.sThumbLX>16000;
            const int direction=int(right)-int(left);
            if(frontend.stage==FrontendStage::Name){
                const float stick=input.connected?std::clamp(input.pad.Gamepad.sThumbLX/32767.f,-1.f,1.f):0.f;
                frontend.setNameSteering(direction?float(direction):std::abs(stick)>.13f?stick:0.f);
                menuDirection=0;menuRepeatWait=0;
            }else if(!direction){menuDirection=0;menuRepeatWait=0;}
            else if(direction!=menuDirection){change(direction);menuDirection=direction;menuRepeatWait=.32;}
            else if(!frontend.saveDeleteOpen){menuRepeatWait-=std::min(dt,.1);if(menuRepeatWait<=0){change(direction);menuRepeatWait+=.12;}}
            if((input.key(VK_ESCAPE)||input.button(XINPUT_GAMEPAD_B)||(frontend.stage==FrontendStage::Name&&input.key(VK_BACK)))&&!frontend.confirmationInProgress()){
                const bool sourceEntry=frontend.stage==FrontendStage::Name||frontend.stage==FrontendStage::TuningCourse;
                if(!frontend.back())running=false;else if(!sourceEntry)audio.playMenuCue(OriginalMenuCue::Back);
            }
            bool launch=false;
            if(mouseStart||input.key(VK_RETURN)||input.button(XINPUT_GAMEPAD_A)||input.button(XINPUT_GAMEPAD_START)){
                mouseStart=false;
                if(frontend.inputReady()&&frontend.stage!=FrontendStage::Title&&frontend.stage!=FrontendStage::Name&&frontend.stage!=FrontendStage::TuningCourse)audio.playMenuCue(frontend.unsupportedModeSelected()?OriginalMenuCue::Back:OriginalMenuCue::Confirm);
                launch=frontend.confirm();menuRepeatWait=.32;
            }
            if(input.key(VK_F5)&&!frontend.saveDeleteOpen&&!inspectionVisit&&frontend.stage!=FrontendStage::SavedData){audio.playMenuCue(OriginalMenuCue::Confirm);frontend.gameMode=original::OriginalGameMode::TimeAttack;frontend.course=3;frontend.reverse=false;frontend.wet=false;launch=true;}
            courseIndex=Frontend::isImportedCourse(frontend.course)?3:frontend.course;automatic=frontend.automatic;reverse=frontend.reverse;wet=frontend.wet;night=frontend.night;
            if(launch)start();
        }else{
            const bool tuneLeft=input.down[VK_LEFT]||input.down['A']||(input.pad.Gamepad.wButtons&XINPUT_GAMEPAD_DPAD_LEFT);
            const bool tuneRight=input.down[VK_RIGHT]||input.down['D']||(input.pad.Gamepad.wButtons&XINPUT_GAMEPAD_DPAD_RIGHT);
            const float tuneStick=input.connected?input.pad.Gamepad.sThumbLX/32767.f:0.f;
            resultSelectionAxis=tuneLeft!=tuneRight?(tuneLeft?0.f:1.f):std::abs(tuneStick)>.13f?std::clamp((tuneStick+1.f)*.5f,0.f,1.f):.5f;
            // Full Tune is also entered with buttons. Keep the selected choice
            // after releasing Left/Right so a separate Confirm press selects it.
            if(fullTuneActive&&resultVisit.tuning.kind==original::OriginalTuningChildKind::optionalPart&&
                !tuneLeft&&!tuneRight&&std::abs(tuneStick)<=.13f)
                resultSelectionAxis=resultVisit.child.choice?1.f:0.f;
            if(!originalOfflineCabinetContext()&&!(originalOfflineFinishContext()&&race.phase==RacePhase::Finished)&&(input.key('C')||input.button(XINPUT_GAMEPAD_Y)))cycleDrivingView();
            if(input.key('R')&&!fullTuneActive)start();
            if(fullTuneActive&&resultVisit.tuning.kind==original::OriginalTuningChildKind::optionalPart&&resultVisit.child.phase==0&&
                (input.key(VK_ESCAPE)||input.button(XINPUT_GAMEPAD_B))){
                if(garageTuning==original::OriginalGarageTuning::None)finishFullTune();
                else if(garageLeaveTicks<0){garageLeaveTicks=0;audio.playMenuCue(OriginalMenuCue::Back);}
                return;
            }
            if(garageLeaveTicks>=0)return; // Fading back to the garage.
            if(originalOfflineFinishContext()&&race.phase==RacePhase::Finished&&offlineFinishParentStep<3&&
                (input.key(VK_ESCAPE)||input.button(XINPUT_GAMEPAD_START))){
                //Source05C7C8 reads accepted cabinet Start bit7 after120. A
                //host Pause/Escape or render-frame edge cannot bypass it.
                resultConfirmPending=false;
            }
            else if((input.key(VK_ESCAPE)||input.button(XINPUT_GAMEPAD_START))&&race.phase==RacePhase::Finished&&!resultVisit.initialized&&pendingResultSetup){
                // Start is the explicit opt-out from the entire finish audio
                // hold, including a record banner that has already appeared.
                finishAudioSkipped=true;finishBannerDone=true;resultConfirmPending=false;
            }
            else if((input.key(VK_ESCAPE)||input.button(XINPUT_GAMEPAD_START))&&race.phase==RacePhase::Finished)resultConfirmPending=true;
            else if(input.key(VK_ESCAPE)||(input.button(XINPUT_GAMEPAD_START)&&!sourceCabinetStartReserved())){paused=!paused;clock.reset();}
            if(paused&&input.key(VK_BACK))returnToCourseSelection();
            else if(race.phase==RacePhase::Finished&&!paused&&(input.key(VK_RETURN)||input.button(XINPUT_GAMEPAD_A))){
                if(resultVisit.initialized)resultConfirmPending=true;
                else if(!pendingResultSetup)returnToCourseSelection();
            }
        }
    }
    // The source post-result owner runs between a settled Legend result and the
    // next destination. Without its artwork the existing shortcut is kept.
    bool beginLegendVisit(){
        if(!battle||bunta||(validationMode&&!legendVisitSmoke))return false;
        if(battleProfile.u(0)!=0||battleProfile.u(4)>8||battleProfile.u(24)>30)return false;
        if(!legendVisitLoaded){
            if(!original::OriginalLegendVisit::available(root))return false;
            legendVisit.load(root);
            legendVisitLoaded=true;
        }
        original::OriginalLegendVisit::Setup setup;
        setup.resultStatus=battleResults.resultStatus;
        setup.playerCar=unsigned(frontend.car);
        setup.weather=wet?1u:0u;
        originalSession.withSharedRandom([&](std::uint32_t& seed){legendVisit.begin(battleProfile,setup,seed);});
        frontend.battleProfile=battleProfile;
        legendVisitActive=true;legendVisitClock.reset();sceneSkip.begin();
        legendConfirmPending=legendPreviousPending=legendNextPending=false;legendSkipHeld=false;
        audio.endResultMusic();
        return true;
    }
    void finishLegendVisit(){
        const auto destination=legendVisit.destination();
        legendVisitActive=false;
        frontend.battleProfile=battleProfile;
        saveResultProfile();
        // The owner already selected the next rival/course. A completed run
        // owns a separate ending screen before returning to the title.
        if(destination==original::OriginalLegendReturnDestination::CourseLoad){
            frontend.gameMode=original::OriginalGameMode::LegendOfTheStreets;
            start();
            return;
        }
        // Keep the completed course, cars and private recording alive until
        // the ending leaves. Course selection reloads these resources.
        if(destination==original::OriginalLegendReturnDestination::Ending)beginEnding();
        else if(destination==original::OriginalLegendReturnDestination::EjectCard)beginSessionExit();
        else returnToCourseSelection();
    }
    void clearEndingPresentation(){
        // No renderer may retain pointers into the discarded ending owner.
        renderer.courseLighting=nullptr;renderer.playerLighting=nullptr;renderer.rivalLighting=nullptr;renderer.courseFog=nullptr;
        endingReplay.clear();endingCars={};endingTexturesLoaded=false;endingCamera={};
        endingCourseLighting.reset();endingLightSets.reset();endingLightCoordinates={};endingCourseAnimation={};
        endingDrawLightSets.reset();endingBackfire.reset();endingBackfireTextureBase=0;
        for(auto& light:endingProjectedHeadlights)light.reset();
        for(auto& body:endingHeadlightBodies)body.reset();
        endingProjectedHeadlightTextureBase=0;
        endingSmoke.reset();endingSmokeTextureBase=0;
        endingRain.reset();endingRainTextureBase=0;
        endingSnow.reset();endingSnowTextureBase=0;
        endingLampTrails.reset();endingLampTrailTextureBase=0;
        endingFlare.reset();endingFlareTextureBase=0;
        endingLeaves.reset();endingLeafTextureBase=0;
        endingTireMarks.reset();
        endingHeadlightGlare.reset();endingHeadlightGlareTextureBase=0;
    }
    void beginEnding(){
        ending.begin(root);endingClock.reset();endingActive=true;paused=false;menu=false;sceneSkip.begin();
        endingReplay.seal();endingTexturesLoaded=false;
        endingSmoke.reset(wet?1u:0u,courseIndex==8);
        endingLeaves.reset();endingLeafTextureBase=0;
        if(endingReplay.ready()&&courseLightFsca&&!importedCourse)endingLeaves.begin(root);
        endingTireMarks.reset();
        if(endingReplay.ready()&&courseLightFsca&&!importedCourse)endingTireMarks.begin(wet);
        endingHeadlightGlare.reset();endingHeadlightGlareTextureBase=0;
        if(endingReplay.ready())endingHeadlightGlare.begin(root,night);
        if(endingReplay.ready()){
            const auto& first=endingReplay.playbackFrame(0);
            endingCamera.reset(first.eye,first.target,originalSession.sharedRandomSeed());
        }
        endingCars={carPresentation,rivalPresentation};
        endingBackfire.reset();endingBackfireTextureBase=0;
        if(endingReplay.ready()){
            endingBackfire.begin({endingCars[0].appearance(),endingCars[1].appearance()},rivalVisible);
            if(endingBackfire.active())backfire.load(root);
        }
        endingCourseLighting=original::originalCourseLighting(unsigned(courseIndex),night,wet);
        endingLightCoordinates={};endingLightSets.reset();
        endingCourseAnimation.reset(unsigned(courseIndex),night,wet);
        initializeEndingHeadlights();
        endingRain.reset();endingRainTextureBase=0;
        endingSnow.reset();endingSnowTextureBase=0;
        if(wet&&courseIndex!=8&&endingReplay.ready()&&presentedSession().ready()&&courseLightFsca){
            if(!endingRain.loaded())endingRain.load(root);
            endingRain.begin(endingRainCars(endingReplay.playbackFrame(0)),unsigned(night));
        }
        if(wet&&courseIndex==8&&endingReplay.ready()&&courseLightFsca)endingSnow.begin();
        endingLampTrails.reset();endingLampTrailTextureBase=0;
        if(endingReplay.ready()&&presentedSession().ready()&&courseLightFsca)
            endingLampTrails.begin(root,unsigned(night),unsigned(wet));
        endingFlare.reset();endingFlareTextureBase=0;
        if(endingReplay.ready()&&courseLightFsca&&!importedCourse)
            endingFlare.begin(root,unsigned(courseIndex),night,wet,reverse);
        if(endingReplay.ready()&&courseLightFsca)updateEndingLighting(endingReplay.playbackFrame(0));
        endingSkipArmed=endingSkipPending=false;legendRunCompleted=false;
        audio.endResultMusic();audio.resetRaceEffects();
        using C=original::OriginalLegendReturnCommand;
        audio.applyLegendStreamCommand({C::SoundSet,0});
        audio.applyLegendStreamCommand({C::StreamStart,12});
        updateAudioScene();
    }
    void advanceEnding(double dt){
        if(!endingActive||paused)return;
        endingClock.advance(dt,[&]{
            if(!endingActive)return;
            audio.tickLegendStream();
            if(ending.timeline.phase<=6&&endingReplay.ready())originalSession.withSharedRandom([&](auto& sharedRandom){
                const auto& frame=endingReplay.playbackFrame(ending.timeline.totalFrame);
                endingCamera.advanceShared(frame.eye,frame.target,sharedRandom);
                updateEndingLighting(frame);
                advanceEndingSmoke(frame,sharedRandom);
                endingTireMarks.advance(frame,{endingCars[0].originalEffectOrigins(),endingCars[1].originalEffectOrigins()});
                // E4320 runs between replay smoke update and the weather/
                // backfire effect list. Its constructors share this RNG.
                if(endingLeaves.active())endingLeaves.advance(frame,endingCars[0].originalEffectOrigins(),*courseLightFsca,sharedRandom);
                if(endingRain.active())endingRain.advance(endingCamera.worldToView(),OriginalEndingCamera::fieldOfViewPhase(),
                    endingRainCars(frame),presentedSession().collision(),sharedRandom);
                if(endingSnow.active())endingSnow.advance(endingCamera.worldToView(),sharedRandom);
                //17DFE0 list order: weather, backfire, daytime flare, lamps.
                //Original ending draws still consume37C778. Only this
                //accepted update advances it; a repaint never does.
                endingBackfire.advance(frame,sharedRandom);
                if(endingBackfire.fields().primarySoundRequest)audio.playRaceCue(2,7);
                if(endingFlare.active())endingFlare.advance(frame.pathIndex,endingCamera,*courseLightFsca);
                // E36A4 compares the camera-list indices, not replay cursors.
                // The authored ending has one kind13 camera; its index stays0
                // across both recorded playback passes, so there is no cut.
                if(endingLampTrails.active())endingLampTrails.advance(frame,{unsigned(frontend.car),unsigned(loadedRivalCar)},
                    rivalVisible,endingCamera,presentedSession().collision());
                advanceEndingHeadlights(frame);
                endingCourseAnimation.advance();
            });
            ending.timeline.step(endingSkipPending);endingSkipPending=false;
            using C=original::OriginalLegendReturnCommand;
            if(ending.timeline.playStream){
                audio.applyLegendStreamCommand({C::StreamPlay});
                audio.applyLegendStreamCommand({C::StreamVolume,127});
            }
            if(ending.timeline.fadeStream)audio.applyLegendStreamCommand({C::StreamFade,8});
            if(ending.timeline.stopStream){
                audio.applyLegendStreamCommand({C::StreamStop});
                audio.applyLegendStreamCommand({C::SoundSet,0});
            }
            if(ending.timeline.finished){
                endingActive=false;legendRunCompleted=true;input={};menu=true;
                clearEndingPresentation();
                menuTexturesLoaded=false;texturesPending=true;
                frontend.stage=FrontendStage::Title;frontend.advance(0);
                renderer.screenFadeArgb=0;
            }
        });
    }
    void updateEndingLighting(const EndingReplayFrame&frame){
        if(!endingCourseLighting||!courseLightFsca)return;
        const original::OriginalCarLightingSetup setup{unsigned(courseIndex),rivalVisible?0u:2u,night,wet};
        const auto ref=originalCourseLightReference(course.points,frame.pathIndex);
        original::updateOriginalCourseLighting(*endingCourseLighting,frame.cars[0].visualWorld.elements,{ref.x,ref.y,ref.z});
        std::array<original::OriginalCarLighting,2> cars;
        for(unsigned i=0;i<2;++i){const auto&car=frame.cars[i];
            originalPath.project({car.actor.x,car.actor.y,car.actor.z},endingLightCoordinates[i],true);
            // E3524/E358E evaluate the shadow stream in both day and night.
            const float gain=carLightGain.evaluate(endingLightCoordinates[i].index,endingLightCoordinates[i].fraction);
            cars[i]=original::originalReplayCarLighting(setup,car.visualWorld.elements,gain,car.visible&&car.lights);
        }
        const auto view=endingCamera.worldToView().elements;
        endingLightSets=original::composeOriginalReplayLighting(*endingCourseLighting,cars[0],cars[1],setup,
            original::originalReplayCameraLight(view,wet,*courseLightFsca));
    }
    void initializeEndingHeadlights(){
        for(auto& light:endingProjectedHeadlights)light.reset();
        for(auto& body:endingHeadlightBodies)body.reset();
        endingProjectedHeadlightTextureBase=0;
        if(!endingReplay.ready()||!originalHandling||!presentedSession().ready())return;
        const auto& frame=endingReplay.playbackFrame(0);
        for(unsigned i=0;i<2;++i){
            auto& light=endingProjectedHeadlights[i];const auto& car=frame.cars[i];
            if(!car.visible||(i&&!rivalVisible))continue;
            if(!light.loaded())light.load(root);
            auto& body=endingHeadlightBodies[i];
            body.update(presentedSession().collision(),unsigned(i?loadedRivalCar:frontend.car),car.actor);
            // E4FC0 initially turns each replay car's lamps on at night.
            // E31A0 applies recorded blind-attack changes later, after pose
            // publication and immediately before the projected-mesh draw.
            light.request(night,presentedSession().collision(),body.query(),{car.actor.x,car.actor.y,car.actor.z});
        }
    }
    void advanceEndingHeadlights(const EndingReplayFrame& frame){
        if(!originalHandling||!presentedSession().ready())return;
        for(unsigned i=0;i<2;++i){
            auto& light=endingProjectedHeadlights[i];const auto& car=frame.cars[i];
            if(!car.visible||(i&&!rivalVisible)||!light.loaded())continue;
            // E3298/E32B4 -> 034840 publishes the prior working geometry.
            light.publish();
            auto& body=endingHeadlightBodies[i];
            body.update(presentedSession().collision(),unsigned(i?loadedRivalCar:frontend.car),car.actor);
            // E3700 gates the whole replay headlight pass on night==1.
            if(!night)continue;
            light.request(car.lights,presentedSession().collision(),body.query(),{car.actor.x,car.actor.y,car.actor.z});
            // E3728/E3744 -> 034E60 draws the published mesh, then advances
            // its private road queries. Host repaint only reads that mesh.
            light.advance(presentedSession().collision(),car.visualWorld.elements);
        }
    }
    void appendEndingHeadlights(Mesh& mesh,const EndingReplayFrame& frame)const{
        if(!night)return;
        for(unsigned i=0;i<2;++i){const auto& light=endingProjectedHeadlights[i];
            if(!frame.cars[i].visible||(i&&!rivalVisible)||!light.enabled())continue;
            const auto begin=mesh.ranges.size();
            mesh.originalWorldChunk(light.model(),0,endingProjectedHeadlightTextureBase);
            for(auto j=begin;j<mesh.ranges.size();++j)mesh.ranges[j].emissive=true;
        }
    }
    bool canRetireLegendRace()const{
        return originalHandling&&battle&&!bunta&&!multiplayer.active&&!menu&&!loadingActive&&
            !legendVisitActive&&!preRaceDialogueActive&&!buntaVisitActive&&!timeAttackVisitActive&&
            (race.phase==RacePhase::Running||race.phase==RacePhase::Countdown);
    }
    bool retireLegendRace(){
        return canRetireLegendRace()&&retireCardRace();
    }
    bool retireCardRace(){
        if(!originalHandling||multiplayer.active||menu||bunta||loadingActive||extraModeVisitActive()||
            legendVisitActive||preRaceDialogueActive||
            (race.phase!=RacePhase::Running&&race.phase!=RacePhase::Countdown)||!originalRace.retire())return false;
        paused=false;vsActive=false;vsSeconds=0;vsPhase=vsFrame=vsShot=0;clock.reset();
        race.phase=RacePhase::Finished;race.timeUp=true;race.remaining6000=0;
        hostRetireWaitForStop=true;
        race.elapsed6000=originalRace.displayedElapsed();
        originalSession.setRaceAutomaticBrake(true);
        finishBannerTicks=finishFadeTicks=0;finishBannerDone=finishAudioSkipped=false;resultConfirmPending=false;
        settleBattleResult(false);
        return true;
    }
    void settleBattleResult(bool finished){
        if(!battle||battleProgressApplied||race.phase!=RacePhase::Finished)return;
        const auto previousDriverRank=battleProfile.u(496);
        if(bunta)battleResult=original::recordOriginalBuntaResult(battleProfile,finished?1u:0u,originalRace.state().battleResult.outcomeCode)?original::OriginalLegendResult::Win:original::OriginalLegendResult::Loss;
        else battleResult=original::recordOriginalLegendResult(battleProfile,finished?1u:0u,originalRace.state().battleResult.outcomeCode);
        original::updateOriginalPostRaceRank(battleProfile);
        battleResults.levelNoticeFlags=(battleProfile.u(496)>previousDriverRank?0x200000u:0u)|
            (bunta?(battleProfile.u(1180)&0x100000u):0u);
        settledBattleAdvantage=battleMetrics.advantage(originalRace.state().progress,originalRace.state().rivalProgress);
        if(bunta)buntaPoints=original::awardOriginalBuntaPoints(battleProfile,battleResult==original::OriginalLegendResult::Win?0u:1u,settledBattleAdvantage);
        else battlePoints=original::awardOriginalLegendPoints(battleProfile,battleResult==original::OriginalLegendResult::Win?0u:1u,settledBattleAdvantage);
        battleResults.resultStatus=race.timeUp?2u:battleResult==original::OriginalLegendResult::Win?0u:1u;
        // A win goes on the open file, so the list can count them.
        if(!battleResults.resultStatus&&activeSaveSlot>=0&&!validationMode)
            saveSlots.addWin(unsigned(activeSaveSlot));
        battleResults.profileMode=battleProfile.u(0);battleResults.totalTicks6000=race.elapsed6000;
        battleResults.sectionTimes6000=race.sectionTimes6000;battleResults.sectionCount=unsigned(race.sector);battleResults.sectionCapacity=race.sectionCapacity;
        battleResults.signedAdvantage=settledBattleAdvantage;
        battleResults.circuitLayout=courseIndex==0||courseIndex==1;
        battleResults.deduction=bunta&&buntaPoints.deduction;
        if(bunta)battleResults.points={buntaPoints.participation,buntaPoints.win,buntaPoints.advantage,buntaPoints.total,battleProfile.u(72)};
        else battleResults.points={battlePoints.participation,battlePoints.win,battlePoints.advantage,battlePoints.total,battleProfile.u(72)};
        // The scorer commits once before the original visible count.
        // Its uncapped result preserves the source's starting balance.
        pendingResultSetup=original::OriginalBattleResultAnimationSetup{battleResults.points[3],
            bunta?buntaPoints.balanceBeforeCap:battlePoints.balanceBeforeCap,battleResults.deduction};
        battleProgressApplied=true;frontend.battleProfile=battleProfile;
        if(!validationMode){pendingProfiles.at(unsigned(frontend.car))=battleProfile;flushProfiles();}
    }
    void returnToCourseSelection(bool challengerInterrupt=false){
        if(inspectionVisit){closeCarInspection();return;}
        const bool leavingStory=storyRace(),leavingPasses=passRun();
        if(storyVisitActive)closeStoryScene();
        endStoryRace();
        sessionExit.stage=original::OriginalSessionExit::Stage::Inactive;
        NativeLoadProfile trace("app.returnToCourse");
        if(endingActive){endingActive=false;audio.applyLegendStreamCommand({original::OriginalLegendReturnCommand::StreamStop});}
        resetHudDrift();
        if(importedCourse){importedCourse.reset();renderer.farClip=5000;}
        // Leaving an unfinished Legend battle is the same retirement action.
        // Completed dialogue/results still return directly to selection.
        if(!challengerInterrupt&&canRetireLegendRace()){retireLegendRace();return;}
        if(multiplayer.active){leaveMultiplayer();return;}
        if(challengerInterrupt){
            // A network challenger interrupts play, never awards a time-out
            // loss or writes an unfinished result to the driver's card.
            loadingActive=preRaceDialogueActive=legendVisitActive=false;
            resultVisit={};pendingResultSetup.reset();battleProgressApplied=false;resultsReady=false;
            battle=bunta=false;input={};steering=0;steeringSource.reset();
            audio.resetRaceEffects();audio.useDevelopmentEngine();
            if(originalSession.ready())originalSession.setEngineOutput({});rivalVisible=false;
        }
        // Returning during either showcase shot must release its music/input
        // ownership too. The presentation no longer advances in menu mode.
        vsActive=false;vsSeconds=0;vsPhase=vsFrame=vsShot=0;clock.reset();
        buntaVisitActive=timeAttackVisitActive=false;
        raceFog=original::originalBootstrapFog();raceLighting.reset();raceLightSets.reset();
        renderer.courseFog=nullptr;renderer.courseLighting=nullptr;renderer.playerLighting=nullptr;renderer.rivalLighting=nullptr;
        bool persistResult=resultVisit.initialized;
        if(battleProgressApplied&&!bunta&&battleResult==original::OriginalLegendResult::Win){
            original::refreshOriginalLegendCourseProgress(battleProfile);frontend.battleProfile=battleProfile;
            persistResult=true;
        }
        if(persistResult){
            frontend.battleProfile=battleProfile;
            saveResultProfile();
        }
        audio.endResultMusic();tuningPreview.reset();tuningTexturesLoaded=false;
        if(tuningPresentation)tuningPresentation->clear();
        clearEndingPresentation();
        menuTexturesLoaded=false;texturesPending=true;
        trace.mark("return.cleanup");
        // Selection uses its own artwork. Load world scenery when start()
        // commits the next course/conditions, not for a menu that cannot show it.
        menu=true;paused=false;frontend.stage=leavingStory&&!challengerInterrupt?leavingPasses?FrontendStage::Passes:FrontendStage::Story:FrontendStage::Course;renderer.screenFadeArgb=0;load(false);
        trace.mark("return.load");
    }
    void resetSteeringSmoothing(){
        steeringSmoothing.reset();
        steeringSource.reset();
        // With the preference disabled, preserve the existing conditioner.
        if(steeringSmoothing.amount()>0.f)steering=0;
    }
    void setHostDrivingControlsBlocked(bool blocked){
        hostDrivingControlsBlocked=blocked;
        if(blocked){steering=0;steeringSmoothing.reset();steeringSource.reset();}
    }
    void updateSteeringSmoothingLifecycle(){
        if(!active||hostDrivingControlsBlocked||paused||menu||loadingActive||
            extraModeVisitActive()||legendVisitActive||preRaceDialogueActive||
            (multiplayer.active&&multiplayer.waiting)||(steeringControllerConnected&&!input.connected))
            resetSteeringSmoothing();
        steeringControllerConnected=input.connected;
    }
    DriverInput driver(bool advanceSmoothing=true){
        if(storyRolling||storyCrashShown()||storyBlown()||storyResting())return storyApproachDriver();
#if defined(IDAS3_STORY_TEST)
        if(storyRace()&&originalHandling&&presentedSession().ready()&&race.phase==RacePhase::Running&&!std::getenv("STORY_IDLE"))return storyTestDriver();
#endif
        DriverInput d;d.automatic=automatic;
        if(hostDrivingControlsBlocked||(multiplayer.active&&(!active||!onlineFinishAcceptsDriving()))){
            steering=0;steeringSmoothing.reset();steeringSource.reset();return d;
        }
        const float keyboard=float(input.down['D']||input.down[VK_RIGHT])-float(input.down['A']||input.down[VK_LEFT]);
        const auto pad=input.connected?original::controllerHostControls(input.pad.Gamepad.sThumbLX,
            input.pad.Gamepad.sThumbLY,input.pad.Gamepad.bRightTrigger,input.pad.Gamepad.bLeftTrigger,
            controllerResponse,steeringDeadzone):original::OriginalHostControls{};
        steering=steeringSource.advance(steering,keyboard,pad.steering,input.connected,originalHandling,physicsDt);
        // Called once per physics tick. The race-start input snapshot observes
        // the neutral filter without advancing a tick before driving begins.
        d.steer=steeringSmoothing.advance(steering,advanceSmoothing?physicsDt:0.f);
        d.throttle=std::max(float(input.down['W']||input.down[VK_UP]),pad.throttle);
        d.brake=std::max(float(input.down['S']||input.down[VK_DOWN]||input.down[VK_SPACE]),pad.brake);
        // Gamepads use the released byte trigger curve. Dedicated wheel profiles keep their high-resolution pedals.
        if(originalHandling&&controllerResponse==original::ControllerResponse::FlycastWheel&&input.connected){
            if(!input.down['W']&&!input.down[VK_UP])d.originalThrottleAnalog=input.originalThrottleAnalog;
            if(!input.down['S']&&!input.down[VK_DOWN]&&!input.down[VK_SPACE])d.originalBrakeAnalog=input.originalBrakeAnalog;
            if(d.originalThrottleAnalog>=0)d.throttle=original::originalHostPedalAmount(std::uint16_t(d.originalThrottleAnalog));
            if(d.originalBrakeAnalog>=0)d.brake=original::originalHostPedalAmount(std::uint16_t(d.originalBrakeAnalog));
        }
        d.shiftUp=input.down['E']||(input.pad.Gamepad.wButtons&XINPUT_GAMEPAD_B);d.shiftDown=input.down['Q']||(input.pad.Gamepad.wButtons&XINPUT_GAMEPAD_X);d.requestedGear=input.requestedGear;return d;
    }
    bool originalShowcaseUsesDrivingClock()const{
        return vsActive&&originalHandling&&!importedCourse&&courseIndex>=0&&courseIndex<9&&
            !multiplayer.active&&!authorityRace&&!authorityLink&&!replayPlaybackActive;
    }
    bool originalOfflineFinishContext()const{
        return originalHandling&&originalSession.ready()&&!importedCourse&&courseIndex>=0&&courseIndex<9&&
            !multiplayer.active&&!authorityRace&&!authorityLink&&!replayPlaybackActive&&!fullTuneActive&&
            !hostRetireWaitForStop;
    }
    bool originalOfflineCabinetContext()const{
        return originalOfflineFinishContext()&&!menu&&!loadingActive&&!extraModeVisitActive()&&
            !legendVisitActive&&!preRaceDialogueActive&&!resultVisit.initialized&&offlineFinishParentStep==0;
    }
    bool sourceCabinetStartReserved()const{
        return originalOfflineCabinetContext()&&battleProfile.byte(1189)!=0&&
            (vsActive||race.phase==RacePhase::Countdown||race.phase==RacePhase::Running);
    }
    void advanceOriginalCabinetButtons(){
        if(!originalOfflineCabinetContext())return;
        const bool enabled=active&&!hostDrivingControlsBlocked;
        const bool view=enabled&&(input.down['C']||(input.pad.Gamepad.wButtons&XINPUT_GAMEPAD_Y));
        original::advanceOriginalCabinetButtons(cabinetButtons,std::uint8_t(
            (enabled&&input.cabinetStartHeld?0x80u:0u)|(view?0x10u:0u)));
    }
    void applyOriginalCabinetViewChange(){
        //0683C0 runs after067D00. Consumed4 therefore cannot also toggle view.
        if(active&&!hostDrivingControlsBlocked&&!paused&&
            (cabinetButtons.view==3u||(cabinetButtons.view==0u&&cabinetButtons.releasedView-1u<=1u)))cycleDrivingView();
    }
    bool originalOfflineFinishOwnsDriving()const{
        return originalOfflineFinishContext()&&race.phase==RacePhase::Finished&&
            !offlineFinish.done()&&!resultVisit.initialized&&!extraModeVisitActive();
    }
    bool advanceOriginalOfflinePostRace(){
        if(!originalOfflineFinishContext()||!offlineFinish.done())return false;
        if(!active||hostDrivingControlsBlocked||paused||menu||loadingActive||extraModeVisitActive()||legendVisitActive||preRaceDialogueActive)return true;
        cabinetStartEdge.accept(input.cabinetStartHeld);
        if(offlineFinishParentStep==1){
            //TA07D140 / shared Legend-Bunta090EE0 complete Close in one
            //offline dispatch, without car, camera, or statistic publication.
            offlineFinishParentStep=2;return true;
        }
        if(offlineFinishParentStep==2){
            //Next source dispatch owns result Init. Do not defer this to
            //render or let remaining callbacks in this host batch run cars.
            offlineFinishParentStep=3;timeSummaryDone=true;resultConfirmPending=false;
            if(storyRace()){storyRaceDone=true;return true;} // Judged by the story, with no result pages.
            if(!battle&&!timeAttackLectureDone){beginTimeAttackVisit(true);}
            else if(pendingResultSetup){beginResultVisit(*pendingResultSetup);pendingResultSetup.reset();}
        }
        return true;
    }
    bool hostDrivingClockMayAdvance()const{
        if(originalOfflineFinishContext()&&race.phase==RacePhase::Finished&&
            (offlineFinishParentStep>=3||hostDrivingControlsBlocked||!active))return false;
        return !menu&&!paused&&!loadingActive&&!extraModeVisitActive()&&!legendVisitActive&&
            !preRaceDialogueActive&&(!vsActive||originalShowcaseUsesDrivingClock())&&
            !(multiplayer.active&&multiplayer.waiting);
    }
    template<class F> void advanceHostClock(double elapsed,F&& step){
        if(multiplayerDisconnected()){clock.reset();return;}
        if(!clock.steppedSinceReset||authorityStalled){frontTurn.reset();rearTurn.reset();}
        if(!multiplayer.active){
            // StandBy, PreInit/countdown and GO share the original outer
            // driving owner. Keep its source cadence and fractional time
            // through the child handoff; render only reads this showcase.
            clock.advance(elapsed,[&]{
                //A single host batch may end ARace, dispatch Close, and enter
                //results. Recheck each callback; no render is required.
                if(!hostDrivingClockMayAdvance())return;
                if(advanceOriginalOfflinePostRace())return;
                if(originalShowcaseUsesDrivingClock())advanceStartPresentationStep(true);
                else step();
            });
            return;
        }
        // Keep original per-frame physics and its measured video cadence.
        // Online background frames can
        // represent up to250ms, rather than silently losing time at100ms.
        const auto onlineStep=[&]{
            advanceOnlineFinishSourceTick();onlineFinishTickActive=true;
            // Finish draws the active camera before the parent runs physics.
            // Exit05D180 never draws it, including its final unblanking call.
            if(onlineFinishTickViews)advanceOriginalCamera();
            try{step();}catch(...){onlineFinishTickActive=false;throw;}
            onlineFinishTickActive=false;
        };
        double remaining=std::clamp(elapsed,0.0,.25);
        while(remaining>0){const double slice=std::min(remaining,.1);clock.advance(slice,onlineStep);remaining-=slice;}
    }
    original::OriginalMatrix actorVisualMatrix(const std::array<std::uint32_t,42>& actor)const{
        const auto value=[&](unsigned offset){return std::bit_cast<float>(actor.at(offset/4));};
        auto matrix=original::originalActorMatrix(
            {value(0),value(4)-std::bit_cast<float>(0x3ca3d70au),value(8)},
            {value(24),value(28),value(32)},*courseLightFsca);
        original::rotateOriginalMatrixPhase(matrix,1,0x8000,*courseLightFsca);return matrix;
    }
    bool raceRearViewActive()const{
        // The rear camera belongs to every driving mode and front-camera choice.
        return !menu&&!vsActive&&!replayPlaybackActive&&originalHandling&&
            originalCamera.ready()&&race.phase!=RacePhase::Finished;
    }
    original::OriginalCarLightingSetup carLightingSetup()const{
        // Visual scopes contain two cars for multiplayer, while all physics
        // and finish rules retain numeric Time Attack mode2.
        return {unsigned(courseIndex),(battle||multiplayer.active)?0u:2u,night,wet};
    }
    void updateCarAmbient(bool rival,float advantage,bool priorRivalLights){
        original::updateOriginalCarAmbient(rival?rivalCarLight:playerCarLight,
            {raceCarAmbient,unsigned(courseIndex),rainNow(),night,rival,priorRivalLights,advantage});
    }
    void publishCarLighting(bool rival){
        const auto& actors=presentedSession().publishedActors();
        const auto& actor=rival?renderedRivalActor():actors.player0C8FF388;
        const original::OriginalRacePoint position{std::bit_cast<float>(actor[0]),std::bit_cast<float>(actor[1]),std::bit_cast<float>(actor[2])};
        //034AC2 uses current actor XYZ, with independently retained path words.
        originalPath.project(position,rival?rivalLightCoordinate:playerLightCoordinate);
        original::publishOriginalCarLight(rival?rivalCarLight:playerCarLight,actorVisualMatrix(actor).elements);
    }
    void initializeRaceCarLighting(unsigned condition){
        raceLightSets.reset();
        playerCarLight=original::originalCarLighting();rivalCarLight=original::originalCarLighting();
        raceCarAmbient=original::originalCourseCarAmbient(carLightingSetup());
        // Imported roads have no matching D3 shadow-intensity stream. Their
        // path indices cannot address the presentation donor's Akina table.
        // Keep neutral shadow gain, retaining ambient, spots and headlights.
        carLightGain=importedCourse?original::OriginalCarLightGain{}:
            original::OriginalCarLightGain::load(root,unsigned(courseIndex),night,wet,reverse);
        playerLightCoordinate={importedCourse?importedCourse->rules(reverse).startIndex:
            original::originalRaceRuleRow(original::originalRaceRuleRowIndex(condition,battle?0u:2u)).startIndex,0};
        rivalLightCoordinate=playerLightCoordinate;
        publishCarLighting(false);
        // Initial063CE0 precedes the HUD allocation and initial LightON.
        // The supplied BIOS value atNULL+100 closes this initial gap input.
        const float initialGap=std::bit_cast<float>(0xa05f7480u);
        updateCarAmbient(false,initialGap,false);
        if(rivalVisible){
            publishCarLighting(true);
            updateCarAmbient(true,initialGap,false);
        }
    }
    void composeRaceCarLights(){
        if(!originalHandling||!raceLighting){raceLightSets.reset();return;}
        original::setOriginalCarLightEnabled(playerCarLight,playerProjectedHeadlight.enabled());
        original::setOriginalCarLightEnabled(rivalCarLight,rivalProjectedHeadlight.enabled());
        raceLightSets=original::composeOriginalRaceLighting(*raceLighting,playerCarLight,rivalCarLight,carLightingSetup());
    }
    void advanceCarLightGain(){
        if(!originalHandling||night||!raceLightSets)return;
        //069020 follows the current pose/ambient callbacks. Startup's sixty
        //solver/pose warmups do not run this owner; night retains prior gain.
        playerCarLight.gain=carLightGain.evaluate(playerLightCoordinate.index,playerLightCoordinate.fraction);
        if(rivalVisible)rivalCarLight.gain=carLightGain.evaluate(rivalLightCoordinate.index,rivalLightCoordinate.fraction);
        raceLightSets=original::composeOriginalRaceLighting(*raceLighting,playerCarLight,rivalCarLight,carLightingSetup());
    }
    void preparePresentedRaceLights(){
        presentedRaceLightSets=raceLightSets;
        if(!presentedRaceLightSets||menu||validationHideDrivingEffects||
                !originalHandling||!presentedSession().ready())return;
        if(replayPlaybackActive){
            const auto matrix=[&](const VehicleState& car,float pitch,float roll){
                auto world=original::originalActorMatrix({car.position.x,car.position.y-std::bit_cast<float>(0x3ca3d70au),car.position.z},
                    {-pitch,wrapAngle(car.yaw-pi),-roll},*courseLightFsca);
                original::rotateOriginalMatrixPhase(world,1,0x8000,*courseLightFsca);return world.elements;
            };
            // ReplayStart initializes a solo race. Compose the recorded cars'
            // scopes here: copying that initial snapshot leaves the opponent
            // without a light array and keeps spots at their starting poses.
            auto setup=carLightingSetup();setup.numericRaceMode=replayOpponent?0u:2u;
            const auto playerMatrix=matrix(vehicle,bodyPitch,bodyRoll),rivalMatrix=matrix(rivalVehicle,rivalPitch,rivalRoll);
            const auto light=[&](const VehicleState& car,const original::OriginalLightMatrix& world,bool rival,bool enabled){
                auto value=original::originalCarLighting();
                original::publishOriginalCarLight(value,world);
                original::setOriginalCarLightEnabled(value,enabled);
                original::updateOriginalCarAmbient(value,{raceCarAmbient,unsigned(courseIndex),wet,night,rival,replayRivalLights,replayAdvantage});
                if(!night&&!importedCourse){
                    original::OriginalPathCoordinate coordinate{};
                    originalPath.project({car.position.x,car.position.y,car.position.z},coordinate,true);
                    value.gain=carLightGain.evaluate(coordinate.index,coordinate.fraction);
                }
                return value;
            };
            presentedRaceLightSets=original::composeOriginalRaceLighting(*raceLighting,
                light(vehicle,playerMatrix,false,replayLights),light(rivalVehicle,rivalMatrix,true,replayRivalLights),setup);
            backfire.appendLight(*presentedRaceLightSets,replayBackfireFrames[0],original::originalPlayerAppearanceConfig(frontend.battleProfile),playerMatrix);
            if(rivalVisible)backfire.appendLight(*presentedRaceLightSets,replayBackfireFrames[1],original::originalPlayerAppearanceConfig(replayRivalProfile),rivalMatrix);
            return;
        }
        backfire.appendLight(*presentedRaceLightSets,audio.backfireFrame(),
            original::originalPlayerAppearanceConfig(frontend.battleProfile),
            actorVisualMatrix(presentedSession().publishedActors().player0C8FF388).elements);
        if(authorityRace&&rivalVisible)
            backfire.appendLight(*presentedRaceLightSets,remoteBackfireFrame(),
                original::originalPlayerAppearanceConfig(multiplayer.remoteProfile),
                actorVisualMatrix(renderedRivalActor()).elements);
    }
    void initializeProjectedHeadlights(){
        if(!originalHandling)return;
        if(!playerProjectedHeadlight.loaded()){
            playerProjectedHeadlight.load(root);rivalProjectedHeadlight.load(root);
            projectedHeadlightTextures=NativeTextureBank::load(root/"data/original_assets/headlight_projection/textures/textures.idastex");
        }
        playerProjectedHeadlight.reset();rivalProjectedHeadlight.reset();
        rivalLightState={};projectedLightPriorAdvantage=0;
        //061C08 performs the initial car pose before night-only063D20/LightON.
        //Bind the initial query, but do not invent a projection during setup.
        const auto& actor=presentedSession().actor();
        playerProjectedHeadlight.request(night,presentedSession().collision(),playerBody.query(),{actor.f(0),actor.f(4),actor.f(8)});
        if(rivalVisible){const auto& p=renderedRivalActor();
            //The initial enemy29 tail requests On before HUD allocation.
            //Source address64 reads Naomi2 BIOS wordA05F7480, inside the
            //dwell interval. This initial publication contributes one tick.
            const bool initialRivalLights=multiplayer.active?(multiplayer.remote.flags&Idas3MpHeadlights)!=0:night||(battleProfile.u(0)==0&&battleProfile.u(24)==29);
            if(!multiplayer.active&&battleProfile.u(0)==0&&battleProfile.u(24)==29)rivalLightState.frames1732=1;
            if(originalActorLightFeedbackActive()){
                // Initial0638C0 handles enemy29 before061C24's night LightON.
                // Its035220 tail observes that pre-night request; LightON
                // itself changes byte81 but never immediately edits actor50.
                const bool beforeNight=battleProfile.u(0)==0&&battleProfile.u(24)==29;
                rivalProjectedHeadlight.request(beforeNight,presentedSession().collision(),rivalBody.query(),
                    {std::bit_cast<float>(p[0]),std::bit_cast<float>(p[1]),std::bit_cast<float>(p[2])});
                feedbackOriginalActorHeadlights(true);
            }
            rivalProjectedHeadlight.request(initialRivalLights,presentedSession().collision(),rivalBody.query(),
                {std::bit_cast<float>(p[0]),std::bit_cast<float>(p[1]),std::bit_cast<float>(p[2])});}
        composeRaceCarLights();
    }
    void publishProjectedHeadlights(float priorAdvantage,std::int32_t accumulatedProgress){
        if(!originalHandling)return;
        //034840 publishes last frame's working records.034E60 then draws
        //that immutable model and updates working records using current pose.
        const auto& actors=presentedSession().publishedActors();
        publishCarLighting(false);
        playerProjectedHeadlight.publish();
        updateCarAmbient(false,priorAdvantage,false);
        if(rivalVisible){
            publishCarLighting(true);
            rivalProjectedHeadlight.publish();
            // Source ambient/gain consumes prior byte81 before the light request.
            updateCarAmbient(true,priorAdvantage,rivalProjectedHeadlight.enabled());
            //0638C0 changes outer light81 after034840 publication. This
            //includes enemy29's original temporary headlight shutoff.
            const auto request=multiplayer.active
                ? ((multiplayer.remote.flags&Idas3MpHeadlights)?original::OriginalRivalLightRequest::On:original::OriginalRivalLightRequest::Off)
                : original::advanceOriginalRivalLightRequest(rivalLightState,
                    {battle?0u:2u,battleProfile.u(0),battleProfile.u(24),actors.secondary0C8FF430[80/4],
                     priorAdvantage,accumulatedProgress});
            if(request!=original::OriginalRivalLightRequest::Hold){const auto& p=renderedRivalActor();
                rivalProjectedHeadlight.request(request==original::OriginalRivalLightRequest::On,
                    presentedSession().collision(),rivalBody.query(),
                    {std::bit_cast<float>(p[0]),std::bit_cast<float>(p[1]),std::bit_cast<float>(p[2])});
            }
            //063B08 runs after the rival request. Linked mode exits before
            //this feedback; the explicit offline guard preserves that scope.
            feedbackOriginalActorHeadlights(true);
        }
        composeRaceCarLights();
    }
    void advanceProjectedHeadlights(){
        if(!originalHandling)return;
        publishProjectedHeadlights(projectedLightPriorAdvantage,originalRace.state().progress.index);
        advanceCarLightGain();
        const auto& actors=presentedSession().publishedActors();
        playerProjectedHeadlight.evenLight(importedCourse.has_value());rivalProjectedHeadlight.evenLight(importedCourse.has_value());
        playerProjectedHeadlight.advance(presentedSession().collision(),actorVisualMatrix(actors.player0C8FF388).elements);
        if(rivalVisible){const auto matrix=actorVisualMatrix(renderedRivalActor());
            rivalProjectedHeadlight.advance(presentedSession().collision(),matrix.elements);
            //The rear callback draws the same published model, then updates
            //the rival's working query state again. Render never advances it.
            if(raceRearViewActive())rivalProjectedHeadlight.advance(presentedSession().collision(),matrix.elements);
        }
    }
    bool sourceCarSmokeActive()const{
        return originalHandling&&!importedCourse&&courseIndex>=0&&courseIndex<9&&!menu&&!replayPlaybackActive;
    }
    bool sourceCarSmokeDisplayed()const{
        return sourceCarSmokeActive()||(replayPlaybackActive&&!replaySmoke.empty());
    }
    const CarSmokeState& displayedCarSmoke()const{
        return authorityRace?authorityRace->smoke(multiplayer.config.localSlot):carSmoke;
    }
    void advanceRoadsideDust(){
        if(!sourceCarSmokeActive()||!courseLightFsca){
            if(!roadsideDust.system().order().empty())roadsideDust.reset();
            return;
        }
        std::array<original::OriginalCarSmokeInput,2> cars;
        const auto& actors=presentedSession().publishedActors();
        std::array<original::OriginalTireCar,2> tires;bool brown=false;
        const auto bind=[&](unsigned index,const auto& actor,const CarPresentation& presentation){
            cars[index]=makeCarSmokeInput(actor,presentation.originalEffectOrigins(),*courseLightFsca);
            tires[index]={actorVisualMatrix(actor),presentation.originalEffectOrigins(),{}};
            for(unsigned wheel=0;wheel<4;++wheel){
                tires[index].intensity[wheel]=std::uint8_t(actor[22]>>(wheel*8));
                if(!index)brown|=((actor[29]>>(wheel*8))&8u)!=0;
            }
        };
        bind(0,actors.player0C8FF388,carPresentation);
        if(rivalVisible){
            // Legacy network poses do not publish contact flags/displacement.
            // The shared online simulation does; never invent dusty contacts.
            if(authorityRace)bind(1,authorityRace->car(1-multiplayer.config.localSlot).publishedActors().player0C8FF388,rivalPresentation);
            else if(!multiplayer.active)bind(1,actors.secondary0C8FF430,rivalPresentation);
        }
        //05BC8C..05BCA0 copies profile+1180 bit7 to ARace+494.
        //Solo race mode2 independently selects the player's four slots.
        const unsigned mode=(battle||multiplayer.active)?0u:2u;
        // That bit is the outside view: from the driver's seat a battle gives
        // the four clouds to the rival's car instead. The host keeps its own view.
        const bool playerRequested=drivingView==OriginalDrivingView::Chase||storyBlown();
        arcadeSkidMarks.advance(unsigned(courseIndex),rainNow(),drivingView==OriginalDrivingView::Chase,mode==2u,tires,cars[1].available,brown);
        if(storyBlown())cars[0].intensity={255,255,0,0}; // The engine smokes from both front wheel arches.
        // Online effects have already advanced inside the rollback checkpoint.
        // Rendering and the App projection must never advance them a second time.
        if(!authorityRace){
            const original::OriginalCarSmokeScene scene{unsigned(courseIndex),unsigned(night),unsigned(rainNow()),unsigned(courseIndex),mode,playerRequested};
            originalSession.withSharedRandom([&](auto& seed){
                if(archiveThisRace&&!archivePublished&&!diagnosticCaptureOff)
                    recording.recordSmoke(captureReplayCarSmoke(scene,cars,seed,courseIndex==8));
                carSmoke.advanceShared(scene,cars,seed);
            });
        }
        // Keep revision2's dust-only timeline reproducible while the new
        // combined-controller replay payload is being integrated separately.
        if(courseIndex==7&&!night&&!wet){
            const std::array<original::OriginalRoadsideDustCar,2> legacy{cars[0],cars[1]};
            if(archiveThisRace&&!archivePublished&&!diagnosticCaptureOff)recording.recordDust(captureReplayRoadsideDust(mode,playerRequested,legacy));
            roadsideDust.advance(7,0,0,mode,playerRequested,legacy);
        }
    }
    void refreshReplayHeadlights(){
        if(!replayPlaybackActive||!originalHandling||!presentedSession().ready())return;
        const auto& collision=presentedSession().collision();
        const auto refresh=[&](OriginalHeadlightPresentation& light,bool on,Vec3 position,float yaw,float pitch,float roll){
            // Replays can seek in either direction. Rebind at the recorded
            // pose rather than advancing the stopped race actor's projection.
            light.reset();
            original::OriginalCollisionQuery query{};
            original::clearOriginalCollisionQuery(query);
            light.request(on,collision,query,{position.x,position.y,position.z});
            if(on){
                auto matrix=original::originalActorMatrix({position.x,position.y,position.z},{pitch,yaw,roll},*courseLightFsca);
                light.advance(collision,matrix.elements);light.publish();
            }
        };
        refresh(playerProjectedHeadlight,replayLights,playerBodyWorld,vehicle.yaw,bodyPitch,bodyRoll);
        refresh(rivalProjectedHeadlight,rivalVisible&&replayRivalLights,rivalBodyWorld,rivalVehicle.yaw,rivalPitch,rivalRoll);
    }
    void appendProjectedHeadlights(Mesh& mesh,float alpha=1.f){
#if defined(IDAS3_RIM_PREVIEW)
        if(std::getenv("HEADLIGHT_HIDE"))return;
        if(const char* file=std::getenv("HEADLIGHT_VERT")){std::ofstream o(file,std::ios::app);o<<race.ticks<<' '<<playerProjectedHeadlight.enabled();const auto& m=playerProjectedHeadlight.renderModel(alpha);
            for(const auto& v:m.chunks[0].batches[0].vertices)o<<" ("<<v.position.x-vehicle.position.x<<','<<v.position.y-vehicle.position.y<<','<<v.position.z-vehicle.position.z<<' '<<v.u<<' '<<v.v<<')';o<<std::endl;}
#endif
        const auto append=[&](OriginalHeadlightPresentation& light,unsigned viewMask){
            if(!light.enabled())return;
            const auto begin=mesh.ranges.size();
            mesh.originalWorldChunk(light.renderModel(alpha),0,projectedHeadlightTextureBase);
            for(auto i=begin;i<mesh.ranges.size();++i){mesh.ranges[i].emissive=true;mesh.ranges[i].viewMask=viewMask;}
        };
        append(playerProjectedHeadlight,1);if(rivalVisible)append(rivalProjectedHeadlight,3);
    }
    void advanceCourseLighting(){
        if(!raceLighting||!originalHandling||!presentedSession().ready())return;
        //05FE1A..46 supplies the prior ACar visual matrix to course+80.
        //034840 builds it from the actor, before this frame's solver, using
        // source FSCA angles and its final visual half-turn.
        const auto& actor=presentedSession().actor();
        auto matrix=original::originalActorMatrix(
            {actor.f(0),actor.f(4)-std::bit_cast<float>(0x3ca3d70au),actor.f(8)},
            {actor.f(24),actor.f(28),actor.f(32)},*courseLightFsca);
        original::rotateOriginalMatrixPhase(matrix,1,0x8000,*courseLightFsca);
        const auto point=originalCourseLightReference(course.points,courseLightPathIndex);
        original::updateOriginalCourseLighting(*raceLighting,matrix.elements,{point.x,point.y,point.z});
        if(courseIndex==7&&!importedCourse){
            const auto codes=presentedSession().publishedActors().player0C8FF388[29];
            tunnelLight.update(*raceLighting,{std::uint8_t(codes),std::uint8_t(codes>>8),std::uint8_t(codes>>16),std::uint8_t(codes>>24)},night);
        }
        //03A2E0 copies the existing race history index after light update.
        //099460 alone handles reversal; Course::load already orients points.
        //The current GO/rules projection occurs later in simulate().
        courseLightPathIndex=originalCoordinate.index;
    }
    void recordTimeAttackDrivingFrame(const original::OriginalDrivingStepEffects& effects,const DriverInput& d,
        bool recordPath,bool captureResult=false){
        if(!originalHandling||!originalSession.ready()||battle||multiplayer.active||authorityRace||authorityLink||replayPlaybackActive)return;
        if(!importedCourse&&!originalSession.usesRecordingProgress())return;
        if(importedCourse&&!recordPath)return;
        const auto& timing=originalRace.state();
        const auto recordIndex=importedCourse?timeAttackTelemetry.recordImportedProgress(timing.progress.index,originalRace.displayedElapsed()):
            timeAttackTelemetry.recordProgress(unsigned(courseIndex),unsigned(reverse),timing.progress.index,
                original::originalTimeAttackRecordingLength(unsigned(courseIndex),unsigned(reverse)),originalRace.displayedElapsed());
        if(importedCourse){
            timeAttackTelemetry.record(effects.newImpactRecords,recordIndex);
            timeAttackTelemetry.recordDitches(presentedSession().contactCompletion(),recordIndex);
        }else{
            //05FFB0 solver appends using the retained global;06007C then
            //updates190D00 even during mode2 countdown/Finish. Only the
            //next solver sees this value. Do not restamp old contacts.
            timeAttackTelemetry.record(effects.newImpactRecords);
            timeAttackTelemetry.recordDitches(presentedSession().contactCompletion());
            originalSession.setRecordingProgress(recordIndex);
        }
        // The existing path renderer samples the current rules progress;
        // contact stamps have their own, earlier source boundary.
        if(recordPath)timeAttackTelemetry.recordDrivingPoint({vehicle.position.x,vehicle.position.y,vehicle.position.z},recordIndex,d.throttle,d.brake);
        if(captureResult){
            const auto& sourceVehicle=presentedSession().vehicle();
            timeAttackSnapshot=timeAttackTelemetry.snapshot(unsigned(courseIndex),sourceVehicle.drive,sourceVehicle.tail,
                presentedSession().contactCompletion(),0,!importedCourse);
        }
    }
#if defined(IDAS3_RIM_PREVIEW)
    void simulate(const DriverInput& given){ // RIM_STEER="amount tick": into the guardrail from that race tick on.
        DriverInput d=given;if(const char* text=std::getenv("RIM_STEER")){float steer=0;unsigned from=0;std::istringstream(text)>>steer>>from;if(race.ticks>=from){d.steer=steer;d.throttle=.3f;d.originalThrottleAnalog=-1;}}
#else
    void simulate(const DriverInput& d){
#endif
        finishPendingRaceSave(false);
        // Full Tune owns the result children without a race or physics actor.
        if(fullTuneActive)return;
        const bool sourceOffline=originalOfflineFinishContext();
        if(sourceOffline&&race.phase==RacePhase::Finished){
            if(advanceOriginalOfflinePostRace())return;
            if(!active||hostDrivingControlsBlocked||paused||menu||loadingActive||extraModeVisitActive()||legendVisitActive||preRaceDialogueActive)return;
        }
        advanceOriginalCabinetButtons();
        const bool cabinetStartPressed=sourceOffline?cabinetStartEdge.accept(input.cabinetStartHeld):false;
        if(race.phase==RacePhase::Finished)publishLocalReplay();
        if(multiplayer.active&&(multiplayer.waiting||multiplayer.disconnected))return;
        // The original primary draw continues animating while its course is
        // visible behind the finish banner. Mirrors/repaints never tick it.
        if(race.phase==RacePhase::Countdown||race.phase==RacePhase::Running||race.phase==RacePhase::Finished)courseAnimation.advance();
        // The race-end announcement runs on every update once the race is
        // over, ahead of the guard that returns while only racing.
        if(sourceOffline&&race.phase==RacePhase::Finished){
            if(!offlineFinish.active())offlineFinish.begin(battle&&!storyBlown()?0u:2u,!race.timeUp,
                battle&&!storyBlown()&&battleResult==original::OriginalLegendResult::Loss,results.recordFlags,(battleProfile.u(1180)&3u)!=0);
            const bool views=offlineFinish.drawsViews();
            const bool stopStream=offlineFinish.advance(cabinetStartPressed||storyBlown()); // No sign to read after our engine blew: two seconds are enough.
            finishBannerTicks=offlineFinish.counter;finishFadeTicks=0;
            //Finish's common024100 view dispatch precedes062DE0. Exit
            //does not dispatch these views, including its final solver tick.
            if(views)advanceOriginalCamera();
            if(stopStream)audio.stopOriginalFinishStream();
        }
        if(!sourceOffline&&race.phase==RacePhase::Finished&&!finishBannerDone){
            ++finishBannerTicks;
            // The outcome stays up for its own minimum and then for as long
            // as the win, loss or time-up stream keeps playing. A silent device
            // reports the stream as over at once, so the minimum is what
            // keeps the wording readable there.
            if(!battle&&!multiplayer.active&&!race.timeUp){
                // Show a genuine record immediately after FINISH, but retain
                // its audio through the record panel. Without a record, keep
                // FINISH visible until the stream ends instead of an empty HUD.
                const bool hasRecord=resultsReady&&(results.recordFlags&OriginalResultsState::newRecord);
                finishBannerDone=finishBannerTicks>=finishBannerSwap&&
                    (hasRecord||finishAudioSkipped||audio.raceMusicFinished());
            }else{
                const bool announcementOver=finishBannerTicks>=finishBannerSwap+finishBannerOutcome&&
                    (finishAudioSkipped||audio.raceMusicFinished());
                if(announcementOver&&++finishFadeTicks>=15)finishBannerDone=true;
            }
        }
        if(race.phase==RacePhase::Countdown||race.phase==RacePhase::Running){
            //05FE66 updates the course before countdown/rules/solver. The
            // sixty solver-only startup warmups never call this owner.
            advanceCourseLighting();
            if(courseCrows)courseCrows->advance();
            carPresentation.advanceOriginalFrame(originalHandling?playerProjectedHeadlight.enabled():night);
            if(rivalVisible&&(!multiplayer.active||authorityRace))rivalPresentation.advanceOriginalFrame(originalHandling?rivalProjectedHeadlight.enabled():night);
        }
        if(authorityLink){simulateAuthority(d);return;}
        previous=vehicle;
        previousPitch=bodyPitch;previousRoll=bodyRoll;
        previousWheelPose=wheelPose;
        if(race.phase==RacePhase::Countdown&&!originalHandling){
            race.tick(0);
            return;
        }
        if(race.phase==RacePhase::Finished&&originalHandling){
            // 05C040 marks the race child complete on finish/time-up. Its
            // successor05C280 starts on the NEXT outer update, before the
            // solver, and061A80/1427E0 stop engine/tire RNG consumers. A
            // source challengerflag(+64C) defers this to actorbit14. Native
            //host retirement retains that policy as an explicit extension;
            //it is not proof of the original forced-quit route.
            if(!multiplayer.active&&(!hostRetireWaitForStop||originalSession.stoppedForRace()))
                audio.stopOriginalDriving();
            originalSession.setRaceAutomaticBrake(true);
            //05C280 adds actorbit13 for automatic braking. It does not clear
            //the GO gear-enable bit or replace the cabinet's pedal/shift ADCs.
            //The original numerical owner performs its own throttle cut.
            const original::OriginalHostControls controls{d.steer,d.throttle,d.brake,d.shiftDown,d.shiftUp,d.requestedGear,-1,d.originalThrottleAnalog,d.originalBrakeAnalog};
            const bool gearEnabled=(originalSession.actor().u(0x50)&0x8000u)!=0;
            auto inputs=original::adaptOriginalHostInput(originalInput,controls,d.automatic,gearEnabled,0);
            noteReplayShift(inputs,controls,gearEnabled);
            const auto effects=originalSession.tick(inputs);
            if(effects.invalidScalarDiagnostics)throw std::runtime_error("Post-race braking produced invalid physics");
            recordTimeAttackDrivingFrame(effects,d,false);
            projectOriginalPose(true);
            if(!sourceOffline&&(!multiplayer.active||onlineResult.page<0))advanceOriginalCamera();
            projectRivalPose(true);advanceProjectedHeadlights();advanceRoadsideDust();
            originalSession.finishSoundFrame([&](auto& seed){audio.finishSoundFrame(seed);});
            if(sourceOffline&&offlineFinish.done()){
                //The source outer still publishes this final solver/contact/
                //recorder update before wrapper End unblanks and closes it.
                finishBannerDone=true;offlineFinishParentStep=1;
            }
            return;
        }
        if(race.phase!=RacePhase::Running&&race.phase!=RacePhase::Countdown)return;
        original::OriginalRaceEvents event;
        if(originalHandling){
            original::OriginalRaceStartFrame startFrame;
            if(std::exchange(originalRaceCountdownInitPending,false)){
                // The actual StandBy -> PreInit handoff creates the240-count
                // auxiliary child AFTER this update's auxiliary pass. Its
                // first decrement belongs to the next update; the solver
                // still runs once with neutral gear on this creation update.
                startFrame.countdownRemaining=originalRaceStart.remaining();
            }else startFrame=originalRaceStart.step();
            ++originalRaceOwnerFrame;
            projectedLightPriorAdvantage=battle?battleMetrics.advantage(originalRace.state().progress,originalRace.state().rivalProgress):0.f;
            race.originalStartDigit=startFrame.countdownDigit;race.originalStartElapsed=240-startFrame.countdownRemaining;
            race.countdown=int(startFrame.countdownRemaining>60?startFrame.countdownRemaining-60:0);
            if(startFrame.cue2)audio.playRaceCue(4,2);
            if(startFrame.go){originalSession.enableRaceStart(originalRaceStart.mode());originalRace.start();race.phase=RacePhase::Running;}
            if(startFrame.cue3)audio.playRaceCue(4,3);
            //05C040 updates projection, checkpoints, outcome and timers on
            // the prior published pose BEFORE this frame's062DE0 solver.
            if(startFrame.runRules&&!storyResting()){
                const original::OriginalRacePoint position{vehicle.position.x,vehicle.position.y,vehicle.position.z};
                originalPath.project(position,originalCoordinate);
                auto flags=battleProfile.u(1180);
                original::OriginalRaceCabinetControls cabinet{cabinetButtons,flags,cabinetConfigWord12,battleProfile.byte(1189)};
                const auto* cabinetOwner=originalOfflineCabinetContext()?&cabinet:nullptr;
                if(battle){originalPath.project({rivalVehicle.position.x,rivalVehicle.position.y,rivalVehicle.position.z},rivalCoordinate);event=originalRace.tickBattle(originalCoordinate,position,rivalCoordinate,originalSession.stoppedForRace(),cabinetOwner);}
                else event=originalRace.tick(originalCoordinate,position,originalSession.stoppedForRace(),cabinetOwner);
                if(cabinetOwner)battleProfile.setu(1180,flags);
                originalSession.setRaceAutomaticBrake(originalRace.state().automaticBrake);
            }
            //PreInit05BE6C also calls0683C0, including its creation Main.
            //GO calls it after timer/chord consumption; neither phase polls
            //View on host-render frames or through the command fallback.
            if(originalOfflineCabinetContext())applyOriginalCabinetViewChange();
            original::OriginalHostControls controls{d.steer,d.throttle,d.brake,d.shiftDown,d.shiftUp,d.requestedGear,-1,d.originalThrottleAnalog,d.originalBrakeAnalog};
            controls.steering=storyTapedSteer(controls.steering,controls.throttle);
            if(storyBlown()||storyResting()){controls.throttle=0;controls.throttleAnalog=-1;}
            if(storyResting()){controls.brake=.45f;controls.brakeAnalog=-1;}
            //A finish crossing completes05C040 but still runs this solver
            //with its accepted controls. The next child applies automatic
            //braking on the following update; timeout rules own their brake.
            auto inputs=original::adaptOriginalHostInput(originalInput,controls,d.automatic,startFrame.gearEnabled,0);
            noteReplayShift(inputs,controls,startFrame.gearEnabled);
            //062DE0 feeds06A420's accumulated path-distance difference to
            // the local battle solver; solo modes receive exact +0. Local
            // race initialization leaves the linked-race override at0.
            const auto& timing=originalRace.state();
            originalSession.setProgressCorrection(battle?battleMetrics.advantage(timing.progress,timing.rivalProgress):0.f,0);
#if defined(IDAS3_STORY_TEST)
            if(const char* gap=std::getenv("STORY_GAP");gap&&battle)originalSession.setProgressCorrection(float(std::atof(gap)),0); // The rival believes the player is that far ahead.
#endif
            // 05C13A records the currently published actors after rules/HUD
            // updates and before062DE0 advances the driving solver.
            if(startFrame.runRules)captureEndingFrame();
            const auto effects=originalSession.tick(inputs);
            recordTimeAttackDrivingFrame(effects,d,startFrame.runRules,event.finished||event.timeUp);
            audio.requestOriginalTire(effects.vehicle.feedback);
            if(effects.invalidScalarDiagnostics)throw std::runtime_error("Original contact reported invalid numerical state");
            projectOriginalPose(true);
            advanceOriginalCamera();
            projectRivalPose(true);
            advanceProjectedHeadlights();
            advanceRoadsideDust();
            if(!std::isfinite(vehicle.position.x)||!std::isfinite(vehicle.position.y)||!std::isfinite(vehicle.position.z)||!std::isfinite(vehicle.yaw)||!std::isfinite(vehicle.speed))
                throw std::runtime_error("Original player simulation produced non-finite state");
            if(!startFrame.runRules){
                originalSession.finishSoundFrame([&](auto& seed){audio.finishSoundFrame(seed);});
                return;
            }
        }else{
            auto projection=course.project(vehicle.position,segment);segment=projection.segment;
            auto& sample=projection.sample;RoadContact road;road.centre=sample.center;road.heading=std::atan2(sample.tangent.x,sample.tangent.z);road.curvature=sample.curvature;road.grade=sample.grade;road.halfWidth=sample.width*.5f;road.lateralOffset=projection.lateral;road.surfaceGrip=wet?.78f:1.f;
            auto legacyInput=d;legacyInput.steer=-d.steer;
            step(vehicle,legacyInput,config,road);
        }
        auto next=projectRacePosition(vehicle.position);segment=next.segment;progress=next.sample.distance;
        if(!originalHandling)vehicle.position.y=next.sample.center.y;
        if(!originalHandling){advanceHudDrift();advanceDrivingView(true);}
        if(originalHandling){
            const auto& originalState=originalRace.state();
            ++race.ticks;race.elapsed6000=originalRace.displayedElapsed();race.remaining6000=std::bit_cast<std::int32_t>(originalState.remaining.value);
            race.progress=float(originalState.progress.index)+originalState.progress.fraction;race.furthest=std::max(race.furthest,race.progress);
            race.sector=int(originalState.times.sectionCount);race.sectionTimes6000=originalState.times.sectionTimes;
            for(std::size_t i=0;i<4;++i)race.splits[i]=race.sectionTimes6000[i]/100;
            if(event.finished||event.timeUp){race.phase=RacePhase::Finished;race.timeUp=event.timeUp;}
            settleBattleResult(event.finished);
            if(event.timeExtension)raceFeedback.extend(race.remaining6000-event.secondsAdded*6000);
            if(raceFeedback.tick(race.remaining6000))audio.playRaceCue(4,1);
        }else race.tick(progress-trackStart);
        if(originalHandling)originalSession.finishSoundFrame([&](auto& seed){audio.finishSoundFrame(seed);});
        // Optional replay files are separate from multiplayer progression/saves.
        if(multiplayer.active&&!archiveThisRace)return;
        captureReplayFrame();
        stepStoryRace();
        if(multiplayer.active)return; // Online results own their separate durable profile update.
        if(originalHandling&&!battle)timeAttackTrace.recordFrame(vehicle.speed*3.6f,vehicle.travel,d.throttle,d.brake,vehicle.wallContact,race.elapsed6000);
        if(race.originalTiming&&!battle&&race.phase==RacePhase::Finished&&!race.timeUp&&!resultsReady){
            resultsReady=true;results.totalTicks6000=race.elapsed6000;results.remainingTicks6000=race.remaining6000;
            results.sectionTimes6000=race.sectionTimes6000;results.sectionCount=unsigned(race.sector);results.sectionCapacity=race.sectionCapacity;
            if((!results.bestTimes6000[0])||original::originalModelRecordImproved(results.bestTimes6000[0],race.elapsed6000))results.recordFlags|=OriginalResultsState::courseRecord;
            if((!results.bestTimes6000[1])||original::originalModelRecordImproved(results.bestTimes6000[1],race.elapsed6000))results.recordFlags|=OriginalResultsState::modelRecord;
            if(original::originalPersonalRecordImproved(results.bestTimes6000[2],race.elapsed6000))results.recordFlags|=OriginalResultsState::personalBest;
            if(results.recordFlags)results.recordFlags|=OriginalResultsState::newRecord;
            // Stable local insertion ranks ties after earlier rows. Capture
            // before persistence: a top-ten run need not be a new best.
            const auto& rankingRecords=displayedTimeAttackRecords().entries();
            const auto earlier=std::count_if(rankingRecords.begin(),rankingRecords.end(),[&](const auto& e){
                return e.condition==results.condition&&e.weather==unsigned(wet)&&e.ticks6000<=race.elapsed6000;});
            timeAttackCourseRankingQualified=earlier<10;
            if(storyRace()){results.recordFlags=0;timeAttackCourseRankingQualified=false;} // Not the arcade's run: no record.
        }
        if(race.originalTiming&&!battle&&race.phase==RacePhase::Finished&&!pendingResultSetup&&!resultVisit.initialized){
            // The source AResultTA producer reads the pre-insertion clocks.
            // In particular, a first personal record is different from a tie.
            // Queue on the actual finish/time-up event: later Finished ticks
            // return before this block. Rendering waits for the announcement
            // before entering the result owner, as it does for battles.
            timeAttackPoints=original::calculateOriginalTimeAttackPoints(battleProfile,
                {race.timeUp?2:0,race.elapsed6000,!results.bestTimes6000[0]?UINT32_MAX:results.bestTimes6000[0],!results.bestTimes6000[1]?UINT32_MAX:results.bestTimes6000[1],results.bestTimes6000[2]});
            battleResults.resultStatus=race.timeUp?2u:0u;battleResults.profileMode=1;
            battleResults.totalTicks6000=race.elapsed6000;battleResults.sectionTimes6000=race.sectionTimes6000;
            battleResults.sectionCount=unsigned(race.sector);battleResults.sectionCapacity=race.sectionCapacity;
            completeOriginalResultSections(battleResults);
            battleResults.circuitLayout=courseIndex==0||courseIndex==1;
            battleResults.points={timeAttackPoints.participation,timeAttackPoints.finish,timeAttackPoints.recordBonus,timeAttackPoints.total,battleProfile.u(72)};
            pendingResultSetup=original::OriginalBattleResultAnimationSetup{timeAttackPoints.total,timeAttackPoints.balanceBeforeCap,false};
        }
        if(!originalHandling&&vehicle.slip>.18f&&vehicle.speed>7&&race.ticks%3==0){auto r=right(vehicle.yaw)*.68f;skids.push_back({vehicle.position-r+Vec3{0,.035f,0},vehicle.position+r+Vec3{0,.035f,0}});if(skids.size()>2000)skids.erase(skids.begin(),skids.begin()+500);}
        if(race.phase==RacePhase::Finished&&!finishedSaved&&!validationMode){
            NativeLoadProfile trace("app.saveFinishedRace");
            finishedSaved=true;
            if(resultsReady&&communityLeaderboardCourse(results.condition/2)&&!installationOnly&&!battle&&!multiplayer.active&&!race.timeUp&&race.originalTiming){
                // Only a newly completed production Time Attack can produce
                // an upload. Historical CSV rows and saves are never scraped.
                std::ostringstream out;out<<"{\"condition\":"<<results.condition<<",\"weather\":"<<unsigned(wet)<<",\"car\":"<<results.carId<<",\"ticks6000\":"<<race.elapsed6000<<",\"nameGlyphs\":[";
                for(unsigned i=0;i<5;++i){if(i)out<<',';out<<battleProfile.u(44+4*i);}out<<"],\"splits\":[";
                // The original race stores intermediate crossings separately
                // from its finish. Reuse the completed result owner's splits.
                for(unsigned i=0;i<4;++i){if(i)out<<',';out<<battleResults.sectionTimes6000[i];}
                out<<"],\"manual\":"<<unsigned(!automatic)<<",\"night\":"<<unsigned(night)<<",\"points\":"<<std::min(battleProfile.u(72),999999u)<<'}';
                // Leaderboards accept times only. Local archives/ghosts have
                // their own owners; do not build an unused upload replay here.
                sharedFinishJson=out.str();
            }
            trace.mark("finish.timePayload");
            if(race.originalTiming&&!race.timeUp)recording.finishTicks6000=race.elapsed6000;
            if(resultsReady){TimeAttackEntry entry{results.condition,unsigned(wet),results.carId,race.elapsed6000};for(unsigned i=0;i<5;++i)entry.nameGlyphs[i]=std::uint8_t(battleProfile.u(44+4*i));entry.manual=!automatic;entry.night=night;if(importedCourse)std::copy_n(race.sectionTimes6000.begin(),3,entry.intermediate6000.begin());records.record(entry);if(installationBoard){installationBoard->record(entry);if(installationOnly)frontend.localRanking=original::OriginalRankingRecords::fromTimes(installationBoard->entries());}}
            trace.mark("finish.records");
            const bool newBest=!battle&&!race.timeUp&&(bestTime<=0||race.seconds()<bestTime)&&!recording.truncated;
            queueRaceSave(resultsReady&&personalGhostContext()&&!race.timeUp&&race.originalTiming,newBest);
            trace.mark("finish.queueFiles");
        }
    }
    void noteReplayShift(const original::OriginalVehicleInputs& in,const original::OriginalHostControls& controls,bool gearEnabled){
        replayShiftEdges=std::uint8_t(in.pressedByte&0x30u);
        // Same rule as original_vehicle.cpp: an H-pattern selection below the
        // current gear is a downshift press for steering memory.
        if(!in.automaticMode&&gearEnabled&&in.requestedGear>=1&&int(in.requestedGear)<vehicle.gear)replayShiftEdges|=0x10u;
        replayShiftHeld=std::uint8_t((controls.shiftDown?1u:0u)|(controls.shiftUp?2u:0u));
    }
    void advanceEndingSmoke(const EndingReplayFrame& frame,std::uint32_t& sharedRandom){
        std::array<original::OriginalCarSmokeInput,2> cars;
        const unsigned count=rivalVisible?2u:1u;
        for(unsigned i=0;i<count;++i){
            const auto& car=frame.cars[i];auto& input=cars[i];input.available=true;
            input.owner=original::originalRoadsideDustOwner(car.visualWorld,
                endingCars[i].originalEffectOrigins(),car.displacement);
            input.intensity=car.smokeIntensity;input.wheelSurfaces=car.wheelSurfaces;
        }
        // Original course scene selector, distinct from the route/direction.
        endingSmoke.advance(unsigned(courseIndex)*2u+unsigned(night),unsigned(wet),count,cars,[&]{
            sharedRandom=sharedRandom*0x41c64e6du+12345u;
            return float((sharedRandom>>16)&32767u)/32768.f;
        });
    }
    std::array<OriginalRainPresentation::Car,2> endingRainCars(const EndingReplayFrame& frame)const{
        std::array<OriginalRainPresentation::Car,2> cars;
        for(unsigned i=0;i<2;++i){
            const auto& car=frame.cars[i];auto& input=cars[i];
            input.available=car.visible&&(i==0||rivalVisible);
            input.model=unsigned(i?loadedRivalCar:frontend.car);input.world=car.visualWorld;
            input.actorPosition={car.actor.x,car.actor.y,car.actor.z};
            input.effectOrigins=endingCars[i].originalEffectOrigins();input.wheelSurfaces=car.wheelSurfaces;
            input.blindAttack=!car.lights;input.braking=car.braking;
        }
        return cars;
    }
    void captureEndingFrame(){
        // Credits must work with battle-replay saving disabled. Capture only
        // live Legend racing, before the optional archive's early return.
        if(originalHandling&&battle&&!bunta&&!multiplayer.active&&!replayPlaybackActive&&
           !endingActive&&race.phase==RacePhase::Running&&courseLightFsca){
            EndingReplayFrame frame;frame.pathIndex=courseLightPathIndex;
            const auto& drive=presentedSession().vehicle().drive;
            frame.cameraActorAngles={drive.f(0x0c),drive.f(0x10),drive.f(0x14)};
            frame.cars[0]={vehicle.position,playerBodyWorld,vehicle.yaw,bodyPitch,bodyRoll,
                wheelPose,carPresentation.headlightState(),true,playerProjectedHeadlight.enabled(),vehicle.brake>.05f};
            frame.cars[1]={rivalVehicle.position,rivalBodyWorld,rivalVehicle.yaw,rivalPitch,rivalRoll,
                rivalWheels,rivalPresentation.headlightState(),rivalVisible,rivalProjectedHeadlight.enabled(),
                (renderedRivalActor()[92/4]&1)!=0};
            frame.cars[0].visualWorld=actorVisualMatrix(presentedSession().publishedActors().player0C8FF388);
            frame.cars[1].visualWorld=actorVisualMatrix(renderedRivalActor());
            const auto smokeActor=[&](unsigned i,const auto& actor){
                frame.cars[i].actorFlags=actor[92/4];
                for(unsigned axis=0;axis<3;++axis)frame.cars[i].displacement[axis]=std::bit_cast<float>(actor[3+axis]);
                for(unsigned wheel=0;wheel<4;++wheel){
                    frame.cars[i].smokeIntensity[wheel]=std::uint8_t(actor[21]>>(wheel*8));
                    frame.cars[i].tireMarkIntensity[wheel]=std::uint8_t(actor[22]>>(wheel*8));
                    frame.cars[i].wheelSurfaces[wheel]=std::uint8_t(actor[29]>>(wheel*8));
                }
            };
            smokeActor(0,presentedSession().publishedActors().player0C8FF388);
            smokeActor(1,renderedRivalActor());
            // 067000 passes HUD+92 (raw course distance fraction) and
            // truncated accumulated path-index / path-period to E1200.
            endingReplay.record(std::move(frame),*courseLightFsca,
                battleMetrics.positionFraction(originalCoordinate),
                originalRace.state().progress.index/originalRace.pathPeriod());
        }
    }
    void captureReplayFrame(){
        // Shared online races record immutable confirmed poses in their callback.
        if(authorityRace)return;
        if(diagnosticCaptureOff||replayPlaybackActive||archivePublished||(multiplayer.active&&!archiveThisRace))return;
        const auto replayTick=multiplayer.active?std::uint64_t(recording.frames.size()+1):race.ticks;
        ReplayDetail detail;
        detail.rpm=vehicle.rpm;detail.bodyPosition=playerBodyWorld;detail.pitch=bodyPitch;detail.roll=bodyRoll;detail.steering=wheelPose.steeringRadians;
        detail.suspension=wheelPose.suspensionY;detail.rotation=wheelPose.rotationRadians;detail.throttle=vehicle.throttle;detail.brake=vehicle.brake;
        detail.elapsed=race.elapsed6000;detail.remaining=raceFeedback.displayedRemaining;detail.sections=race.sectionTimes6000;detail.sector=unsigned(race.sector);detail.capacity=race.sectionCapacity;
        const auto& lamps=carPresentation.headlightState();detail.lightCounter=lamps.counter;detail.lightMaximum=lamps.maximumPhase;detail.lightPhase=lamps.phase;detail.lightVisible=unsigned(lamps.visible);detail.lightFraction=lamps.fraction;
        detail.lights=unsigned(playerProjectedHeadlight.enabled());detail.progress=race.progress;detail.extension=raceFeedback.extensionTicks;
        ReplayTelemetry telemetry;
        if(originalHandling){
            const auto& state=presentedSession().vehicle();
            const auto& drive=state.drive;
            telemetry={vehicle.slip,vehicle.yawRate,state.appliedSpeedLoss,state.loss.persistentPenalty0CAA9884,vehicle.wallImpactSpeed,
                drive.f(0x288),drive.f(0x284),
                (vehicle.wallContact?1u:0u)|(replayShiftEdges&0x10u?2u:0u)|(replayShiftEdges&0x20u?4u:0u)|(replayShiftHeld&1u?8u:0u)|(replayShiftHeld&2u?16u:0u)|
                (std::uint32_t(input.steeringSource)<<5)};
        }
        const auto settings=currentSteeringSettings();
        if(recording.frames.empty()){replaySteeringTicks={};replaySteeringSettings=settings;replaySteeringSettingsChanged=false;}
        else if(!(settings==replaySteeringSettings))replaySteeringSettingsChanged=true;
        ++replaySteeringTicks[std::min<unsigned>(input.steeringSource,4)];
        recording.record(replayTick,vehicle.position,vehicle.yaw,vehicle.speed,vehicle.gear,originalHandling?&detail:nullptr,audio.backfireFrame(),originalHandling?&telemetry:nullptr);
        if(archiveThisRace&&archiveMode!=0&&rivalVisible){
            archiveRivalCar=loadedRivalCar;
            ReplayDetail other=detail;other.rpm=rivalVehicle.rpm;other.bodyPosition=rivalBodyWorld;
            other.pitch=rivalPitch;other.roll=rivalRoll;other.steering=rivalWheels.steeringRadians;
            other.suspension=rivalWheels.suspensionY;other.rotation=rivalWheels.rotationRadians;
            other.throttle=rivalVehicle.throttle;other.brake=rivalVehicle.brake;
            if(authorityRace){const auto& remote=authorityRace->rules(1-multiplayer.config.localSlot);const auto& state=remote.state();other.elapsed=remote.displayedElapsed();other.remaining=std::bit_cast<std::int32_t>(state.remaining.value);other.sections=state.times.sectionTimes;other.sector=state.times.sectionCount;other.extension=0;}
            const auto& lamp=rivalPresentation.headlightState();other.lightCounter=lamp.counter;other.lightMaximum=lamp.maximumPhase;other.lightPhase=lamp.phase;other.lightVisible=unsigned(lamp.visible);other.lightFraction=lamp.fraction;
            other.lights=unsigned(multiplayer.active?(multiplayer.remote.flags&Idas3MpHeadlights)!=0:rivalProjectedHeadlight.enabled());
            // In an opponent stream the progress slot preserves the displayed
            // battle advantage, rather than reconstructing it from transforms.
            if(multiplayer.active){const auto p=multiplayer.remote.progress;other.progress=multiplayer.received?battleMetrics.distance(originalRace.state().progress)-battleMetrics.distance({std::int32_t(std::floor(p)),p-std::floor(p)}):0.f;}
            else {other.progress=battleProgressApplied?settledBattleAdvantage:battleMetrics.advantage(originalRace.state().progress,originalRace.state().rivalProgress);other.brake=(renderedRivalActor()[92/4]&1)?1.f:0.f;}
            // The legacy/AI opponent path has no accepted flash timeline.
            // Keep it absent rather than copying the local car's effect.
            rivalRecording.record(replayTick,rivalVehicle.position,rivalVehicle.yaw,rivalVehicle.speed,rivalVehicle.gear,&other);
        }
        if(archiveThisRace&&race.phase==RacePhase::Finished)publishLocalReplay();
    }
    void publishLocalReplay(){
        if(archivePublished||!archiveThisRace||recording.frames.size()<2||validationMode)return;
        archivePublished=true;
        const auto duration=archiveMode==0&&!race.timeUp?race.elapsed6000:unsigned(recording.frames.back().tick*100);
        auto bytes=recording.sharedBytes(duration);if(bytes.empty())return;
        auto other=archiveMode!=0?rivalRecording.sharedBytes(duration):std::vector<std::uint8_t>{};
        if(archiveMode!=0&&(other.empty()||rivalRecording.frames.size()!=recording.frames.size())){status("Replay unavailable: incomplete opponent recording");return;}
        const int outcome=authorityRace?(authorityConfirmedWinner==-3?2:authorityConfirmedWinner==-1?1:0):(race.phase!=RacePhase::Finished?2:race.timeUp?1:0);
        std::ostringstream meta;meta<<"{\"mode\":"<<archiveMode<<",\"opponentCar\":"<<archiveRivalCar<<",\"opponentEnemy\":"<<archiveRivalEnemy<<",\"condition\":"<<((archiveMode==2?courseIndex:frontend.course)*2+unsigned(reverse))<<",\"weather\":"<<unsigned(wet)<<",\"night\":"<<unsigned(night)<<",\"car\":"<<frontend.car<<",\"manual\":"<<unsigned(!automatic)<<",\"ticks6000\":"<<duration<<",\"outcome\":"<<outcome<<",\"nameGlyphs\":[";
        for(unsigned i=0;i<5;++i){if(i)meta<<',';meta<<recording.profile[2+i];}meta<<"]";
        if(archiveMode==1)meta<<",\"playerName\":"<<std::quoted(multiplayer.localName)<<",\"opponentName\":"<<std::quoted(multiplayer.remoteName);
        else {meta<<",\"playerName\":"<<std::quoted(vsBanner.profileDisplayName(battleProfile));if(archiveMode==2)meta<<",\"opponentName\":"<<std::quoted(OriginalVsBanner::rivalDisplayName(unsigned(archiveRivalEnemy)));}
        meta<<",\"opponentManual\":"<<unsigned(!archiveOpponentAutomatic)<<",\"opponentTelemetry\":"<<unsigned(bool(authorityRace));
        // The confirmed online recorder owns its settings/counts independently of
        // previous solo runs and of currently predicted host inputs.
        if(authorityRace){
            replaySteeringTicks=authorityReplay.steeringTicks();const auto& settings=authorityReplay.steeringSettings();
            replaySteeringSettings={settings.response,settings.deadzone,settings.smoothing};
            replaySteeringSettingsChanged=authorityReplay.steeringSettingsChanged();
        }
        if(replaySteeringTicks[0]+replaySteeringTicks[1]+replaySteeringTicks[2]+replaySteeringTicks[3]+replaySteeringTicks[4]==recording.frames.size()){
            meta<<",\"steeringTicks\":[";for(unsigned i=0;i<5;++i){if(i)meta<<',';meta<<replaySteeringTicks[i];}meta<<"]";
        }
        meta<<",\"steeringResponse\":"<<replaySteeringSettings.response<<",\"steeringDeadzone\":"<<replaySteeringSettings.deadzone<<
            ",\"steeringSmoothing\":"<<replaySteeringSettings.smoothing<<",\"steeringSettingsChanged\":"<<unsigned(replaySteeringSettingsChanged);
        meta<<'}';
        localReplayJson=meta.str();localReplayPlayer=std::move(bytes);localReplayRival=std::move(other);localReplayTelemetry=recording.telemetryBytes();
    }
    void saveResultProfile(){
        if(multiplayer.active||validationMode)return;
        const auto car=unsigned(frontend.car);const auto saved=profiles.load(car);
        // A result event can also finish the owner. Do not rewrite an already
        // saved state or replace the previous distinct recovery snapshot.
        if(saved.origin==LocalDriverProfiles::Origin::Saved&&saved.profile.words==battleProfile.words){
            pendingProfiles.at(car).reset();return;
        }
        pendingProfiles.at(car)=battleProfile;flushProfiles();
    }
    void beginResultVisit(const original::OriginalBattleResultAnimationSetup& setup){
        //06FA2C resets graphics before the result owner initializes.
        raceFog=original::originalBootstrapFog();
        renderer.courseFog=nullptr;renderer.courseLighting=nullptr;renderer.playerLighting=nullptr;renderer.rivalLighting=nullptr;
        if(!tuningTables)tuningTables=original::OriginalTuningData::load(root);
        original::OriginalResultTuningVisitBegin begun;
        const auto begin=[&](auto& seed){begun=original::beginOriginalResultTuningVisit(resultVisit,battleProfile,*tuningTables,seed,setup,fullTuneActive?&fullTuneOffers:nullptr,garageTuning);};
        // A menu tuning visit can precede the first race; it has no driving
        // session whose RNG can be borrowed. Ordinary results retain theirs.
        if(fullTuneActive)begin(fullTuneRandomSeed);else originalSession.withSharedRandom(begin);
        resultAnimationFrame={};resultAnimationFrame.displayedBalance=resultVisit.animation.displayedBalance;resultAnimationFrame.fadeAlpha=255;
        if(fullTuneActive){resultAnimationFrame.fadeAlpha=0;resultAnimationFrame.showUpgradeChild=resultVisit.animation.showUpgradeChild;}
        battleResults.points[4]=resultVisit.animation.displayedBalance;
        if(resultVisit.tuning.kind!=original::OriginalTuningChildKind::none){
            if(!tuningPresentation)tuningPresentation=std::make_unique<OriginalTuningPresentation>(root);
            tuningPresentation->begin(resultVisit.child,*tuningTables);
        }
        tuningPreview=std::make_unique<original::OriginalTuningPreviewPresentation>();
        tuningPreview->load(root,battleProfile);tuningTexturesLoaded=false;
        tuningPreview->ownRoom=garageTuning==original::OriginalGarageTuning::None;
        frontend.battleProfile=battleProfile;
        if(begun.profileChanged)saveResultProfile();
        // A Time Attack result leaves the music to its own later screens. A shop
        // opened from a menu has none, whatever mode was played last.
        audio.beginResultMusic(begun.requestResultSoundSet||fullTuneActive);
    }
    bool canFullTune()const{
        if(inspectionVisit||frontend.inspectingCar())return false;
        if(fullTuneActive||multiplayer.active||loadingActive||preRaceDialogueActive||legendVisitActive||extraModeVisitActive())return false;
        // Returning to the frontend can retain the completed result owner or
        // an unfinished Full Tune car selection. Neither owns an ordinary
        // menu anymore; beginFullTune safely restarts the save/car selection.
        if(menu)return true;
        return !fullTuneSelecting&&!resultVisit.initialized&&race.phase!=RacePhase::Finished;
    }
    bool needsFullTuneCourseSelection()const{
        const auto& profile=frontend.battleProfile;
        // The source skips package selection for the single-route GC8V.
        if(profile.u(16)==29)return false;
        // Change Car can complete driver setup while leaving this model stock.
        // A setup marker and package A (zero) do not prove a route was chosen.
        // Only offer a route while no upgrade/part progress can be overwritten;
        // earned points, race records, factory paint and identity are unrelated.
        if((profile.u(1180)&0xc00u)||profile.byte(153))return false;
        for(unsigned offset=156;offset<=166;++offset)if(profile.byte(offset))return false;
        return true;
    }
    // The shop's music takes the menu music's place. Close the menu's own
    // manager first, or it believes it still plays and stays silent afterwards.
    void releaseMenuMusic(){
        frontend.endSelectionMusic();
        for(const auto& command:frontend.takeSelectionMusicCommands())audio.selection(command);
    }
    void beginFullTune(){
        if(!canFullTune())throw std::logic_error("Leave online play and finish the current screen before using Full Tune");
        flushProfiles();returnToCourseSelection(true);
        fullTuneSelecting=true;frontend.stage=FrontendStage::SaveSelect;
        frontend.garageNewCar=frontend.garageCourse=false;garageTuning=original::OriginalGarageTuning::None;
        frontend.saveDeleteEnabled=false;
        frontend.saveDeleteOpen=false;frontend.saveDeleteFailed=false;frontend.saveDeleteRequested=-1;
        frontend.changingSavedCar=frontend.savedDriverSelected=false;
        frontend.saveSelected=activeSaveSlot>=0?activeSaveSlot:0;
        saveFilesShown=false;browsedSaveSlot=-2;menuTexturesLoaded=false;
    }
    void beginSelectedFullTune(){
        if(!fullTuneSelecting||activeSaveSlot<0||frontend.stage!=FrontendStage::Mode||
            original::originalDriverSetupRequested(frontend.battleProfile))
            throw std::logic_error("Full Tune requires a selected, configured save");
        fullTuneSelecting=false;
        // A file can contain several per-car profiles. Remember the car just
        // chosen, while keeping the other cars' profiles in the same file.
        if(!validationMode)saveSlots.adopt(unsigned(activeSaveSlot),frontend.battleProfile);
        // Reuse the interruption cleanup, without awarding a fictitious race.
        returnToCourseSelection(true);battleProfile=frontend.battleProfile;
        fullTuneActive=true;fullTuneOffers.clear();battleProfile.setu(72,999999);frontend.battleProfile=battleProfile;
        saveResultProfile();menu=false;paused=false;race.phase=RacePhase::Finished;
        battle=bunta=false;finishBannerDone=timeSummaryDone=timeAttackLectureDone=true;
        battleResults={};battleResultsClock.reset();resultConfirmPending=false;resultSelectionAxis=.5f;
        releaseMenuMusic();
        beginResultVisit({0,999999,false});
        if(resultVisit.tuning.kind==original::OriginalTuningChildKind::none)finishFullTune();
    }
    void finishFullTune(){
        saveResultProfile();fullTuneActive=false;fullTuneOffers.clear();
        const bool garage=garageTuning!=original::OriginalGarageTuning::None;
        garageTuning=original::OriginalGarageTuning::None;
        returnToCourseSelection(true);frontend.stage=garage?FrontendStage::Garage:FrontendStage::Mode;menuTexturesLoaded=false;
        garageShown=false;garageLeaveTicks=-1;if(garage)frontend.fadeInGarage();
    }
#include "garage_host.inl"
#include "story_host.inl"
#include "extra_host.inl"
    void advanceResultVisit(){
        if(resultAnimationFrame.finished)return;
        const auto frame=original::advanceOriginalResultTuningVisit(resultVisit,battleProfile,*tuningTables,{resultConfirmPending,resultSelectionAxis});
        resultConfirmPending=false;resultAnimationFrame=frame.result;++battleResults.frame60;
        battleResults.points[4]=resultAnimationFrame.displayedBalance;
        battleResults.balanceHighlighted=resultAnimationFrame.highlightBalance;battleResults.balanceVisible=resultAnimationFrame.balanceVisible;
        if(frame.childAdvanced&&tuningPresentation)tuningPresentation->consume(frame.child);
        if(tuningPreview)tuningPreview->consume(frame.previewEvents,battleProfile,*tuningTables,resultVisit.tuning.kind);
        for(const auto cue:frame.cueIds){
            if(cue==14)audio.playMenuCue(OriginalMenuCue::UpgradeNotice);
            else audio.playTuningCue(cue);
        }
        audio.tickResultMusic();
        // Preview commands5/6 never alter the saved appearance. Persist the
        // original award/purchase/candidate mutation once at its owner event;
        // the per-frame optional countdown is saved only when the visit ends.
        frontend.battleProfile=battleProfile;
        if(frame.mutation.profileChanged)saveResultProfile();
    }
#if defined(IDAS3_RIM_PREVIEW)
    float rimAt=-1; // Only for test pictures.
#endif
    void scenery(Mesh& mesh,float at){
        if(importedCourse)return;
        if(hasOriginalScenery){
            std::size_t sourceIndex;
            Vec3 objectReference;
            if(!menu&&originalHandling&&!(replayPlaybackActive&&replayCameraMode==4)){
                // The source course owner receives a driving-cell index once
                // per fixed tick. Its reverse sector cell is N-2-i, whereas
                // 099460 samples the reverse point N-1-i for spatial culling.
                const int period=int(course.points.size()-1);
                const int ownerIndex=(courseLightPathIndex%period+period)%period;
                sourceIndex=std::size_t(course.reversed?period-1-ownerIndex:ownerIndex);
                objectReference=originalCourseLightReference(course.points,courseLightPathIndex);
            }else{
                const auto routeIndex=course.sample(at).segmentIndex;
                sourceIndex=course.reversed?course.points.size()-1-routeIndex:routeIndex;
                objectReference=course.points.at(routeIndex);
            }
#if defined(IDAS3_RIM_PREVIEW)
            if(rimAt>=0){const auto routeIndex=course.sample(rimAt).segmentIndex;sourceIndex=course.reversed?course.points.size()-1-routeIndex:routeIndex;objectReference=course.points.at(routeIndex);}
#endif
#if defined(IDAS3_RIM_PREVIEW)
            if(static bool listed=false;const char* file=std::getenv("SCENE_LIST"))if(!listed){listed=true; // Which objects each road point shows.
                std::ofstream o(file);const auto put=[&](char kind,std::size_t i,const NativeAssembly& a){for(const auto& n:a.instances)o<<kind<<' '<<i<<' '<<n.chunk<<' '<<n.transform[3]<<' '<<n.transform[7]<<' '<<n.transform[11]<<'\n';};
                for(std::size_t i=0;i+1<course.points.size();++i){const std::size_t source=course.reversed?course.points.size()-2-i:i;const auto& a=catalogScenery?courseScene.assemblyForPathIndex(source):originalCourseSectors.at(akinaSectorForPathIndex(source));
                    o<<"P "<<i<<" 0 "<<course.points[i].x<<' '<<course.points[i].y<<' '<<course.points[i].z<<'\n';put('B',i,a);
                    for(const auto& n:courseInsertions.select(a,source,course.points[i],courseAnimation,courseLightFsca,CourseInsertionCache::Oil{unsigned(courseIndex),night,wet,0u}))put('T',i,n.assembly);}
            }
#endif
            const auto& assembly=catalogScenery?courseScene.assemblyForPathIndex(sourceIndex):originalCourseSectors.at(akinaSectorForPathIndex(sourceIndex));
            const unsigned oilOpponent=originalHandling&&presentedSession().ready()?presentedSession().parameters().road.mode0C9015E0:
                bunta?31u:battle?battleProfile.u(24):0u;
            const auto& insertions=courseInsertions.select(assembly,sourceIndex,objectReference,courseAnimation,
                courseLightFsca,CourseInsertionCache::Oil{unsigned(courseIndex),night,wet,oilOpponent});
            courseMeshCache.appendWithInsertions(mesh,originalCourseModel,assembly,insertions);
            return;
        }
        if(at<80){ // Development staging apron, outside the authored route.
            auto s=course.sample(0);Vec3 f=normalized(s.tangent),r=normalized(s.right-s.left);
            mesh.quad(s.left-f*40,s.left,s.right,s.right-f*40,wet?Color{.13f,.16f,.18f}:Color{.20f,.21f,.22f});
            mesh.quad(s.left-r*17-f*40,s.left-r*17,s.left,s.left-f*40,{.19f,.23f,.15f});
            mesh.quad(s.right,s.right+r*17,s.right+r*17-f*40,s.right-f*40,{.19f,.23f,.15f});
        }
        const float begin=std::max(0.f,std::floor((at-65)/4)*4),end=std::min(course.length,at+525);
        for(float d=begin;d<end;d+=4){
            auto a=course.sample(d),b=course.sample(std::min(d+4,course.length));Vec3 up{0,.025f,0};
            auto ra=normalized(Vec3{a.tangent.z,0,-a.tangent.x}),rb=normalized(Vec3{b.tangent.z,0,-b.tangent.x});
            const Color asphalt=wet?Color{.13f,.16f,.18f}:Color{.20f,.21f,.22f};
            mesh.quad(a.left,b.left,b.right,a.right,asphalt);
            mesh.quad(a.left+up,a.left+ra*.12f+up,b.left+rb*.12f+up,b.left+up,{.75f,.75f,.67f});
            mesh.quad(a.right+up,b.right+up,b.right-rb*.12f+up,a.right-ra*.12f+up,{.75f,.75f,.67f});
            if(int(d/4)%3!=0)mesh.quad(a.center-ra*.075f+up,b.center-rb*.075f+up,b.center+rb*.075f+up,a.center+ra*.075f+up,{.94f,.64f,.16f});
            for(float side:{-1.f,1.f}){
                Vec3 ea=side<0?a.left:a.right,eb=side<0?b.left:b.right;
                mesh.quad(ea,eb,eb+rb*(side*17)+Vec3{0,-.5f,0},ea+ra*(side*17)+Vec3{0,-.5f,0},{.19f,.23f,.15f});
                if(side<0)mesh.quad(ea+ra*(side*17)+Vec3{0,-.5f,0},eb+rb*(side*17)+Vec3{0,-.5f,0},eb+rb*(side*63)+Vec3{0,36,0},ea+ra*(side*63)+Vec3{0,36,0},{.18f,.23f,.20f});
                mesh.quad(ea+ra*(side*.45f)+Vec3{0,.59f,0},eb+rb*(side*.45f)+Vec3{0,.59f,0},eb+rb*(side*.45f)+Vec3{0,.84f,0},ea+ra*(side*.45f)+Vec3{0,.84f,0},{.56f,.59f,.57f});
                if(int(d/4)%2==0)mesh.box(ea+ra*(side*.45f)+Vec3{0,.42f,0},{.1f,.88f,.1f},0,{.44f,.46f,.44f});
                if(int(d/4)%5==0){unsigned seed=unsigned(d)*1664525u+1013904223u;float offset=3.f+float((seed>>12)%50)*.1f;mesh.tree(ea+ra*(side*offset),6.f+float(seed%30)*.15f);}
            }
        }
        // Start/finish markings use authoring endpoints until original gates are decoded.
        for(float gate:{trackStart,course.length-1.f})if(std::abs(gate-at)<500){auto a=course.sample(gate),b=course.sample(std::min(course.length,gate+1.2f));for(int stripe=0;stripe<16;stripe++){float t=stripe/16.f,u=(stripe+1)/16.f;mesh.quad(lerp(a.left,a.right,t)+Vec3{0,.04f,0},lerp(b.left,b.right,t)+Vec3{0,.04f,0},lerp(b.left,b.right,u)+Vec3{0,.04f,0},lerp(a.left,a.right,u)+Vec3{0,.04f,0},stripe%2?Color{.94f,.94f,.87f}:Color{.06f,.065f,.06f});}}
        for(std::size_t i=1;i<skids.size();i++)if(length(skids[i].first-vehicle.position)<180&&length(skids[i].first-skids[i-1].first)<8){for(bool rightWheel:{false,true}){Vec3 a=rightWheel?skids[i-1].second:skids[i-1].first,b=rightWheel?skids[i].second:skids[i].first;Vec3 r=normalized(cross(b-a,{0,1,0}))*.08f;mesh.quad(a-r,b-r,b+r,a+r,{.07f,.075f,.076f});}}
    }
    // The file screen is a flat canvas with one hole in it: the panel on the
    // right shows the highlighted file's own car, drawn through that aperture
    // so it is the live model with that file's parts, not a stored picture.
    bool renderSaveSelect(){
        renderer.screenFadeArgb=frontend.screenFadeArgb();
        renderer.cameraUp={0,1,0};renderer.nearClip=1.f;renderer.farClip=5000;
        renderer.overrideClearColor=true;renderer.clearColor={0,0,0,1};
        renderer.vehicleLights=false;renderer.opponentLights=false;renderer.courseLampPositions.clear();
        hud.resize(renderer.width,renderer.height);
        Mesh mesh;
        showroomStage=frontend.stage;
        renderer.sceneViewport={};renderer.projectionAspect=0;renderer.verticalFieldOfView=.95f;
        return renderer.draw(mesh,{0,0,0},{0,0,-1},false,false,frontend.paint(renderer.width,renderer.height).data());
    }
    // One frame of the pre-race loading screen. The first frame is presented
    // before the course is loaded, so the painting is already on screen while
    // the load blocks.
    bool renderLoading(double dt){
        loadingSeconds+=std::clamp(dt,0.,.25);
        // Keep the completed load behind its artwork, fade to black, then
        // hold full black for two seconds before revealing the race.
        if(loadingStarted&&loadingSeconds+1e-9>=loadingMinimumSeconds+loadingFadeSeconds+loadingBlackSeconds){
            loadingActive=false;beginVsBanner();
            return render(0);
        }
        if(renderer.width>0&&renderer.height>0){
            loadingPixels.assign(std::size_t(renderer.width)*renderer.height,0xff000000u);
            unityUiClear(loadingPixels.data(),renderer.width,renderer.height,0xff000000u);
            loadingScreen.paint(loadingPixels,renderer.width,renderer.height);
        }
        renderer.nearClip=1.f;renderer.farClip=5000;renderer.fitOriginalViewport=false;
        renderer.overrideClearColor=true;renderer.clearColor={0,0,0,1};
        renderer.vehicleLights=false;renderer.opponentLights=false;renderer.courseLampPositions.clear();
        renderer.courseFog=nullptr;renderer.courseLighting=nullptr;
        renderer.playerLighting=nullptr;renderer.rivalLighting=nullptr;
        renderer.screenFadeArgb=std::uint32_t(std::lround(255.*std::clamp((loadingSeconds-loadingMinimumSeconds)/loadingFadeSeconds,0.,1.)))<<24;
        renderer.sceneViewport={};renderer.projectionAspect=0;
        renderer.verticalFieldOfView=1.f;renderer.cameraUp={0,1,0};
        hud.resize(renderer.width,renderer.height);
        const Mesh empty;
        const bool drawn=renderer.draw(empty,{0,0,0},{0,0,-1},false,false,menuBackgroundWithMargins(loadingPixels,dt));
        if(!drawn)return false;
        // The load happens after the first frame is on screen.
        if(!loadingStarted){loadingStarted=true;start(false,true);}
        return true;
    }
    const std::uint32_t* menuBackgroundWithMargins(const std::vector<std::uint32_t>& background,double dt=0){
        frontend.advanceMenuBackdrop(dt);
        menuBackdropPixels=background;
        unityUiCopy(menuBackdropPixels.data(),background.data(),renderer.width,renderer.height);
        frontend.paintMenuMargins(menuBackdropPixels,renderer.width,renderer.height);
        return menuBackdropPixels.data();
    }
    const std::uint32_t* menuMarginsOnly(double dt){
        frontend.advanceMenuBackdrop(dt);
        menuBackdropPixels.assign(std::size_t(renderer.width)*renderer.height,0);
        unityUiClear(menuBackdropPixels.data(),renderer.width,renderer.height);
        frontend.paintMenuMargins(menuBackdropPixels,renderer.width,renderer.height);
        return menuBackdropPixels.data();
    }
    int battlePreviewStage=-1,battlePreviewCar=-1,battlePreviewPaint=-1;
    original::OriginalBattleProfile battlePreviewProfile;
    CarPresentation battlePreviewPresentation;
    NativeModel battlePreviewModel;
    OriginalNumberPlate battlePreviewPlate;
    unsigned battlePreviewTextureCount=0;
    OriginalShowroom battleShowroom;
    FixedClock battleShowroomClock;
    bool renderBattleCar(double dt){
        const auto& b=frontend.battleEntry;
        using Page=Frontend::BattlePage;
        const bool waiting=b.page==Page::Waiting;
        if(battlePreviewStage!=int(b.page)||battlePreviewCar!=b.car||battlePreviewPaint!=int(b.paint)||
           (waiting&&b.cardProfile.words!=battlePreviewProfile.words)){
            if(battlePreviewStage!=int(b.page)){battleShowroom.reset();battleShowroomClock.reset();}
            auto profile=waiting?b.cardProfile:original::makeOriginalFreshBattleProfile();
            profile.setu(16,unsigned(b.car));profile.setu(64,b.paint);
            battlePreviewProfile=profile;
            const auto folder=std::string(originalCarFolders.at(b.car));
            battlePreviewModel=NativeModel::load(root/"data/original_models"/folder/(folder+".idasmesh"));
            auto textures=NativeTextureBank::load(root/"data/original_assets/cars"/folder/"textures/textures.idastex");
            original::fitSharedTextures(textures,root,original::sharedParts(profile));
            battlePreviewPlate=OriginalNumberPlate::load(root,unsigned(b.car),original::originalCarPresentationColor(unsigned(b.car),b.paint));
            battlePreviewPlate.setPlayerProfile(profile);
            const auto appearance=original::originalPlayerAppearanceConfig(profile,b.page==Page::Model?1u:0u);
            loadDriverEntryEnvironment();
            battlePreviewPresentation=CarPresentation::loadConfiguredAppearance(root,profile,appearance,2,unsigned(textures.size()+battlePreviewPlate.textures.size()));
            battlePreviewPresentation.applyMaterials(battlePreviewModel);
            if(!renderer.loadTextures(textures)||!renderer.loadTextures(battlePreviewPlate.textures,true)||!renderer.loadTextures(tuningCoursePreviewEnvironment,true))return false;
            battlePreviewTextureCount=unsigned(textures.size());battlePreviewStage=int(b.page);battlePreviewCar=b.car;battlePreviewPaint=b.paint;
        }
        battleShowroomClock.advance(dt,[&]{battleShowroom.advanceTicks();});
        auto pose=b.page==Page::Gearbox?battleShowroom.transmissionFrame(unsigned(b.car)):battleShowroom.frame(unsigned(b.car));
        Mesh mesh;
        if(!showroomDetailsLoaded){
            showroomShadow=NativeModel::load(root/"data/original_models/showroom/selcrs.idasmesh");
            showroomFsca=original::OriginalFscaTable::load(root/"data/original_physics/fsca_table.bin");
            showroomDetailsLoaded=true;
        }
        mesh.originalCar(showroomShadow,OriginalShowroomShadow::assembly(unsigned(b.car),pose.carYaw,showroomFsca),{},0);
        mesh.originalCar(battlePreviewModel,battlePreviewPresentation.pose({},false,false),pose.carPosition,pose.carYaw,0,0,0,{},true);
        mesh.originalCar(battlePreviewPlate.model,battlePreviewPresentation.profilePlateAssembly(),pose.carPosition,pose.carYaw,0,0,battlePreviewTextureCount,{},true);
        renderer.clearColor={1,1,1,1};renderer.verticalFieldOfView=pose.verticalFieldOfView;renderer.cameraUp={0,1,0};
        renderer.nearClip=1;renderer.farClip=5000;renderer.fitOriginalViewport=true;
        return renderer.draw(mesh,pose.eye,pose.target,false,false,frontend.paintBattleEntry(renderer.width,renderer.height).data(),!waiting,&showroomLighting);
    }
    bool renderMenu(double dt){
        offerChallengers=false;
        if(frontend.battleEntry.page!=Frontend::BattlePage::Closed){
            renderer.sceneViewport={};renderer.projectionAspect=0;renderer.screenFadeArgb=frontend.battleEntry.fade<<24;
            renderer.fitOriginalViewport=false;renderer.overrideClearColor=true;renderer.clearColor={0,0,0,1};
            renderer.courseFog=nullptr;renderer.courseLighting=nullptr;renderer.playerLighting=nullptr;renderer.rivalLighting=nullptr;
            renderer.vehicleLights=renderer.opponentLights=false;renderer.courseLampPositions.clear();
            const auto page=frontend.battleEntry.page;
            if(Frontend::BattleEntry::usesSelectionMusic(page)){
                frontend.advanceBattleSelectionMusic(dt);
                for(const auto& command:frontend.takeSelectionMusicCommands())audio.selection(command);
            }
            if(page==Frontend::BattlePage::Model||page==Frontend::BattlePage::Gearbox||page==Frontend::BattlePage::Waiting)return renderBattleCar(dt);
            const Mesh empty;
            if(frontend.battleEntry.page==Frontend::BattlePage::Loading&&loadingScreen.loaded()){
                loadingPixels.resize(std::size_t(renderer.width)*renderer.height);
                unityUiClear(loadingPixels.data(),renderer.width,renderer.height,0xff000000u);
                loadingScreen.paint(loadingPixels,renderer.width,renderer.height);
                return renderer.draw(empty,{0,0,0},{0,0,-1},false,false,loadingPixels.data());
            }
            return renderer.draw(empty,{0,0,0},{0,0,-1},false,false,frontend.paintBattleEntry(renderer.width,renderer.height).data());
        }
        if(!demoPreparationStarted){
            demoPreparationStarted=true;
            // Load source scene/cars and evaluate recorded path/body queries
            // while the original logo/caution owners are on screen.
            demoPreparation=std::async(std::launch::async,[directory=root]{
                auto result=std::make_unique<OriginalDemoPresentation>();
                const auto data=original::OriginalDemoData::load(directory);
                result->load(directory,data);return result;
            });
        }
        frontend.saveDeleteEnabled=!fullTuneSelecting;
        if(!hostDrivingControlsBlocked&&!inspectionVisit){
            if(frontend.stage==FrontendStage::Title||frontend.stage==FrontendStage::SaveSelect)acceptedCards.clear();
            else if(frontend.stage==FrontendStage::Mode||frontend.stage==FrontendStage::Course)ensureSelectedCardAccepted();
        }
        // A change-car visit previews profiles without writing them. Load the
        // selected candidate before its confirmation owner can leave Car.
        if(frontend.takeSaveCarPreviewReset())loadedProfileCar=-1;
        if(frontend.changingSavedCar&&frontend.stage==FrontendStage::Car)loadSelectedProfile();
        frontend.garageOffered=garageOffered();
        frontend.passOffered=saveInUse(); // Its place in the course row stays under the music list.
        const auto previousColor=frontend.selectedColor();
        const auto previousStage=frontend.stage;
        // Keep the lobby's saved-car snapshot stable without freezing Mode's
        // entry fade or preventing its selection score from starting.
        // Other owners still finish their accepted transitions.
        const bool coveredMode=hostDrivingControlsBlocked&&frontend.stage==FrontendStage::Mode;
        frontend.advance(dt,coveredMode);
        const bool confirmedReturningCar=!inspectionVisit&&!fullTuneSelecting&&
            previousStage==FrontendStage::Transmission&&frontend.stage==FrontendStage::Mode;
        advanceCarInspection();
        if(frontend.takeSaveCarPreviewReset()){
            loadedProfileCar=-1;
            if(frontend.changingSavedCar&&frontend.stage==FrontendStage::Car)loadSelectedProfile();
        }
        advanceSavedCarSelection(previousStage);
        // Driver setup and tuning progress are distinct: a saved stock car
        // still needs its own package choice before Full Tune applies parts.
        // Previously upgraded cars keep their route; fresh drivers retain
        // the original transmission/package/name setup sequence.
        if(fullTuneSelecting&&previousStage==FrontendStage::Car&&frontend.stage==FrontendStage::Transmission&&
            !original::originalDriverSetupRequested(frontend.battleProfile)){
            if(needsFullTuneCourseSelection())frontend.selectSavedCarTuningCourse();
            else frontend.stage=FrontendStage::Mode;
        }
        renderer.courseFog=nullptr;renderer.courseLighting=nullptr;renderer.playerLighting=nullptr;renderer.rivalLighting=nullptr;
        if(frontend.stage!=FrontendStage::TuningCourse)tuningCoursePreviewActive=false;
        if(frontend.stage!=FrontendStage::Garage&&frontend.stage!=FrontendStage::Car&&frontend.stage!=FrontendStage::Transmission&&frontend.stage!=FrontendStage::Name)driverEntryPreviewActive=false;
        for(const auto cue:frontend.takeMenuCueIds())audio.playOriginalMenuCue(cue);
        if(frontend.stage==FrontendStage::SaveSelect&&!validationMode&&!saveFilesShown){
            refreshSaveFiles();saveFilesShown=true;
        }
        if(frontend.stage!=FrontendStage::SaveSelect){
            saveFilesShown=false;browsedSaveSlot=-2;
            // Browsing opened a file only to show its car. Leaving without
            // choosing must not leave that file open, or play time would be
            // banked against a file the player never picked.
            if(browsingSaveFiles&&flushPendingDriverWrites()){browsingSaveFiles=false;useSaveSlot(-1);}
        }
        if(frontend.stage==FrontendStage::SaveSelect&&!validationMode&&
           browsedSaveSlot!=frontend.saveSelected&&flushPendingDriverWrites()){
            browsedSaveSlot=frontend.saveSelected;
            browsingSaveFiles=true;
            const auto& browsed=saveSlots.at(unsigned(frontend.saveSelected));
            if(browsed.used){
                // The parts and paint live in that file's own directory, so the
                // panel has to read from it rather than from whatever was open.
                useSaveSlot(frontend.saveSelected);
                frontend.car=int(browsed.car);frontend.make=originalCarMake(browsed.car);
                loadSelectedProfile();
            }else useSaveSlot(-1);
        }
        if(frontend.takeSaveFileChosen()){
            // Explicit Continue accepts the card once; save-list previews above
            // remain read-only.
            openSaveFile(frontend.saveSelected);
            if(frontend.stage==FrontendStage::SaveSelect)frontend.cancelSaveChoice();
            else frontend.advance(0); // Starts the next screen's own fade now, so no bright frame shows first.
        }
        if(const int slot=frontend.takeSaveDeleteRequested();slot>=0)deleteSaveFile(slot);
        // Inspection menus must not add to the driver's play-time stats.
        if(activeSaveSlot>=0&&!validationMode&&!inspectionVisit&&frontend.stage!=FrontendStage::SaveSelect){
            saveSlotSeconds+=dt;
            if(saveSlotSeconds>=30){
                const auto whole=std::uint64_t(saveSlotSeconds);
                if(saveSlots.addPlayTime(unsigned(activeSaveSlot),whole))saveSlotSeconds-=double(whole);
            }
        }
        const bool profileCommitted=frontend.takeDriverProfileCommit();
        const bool setupCompleted=frontend.takeDriverSetupCompleted();
        if((profileCommitted||setupCompleted)&&!validationMode&&!inspectionVisit){
            const auto car=unsigned(frontend.car);pendingProfiles.at(car)=frontend.battleProfile;
            pendingSetupCompletion[car]=pendingSetupCompletion[car]||setupCompleted;flushProfiles();
            if(setupCompleted&&activeSaveSlot>=0){
                const bool cardSaved=saveSlots.adopt(unsigned(activeSaveSlot),frontend.battleProfile);
                offerChallengers=cardSaved&&!pendingSetupCompletion[car]&&!fullTuneSelecting;
            }
        }
#if !defined(IDAS3_RIM_PREVIEW)
        if(!advanceGarage())return render(0);
#endif
        if(advanceStory())return render(0);
        // A returning driver can still have a per-car tuning package to choose.
        if(confirmedReturningCar&&(frontend.stage==FrontendStage::Mode||frontend.stage==FrontendStage::TuningCourse))
            offerChallengers=true;
        // The ordinary file/car/color/transmission/name/package owners have
        // completed. Enter upgrades here before Choose a Mode accepts input.
        if(fullTuneSelecting&&frontend.stage==FrontendStage::Title)fullTuneSelecting=false;
        if(fullTuneSelecting&&frontend.stage==FrontendStage::Mode){beginSelectedFullTune();return render(0);}
        for(const auto& event:frontend.takeAttractAudioEvents()){
            audio.attract(event.child,event.sourceFrame,event.finished);
            if(event.startAccepted)audio.playAttractStart();
        }
        for(const auto& command:frontend.takeSelectionMusicCommands())audio.selection(command);
        renderer.nearClip=1.f;renderer.farClip=5000;renderer.fitOriginalViewport=false;renderer.overrideClearColor=false;
        if(frontend.stage==FrontendStage::Car&&frontend.selectedColor()!=previousColor)audio.playMenuCue(OriginalMenuCue::Change);
        if(frontend.takeStartRequest()){
            courseIndex=Frontend::isImportedCourse(frontend.course)?3:frontend.course;automatic=frontend.automatic;reverse=frontend.reverse;wet=frontend.wet;night=frontend.night;
            // The rival's challenge comes before the load. Continuing to the
            // next opponent already played it, because that path runs through
            // the Legend owner; choosing the race from the menu did not.
            if(beginBuntaVisit(true))return renderBuntaVisit(0);
            if(beginPreRaceDialogue())return renderPreRaceDialogue(0);
            return enterRaceAfterPrompt();
        }
        const unsigned attract=frontend.stage==FrontendStage::Title?frontend.attractChild():~0u;
        const bool changed=attract!=lastAttractRendered;lastAttractRendered=attract;
        if(attract==7){
            if(!demoPresentation)demoPresentation=demoPreparation.get();
            if(changed&&!demoPresentation->upload(renderer))return false;
            texturesPending=true;menuTexturesLoaded=false;
            const auto cursor=frontend.demoCursor();const auto& frame=frontend.demoData().camera(cursor.frame);const auto& m=frame.world;
            const auto cameraOffset=demoPresentation->cameraOffset(cursor.frame);
            const Vec3 eye=Vec3{m[12],m[13],m[14]}+cameraOffset,look=eye-Vec3{m[8],m[9],m[10]};
            renderer.verticalFieldOfView=frame.verticalFovRadians();renderer.cameraUp={m[4],m[5],m[6]};renderer.projectionAspect=0;
            renderer.nearClip=.01f;renderer.farClip=10000;renderer.overrideClearColor=true;renderer.clearColor={0,0,0,1};
            renderer.screenFadeArgb=frontend.screenFadeArgb();
            const auto timeline=frontend.attractFrame()?frontend.attractFrame()-1:0;
            const auto& mesh=demoPresentation->mesh(frontend.demoData(),cursor,timeline);
            demoPresentation->bindLighting(renderer);
            const auto& actor=frontend.demoData().actor(cursor.frame,0);
            renderer.vehiclePosition={actor.f(0),actor.f(4),actor.f(8)};
            const auto heading=forward(wrapAngle(actor.f(28)+pi));const float pitch=-actor.f(24);
            renderer.vehicleForward=heading*std::cos(pitch)-Vec3{0,std::sin(pitch),0};
            return renderer.draw(mesh,eye,look,true,false,frontend.paint(renderer.width,renderer.height).data());
        }
        if(attract==12){
            if(!rankingPresentationLoaded){rankingPresentation.load(root);rankingPresentationLoaded=true;}
            const auto& playback=frontend.rankingState();const auto& mesh=rankingPresentation.mesh(playback);
            const auto revision=rankingPresentation.textureRevision();
            if(changed||revision!=rankingTexturesRevision){
                if(!renderer.loadTextures(rankingPresentation.groundTextures())||!renderer.loadTextures(rankingPresentation.carTextures(),true)||!renderer.loadTextures(rankingPresentation.plateTextures(),true)||!renderer.loadTextures(rankingPresentation.environmentTextures(),true))return false;
                rankingTexturesRevision=revision;
            }
            texturesPending=true;menuTexturesLoaded=false;
            const auto& rankingSource=rankingPresentation.paint(renderer.width,renderer.height,playback,frontend.rankingData());
            rankingOverlay=rankingSource;
            unityUiCopy(rankingOverlay.data(),rankingSource.data(),renderer.width,renderer.height);
            frontend.paintAttractPrompts(rankingOverlay,renderer.width,renderer.height);
            renderer.verticalFieldOfView=rankingPresentation.verticalFieldOfView;renderer.projectionAspect=rankingPresentation.aspect;
            renderer.cameraUp={0,1,0};renderer.nearClip=rankingPresentation.nearClip;renderer.farClip=rankingPresentation.farClip;
            renderer.fitOriginalViewport=true;renderer.overrideClearColor=true;renderer.clearColor={0,0,0,1};
            renderer.screenFadeArgb=frontend.screenFadeArgb();
            return renderer.draw(mesh,rankingPresentation.eye,rankingPresentation.target,false,false,rankingOverlay.data(),false,&rankingPresentation.lighting);
        }
        if(frontend.stage==FrontendStage::SaveSelect)return renderSaveSelect();
        const bool nameEntry=frontend.stage==FrontendStage::Name;
        const bool tuningCourseEntry=frontend.stage==FrontendStage::TuningCourse;
        const bool ordinaryDriverEntry=frontend.stage==FrontendStage::Garage||frontend.stage==FrontendStage::Car||frontend.stage==FrontendStage::Transmission||nameEntry;
        const bool garage=frontend.stage==FrontendStage::Garage;
        // Select a Car's own light stands behind the car. The garage uses the
        // shop's light, so the car does not change brightness on the way in.
        OriginalShowroomLighting previewLighting=showroomLighting;
        if(garage||frontend.garageTransmissionOpen()){const auto in=original::originalTuningPreviewIncomingLight();
            previewLighting.parameters={{-in[0],-in[1],-in[2]},{.7f,.7f,.7f},76.f/255.f,2.f};}
        const bool showCar=(garage&&frontend.garagePage!=Frontend::GaragePage::Menu)||frontend.stage==FrontendStage::Car||frontend.stage==FrontendStage::Transmission||nameEntry||tuningCourseEntry;
        if(showCar&&frontend.stage!=showroomStage){showroom.reset();menuClock.reset();namePaintFrame=~0u;tuningCoursePaintFrame=~0u;}
        const bool partsPage=garage&&(frontend.garagePage==Frontend::GaragePage::Parts||frontend.garagePage==Frontend::GaragePage::PartConfirm);
        // The shop turns the car to the part it offers. So does this page.
        if(partsPage&&!garagePartsShown)garagePartView={};
        garagePartsShown=partsPage;
        if(const auto* part=frontend.garageShownPart()){
            garagePartView.focus=garagePartFocus(*part);
        }else garagePartView.focus=11;
        if(showCar&&!nameEntry&&!tuningCourseEntry)menuClock.advance(dt,[&]{showroom.advanceTicks();if(partsPage)original::advanceOriginalTuningPreview(garagePartView);});
        showroomStage=frontend.stage;
        frontend.liveCarPreview=true;
        auto pose=nameEntry?frontend.nameEntryPresentation().showroomFrame(unsigned(frontend.car)):
            tuningCourseEntry?frontend.tuningCoursePresentation().showroomFrame(unsigned(frontend.car)):
            frontend.stage==FrontendStage::Transmission?showroom.transmissionFrame(unsigned(frontend.car)):showroom.frame(unsigned(frontend.car));
        if(garagePartsShown)pose.carYaw=float(garagePartView.angle&65535u)*(2.f*pi/65536.f);
        Mesh mesh;
        if(showCar){
            loadSelectedCar(!tuningCourseEntry);
            if(tuningCourseEntry)loadTuningCoursePreview();
            else if(ordinaryDriverEntry)loadDriverEntryPreview();
            if(!showroomDetailsLoaded){
                showroomShadow=NativeModel::load(root/"data/original_models/showroom/selcrs.idasmesh");
                showroomFsca=original::OriginalFscaTable::load(root/"data/original_physics/fsca_table.bin");
                showroomDetailsLoaded=true;
            }
            if(!menuTexturesLoaded){if(!renderer.loadTextures(originalTextures)||!renderer.loadTextures(numberPlate.textures,true)||
                ((tuningCourseEntry||ordinaryDriverEntry)&&!renderer.loadTextures(tuningCoursePreviewEnvironment,true)))return false;menuTexturesLoaded=true;texturesPending=true;}
            mesh.originalCar(showroomShadow,OriginalShowroomShadow::assembly(unsigned(frontend.car),pose.carYaw,showroomFsca),{0,0,0},0);
            auto& displayedCar=tuningCourseEntry?tuningCoursePreviewCar:ordinaryDriverEntry?driverEntryPreviewCar:carPresentation;
            const auto& displayedModel=tuningCourseEntry?tuningCoursePreviewModel:ordinaryDriverEntry?driverEntryPreviewModel:originalModel;
            const bool ordinaryCarFaces=true;
            mesh.originalCar(displayedModel,displayedCar.pose({},false,false),pose.carPosition,pose.carYaw,0.f,0.f,0,{},ordinaryCarFaces);
            mesh.originalCar(numberPlate.model,displayedCar.profilePlateAssembly(),pose.carPosition,pose.carYaw,0.f,0.f,std::uint32_t(originalTextures.size()),{},ordinaryCarFaces);
        }
        UiState state;state.menu=true;state.course=&course;state.car=&vehicle;state.race=&race;
        state.frontend=&frontend;state.musicName=audio.musicName();state.message=message;state.gamepad=input.connected;state.showControls=showControls;
        hud.resize(renderer.width,renderer.height);renderer.verticalFieldOfView=pose.verticalFieldOfView;renderer.cameraUp={0,1,0};renderer.projectionAspect=0;
        renderer.screenFadeArgb=frontend.screenFadeArgb();
        if(tuningCourseEntry){
            const auto& entry=frontend.tuningCourseState();const auto& presentation=frontend.tuningCoursePresentation();
            if(tuningCoursePaintWidth!=renderer.width||tuningCoursePaintHeight!=renderer.height||tuningCourseBackground.empty()){
                tuningCoursePaintWidth=renderer.width;tuningCoursePaintHeight=renderer.height;tuningCoursePaintFrame=~0u;
                tuningCourseBackground.assign(std::size_t(renderer.width)*renderer.height,0xff000000u);
                unityUiClear(tuningCourseBackground.data(),renderer.width,renderer.height,0xff000000u);
                presentation.paintBackground(tuningCourseBackground,renderer.width,renderer.height);
            }
            if(tuningCoursePaintFrame!=entry.frame492){
                tuningCourseLayers=presentation.overlays(640,480,entry,frontend.battleProfile.u(1176));
                tuningCoursePaintFrame=entry.frame492;
            }
            std::vector<OverlayPass> passes;passes.reserve(tuningCourseLayers.size());
            for(const auto& layer:tuningCourseLayers)passes.push_back({layer.pixels.data(),layer.additive,true});
            return renderer.draw(mesh,pose.eye,pose.target,false,false,menuBackgroundWithMargins(tuningCourseBackground),true,&showroomLighting,nullptr,passes);
        }
        if(nameEntry){
            const auto& state=frontend.nameEntryState();const auto& presentation=frontend.nameEntryPresentation();
            if(namePaintWidth!=renderer.width||namePaintHeight!=renderer.height||nameLayers[0].empty()){
                namePaintWidth=renderer.width;namePaintHeight=renderer.height;namePaintFrame=~0u;
                nameLayers[0].assign(std::size_t(renderer.width)*renderer.height,0xff000000u);
                unityUiClear(nameLayers[0].data(),renderer.width,renderer.height,0xff000000u);
                presentation.paintBackground(nameLayers[0],renderer.width,renderer.height);
            }
            if(namePaintFrame!=state.frame572){
                for(unsigned layer=1;layer<nameLayers.size();++layer){nameLayers[layer].assign(640*480,0);unityUiClear(nameLayers[layer].data(),640,480);}
                presentation.paintNameBacking(nameLayers[1],640,480);
                presentation.paintGlow(nameLayers[2],640,480,state);
                presentation.paint(nameLayers[3],640,480,state,state.sharedCountdown1176);
                presentation.paintCursor(nameLayers[4],640,480,state);
                presentation.paintLegacy(nameLayers[5],640,480,state);namePaintFrame=state.frame572;
            }
            const std::array<OverlayPass,5> layers{{{nameLayers[1].data(),false,true},{nameLayers[2].data(),true,true},
                {nameLayers[3].data(),false,true},{nameLayers[4].data(),true,true},{nameLayers[5].data(),false,true}}};
            return renderer.draw(mesh,pose.eye,pose.target,false,false,menuBackgroundWithMargins(nameLayers[0]),true,&showroomLighting,nullptr,layers);
        }
        if(garage&&(frontend.garagePage==Frontend::GaragePage::Confirm||frontend.garagePage==Frontend::GaragePage::PartConfirm)){
            const std::array<OverlayPass,1> question{{{frontend.paintGarageQuestion().data(),false,true}}};
            return renderer.draw(mesh,pose.eye,pose.target,false,false,hud.paint(state),true,&previewLighting,nullptr,question);
        }
        return renderer.draw(mesh,pose.eye,pose.target,false,false,hud.paint(state),showCar,showCar?&previewLighting:nullptr);
    }
    // One source owner update of the post-result Legend visit.
    void advanceLegendVisit(double dt){
        if(!paused)legendVisitClock.advance(dt,[&]{
            audio.tickLegendStream();
            original::OriginalLegendVisit::Input in;
            in.confirm=legendConfirmPending;in.previous=legendPreviousPending;in.next=legendNextPending;
            in.skip=legendSkipHeld;
            legendConfirmPending=legendPreviousPending=legendNextPending=false;
            originalSession.withSharedRandom([&](std::uint32_t& seed){in.viewHeld=talkViewHeld();legendVisit.advance(battleProfile,in,seed);});
            for(const auto& event:legendVisit.takeEvents()){
                audio.applyLegendStreamCommand(event);
                using C=original::OriginalLegendReturnCommand;
                // 141EC0 names the cue this scene plays: the rival's own theme
                // for the next-rival step, an after-race track for the result.
                if(event.command==C::MusicRequest)audio.beginOriginalMusicCue(event.a);
                else if(event.command==C::MusicFade)audio.fadeOriginalMusicCue();
                else if(event.command==C::Cue)audio.playOriginalMenuCue(event.a);
            }
            audio.tickResultMusic();
        });
    }
    bool renderLegendVisit(double dt){
        if(input.key(VK_RETURN)||input.button(XINPUT_GAMEPAD_A))legendConfirmPending=true;
        // The prompt this owner draws says "Steering SELECT", so the wheel and
        // the pad have to move the selection. Confirm already accepted the pad
        // while these two did not, which left a player on a controller able to
        // confirm the default and never reach NO or REFUSE. The stick is read
        // as a level rather than an edge because the owner's selection is a
        // plain set to 0 or 1, so repeating it changes nothing.
        const auto stick=input.connected?input.pad.Gamepad.sThumbLX:0;
        if(input.key(VK_LEFT)||input.key(VK_UP)||input.button(XINPUT_GAMEPAD_DPAD_LEFT)
            ||input.button(XINPUT_GAMEPAD_DPAD_UP)||stick<-16000)legendPreviousPending=true;
        if(input.key(VK_RIGHT)||input.key(VK_DOWN)||input.button(XINPUT_GAMEPAD_DPAD_RIGHT)
            ||input.button(XINPUT_GAMEPAD_DPAD_DOWN)||stick>16000)legendNextPending=true;
        // "PRESS THE START BUTTON TO SKIP" is what this owner draws; the same
        // button therefore skips here rather than pausing.
        // The next rival's talk opens within the same visit: a scene of its own.
        if(legendVisit.dialogueState().phase!=0)legendTalkOpen=true;
        else if(legendTalkOpen){legendTalkOpen=false;sceneSkip.begin();}
        legendSkipHeld=sceneSkip.held(dt,input.down[VK_ESCAPE]||(input.pad.Gamepad.wButtons&XINPUT_GAMEPAD_START)!=0);
        advanceLegendVisit(dt);
        // A course load hands straight back to the race the owner selected.
        if(legendVisit.finished()){finishLegendVisit();return render(0);}
        const bool conquered=legendVisit.courseClearRunning();
        const int canvasWidth=conquered?640:renderer.width,canvasHeight=conquered?480:renderer.height;
        legendVisitPixels.assign(std::size_t(canvasWidth)*canvasHeight,0xff000000u);
        unityUiClear(legendVisitPixels.data(),canvasWidth,canvasHeight,0xff000000u);
        legendVisit.paint(legendVisitPixels,canvasWidth,canvasHeight);
        renderer.nearClip=1.f;renderer.farClip=5000;renderer.fitOriginalViewport=false;
        renderer.overrideClearColor=true;renderer.clearColor={0,0,0,1};
        renderer.vehicleLights=false;renderer.opponentLights=false;renderer.courseLampPositions.clear();
        renderer.courseFog=nullptr;renderer.courseLighting=nullptr;
        renderer.playerLighting=nullptr;renderer.rivalLighting=nullptr;
        renderer.screenFadeArgb=legendVisit.courseClearRunning()
            ?legendVisit.courseClearFadeArgb():legendVisit.fadeArgb();
        renderer.verticalFieldOfView=1.f;renderer.projectionAspect=0;renderer.cameraUp={0,1,0};
        hud.resize(renderer.width,renderer.height);
        const Mesh empty;
        if(conquered){
            const std::array<OverlayPass,1> layers{{{legendVisitPixels.data(),false,true}}};
            return renderer.draw(empty,{0,0,0},{0,0,-1},false,false,menuMarginsOnly(paused?0:dt),false,nullptr,nullptr,layers);
        }
        return renderer.draw(empty,{0,0,0},{0,0,-1},false,false,menuBackgroundWithMargins(legendVisitPixels,paused?0:dt),false,nullptr);
    }
    bool renderEnding(double dt){
        // A press while the credits fade out would start that fade again; the last card then waits its own second.
        if(ending.timeline.phase==6)sceneSkip.begin();
        const bool held=sceneSkip.held(dt,input.down[VK_ESCAPE]||(input.pad.Gamepad.wButtons&XINPUT_GAMEPAD_START)!=0);
        // A held Start used to skip the final dialogue must not skip credits.
        if(!held)endingSkipArmed=true;
        if(held&&endingSkipArmed){endingSkipPending=true;endingSkipArmed=false;}
        advanceEnding(dt);
        if(!endingActive)return renderMenu(0);
        const bool driving=!ending.timeline.finalCard&&endingReplay.ready()&&hasOriginalScenery;
        constexpr int width=640,height=480;
        const auto clear=driving?0u:0xff000000u;
        legendVisitPixels.assign(width*height,clear);
        unityUiClear(legendVisitPixels.data(),width,height,clear);
        ending.paint(legendVisitPixels,width,height);
        renderer.nearClip=.1f;renderer.farClip=5000;renderer.fitOriginalViewport=true;renderer.sceneViewport={};
        renderer.overrideClearColor=true;renderer.clearColor={0,0,0,1};
        renderer.vehicleLights=false;renderer.opponentLights=false;renderer.courseLampPositions.clear();
        renderer.courseFog=nullptr;renderer.courseLighting=nullptr;
        renderer.playerLighting=nullptr;renderer.rivalLighting=nullptr;
        renderer.screenFadeArgb=std::uint32_t(ending.timeline.alpha)<<24;
        renderer.verticalFieldOfView=OriginalEndingCamera::fieldOfView();renderer.projectionAspect=4.f/3.f;renderer.cameraUp={0,1,0};
        Mesh mesh;Vec3 eye{},target{0,0,-1};
        if(driving){
            if(!endingTexturesLoaded){
                if(!renderer.loadTextures(originalCourseTextures)||!renderer.loadTextures(originalBackgroundTextures,true)||
                   !renderer.loadTextures(originalTextures,true)||!renderer.loadTextures(numberPlate.textures,true)||
                   (rivalVisible&&(!renderer.loadTextures(rivalTextures,true)||!renderer.loadTextures(rivalPlate.textures,true))))return false;
                endingProjectedHeadlightTextureBase=unsigned(originalCourseTextures.size()+originalBackgroundTextures.size()+
                    originalTextures.size()+numberPlate.textures.size()+
                    (rivalVisible?rivalTextures.size()+rivalPlate.textures.size():0));
                if(!renderer.loadTextures(projectedHeadlightTextures,true))return false;
                endingSmokeTextureBase=endingProjectedHeadlightTextureBase+unsigned(projectedHeadlightTextures.size());
                if(smokeTextures.size()==0)smokeTextures=NativeTextureBank::load(root/"data/original_assets/effects/smoke/textures.idastex");
                endingSmokePresentation.load(root,smokeTextures);
                if(!renderer.loadTextures(smokeTextures,true))return false;
                endingRainTextureBase=endingSmokeTextureBase+unsigned(smokeTextures.size());
                if(endingRain.active()&&!renderer.loadTextures(endingRain.textures,true))return false;
                endingSnowTextureBase=endingRainTextureBase;
                if(endingSnow.active()){
                    if(rainTextures.size()==0)rainTextures=NativeTextureBank::load(root/"data/original_assets/weather/rain/textures/textures.idastex");
                    if(rainTextures.size()!=11||rainTextures.at(0).width!=32||rainTextures.at(0).height!=32)
                        throw std::runtime_error("Invalid original snow texture bank");
                    if(!renderer.loadTextures(rainTextures,true))return false;
                }
                endingLampTrailTextureBase=endingRainTextureBase+unsigned(endingRain.active()?endingRain.textures.size():
                    endingSnow.active()?rainTextures.size():0);
                if(endingLampTrails.active()&&!renderer.loadTextures(endingLampTrails.textures(),true))return false;
                endingBackfireTextureBase=endingLampTrailTextureBase+unsigned(endingLampTrails.active()?endingLampTrails.textures().size():0);
                if(endingBackfire.active()&&!renderer.loadTextures(backfire.textures,true))return false;
                endingFlareTextureBase=endingBackfireTextureBase+unsigned(endingBackfire.active()?backfire.textures.size():0);
                if(endingFlare.active()&&!renderer.loadTextures(endingFlare.textures(),true))return false;
                endingLeafTextureBase=endingFlareTextureBase+unsigned(endingFlare.active()?endingFlare.textures().size():0);
                if(endingLeaves.active()&&!renderer.loadTextures(endingLeaves.textures(),true))return false;
                endingHeadlightGlareTextureBase=endingLeafTextureBase+unsigned(endingLeaves.active()?endingLeaves.textures().size():0);
                if(endingHeadlightGlare.active()&&!renderer.loadTextures(endingHeadlightGlare.textures(),true))return false;
                endingTexturesLoaded=true;texturesPending=true;menuTexturesLoaded=false;
            }
            const auto& frame=endingReplay.playbackFrame(ending.timeline.totalFrame?ending.timeline.totalFrame-1:0);
            eye=endingCamera.eye();target=endingCamera.target();
            const auto background=catalogScenery?courseScene.backgroundAssembly(eye):NativeAssembly{{originalAkinaBackgroundInstance(eye)}};
            mesh.originalBackground(originalBackgroundModel,background,unsigned(originalCourseTextures.size()));
            const int period=int(course.points.size()-1);
            const int index=(frame.pathIndex%period+period)%period;
            const auto sourceIndex=std::size_t(course.reversed?period-1-index:index);
            const auto& assembly=catalogScenery?courseScene.assemblyForPathIndex(sourceIndex):originalCourseSectors.at(akinaSectorForPathIndex(sourceIndex));
            const auto& insertions=courseInsertions.select(assembly,sourceIndex,
                originalCourseLightReference(course.points,frame.pathIndex),endingCourseAnimation,courseLightFsca);
            courseMeshCache.appendWithInsertions(mesh,originalCourseModel,assembly,insertions,true);
            for(auto&range:mesh.ranges)range.courseLighting=true;
            unsigned base=unsigned(originalCourseTextures.size()+originalBackgroundTextures.size());
            for(unsigned slot=0;slot<2;++slot){
                const auto& car=frame.cars[slot];auto& presentation=endingCars[slot];
                if(car.visible&&(slot==0||rivalVisible)){
                    const auto carRangeBegin=mesh.ranges.size();
                    presentation.restoreHeadlightState(car.headlights);
                    const auto& pose=presentation.pose(car.wheels,car.lights,car.braking);
                    mesh.originalCar(slot?rivalModel:originalModel,pose,car.body,car.yaw,car.pitch,car.roll,base,presentation.illuminatedChunks(),true);
                    const auto& plate=slot?rivalPlate:numberPlate;
                    mesh.originalCar(plate.model,slot?plate.assembly():presentation.profilePlateAssembly(),
                        car.body,car.yaw,car.pitch,car.roll,base+unsigned(slot?rivalTextures.size():originalTextures.size()),{},true);
                    for(auto i=carRangeBegin;i<mesh.ranges.size();++i)mesh.ranges[i].carLighting=slot+1;
                }
                base+=unsigned(slot?rivalTextures.size()+rivalPlate.textures.size():originalTextures.size()+numberPlate.textures.size());
            }
            if(courseLightFsca)endingLeaves.append(mesh,endingLeafTextureBase,*courseLightFsca);
            endingSmokePresentation.appendSystem(endingSmoke,mesh,eye,target,{0,1,0},
                OriginalEndingCamera::fieldOfView(),4.f/3.f,endingSmokeTextureBase,1,480.f);
            endingTireMarks.append(mesh,endingCamera);
            if(courseLightFsca)endingRain.append(mesh,endingRainTextureBase,*courseLightFsca);
            endingSnow.append(mesh,endingSnowTextureBase);
            endingBackfire.append(mesh,backfire,frame,endingBackfireTextureBase);
            endingFlare.append(mesh,endingFlareTextureBase);
            endingLampTrails.append(mesh,endingLampTrailTextureBase);
            appendEndingHeadlights(mesh,frame);
            endingHeadlightGlare.append(mesh,frame,{unsigned(frontend.car),unsigned(loadedRivalCar)},rivalVisible,
                endingCamera,endingHeadlightGlareTextureBase);
            const auto& player=frame.cars[0];
            renderer.vehiclePosition=player.body;renderer.vehicleForward=forward(player.yaw)*std::cos(player.pitch)-Vec3{0,std::sin(player.pitch),0};renderer.vehicleLights=player.lights;
            mesh.setRearBumper(playerCameraBounds.low.z,player.body,renderer.vehiclePosition,renderer.vehicleForward);
            renderer.opponentPosition=frame.cars[1].body;renderer.opponentForward=forward(frame.cars[1].yaw);renderer.opponentLights=frame.cars[1].visible&&frame.cars[1].lights;
            if(night&&frame.cars[1].visible&&!frame.cars[1].lights)
                mesh.unlitRivalDistance=length(frame.cars[1].body-frame.cars[0].body);
            if(catalogScenery)renderer.courseLampPositions.assign(courseScene.lampPositions().begin(),courseScene.lampPositions().end());
            renderer.courseFog=&raceFog;
            endingDrawLightSets=endingLightSets;
            if(endingDrawLightSets){
                endingBackfire.appendLights(*endingDrawLightSets,frame);
                renderer.courseLighting=&endingDrawLightSets->course;
                renderer.playerLighting=&endingDrawLightSets->player;
                renderer.rivalLighting=endingDrawLightSets->hasRival?&endingDrawLightSets->rival:nullptr;}
        }
        const std::array<OverlayPass,1> layers{{{legendVisitPixels.data(),false,true}}};
        return renderer.draw(mesh,eye,target,driving&&night,driving&&wet,menuMarginsOnly(paused?0:dt),false,nullptr,nullptr,layers);
    }
    void beginVsBanner(){
        vsActive=false;
        audio.useDrivingEngineForShowcase(false);
        if(storyRolling)return; // Already moving: no line-up.
        if(!vsBannerLoaded||(validationMode&&!storyRace())||!courseLightFsca)return;
        if(authorityRace&&authorityRace->setup().showcaseFrames==0)return;
        const auto condition=std::uint32_t(courseIndex)*2u+(reverse?1u:0u);
        if(condition>=18)return;
        const auto playerGrid=importedCourse?(multiplayer.active||battle?importedCourse->onlineSpawn(reverse,0):importedCourse->spawn(reverse)):original::originalStartPose(condition,(!multiplayer.active&&!battle)?1u:0u);
        const auto rivalGrid=importedCourse?(multiplayer.active||battle?importedCourse->onlineSpawn(reverse,1):playerGrid):original::originalStartPose(condition,1);
        std::array<float,3> midpoint{};
        for(unsigned axis=0;axis<3;++axis)midpoint[axis]=(playerGrid.position[axis]+rivalGrid.position[axis])*.5f;
        startShowcaseCamera.reset(midpoint,playerGrid.angles[1],unsigned(courseIndex),reverse,*courseLightFsca);
        OriginalVsBannerSetup setup;
        setup.course=std::uint32_t(courseIndex);
        setup.compactHeader=true;
        static constexpr unsigned directions[9][2]={{5,4},{5,4},{1,0},{1,0},{2,3},{1,6},{2,3},{2,3},{1,0}};
        setup.drawDirection=true;setup.direction=directions[courseIndex][reverse?1:0];
        if(importedCourse){const auto presentation=originalCoursePresentationCondition(importedCourse->id*2+unsigned(reverse));setup.customCourseName=importedCourse->name;setup.drawDirection=true;setup.direction=directions[presentation/2][presentation&1];}
        if(battle&&!bunta&&!storyRace()){
            const auto metadata=original::originalLegendStartMetadata(battleProfile.u(24));
            setup.drawDirection=true;setup.direction=metadata.direction;
            setup.race=metadata.race;setup.extra=metadata.extra;
        }
        // The cars are behind this, so the bank's full-screen chunk stays off.
        setup.drawBackdrop=false;
        setup.night=night;setup.wet=wet;setup.snow=courseIndex==8;
        setup.profile=frontend.battleProfile;setup.enemy=battle?battleProfile.u(24):0u;
        setup.showVersus=battle||multiplayer.active;
        setup.boostOff=multiplayer.active&&authorityRace&&!authorityRace->setup().boost;
        if(multiplayer.active){
            setup.localNameUtf8=multiplayer.localName;setup.opponentNameUtf8=multiplayer.remoteName;
            setup.showBattleRecords=true;
            for(unsigned side=0;side<2;++side){setup.battles[side]=multiplayer.records[side].battles;setup.wins[side]=multiplayer.records[side].wins;}
            // The shared source showcase frames grid0 on the left and grid1
            // on the right. Labels follow those cars on both clients.
            if(multiplayer.config.localSlot==1){
                std::swap(setup.localNameUtf8,setup.opponentNameUtf8);
                std::swap(setup.battles[0],setup.battles[1]);std::swap(setup.wins[0],setup.wins[1]);
            }
        }
        vsBanner.begin(setup);
        audio.useDrivingEngineForShowcase(originalHandling&&(!multiplayer.active||bool(authorityRace)));
        showcaseInput={};showcaseWheels=wheelPose;
        showcaseTransmission=presentedSession().vehicle().transmission;
        showcaseTransmissionGlobals={};
        vsSeconds=0;vsPhase=1;vsFrame=vsShot=0;vsActive=true;
        clock.reset();
    }
    bool advanceStartPresentationStep(bool drivingClockOwner){
        if(originalShowcaseUsesDrivingClock()){
            advanceOriginalCabinetButtons();cabinetStartEdge.accept(input.cabinetStartHeld);
        }
        if(!advanceShowcaseControls(driver()))return false;
        const auto sourceFrame=vsBanner.sourceTick();
        if(!externalShowcaseSound && original::originalAuraStartCue(sourceFrame,multiplayer.active&&!multiplayer.disconnected,
                multiplayerAura[0].style().visible,multiplayerAura[1].style().visible))
            audio.playRaceCue(4,5);
        vsBanner.tick();
        if(sourceFrame>=240u){
            //05FE6E processes auxiliaries before child dispatch. PreInit
            //creates its240-count child after that pass on the next update.
            originalRaceCountdownInitPending=originalShowcaseUsesDrivingClock();
            vsActive=false;vsPhase=0;vsSeconds=0;
            if(!drivingClockOwner)clock.reset();
            return true;
        }
        if(sourceFrame==120u){vsPhase=2;vsFrame=0;vsShot=1;startShowcaseCamera.selectShot(1);}
        ++vsFrame;
        startShowcaseCamera.advance();
        return true;
    }
    void advanceStartPresentation(double dt){
        // The original offline path advances once per source driving tick.
        // Imported/online presentation keeps its established60Hz contract.
        if(!vsActive||paused||dt<=0||originalShowcaseUsesDrivingClock())return;
        vsSeconds+=std::min(dt,.25);
        while(vsActive&&vsSeconds+1e-9>=1.0/60.0){
            vsSeconds-=1.0/60.0;
            if(!advanceStartPresentationStep(false)){vsSeconds=0;break;}
        }
    }
    bool advanceShowcaseControls(const DriverInput& d){
        if(!originalHandling||!presentedSession().ready())return true;
        if(multiplayer.active&&(multiplayer.waiting||multiplayer.disconnected))return false;
        if(authorityLink){
            // Both drivers' neutral inputs go through the same confirmed /
            // predicted timeline as racing. Never seed a shared car with an
            // unsynchronized local presentation copy at the countdown.
            simulateAuthority(d,true);
            if(authorityStalled)return false;
        }else if(!multiplayer.active){
            // The original race owner runs its solver during StandBy too.
            // Keep that same session (and audio instrument) through countdown.
            auto inputs=original::adaptOriginalHostInput(originalInput,
                {d.steer,d.throttle,d.brake,d.shiftDown,d.shiftUp,d.requestedGear,-1,d.originalThrottleAnalog,d.originalBrakeAnalog},d.automatic,false,0);
            //StandBy05B8A8 clears the constructor gate at OLD counter20,
            //before this outer solver. The source clock owns that counter;
            //render-only frames cannot shorten the first20 suppressed ticks.
            if(originalShowcaseUsesDrivingClock())
                inputs.suppressRawThrottle0C2F4BC8=vsBanner.sourceTick()<20?1u:0u;
            const auto effects=originalSession.tick(inputs);
            if(effects.invalidScalarDiagnostics)throw std::runtime_error("Showcase produced invalid physics");
            recordTimeAttackDrivingFrame(effects,d,false);
            projectOriginalPose(false);projectRivalPose(true);
            audio.requestOriginalTire(effects.vehicle.feedback);
            originalSession.finishSoundFrame([&](auto& seed){audio.finishSoundFrame(seed);});
        }
        if(authorityLink||!multiplayer.active){
            const auto& car=presentedSession().vehicle();
            showcaseTransmission=car.transmission;showcaseWheels=wheelPose;
            audio.setShowcaseEngine({std::max(car.transmission.tach1c,0.f),car.controls.throttle,0,true});
        }else{
        // Compatibility path for the retired pose-only protocol. It has no
        // shared input timeline and must not mutate a remote car's authority.
        const auto& parameters=presentedSession().parameters();
        const auto inputState=original::adaptOriginalHostInput(showcaseInput,{d.steer,d.throttle,d.brake,false,false,0,-1,d.originalThrottleAnalog,d.originalBrakeAnalog},d.automatic,false,0);
        const auto controls=conditionOriginalInputs(inputState.analog,inputState.calibration,{},parameters.inputConstants,0);
        // Original actor+3C uses this wheel angle. Keep tire rotation and the
        // actual race actor unchanged while the showcase holds both cars.
        showcaseWheels.steeringRadians=(controls.steering*std::bit_cast<float>(0x40490fdbu))*std::bit_cast<float>(0x3e70a3d7u);
        OriginalTransmissionDrive drive;drive.field080=.5f;
        showcaseTransmissionGlobals.throttle9898=controls.throttle;
        const auto sine=[](float value,void*){return original::originalSinF32(value);};
        stepOriginalTransmission(showcaseTransmission,drive,showcaseTransmissionGlobals,
            {0,d.automatic,false,1.f},parameters.transmission,parameters.profile,sine);
        // Contact completion feeds 142860 the tach output, not the faster
        // internal convergence value. Use the same rise/fall filter here.
        audio.setShowcaseEngine({std::max(showcaseTransmission.tach1c,0.f),controls.throttle,0,true});
        }
        carPresentation.advanceOriginalFrame(playerProjectedHeadlight.enabled());
        if(rivalVisible)rivalPresentation.advanceOriginalFrame(rivalProjectedHeadlight.enabled());
        if(!authorityLink)advanceProjectedHeadlights();
        return true;
    }
    // The challenge the rival makes before the race. Continuing to the next
    // opponent plays it because that path runs through the Legend owner, which
    // configures the same scene; choosing the race from the menu never did.
    //
    // The kind is that owner's own rule (original_legend_return.cpp): a rival
    // you have already beaten challenges you differently from one who has beaten
    // you, and one you have never met differently again. The record byte is the
    // profile's, read the way it reads it.
    void applyModeVisitEvents(const std::vector<original::OriginalLegendReturnEvent>& events){
        using C=original::OriginalLegendReturnCommand;
        for(const auto& event:events){
            if(event.command==C::SoundSet)modeVisitSoundSet=int(event.a);
            else if(event.command==C::MusicRequest)audio.beginOriginalMusicCue(event.a,true,modeVisitSoundSet);
            else if(event.command==C::MusicFade)audio.fadeOriginalMusicCue();
            else if(event.command==C::Cue)audio.playOriginalMenuCue(event.a);
        }
    }
    bool paintModeVisit(std::uint32_t fade,double dt,bool fullBackdrop=false){
        renderer.nearClip=1.f;renderer.farClip=5000;renderer.fitOriginalViewport=false;
        renderer.overrideClearColor=true;renderer.clearColor={0,0,0,1};
        renderer.vehicleLights=false;renderer.opponentLights=false;renderer.courseLampPositions.clear();
        renderer.courseFog=nullptr;renderer.courseLighting=nullptr;
        renderer.playerLighting=nullptr;renderer.rivalLighting=nullptr;
        renderer.screenFadeArgb=fade;renderer.verticalFieldOfView=1.f;
        renderer.projectionAspect=0;renderer.cameraUp={0,1,0};hud.resize(renderer.width,renderer.height);
        const Mesh empty;
        const auto* pixels=fullBackdrop?modeVisitPixels.data():menuBackgroundWithMargins(modeVisitPixels,dt);
        return renderer.draw(empty,{0,0,0},{0,0,-1},false,false,pixels,false,nullptr);
    }
    bool beginBuntaVisit(bool beforeRace){
        if(multiplayer.active||frontend.gameMode!=original::OriginalGameMode::BuntaChallenge)return false;
        if(!buntaVisit.loaded()){
            if(!original::OriginalBuntaVisit::available(root))throw std::runtime_error("Bunta dialogue assets are missing");
            buntaVisit.load(root);
        }
        if(beforeRace){
            frontend.endSelectionMusic();
            for(const auto& command:frontend.takeSelectionMusicCommands())audio.selection(command);
            battleProfile=frontend.battleProfile;
        }else audio.endResultMusic();
        originalSession.withSharedRandom([&](std::uint32_t& seed){buntaVisit.begin(battleProfile,{beforeRace,beforeRace?0u:battleResults.resultStatus,unsigned(frontend.car)},seed);});
        frontend.battleProfile=battleProfile;
        // Source win Init clamps the temporary level16 sentinel to15. Persist
        // after that Init so a completed course cannot reload at level16.
        if(!beforeRace)saveResultProfile();
        buntaVisitActive=true;paused=false;modeVisitClock.reset();sceneSkip.begin();
        applyModeVisitEvents(buntaVisit.takeEvents());
        return true;
    }
    bool renderBuntaVisit(double dt){
        const bool skip=sceneSkip.held(dt,input.down[VK_ESCAPE]||(input.pad.Gamepad.wButtons&XINPUT_GAMEPAD_START)!=0);
        modeVisitClock.advance(dt,[&]{
            originalSession.withSharedRandom([&](std::uint32_t& seed){buntaVisit.advance(battleProfile,{skip,talkViewHeld()},seed);});
            applyModeVisitEvents(buntaVisit.takeEvents());audio.tickResultMusic();
        });
        frontend.battleProfile=battleProfile;
        if(buntaVisit.finished()){
            const bool before=buntaVisit.beforeRace();buntaVisitActive=false;
            if(before)return enterRaceAfterPrompt();
            saveResultProfile();returnToCourseSelection();return renderMenu(0);
        }
        modeVisitPixels.assign(std::size_t(renderer.width)*renderer.height,0xff000000u);
        unityUiClear(modeVisitPixels.data(),renderer.width,renderer.height,0xff000000u);
        buntaVisit.paint(modeVisitPixels,renderer.width,renderer.height);
        return paintModeVisit(buntaVisit.fadeArgb(),dt);
    }
    original::OriginalTimeAttackVisit::Setup timeAttackVisitSetup()const{
        original::OriginalTimeAttackVisit::Setup setup;
        setup.condition=results.condition;setup.weather=unsigned(wet);setup.car=unsigned(frontend.car);
        setup.resultStatus=race.timeUp?2u:0u;setup.ticks6000=race.elapsed6000;
        setup.passwordSalt=battleProfile.u(1160); // source 0C31CE24, also used by Saved Data
        setup.recordFlags=results.recordFlags;setup.courseRankingQualified=timeAttackCourseRankingQualified;setup.oldBestTimes6000=results.bestTimes6000;
        for(unsigned i=0;i<5;++i)setup.nameGlyphs[i]=i<battleProfile.u(76)?std::uint8_t(battleProfile.u(44+4*i)):221;
        setup.manual=!automatic;setup.night=night;setup.suppressLecture=(battleProfile.u(1180)&0x20000u)!=0;
        setup.localRecords=boardForCurrentVisit();
        setup.trace=timeAttackTrace;
        setup.sourceAnalysisAvailable=timeAttackAnalysisPrepared;setup.analysis=timeAttackAnalysis;setup.telemetry=timeAttackSnapshot;
        setup.analysisInput=timeAttackAnalysisInput;
        if(importedCourse){setup.customCourseName=importedCourse->name;setup.customMaps=importedCourse->analysisMaps(timeAttackSnapshot,reverse);}
        return setup;
    }
    void prepareTimeAttackAnalysis(){
        if(timeAttackAnalysisPrepared||battle||multiplayer.active||(battleProfile.u(1180)&0x20000u))return;
        if(!timeAttackSnapshot.valid)return;
        if(originalHandling&&!importedCourse&&originalSession.ready()&&originalSession.usesRecordingProgress()
                &&!authorityRace&&!authorityLink&&!replayPlaybackActive&&race.phase==RacePhase::Finished){
            //07AB60 enters HLecture only after the race/close children.18B948
            //rewinds its histories, then18B1C2/18B1F0 consume the final live
            //published statistics, not a copy from the goal-crossing frame.
            const auto& sourceVehicle=originalSession.vehicle();
            timeAttackSnapshot=timeAttackTelemetry.snapshotForLecture(unsigned(courseIndex),sourceVehicle.drive,
                sourceVehicle.tail,originalSession.contactCompletion());
        }
        auto prior=original::originalPersonalTimeAttackRecord(battleProfile,
            original::originalRecordPartition(unsigned(courseIndex)*2u+unsigned(reverse),wet));
        if(importedCourse){prior.ticks6000=importedPreviousBest.ticks6000;prior.intermediate6000=importedPreviousBest.intermediate6000;
            timeAttackSnapshot.convertedEventCount=0;for(const auto& event:timeAttackSnapshot.wallEvents)if(event.magnitude>original::originalTimeAttackImpactThreshold(3))++timeAttackSnapshot.convertedEventCount;
        }
        auto& input=timeAttackAnalysisInput;
        input={};input.course=unsigned(courseIndex);input.car=unsigned(frontend.car);input.manual=!automatic;
        input.convertedEventCount=timeAttackSnapshot.convertedEventCount;
        input.acceleratorFraction=timeAttackSnapshot.acceleratorFraction;input.brakeFraction=timeAttackSnapshot.brakeFraction;
        input.maxSteeringDelta=timeAttackSnapshot.maxSteeringDelta;input.wallCount=timeAttackSnapshot.wallCount;
        input.ditchCount=timeAttackSnapshot.ditchCount;input.maxGearUsed=timeAttackSnapshot.maxGearUsed;
        auto analysisTimes=originalRace.state().times;
        if(importedCourse&&importedCourse->laps){
            // Imported coaching uses four sections. Keep actual circuit lap
            // crossings in the race owner, but adapt its section timestamps
            // to the original analysis routine's lap-time input fields.
            analysisTimes.lapCount=std::min(3u,analysisTimes.sectionCount);
            std::copy_n(analysisTimes.sectionTimes.begin(),analysisTimes.lapCount,analysisTimes.lapTimes.begin());
        }
        original::populateOriginalTimeAttackAnalysisTiming(input.course,analysisTimes,race.timeUp?2u:0u,
            prior.ticks6000,prior.intermediate6000,input);
        originalSession.withSharedRandom([&](auto& seed){timeAttackAnalysis=original::analyzeOriginalTimeAttack(input,seed);});
        timeAttackAnalysisPrepared=true;
    }
    bool registerTimeAttackPersonalResult(){
        if(timeAttackPersonalRegistered||multiplayer.active||battle||race.phase!=RacePhase::Finished||race.timeUp)return false;
        timeAttackPersonalRegistered=true;
        const auto& times=originalRace.state().times;
        if(importedCourse){
            if(importedPreviousBest.ticks6000&&race.elapsed6000>=importedPreviousBest.ticks6000)return false;
            TimeAttackEntry entry{results.condition,unsigned(wet),unsigned(frontend.car),race.elapsed6000};
            for(unsigned i=0;i<5;++i)entry.nameGlyphs[i]=std::uint8_t(battleProfile.u(44+i*4));entry.manual=!automatic;entry.night=night;
            std::copy_n(times.sectionTimes.begin(),3,entry.intermediate6000.begin());
            importedPersonalRecords.record(entry);
            personalRecordsDirty=true;
            if(!validationMode){fs::create_directories(importedPersonalPath.parent_path());if(!importedPersonalRecords.save(importedPersonalPath))status("Could not save Hakone personal record");}
            return true;
        }
        const auto count=std::min(times.sectionCount,3u);
        const bool changed=original::registerOriginalPersonalTimeAttackRecord(battleProfile,
            original::originalRecordPartition(unsigned(courseIndex)*2u+unsigned(reverse),wet),race.elapsed6000,unsigned(night),
            {times.sectionTimes.data(),count});
        if(changed){frontend.battleProfile=battleProfile;saveResultProfile();}
        return changed;
    }
    void prepareTimeAttackBackdrop(){
        using Stage=original::OriginalTimeAttackVisit::Stage;
        const auto stage=timeAttackVisit.stage();
        if(stage==timeAttackBackdropStage)return;
        if(stage==Stage::Ranking||stage==Stage::Continue||stage==Stage::Password){
            timeAttackRankingPreview=std::make_unique<original::OriginalTuningPreviewPresentation>();
            timeAttackRankingPreview->load(root,battleProfile,stage==Stage::Ranking||stage==Stage::Password,stage==Stage::Continue,stage==Stage::Password);
            timeAttackRankingTexturesLoaded=false;timeAttackBackdropStage=stage;
        }
    }
    bool beginTimeAttackVisit(bool lecture){
        if(multiplayer.active||battle)return false;
        if(!timeAttackVisit.loaded()){
            if(!original::OriginalTimeAttackVisit::available(root))throw std::runtime_error("Time Attack result assets are missing");
            timeAttackVisit.load(root);
        }
        // Ranking/Continue inherit the common result music. Stopping that
        // owner here would incorrectly replay WIN.bin on the next audio frame.
        if(lecture)audio.endResultMusic();
        if(lecture){prepareTimeAttackAnalysis();timeAttackVisit.beginLecture(timeAttackVisitSetup());}
        else {
            registerTimeAttackPersonalResult();timeAttackVisit.beginAfterResults(timeAttackVisitSetup());
            prepareTimeAttackBackdrop();
        }
        timeAttackVisitActive=true;paused=false;modeVisitClock.reset();
        resultConfirmPending=false;applyModeVisitEvents(timeAttackVisit.takeEvents());return true;
    }
    bool renderTimeAttackVisit(double dt){
        const auto stick=input.connected?input.pad.Gamepad.sThumbLX:0;
        original::OriginalTimeAttackVisit::Input choice{
            input.key(VK_RETURN)||input.button(XINPUT_GAMEPAD_A),
            input.key(VK_LEFT)||input.button(XINPUT_GAMEPAD_DPAD_LEFT)||stick<-16000,
            input.key(VK_RIGHT)||input.button(XINPUT_GAMEPAD_DPAD_RIGHT)||stick>16000,
            input.down[VK_ESCAPE]||(input.pad.Gamepad.wButtons&XINPUT_GAMEPAD_START)!=0,
            input.key('C')||input.button(XINPUT_GAMEPAD_Y)};
        modeVisitClock.advance(dt,[&]{
            if(timeAttackRankingPreview)timeAttackRankingPreview->consume({},battleProfile,*tuningTables,original::OriginalTuningChildKind::none);
            timeAttackVisit.advance(choice);choice.confirm=choice.nextMap=false;
            prepareTimeAttackBackdrop();
            applyModeVisitEvents(timeAttackVisit.takeEvents());audio.tickResultMusic();
        });
        if(timeAttackVisit.finished()){
            const auto route=timeAttackVisit.route();timeAttackVisitActive=false;
            if(route==original::OriginalTimeAttackVisit::Route::Points){timeAttackLectureDone=true;return render(0);}
            if(route==original::OriginalTimeAttackVisit::Route::Exit){beginSessionExit();return renderSessionExit(0);}
            returnToCourseSelection();
            return renderMenu(0);
        }
        const auto background=timeAttackRankingPreview?0u:0xff000000u;
        modeVisitPixels.assign(std::size_t(renderer.width)*renderer.height,background);
        unityUiClear(modeVisitPixels.data(),renderer.width,renderer.height,background);
        timeAttackVisit.paint(modeVisitPixels,renderer.width,renderer.height);
        if(timeAttackRankingPreview){
            if(!timeAttackRankingTexturesLoaded){
                if(!timeAttackRankingPreview->upload(renderer))return false;
                timeAttackRankingTexturesLoaded=true;texturesPending=true;menuTexturesLoaded=false;
            }
            renderer.screenFadeArgb=timeAttackVisit.fadeArgb();renderer.fitOriginalViewport=true;
            renderer.sceneViewport={0,0,640,480};
            renderer.overrideClearColor=true;renderer.clearColor={0,0,0,1};
            renderer.verticalFieldOfView=timeAttackRankingPreview->verticalFieldOfView;
            renderer.projectionAspect=timeAttackRankingPreview->aspect;renderer.cameraUp={0,1,0};
            renderer.nearClip=timeAttackRankingPreview->nearClip;renderer.farClip=timeAttackRankingPreview->farClip;
            renderer.vehicleLights=false;renderer.opponentLights=false;renderer.courseLampPositions.clear();
            renderer.courseFog=nullptr;renderer.courseLighting=nullptr;renderer.playerLighting=nullptr;renderer.rivalLighting=nullptr;
            return renderer.draw(timeAttackRankingPreview->mesh(),timeAttackRankingPreview->eye,timeAttackRankingPreview->target,
                false,false,modeVisitPixels.data(),false,&timeAttackRankingPreview->lighting);
        }
        return paintModeVisit(timeAttackVisit.fadeArgb(),dt,timeAttackVisit.stage()==original::OriginalTimeAttackVisit::Stage::Lecture);
    }
    void beginSessionExit(){
        saveResultProfile();
        sessionExit.begin(root,(battleProfile.u(1180)&3u)!=0);
        sessionExitClock.reset();paused=false;menu=false;resultConfirmPending=false;
        audio.endResultMusic();audio.resetRaceEffects();
    }
    bool renderSessionExit(double dt){
        bool confirm=input.key(VK_RETURN)||input.button(XINPUT_GAMEPAD_A);
        sessionExitClock.advance(dt,[&]{
            if(sessionExit.stage==original::OriginalSessionExit::Stage::SavingCard&&sessionExit.frame%60==0)flushProfiles();
            sessionExit.step(confirm,validationMode||!pendingProfiles.at(unsigned(frontend.car)));
            confirm=false;
        });
        if(!sessionExit.active()){
            returnToCourseSelection();frontend.stage=FrontendStage::Title;frontend.advance(0);input={};
            return renderMenu(0);
        }
        modeVisitPixels.assign(std::size_t(renderer.width)*renderer.height,0xff000000u);
        unityUiClear(modeVisitPixels.data(),renderer.width,renderer.height,0xff000000u);
        sessionExit.paint(modeVisitPixels,renderer.width,renderer.height);
        return paintModeVisit(0,dt,sessionExit.stage!=original::OriginalSessionExit::Stage::GameOver);
    }
    bool beginPreRaceDialogue(){
        preRaceDialogueActive=false;
        if(validationMode&&!preRaceDialogueSmoke)return false;
        // start() has not run yet, so battle/bunta/battleProfile still describe
        // the previous race. The frontend is what has been chosen.
        if(frontend.gameMode!=original::OriginalGameMode::LegendOfTheStreets)return false;
        const auto& profile=frontend.battleProfile;
        if(profile.u(0)!=0||profile.u(4)>8||profile.u(24)>30)return false;
        if(!preRaceDialogueLoaded){
            if(!original::OriginalRivalDialogScene::available(root))return false;
            preRaceDialogue.load(root);preRaceDialogueLoaded=true;
        }
        const unsigned enemy=profile.u(24);
        const unsigned record=profile.byte(116+enemy);
        const auto selected=original::originalBattleSelection(profile);
        original::OriginalRivalDialogSetup setup;
        setup.enemy=enemy;
        setup.kind=(record>>4)?14u:(record&15)?7u:0u;
        // start() takes the battle's own weather, not the menu toggles.
        setup.weather=selected.weather!=0?1u:0u;
        setup.playerCar=unsigned(frontend.car);
        setup.playerName=original::originalRivalDialogPlayerName(profile);
        originalSession.withSharedRandom([&](std::uint32_t& seed){preRaceDialogue.beginWithSharedRandom(profile,setup,seed);});
        // End the menu manager before the rival theme takes its bank slot.
        // The original next-rival owner requests the same enemy + 3 cue.
        frontend.endSelectionMusic();
        for(const auto& command:frontend.takeSelectionMusicCommands())audio.selection(command);
        audio.beginOriginalMusicCue(enemy+3);
        preRaceDialogueActive=true;sceneSkip.begin();
        preRaceDialogueClock.reset();
        return true;
    }
    // Holding VIEW CHANGE lets every rival's talk run seven times as fast.
    bool talkViewHeld()const{return active&&(input.down['C']||(input.pad.Gamepad.wButtons&XINPUT_GAMEPAD_Y)!=0);}
    void advancePreRaceDialogue(double dt,bool skip){
        if(!paused)preRaceDialogueClock.advance(dt,[&]{
            // 051EE0 applies held Start before child Main/Draw, closes this
            // intro on Ready, and hands off as soon as child flag8 is set.
            // A later catch-up tick must not draw the retired child again.
            if(preRaceDialogue.closed())return;
            if(skip)original::skipOriginalRivalDialog(preRaceDialogue.state());
            preRaceDialogue.state().viewHeld=talkViewHeld();
            originalSession.withSharedRandom([&](std::uint32_t& seed){preRaceDialogue.stepWithSharedRandom(frontend.battleProfile,seed);});
            if(preRaceDialogue.ready()){
                original::closeOriginalRivalDialog(preRaceDialogue.state());
                audio.fadeOriginalMusicCue();
            }
            audio.tickResultMusic();
        });
    }
    bool renderPreRaceDialogue(double dt){
        const bool skip=sceneSkip.held(dt,input.down[VK_ESCAPE]||(input.pad.Gamepad.wButtons&XINPUT_GAMEPAD_START)!=0);
        advancePreRaceDialogue(dt,skip);
        if(preRaceDialogue.closed()){preRaceDialogueActive=false;return enterRaceAfterPrompt();}
        preRaceDialoguePixels.assign(std::size_t(renderer.width)*renderer.height,0xff000000u);
        unityUiClear(preRaceDialoguePixels.data(),renderer.width,renderer.height,0xff000000u);
        preRaceDialogue.paint(preRaceDialoguePixels,renderer.width,renderer.height);
        renderer.nearClip=1.f;renderer.farClip=5000;renderer.fitOriginalViewport=false;
        renderer.overrideClearColor=true;renderer.clearColor={0,0,0,1};
        renderer.vehicleLights=false;renderer.opponentLights=false;renderer.courseLampPositions.clear();
        renderer.courseFog=nullptr;renderer.courseLighting=nullptr;
        renderer.playerLighting=nullptr;renderer.rivalLighting=nullptr;
        renderer.screenFadeArgb=preRaceDialogue.fadeArgb();
        renderer.verticalFieldOfView=1.f;renderer.projectionAspect=0;renderer.cameraUp={0,1,0};
        hud.resize(renderer.width,renderer.height);
        const Mesh empty;
        return renderer.draw(empty,{0,0,0},{0,0,-1},false,false,menuBackgroundWithMargins(preRaceDialoguePixels,paused?0:dt),false,nullptr);
    }
    // What a start request does once anything that precedes the race is done.
    bool enterRaceAfterPrompt(){
        // Reject expired cards, failed writes and inspection before preparing
        // a new resource owner. Cancellation/retry must not consume a choice.
        if(inspectionVisit){status("Finish or cancel Car Inspection before starting a race");return renderMenu(0);}
        loadSelectedProfile();
        if(!ensureSelectedCardAccepted())return renderMenu(0);
        const auto sourceArtwork=prepareOriginalRaceLoading();
        if(loadingScreen.loaded()&&(!validationMode||storyRace())){
            loadingActive=true;loadingStarted=false;loadingSeconds=0;
            if(sourceArtwork){
                // A partial optional artwork pool keeps a deterministic visual
                // fallback, without remapping the source choice or RNG state.
                if(!loadingScreen.beginArtwork(*sourceArtwork))loadingScreen.begin(0);
            }else loadingScreen.begin(loadingSequence++);
            return renderLoading(0);
        }
        start(false,true);
        return menu?renderMenu(0):render(0);
    }
    bool render(double dt,bool drawRearView=true){
        if(menu){carPresentation.raceReflections(false);rivalPresentation.raceReflections(false);}
        renderer.supplementalCourseLampLighting=false;
        if(sessionExit.active())return renderSessionExit(dt);
        if(loadingActive)return renderLoading(dt);
        if(storyVisitActive)return renderStoryVisit(dt);
        if(buntaVisitActive)return renderBuntaVisit(dt);
        if(timeAttackVisitActive)return renderTimeAttackVisit(dt);
        if(preRaceDialogueActive)return renderPreRaceDialogue(dt);
        if(endingActive)return renderEnding(dt);
        if(menu)return renderMenu(dt);
        if(legendVisitActive)return renderLegendVisit(dt);
        if(multiplayer.active&&onlineResult.page>=0){
            advanceOnlineResult(dt);
            if(onlineResult.page>0)return renderOnlineResult();
        }
        if(!replayPlaybackActive)advanceStartPresentation(dt);
        if(multiplayer.active){multiplayer.auraRanges={};multiplayer.auraSeconds+=std::clamp(dt,0.,.25);}
        // Auras belong to the car showcase. Clear both cars' submissions on
        // its final frame, before the countdown and normal driving begin.
        const bool showMultiplayerAura=multiplayer.active&&!multiplayer.disconnected&&vsActive;
        // The extra roads have no arcade finish step of their own: the story takes over when the banner is done.
        if(storyRace()&&importedCourse&&race.phase==RacePhase::Finished&&finishBannerDone)storyRaceDone=true;
        if(storyRaceDone&&!paused)return finishStoryRace();
        // Common result Init follows the final driving/sound update. Its
        // candidate selection consumes the same shared RNG at this boundary.
        if(pendingResultSetup&&finishBannerDone&&!paused&&
            (!originalOfflineFinishContext()||(offlineFinishParentStep>=3&&timeAttackLectureDone))){
            if(!battle&&!timeAttackLectureDone){
                // Keep the record's reading time and let the finish stream
                // complete before analysis replaces it with result music.
                // Only Start can bypass this; accelerator/confirm cannot.
                if(!timeSummaryDone&&!race.timeUp&&(results.recordFlags&OriginalResultsState::newRecord)){
                    timeSummaryClock.advance(dt,[&]{++timeSummaryTicks;});
                    if(finishAudioSkipped||(timeSummaryTicks>=180&&audio.raceMusicFinished()))timeSummaryDone=true;
                    resultConfirmPending=false;
                }else timeSummaryDone=true;
                if(timeSummaryDone&&beginTimeAttackVisit(true))return renderTimeAttackVisit(0);
            }
            if(battle||timeAttackLectureDone){beginResultVisit(*pendingResultSetup);pendingResultSetup.reset();}
        }
        // The arcade's 1 m cuts off the guardrail right beside the car, more so on a wide screen.
        renderer.nearClip=.1f;renderer.farClip=importedCourse?12000.f:5000.f;renderer.fitOriginalViewport=false;renderer.overrideClearColor=false;renderer.vehicleLights=true;lastAttractRendered=~0u;
        if(resultVisit.initialized&&!paused)battleResultsClock.advance(dt,[&]{
            if(garageLeaveTicks>=0){++garageLeaveTicks;return;}
            advanceResultVisit();++garageShopTicks;
        });
        if(garageLeaveTicks>=8){finishFullTune();return render(0);}
        if(resultVisit.initialized&&resultAnimationFrame.finished){
            if(fullTuneActive){
                saveResultProfile();beginResultVisit({0,battleProfile.u(72),false});garageShopTicks=0;
                if(resultVisit.tuning.kind==original::OriginalTuningChildKind::none)finishFullTune();
                return render(0);
            }
            if(bunta&&beginBuntaVisit(false))return renderBuntaVisit(0);
            if(!battle&&beginTimeAttackVisit(false))return renderTimeAttackVisit(0);
            if(beginLegendVisit())return renderLegendVisit(0);
            returnToCourseSelection();return renderMenu(0);
        }
        renderer.sceneViewport={};
        renderer.screenFadeArgb=resultVisit.initialized?resultAnimationFrame.fadeAlpha<<24:
            race.phase==RacePhase::Finished&&!finishBannerDone?(std::min(finishFadeTicks,15u)*255u/15u)<<24:0;
        // The shop fades in from the garage's fade out.
        if(resultVisit.initialized&&garageTuning!=original::OriginalGarageTuning::None&&garageShopTicks<8)
            renderer.screenFadeArgb=std::max(renderer.screenFadeArgb,((8u-garageShopTicks)*255u/8u)<<24);
        if(garageLeaveTicks>=0)renderer.screenFadeArgb=std::uint32_t(std::min(garageLeaveTicks+1,8)*255/8)<<24;
        if(multiplayer.active&&onlineResult.page==0)
            renderer.screenFadeArgb=onlineResult.finish.blank?0xff000000u:0u;
        if(originalOfflineFinishContext()&&offlineFinish.active()&&offlineFinishParentStep<3)
            renderer.screenFadeArgb=offlineFinish.blank?0xff000000u:0u;
        if(resultVisit.initialized){
            if(!tuningPreview)throw std::logic_error("Result owner has no car preview");
            if(!tuningTexturesLoaded||loadedTuningTextureRevision!=tuningPreview->textureRevision()){
                if(!tuningPreview->upload(renderer))return false;
                tuningTexturesLoaded=true;loadedTuningTextureRevision=tuningPreview->textureRevision();
                texturesPending=true;menuTexturesLoaded=false;
            }
            std::span<const std::uint32_t> overlay;
            if(resultAnimationFrame.showUpgradeChild&&tuningPresentation){
                tuningPixels.assign(std::size_t(renderer.width)*renderer.height,0u);
                unityUiClear(tuningPixels.data(),renderer.width,renderer.height);
                tuningPresentation->paintOverlay(tuningPixels,renderer.width,renderer.height,
                    resultVisit.child,*tuningTables,battleProfile.u(1176));
                overlay=tuningPixels;
            }
            hud.resize(renderer.width,renderer.height);
            renderer.verticalFieldOfView=tuningPreview->verticalFieldOfView;
            renderer.projectionAspect=tuningPreview->aspect;renderer.cameraUp={0,1,0};
            renderer.nearClip=tuningPreview->nearClip;renderer.farClip=tuningPreview->farClip;
            renderer.fitOriginalViewport=true;renderer.overrideClearColor=true;renderer.clearColor={0,0,0,1};
            renderer.vehicleLights=false;renderer.opponentLights=false;renderer.courseLampPositions.clear();
            if(garageTuning!=original::OriginalGarageTuning::None){
                if(garageRoomWidth!=renderer.width||garageRoomHeight!=renderer.height||garageRoom.empty()){
                    garageRoomWidth=renderer.width;garageRoomHeight=renderer.height;
                    frontend.paintGarageRoom(garageRoom,renderer.width,renderer.height);
                }
                const std::array<OverlayPass,1> front{{{hud.paintResult(battleResults,overlay,paused,showControls,managedPauseOverlay),false,false}}};
                return renderer.draw(tuningPreview->mesh(),tuningPreview->eye,tuningPreview->target,false,false,
                    menuBackgroundWithMargins(garageRoom,paused?0:dt),true,&tuningPreview->lighting,nullptr,front);
            }
            return renderer.draw(tuningPreview->mesh(),tuningPreview->eye,tuningPreview->target,false,false,
                hud.paintResult(battleResults,overlay,paused,showControls,managedPauseOverlay),false,&tuningPreview->lighting);
        }
        if(texturesPending){
            if(hasOriginalScenery){if(!renderer.loadTextures(originalCourseTextures))return false;if(!renderer.loadTextures(originalBackgroundTextures,true))return false;}
            if(!renderer.loadTextures(originalTextures,hasOriginalScenery)||!renderer.loadTextures(numberPlate.textures,true))return false;
            if(rivalVisible&&(!renderer.loadTextures(rivalTextures,true)||!renderer.loadTextures(rivalPlate.textures,true)))return false;
            crowTextureBase=(hasOriginalScenery?std::uint32_t(originalCourseTextures.size()+originalBackgroundTextures.size()):0u)+
                std::uint32_t(originalTextures.size()+numberPlate.textures.size())+
                (rivalVisible?std::uint32_t(rivalTextures.size()+rivalPlate.textures.size()):0u);
            if(courseCrows&&!renderer.loadTextures(courseCrows->textures,true))return false;
            projectedHeadlightTextureBase=crowTextureBase+(courseCrows?std::uint32_t(courseCrows->textures.size()):0u);
            if(originalHandling&&!renderer.loadTextures(projectedHeadlightTextures,true))return false;
            rainTextureBase=projectedHeadlightTextureBase+(originalHandling?std::uint32_t(projectedHeadlightTextures.size()):0u);
            if(wet||courseIndex==8){
                if(rainTextures.size()==0)rainTextures=NativeTextureBank::load(root/"data/original_assets/weather/rain/textures/textures.idastex");
                if(!renderer.loadTextures(rainTextures,true))return false;
                if(courseIndex!=8){
                    rainmarkTextureBase=rainTextureBase+std::uint32_t(rainTextures.size());
                    if(rainmarkTextures.size()==0)rainmarkTextures=NativeTextureBank::load(root/"data/original_assets/weather/rainmark/textures/textures.idastex");
                    if(!renderer.loadTextures(rainmarkTextures,true))return false;
                }
            }
            smokeTextureBase=rainTextureBase+((wet||courseIndex==8)?std::uint32_t(rainTextures.size()):0u)+((wet&&courseIndex!=8)?std::uint32_t(rainmarkTextures.size()):0u);
            if(smokeTextures.size()==0)smokeTextures=NativeTextureBank::load(root/"data/original_assets/effects/smoke/textures.idastex");
            if(!renderer.loadTextures(smokeTextures,true))return false;
            if(originalHandling&&!importedCourse)roadsideDust.load(root,smokeTextures);
            backfire.load(root);backfireTextureBase=smokeTextureBase+unsigned(smokeTextures.size());
            if(!renderer.loadTextures(backfire.textures,true))return false;
            environment.load(root);leafTextureBase=backfireTextureBase+unsigned(backfire.textures.size());
            if(!renderer.loadTextures(environment.leafTextures,true))return false;
            flareTextureBase=leafTextureBase+unsigned(environment.leafTextures.size());
            if(!renderer.loadTextures(environment.flareTextures,true))return false;
            headlightGlare.load(root);headlightGlareTextureBase=flareTextureBase+unsigned(environment.flareTextures.size());
            if(!renderer.loadTextures(headlightGlare.textures,true))return false;
            courseReflectionTextureBase=0xffffffffu;
            arcadeCarShadow.load(root);
            if(originalHandling&&(importedCourse?courseReflection.load(root,CourseReflection::likeness(int(importedCourse->id)),night,true):
                courseIndex>=0&&courseIndex<9&&courseReflection.load(root,unsigned(courseIndex),night))){
                courseReflectionTexture=NativeTextureBank::blank(CourseReflection::width,CourseReflection::height);
                if(!renderer.loadTextures(courseReflectionTexture,true))return false;
                courseReflectionTextureBase=headlightGlareTextureBase+unsigned(headlightGlare.textures.size());courseReflectionShown=0;
            }
            texturesPending=false;menuTexturesLoaded=false;
        }
        const float alpha=racePresentationAlpha();VehicleState drawCar=vehicle;drawCar.position=lerp(previous.position,vehicle.position,alpha);drawCar.yaw=lerpAngle(previous.yaw,vehicle.yaw,alpha);
        if(menu||paused||race.phase==RacePhase::Finished)drawCar=vehicle;
        if(importedCourse&&!replayPlaybackActive&&importedRoadPresentation.ready())
            drawCar.position=menu||paused||race.phase==RacePhase::Finished?importedRoadPresentation.position():lerp(previousImportedActor,importedRoadPresentation.position(),alpha);
        Vec3 target;
        float chaseFraction=0;
        bool liveNoseView=false;
        if(menu){
            const Vec3 desired=drawCar.position-forward(drawCar.yaw)*6.3f+right(drawCar.yaw)*7.2f+Vec3{0,3.1f,0};
            target=drawCar.position+Vec3{0,.72f,0};renderer.verticalFieldOfView=.95f;
            if(!cameraReady){camera=desired;cameraReady=true;}else camera=lerp(camera,desired,float(1-std::exp(-std::min(dt,.1)*9)));
        }else if(replayPlaybackActive){
            const auto heading=forward(drawCar.yaw);
            const auto center=drawCar.position+Vec3{0,1.0f,0};
            if(liveAttractPlayback){
                const auto pose=liveCamera.evaluate(battleMetrics.positionFraction(originalCoordinate),
                    replayLastTick,drawCar.position,drawCar.yaw,bodyPitch,bodyRoll,course,segment);
                camera=pose.eye;target=pose.target;renderer.cameraUp=pose.up;
                renderer.verticalFieldOfView=pose.fov;liveNoseView=pose.hideBody;
            }else if(replayCameraMode==1){
                const auto& frame=replayBumperFrame(drawCar);
                camera=frame.eye;target=frame.target;renderer.cameraUp=frame.up;
                renderer.verticalFieldOfView=frame.verticalFieldOfView;
            }
            else if(replayCameraMode==4){camera=replayFreeEye;target=replayFreeTarget;}
            else if(replayCameraMode==2){camera=center-heading*3.f+Vec3{0,24.f,0};target=center;}
            else if(replayCameraMode==3){camera=center-forward(drawCar.yaw+replayOrbit)*8.f+Vec3{0,3.f,0};target=center;}
            else{camera=center-heading*7.f+Vec3{0,2.f,0};target=center+heading*9.f;}
            if(!liveAttractPlayback&&replayCameraMode!=1){renderer.cameraUp={0,1,0};renderer.verticalFieldOfView=.95f;}
            renderer.projectionAspect=0;renderer.nearClip=.15f;
        }else if(originalHandling&&originalCamera.ready()){
            const float a=paused||race.phase==RacePhase::Finished?1.f:alpha;
            const bool chase=drivingView==OriginalDrivingView::Chase;
            const auto& prior=chase?previousCameraFrame:previousBumperFrame;
            const auto& current=chase?originalCamera.frame():bumperCamera.frame();
            chaseFraction=prior.chaseFraction+(current.chaseFraction-prior.chaseFraction)*a;
            camera=lerp(prior.eye,current.eye,a);
            const float turn=frontTurn.offset(a);
            target=interpolatedRaceCameraTarget(camera,prior,current,a,turn);
            renderer.cameraUp=rotateRaceCameraYaw(normalized(lerp(prior.up,current.up,a)),turn);
            renderer.verticalFieldOfView=prior.verticalFieldOfView+(current.verticalFieldOfView-prior.verticalFieldOfView)*a;
            // Preserve the original vertical FOV and follow transform while
            // matching the window aspect, so wider views reveal more road
            // instead of stretching cars and course geometry horizontally.
            renderer.projectionAspect=0;
        }else{
            const Vec3 heading=forward(drawCar.yaw),bumperEye=drawCar.position+Vec3{0,.98f,0}+heading;
            const auto chase=chaseCamera.update(drawCar.position,drawCar.yaw,paused?0:dt);
            const float blend=previousChaseBlend+(chaseBlend-previousChaseBlend)*alpha;
            chaseFraction=blend;
            camera=lerp(bumperEye,chase.eye,blend);target=lerp(bumperEye+heading,chase.target,blend);
            renderer.verticalFieldOfView=OriginalChaseCamera::sourceBumperFieldOfView+
                (ChaseCamera::verticalFieldOfView-OriginalChaseCamera::sourceBumperFieldOfView)*blend;
            renderer.cameraUp={0,1,0};renderer.projectionAspect=0;
        }
        if(storyScenicView())placeStoryCamera(camera,target,paused?1.f:alpha);
        if(vsActive){
            const auto& frame=startShowcaseCamera.frame();
            camera={frame.eye[0],frame.eye[1],frame.eye[2]};
            target={frame.target[0],frame.target[1],frame.target[2]};
            renderer.verticalFieldOfView=frame.verticalFieldOfView;
            renderer.cameraUp={frame.up[0],frame.up[1],frame.up[2]};renderer.projectionAspect=0;
            // Imported starts can be much steeper than the D3 showcase grids.
            // Keep the authored camera motion, but retain nearby road geometry
            // when the low shot is less than a metre above an uphill surface.
            if(importedCourse)renderer.nearClip=.1f;
        }
        // Local main-view lens adjustment, after the authored/dynamic camera
        // chooses its FOV. Keep 100% bit-identical and leave the independently
        // authored rear-view, showcase and menu projections untouched.
#if defined(IDAS3_RIM_PREVIEW)
        if(const char* wide=std::getenv("RIM_FOV"))cameraFovPercent=std::atoi(wide);
#endif
        const float authoredFieldOfView=renderer.verticalFieldOfView;
        if(!menu&&!vsActive&&!storyScenicView()&&!liveAttractPlayback&&cameraFovPercent!=100){
            const float authoredAperture=std::tan(renderer.verticalFieldOfView*.5f);
            renderer.verticalFieldOfView=std::clamp(2.f*std::atan(authoredAperture*
                (float(cameraFovPercent)/100.f)),pi/6.f,2.f*pi/3.f);
            // Widen the view without growing its near rectangle into the road.
            renderer.nearClip*=std::min(1.f,authoredAperture/std::tan(renderer.verticalFieldOfView*.5f));
        }
        const float poseAlpha=menu||paused||race.phase==RacePhase::Finished?1.f:alpha;
        const auto bodyAngles=interpolateCarBodyAngles({previousPitch,previousRoll},{bodyPitch,bodyRoll},poseAlpha);
        const float drawPitch=bodyAngles.pitch,drawRoll=bodyAngles.roll;
        const Vec3 bodyPosition=originalHandling?lerp(previousPlayerBodyWorld,playerBodyWorld,poseAlpha):drawCar.position+Vec3{0,originalCarRideHeight(unsigned(frontend.car)),0};
        const float aspect=renderer.projectionAspect>0?renderer.projectionAspect:float(renderer.width)/std::max(1,renderer.height);
        presentedCarPose={bodyPosition.x,bodyPosition.y,bodyPosition.z,drawCar.yaw,drawPitch,drawRoll};
        bool drawPlayerBody=menu||vsActive||storyScenicView()||(replayPlaybackActive&&replayCameraMode!=1&&!liveNoseView);
        if(liveAttractPlayback&&!liveNoseView)
            playerCameraBounds.protect(camera,target,renderer.nearClip,renderer.verticalFieldOfView,aspect,
                bodyPosition,drawCar.yaw,drawPitch,drawRoll);
        if(!menu&&!vsActive&&!storyScenicView()&&!replayPlaybackActive&&chaseFraction>.0001f){
            drawPlayerBody=true;
            if(chaseFraction<.9999f){
                Vec3 safeEye=camera,safeTarget=target;
                float safeNear=renderer.nearClip;
                playerCameraBounds.protect(safeEye,safeTarget,safeNear,renderer.verticalFieldOfView,aspect,
                    bodyPosition,drawCar.yaw,drawPitch,drawRoll);
                // Ease from the cabinet bumper eye to the exterior of the roof.
                // During the short lift the eye can still be inside the shell.
                const float t=std::min(chaseFraction/.14f,1.f);
                const float mix=t*t*(3.f-2.f*t);
                drawPlayerBody=t>=1.f||length(safeEye-camera)<.001f;
                camera=lerp(camera,safeEye,mix);
                target=lerp(target,safeTarget,mix);
                renderer.nearClip+=(safeNear-renderer.nearClip)*mix;
            }
        }
        const auto rivalBodyAtFrame=lerp(previousRivalBodyWorld,rivalBodyWorld,poseAlpha);
        const auto rivalYawAtFrame=lerpAngle(previousRival.yaw,rivalVehicle.yaw,poseAlpha);
        const auto rivalAnglesAtFrame=interpolateCarBodyAngles({previousRivalPitch,previousRivalRoll},{rivalPitch,rivalRoll},poseAlpha);
        const bool protectDrivingCamera=rivalVisible&&!menu&&!vsActive&&!storyScenicView()&&(!replayPlaybackActive||replayCameraMode<=1);
        if(protectDrivingCamera||(liveAttractPlayback&&rivalVisible)){
            rivalCameraBounds.protect(camera,target,renderer.nearClip,renderer.verticalFieldOfView,aspect,
                rivalBodyAtFrame,rivalYawAtFrame,rivalAnglesAtFrame.pitch,rivalAnglesAtFrame.roll);
        }
        auto& mesh=raceMesh;mesh.vertices.clear();mesh.ranges.clear();mesh.vertices.reserve(140000);
        mesh.unlitRivalDistance=0;
        static const bool copyCourseBaseline=std::getenv("IDAS3_COPY_COURSE_BASELINE")!=nullptr;
        mesh.borrowCachedGeometry=renderer.sceneCapture()!=nullptr&&!copyCourseBaseline;
        if(originalHandling){
            const bool liveBeam=!replayPlaybackActive&&!vsActive&&!menu&&race.phase==RacePhase::Running;
            appendProjectedHeadlights(mesh,liveBeam?poseAlpha:1.f);
        }
        const auto courseRangeBegin=mesh.ranges.size();
        if(hasOriginalScenery){
            NativeAssembly background;if(catalogScenery)background=courseScene.backgroundAssembly(camera);else background.instances.push_back(originalAkinaBackgroundInstance(camera));
            mesh.originalBackground(originalBackgroundModel,background,std::uint32_t(originalCourseTextures.size()));
        }
        float sceneryAt=menu?trackStart:progress;
        if(!menu&&replayPlaybackActive&&replayCameraMode==4)
            sceneryAt=liveAttractPlayback?liveCamera.sceneryDistance(course,camera):course.project(camera).sample.distance;
#if defined(IDAS3_RIM_PREVIEW)
        if(const char* place=std::getenv("RIM_AT")){float share=0,up=1.2f,turn=0,step=0;std::istringstream(place)>>share>>up>>turn>>step;turn*=pi/180;rimAt=share*course.length+step*float(race.ticks);if(const char* hop=std::getenv("RIM_HOP"))rimAt=std::fmod(share*course.length+float(std::atof(hop))*float(race.ticks/4),course.length*.98f)+.004f*float(race.ticks%4);const auto here=course.sample(rimAt);
            camera=here.center+Vec3{0,up,0};const auto way=normalized(here.tangent);target=camera+Vec3{way.x*std::cos(turn)+way.z*std::sin(turn),way.y,way.z*std::cos(turn)-way.x*std::sin(turn)}*60.f;renderer.verticalFieldOfView=ChaseCamera::verticalFieldOfView;renderer.cameraUp={0,1,0};
            if(const char* wide=std::getenv("RIM_FOV")){const float was=std::tan(renderer.verticalFieldOfView*.5f);renderer.verticalFieldOfView=std::clamp(2.f*std::atan(was*float(std::atoi(wide))/100.f),pi/6.f,2.f*pi/3.f);renderer.nearClip=.1f*was/std::tan(renderer.verticalFieldOfView*.5f);}}
#endif
        scenery(mesh,sceneryAt);
        if(courseCrows)mesh.originalCar(courseCrows->model,courseCrows->assembly(),{0,0,0},0,crowTextureBase);
        if(hasOriginalScenery)for(auto i=courseRangeBegin;i<mesh.ranges.size();++i)mesh.ranges[i].courseLighting=true;
        std::array<DrivingEffects::Car,2> effectCars{};
        if(originalHandling&&!menu&&presentedSession().ready()){
            const auto bind=[&](unsigned slot,const VehicleState& state,Vec3 position,float yaw,const CarPresentation& presentation){
                auto& car=effectCars[slot];car.position=position;car.yaw=yaw;car.visible=true;
                car.speed=std::abs(state.speed);car.slip=state.slip;car.grounded=true;
                const auto origins=presentation.wheelOrigins();
                original::OriginalTriangleSearchTrace trace;original::OriginalSurfaceScratch scratch;
                for(unsigned i=0;i<4;++i){
                    const auto p=position+right(yaw)*origins[i].x+forward(yaw)*origins[i].z;
                    auto& q=effectRoadQueries[slot][i];
                    q.setf(32,p.x);q.setf(36,p.y);q.setf(40,p.z);
                    if(!original::queryOriginalCollisionSurface(presentedSession().collision(),q,trace,scratch)||q.f(4)<.2f||std::abs(q.f(16)-p.y)>1.25f){car.grounded=false;break;}
                    car.points[i]={q.f(12),q.f(16),q.f(20)};car.normals[i]=normalized(Vec3{q.f(0),q.f(4),q.f(8)});
                }
                // Remote/replay records carry pose, not the local slip scalar.
                // Estimate lateral travel from their actual displayed movement.
                if(slot==1||replayPlaybackActive){const auto old=slot?previousRival.position:previous.position;
                    const auto motion=state.position-old;
                    if(length(motion)>.015f){car.slip=2.f/pi*std::asin(std::clamp(std::abs(dot(normalized(motion),right(yaw))),0.f,1.f));car.speed=length(motion)*60.f;}
                }
                // The arcade draws your own car, and with it its shadow, only in
                // the outside view. From the driver's seat it would lie in front.
                if(car.grounded&&!validationHideDrivingEffects&&(slot||drawPlayerBody)){CarShadowFootprint shadow;shadow.roadPoints=car.points;
                    shadow.widthScale=1.35f;shadow.lengthScale=1.65f;shadow.opacity=.48f;shadow.surfaceLift=.012f;
                    float ground=0;for(auto p:car.points)ground+=p.y*.25f;shadow.separation=std::max(0.f,position.y-ground);
                    // 19B1E0: away from the sun on a dry day, otherwise straight down.
                    Vec3 light{0,-1,0};
                    if(!wet&&!night&&raceLighting)for(unsigned i=0;i<raceLighting->count;++i){const auto& l=raceLighting->lights[i];
                        if(l.kind==original::OriginalCourseLightKind::Parallel&&l.sourceSlot==0){light={l.incomingDirection[0],l.incomingDirection[1],l.incomingDirection[2]};break;}}
                    // An added track has its own sun; raceLighting is its donor's.
                    if(!wet&&!night&&importedCourse){
                        const auto& path=importedCourse->center;int point=0;float best=1e30f;
                        for(std::size_t i=0;i<path.size();i+=8){const float x=path[i][0]-position.x,y=path[i][1]-position.y,z=path[i][2]-position.z,d=x*x+y*y+z*z;if(d<best){best=d;point=int(i);}}
                        importedRoadSurface.light(point,reverse,importedCourse->id>=16,light);}
                    auto probe=effectRoadQueries[slot][0];
                    if(importedCourse&&!importedRoadSurface.empty())drawnRoad[slot].gather(importedRoadSurface,position);else drawnRoad[slot].gather(mesh,position);drawnRoad[slot].focus(position,7);
                    const auto road=[&](Vec3 p,float& height){
                        if(drawnRoad[slot].height(p,.5f,.45f,height))return;
                        probe.setf(32,p.x);probe.setf(36,p.y);probe.setf(40,p.z);
                        if(original::queryOriginalCollisionSurface(presentedSession().collision(),probe,trace,scratch)&&probe.f(4)>.2f&&std::abs(probe.f(16)-p.y)<.6f)height=probe.f(16);
                    };
                    if(!arcadeCarShadow.append(mesh,slot?unsigned(loadedRivalCar):unsigned(frontend.car),slot?rivalBodyAtFrame:bodyPosition,yaw,
                            slot?rivalAnglesAtFrame.pitch:drawPitch,slot?rivalAnglesAtFrame.roll:drawRoll,light,car.points,origins,slot?3u:1u,road)&&!arcadeCarShadow.loaded())
                        appendCarContactShadow(mesh,shadow);}
                if(car.grounded){float ground=0;for(auto p:car.points)ground+=p.y*.25f;car.grounded=std::abs(position.y-ground)<.3f;}
            };
            bind(0,vehicle,drawCar.position,drawCar.yaw,carPresentation);
            if(rivalVisible)bind(1,rivalVehicle,lerp(previousRival.position,rivalVehicle.position,poseAlpha),lerpAngle(previousRival.yaw,rivalVehicle.yaw,poseAlpha),rivalPresentation);
        }
        const auto carTextureBase=hasOriginalScenery?std::uint32_t(originalCourseTextures.size()+originalBackgroundTextures.size()):0u;
        CarWheelPose drawWheels;
        if(originalHandling&&!menu){
            drawWheels=interpolateCarWheels(previousWheelPose,wheelPose,poseAlpha);
        }else if(!menu){drawWheels.steeringRadians=vehicle.steering*.3f;for(auto& rotation:drawWheels.rotationRadians)rotation=std::fmod(vehicle.travel/.3f,2*pi);}
        if(vsActive)drawWheels=showcaseWheels;
        // 062FB0: the first extra layer is drawn on dry roads, on both cars. In
        // the rain only your own car has it, and only in Tsuchisaka's tunnel.
        // The course owner paints its picture; without the disc's strips the
        // cars keep their plain paint.
        const bool reflectionsReady=courseReflectionTextureBase!=0xffffffffu&&!menu;
        bool tunnelReflection=false;
        if(wet&&courseIndex==7)for(const auto& q:effectRoadQueries[0]){const auto kind=q.u(28)&15u;tunnelReflection|=kind==6||kind==7;}
        const auto showReflection=[&](std::size_t from,const CarPresentation& presentation,const NativeModel& model,std::uint32_t base){
            const auto texture=presentation.raceReflectionTexture(model);if(!texture)return;
            for(auto i=from;i<mesh.ranges.size();++i)if(mesh.ranges[i].texture==*texture+base){
                auto& range=mesh.ranges[i];range.texture=courseReflectionTextureBase;
                // Paint and windows add the picture; the mirrors' glass shows it as it is, so by night it goes back to the disc's darkness.
                if(night&&!range.borrowedVertices&&(range.tsp>>26&7)!=1)for(auto v=range.first;v<range.first+range.count;++v){auto& c=mesh.vertices[v].color;c.r*=.3f;c.g*=.28f;c.b*=.33f;}
            }
        };
        carPresentation.raceReflections(reflectionsReady&&(!rainNow()||tunnelReflection));
#if defined(IDAS3_RIM_PREVIEW)
        if(std::getenv("REFLECT_OFF"))carPresentation.raceReflections(false);
#endif
        // A replay's recording has no disc heat.
        const bool discGlow=originalHandling&&!menu&&!replayPlaybackActive&&presentedSession().ready();
        const auto& carAssembly=carPresentation.pose(drawWheels,replayPlaybackActive?replayLights:originalHandling&&!menu?playerProjectedHeadlight.enabled():night,!menu&&vehicle.brake>.05f);
        if(drawPlayerBody){
#if defined(IDAS3_RIM_PREVIEW)
        if(std::getenv("RIM_FORCE")){camera=bodyPosition+Vec3{std::cos(drawCar.yaw)*3.f+std::sin(drawCar.yaw)*1.2f,.7f,-std::sin(drawCar.yaw)*3.f+std::cos(drawCar.yaw)*1.2f};target=bodyPosition+Vec3{0,.4f,0};}
#endif
        const auto playerRangeBegin=mesh.ranges.size();
        mesh.originalCar(originalModel,carAssembly,bodyPosition,drawCar.yaw,
            drawPitch,drawRoll,carTextureBase,carPresentation.illuminatedChunks(),true);
        if(reflectionsReady)showReflection(playerRangeBegin,carPresentation,originalModel,carTextureBase);
        if(discGlow)carPresentation.appendDiscGlow(mesh,originalModel,drawWheels,presentedSession().publishedActors().player0C8FF388[39],
            bodyPosition,drawCar.yaw,drawPitch,drawRoll,carTextureBase);
        mesh.originalCar(numberPlate.model,carPresentation.profilePlateAssembly(),bodyPosition,drawCar.yaw,
            drawPitch,drawRoll,carTextureBase+std::uint32_t(originalTextures.size()),{},true);
        if(originalHandling&&!menu)for(auto i=playerRangeBegin;i<mesh.ranges.size();++i)mesh.ranges[i].carLighting=1;
        if(showMultiplayerAura && !(externalShowcaseMask&1u)){
            auto& aura=multiplayerAura[0];
            aura.update(std::uint32_t(std::fmod(multiplayer.auraSeconds*60.,4294967296.)),unsigned(frontend.car),drawCar.position,camera);
            if(aura.visible()){const auto begin=mesh.ranges.size();mesh.originalCar(aura.model(),aura.assembly(),{0,0,0},0);multiplayer.auraRanges[0]=std::uint32_t(mesh.ranges.size()-begin);}
        }
        // The source rear camera sits inside the local car. Its body, plate
        // and aura belong only to the primary view; the peer remains visible
        // in both views. This also keeps chase-view mirrors clear.
        for(auto i=playerRangeBegin;i<mesh.ranges.size();++i)mesh.ranges[i].viewMask=1;
        }
        if(rivalVisible){
            const auto position=lerp(previousRival.position,rivalVehicle.position,poseAlpha);
            const auto yaw=rivalYawAtFrame,pitch=rivalAnglesAtFrame.pitch,roll=rivalAnglesAtFrame.roll;
            const auto wheels=interpolateCarWheels(previousRivalWheels,rivalWheels,poseAlpha);
            const auto base=carTextureBase+std::uint32_t(originalTextures.size()+numberPlate.textures.size());
            const auto body=rivalBodyAtFrame;
            // 034ADC..034B24 copies the original published actor+92 bit0
            // into ACar+80. The rival solver already produces this signal.
            const bool braking=replayPlaybackActive?rivalVehicle.brake>.05f:(renderedRivalActor()[92/4]&1)!=0;
            rivalPresentation.raceReflections(reflectionsReady&&!rainNow());
            const bool rivalLights=replayPlaybackActive?replayRivalLights:originalHandling?rivalProjectedHeadlight.enabled():night;
            if(night&&!rivalLights)mesh.unlitRivalDistance=length(body-bodyPosition);
            const auto& assembly=rivalPresentation.pose(wheels,rivalLights,braking);
            const auto rivalRangeBegin=mesh.ranges.size();
            mesh.originalCar(rivalModel,assembly,body,yaw,pitch,roll,base,rivalPresentation.illuminatedChunks(),true);
            if(reflectionsReady)showReflection(rivalRangeBegin,rivalPresentation,rivalModel,base);
            if(discGlow)rivalPresentation.appendDiscGlow(mesh,rivalModel,wheels,authorityRace?
                authorityRace->car(1-multiplayer.config.localSlot).publishedActors().player0C8FF388[39]:renderedRivalActor()[39],body,yaw,pitch,roll,base);
            mesh.originalCar(rivalPlate.model,(multiplayer.active||(replayPlaybackActive&&loadedRivalEnemy==-2))?rivalPresentation.profilePlateAssembly():rivalPlate.assembly(),body,yaw,pitch,roll,base+std::uint32_t(rivalTextures.size()),{},true);
            if(originalHandling)for(auto i=rivalRangeBegin;i<mesh.ranges.size();++i)mesh.ranges[i].carLighting=2;
            if((authorityRace||replayPlaybackActive)&&!menu&&!validationHideDrivingEffects)
                backfire.append(mesh,replayPlaybackActive?replayBackfireFrames[1]:remoteBackfireFrame(),original::originalPlayerAppearanceConfig(replayPlaybackActive?replayRivalProfile:multiplayer.remoteProfile),
                    body,yaw,pitch,roll,backfireTextureBase,3);
            presentedRivalPose={body.x,body.y,body.z,yaw,pitch,roll};
            if(showMultiplayerAura && !(externalShowcaseMask&2u)){
                auto& aura=multiplayerAura[1];
                aura.update(std::uint32_t(std::fmod(multiplayer.auraSeconds*60.,4294967296.)),multiplayer.config.remoteCar,position,camera);
                if(aura.visible()){const auto begin=mesh.ranges.size();mesh.originalCar(aura.model(),aura.assembly(),{0,0,0},0);multiplayer.auraRanges[1]=std::uint32_t(mesh.ranges.size()-begin);}
            }
        }
        // The host draws the personal-best ghost independently of collision and AI.
        if(roadsideDust.loaded())for(unsigned car=0;car<2;++car)
            effectCars[car].smokeSuppressed=roadsideDust.system().suppressedTireSmoke()[car];
        if(sourceCarSmokeDisplayed())for(auto& car:effectCars)car.smokeSuppressed.fill(true);
        // 0610C0 owns the marks of a live race; replays carry no contact strengths.
        const bool arcadeMarks=sourceCarSmokeActive();
        drivingEffects.advance(dt,originalHandling&&!menu&&!rainNow()&&courseIndex!=8&&!arcadeMarks,paused&&!multiplayer.active,effectCars);
        if(!validationHideDrivingEffects)drivingEffects.append(mesh,camera,target,smokeTextureBase+4,night);
        if(!validationHideDrivingEffects&&arcadeMarks)arcadeSkidMarks.append(mesh,camera,target,renderer.verticalFieldOfView,aspect);
        std::array<std::array<unsigned,4>,2> leafSurfaces{};
        for(unsigned c=0;c<2;++c)for(unsigned i=0;i<4;++i)leafSurfaces[c][i]=effectRoadQueries[c][i].u(28);
        // Recovered arcade owners for leaves, rain, snow and the paint's
        // surroundings. All of them take the pose that is on the screen, so
        // solo, online and replayed races share one path.
        const bool arcadeOwners=originalHandling&&!menu&&presentedSession().ready()&&courseLightFsca.has_value();
        RaceEffectFrame effectFrame;
        if(arcadeOwners){
            effectFrame.eye=camera;effectFrame.target=target;effectFrame.verticalFieldOfView=renderer.verticalFieldOfView;
            effectFrame.course=unsigned(courseIndex);effectFrame.night=night;effectFrame.wet=rainNow();
            const auto fill=[&](unsigned slot,unsigned model,Vec3 position,float yaw,float pitch,float roll,bool lights,bool braking,const CarPresentation& presentation){
                auto& car=effectFrame.cars[slot];car.visible=true;car.model=model;car.position=position;car.yaw=yaw;car.pitch=pitch;car.roll=roll;
                car.lights=lights;car.braking=braking;car.origins=presentation.originalEffectOrigins();
                if(effectCars[slot].grounded)for(unsigned i=0;i<4;++i)car.surfaces[i]=std::uint8_t(effectRoadQueries[slot][i].u(28));
            };
            fill(0,unsigned(frontend.car),drawCar.position,drawCar.yaw,drawPitch,drawRoll,
                replayPlaybackActive?replayLights:playerProjectedHeadlight.enabled(),vehicle.brake>.05f,carPresentation);
            if(rivalVisible)fill(1,unsigned(loadedRivalCar),lerp(previousRival.position,rivalVehicle.position,poseAlpha),rivalYawAtFrame,
                rivalAnglesAtFrame.pitch,rivalAnglesAtFrame.roll,replayPlaybackActive?replayRivalLights:rivalProjectedHeadlight.enabled(),
                replayPlaybackActive?rivalVehicle.brake>.05f:(renderedRivalActor()[92/4]&1)!=0,rivalPresentation);
            const bool still=(paused&&!multiplayer.active)||multiplayer.waiting||authorityStalled;
            // 0693C0 paints for the car you look at.
            const bool lookAtRival=!drawPlayerBody&&rivalVisible;
            arcadeEffects.advance(dt,still,root,effectFrame,!importedCourse&&courseIndex!=8&&!rainNow(), // 069EC0 draws no leaves in the rain
                presentedSession().collision(),*courseLightFsca,
                [&](const RaceEffectFrame& update,const std::array<Vec3,2>& moved){
                    if(!reflectionsReady||(rainNow()&&!tunnelReflection)||course.points.size()<3)return;
                    const unsigned slot=lookAtRival?1u:0u;const auto& car=update.cars[slot];
                    if(importedCourse){ // One set of strips the whole way, sliding along the car.
                        const float yaw=slot?rivalYawAtFrame:drawCar.yaw;
                        courseReflection.advance(0,{std::sin(yaw),0,std::cos(yaw)},update.eye,car.position,moved[slot]);return;
                    }
                    original::OriginalPathCoordinate at=slot?rivalLightCoordinate:playerLightCoordinate;
                    originalPath.project({car.position.x,car.position.y,car.position.z},at);
                    const int count=int(course.points.size()),index=std::clamp(at.index%count,0,count-1);
                    const int from=std::min(index,count-2);
                    const auto way=(course.points[std::size_t(from+1)]-course.points[std::size_t(from)])*(course.reversed?-1.f:1.f);
                    courseReflection.advance(std::size_t(course.reversed?count-1-index:index),way,update.eye,car.position,moved[slot]);
                });
            if(reflectionsReady&&courseReflection.revision()!=courseReflectionShown&&!courseReflection.pixels().empty()){
                courseReflectionShown=courseReflection.revision();
                courseReflectionTexture.repaint(0,courseReflection.pixels());
                if(!renderer.updateTexture(courseReflectionTextureBase,courseReflectionTexture.at(0)))return false;
            }
            if(!validationHideDrivingEffects)arcadeEffects.appendLeaves(mesh,environment.leafModel(),leafTextureBase,*courseLightFsca);
        }else{
            environment.advance(dt,originalHandling&&!importedCourse&&!menu&&courseIndex!=8,
                (paused&&!multiplayer.active)||multiplayer.waiting||authorityStalled,effectCars,leafSurfaces);
            if(!validationHideDrivingEffects)environment.appendLeaves(mesh,leafTextureBase);
        }
        if(drawPlayerBody&&originalHandling&&!menu&&!validationHideDrivingEffects)
            backfire.append(mesh,replayPlaybackActive?replayBackfireFrames[0]:audio.backfireFrame(),original::originalPlayerAppearanceConfig(frontend.battleProfile),
                bodyPosition,drawCar.yaw,drawPitch,drawRoll,backfireTextureBase);
        // Snow/rain and tire spray are scene geometry, depth-tested against cars/scenery
        // and drawn before the HUD. Their private clock cannot alter physics.
        const bool snowWeather=courseIndex==8;
        const bool weatherVisible=(rainNow()||snowWeather)&&!menu&&!arcadeOwners;
        arcadeWeatherCount=arcadeOwners&&rainNow()?arcadeEffects.appendWeather(mesh,rainTextureBase,effectFrame,*courseLightFsca,performanceRainDetail==1):0u;
        std::array<WetWeather::Car,2> weatherCars{{
            {drawCar.position,drawCar.yaw,std::abs(drawCar.speed),true},
            {lerp(previousRival.position,rivalVehicle.position,poseAlpha),lerpAngle(previousRival.yaw,rivalVehicle.yaw,poseAlpha),std::abs(rivalVehicle.speed),rivalVisible}}};
        if(weatherVisible&&!snowWeather){
            // Reuse the wheel/road queries for every rendered actor, including
            // remote and replay cars. Body yaw cannot describe a banked road.
            for(unsigned c=0;c<weatherCars.size();++c){
                weatherCars[c].contactsValid=effectCars[c].visible&&effectCars[c].grounded;
                for(unsigned i=0;i<2;++i){
                    weatherCars[c].rearContacts[i]=effectCars[c].points[i+2];
                    weatherCars[c].rearNormals[i]=effectCars[c].normals[i+2];
                }
            }
        }
        if(weatherVisible&&snowWeather&&originalHandling&&!replayPlaybackActive&&presentedSession().ready()){
            const auto bindContacts=[&](WetWeather::Car& car,const auto& contacts,Vec3 offset){
                car.contactsValid=true;
                for(unsigned i=0;i<2;++i){const auto& contact=contacts[i+2];
                    if(std::int32_t(contact.u(60))<0)car.contactsValid=false;
                    car.rearContacts[i]=Vec3{contact.f(12),contact.f(16),contact.f(20)}+offset;
                }
            };
            bindContacts(weatherCars[0],presentedSession().roadContact().surfaces0CAA9518,drawCar.position-vehicle.position);
            if(rivalVisible&&!multiplayer.active&&!replayPlaybackActive)bindContacts(weatherCars[1],presentedSession().rivalRoadContact().surfaces0CAA9764,weatherCars[1].position-rivalVehicle.position);
        }
        wetWeather.advance(dt,weatherVisible,paused&&!multiplayer.active,weatherCars,snowWeather);
        wetWeather.build(camera,target,weatherVisible,performanceRainDetail==1?4u:1u,courseIndex==7&&!importedCourse?&weatherShelter:nullptr);
        for(unsigned i=0;i<wetWeather.count;++i){
            const auto& q=wetWeather.quads[i];
            // Original rain material: translucent list, source alpha blending.
            // Use explicit vertex tint/alpha and unlit world geometry; never
            // enter the opaque course alpha-depth prepass.
            mesh.beginRange((q.waterTrail?rainmarkTextureBase:rainTextureBase)+q.texture,0x941024d2u,0x8a00072cu,0x93000000u,512,true,true);
            const float tint=night?.62f:.88f;const Color color{tint,tint,tint,q.alpha};
            const auto a=q.center-q.across+q.up,b=q.center+q.across+q.up,
                c=q.center+q.across-q.up,d=q.center-q.across-q.up;
            const Vec3 normal=normalized(camera-q.center);
            mesh.vertices.insert(mesh.vertices.end(),{{a,normal,color,0,0},{b,normal,color,1,0},{c,normal,color,1,1},
                {a,normal,color,0,0},{c,normal,color,1,1},{d,normal,color,0,1}});
            mesh.ranges.back().count+=6;
        }
        if(!menu&&!importedCourse&&!validationHideDrivingEffects&&sunGlareEnabled){
            auto sunCoordinate=originalCoordinate;
            if(replayPlaybackActive)originalPath.project({drawCar.position.x,drawCar.position.y,drawCar.position.z},sunCoordinate);
            environment.appendSun(mesh,unsigned(courseIndex),night,wet,reverse,float(sunCoordinate.index)+sunCoordinate.fraction,
                camera,target,renderer.cameraUp,renderer.verticalFieldOfView,renderer.nearClip,flareTextureBase);
        }
        // Draw the map at the same presented position as the car, including
        // frames between solver ticks. This only changes display copies;
        // race progress, gear, timing and simulation state remain authoritative.
        auto hudCar=drawCar;const auto analog=presentedHudAnalog();hudCar.speed=analog.speed;hudCar.rpm=analog.rpm;
        auto hudRival=rivalVehicle;hudRival.position=lerp(previousRival.position,rivalVehicle.position,poseAlpha);
        const float mapProgress=course.project(drawCar.position,segment,12).sample.distance;
        UiState state;state.menu=menu;state.paused=paused;state.wet=rainNow();state.night=night;state.automatic=automatic;state.debug=debug;state.gamepad=input.connected;state.carProfile=profile;state.course=&course;state.car=&hudCar;state.race=&race;state.rival=(battle||multiplayer.active)?&hudRival:nullptr;state.bestTime=bestTime;state.progress=mapProgress;state.fps=renderFps;state.message=message;
        state.suppressPauseOverlay=managedPauseOverlay;state.multiplayer=multiplayer.active;
        state.hudIntroFrame=originalHandling&&!replayPlaybackActive?originalRaceOwnerFrame:240u;
        state.frontend=&frontend;state.originalHandling=originalHandling;state.originalWeatherScenery=!wet||sceneWet;state.snow=courseIndex==8;state.musicName=audio.musicName();hud.resize(renderer.width,renderer.height);
        state.tachDial=storyDial();state.noTimeLimit=storyNoLimit();state.extendedCountdown=bool(importedCourse);state.timeExtended=raceFeedback.extensionTicks!=0;state.useDisplayedRemaining=originalHandling;
        state.rearView=drawRearView&&raceRearViewActive()&&!storyScenic();
        state.displayedRemaining6000=replayPlaybackActive?race.remaining6000:raceFeedback.displayedRemaining;
        auto displayRecords=results;
        displayRecords.livePanel=originalHandling&&!battle&&!multiplayer.active&&!replayOpponent&&!menu&&race.phase!=RacePhase::Finished;
        if(displayRecords.livePanel){
            displayRecords.recordFlags=0;
            auto prior=original::originalPersonalTimeAttackRecord(battleProfile,original::originalRecordPartition(unsigned(courseIndex*2+reverse),wet));
            if(importedCourse){prior.ticks6000=importedPreviousBest.ticks6000;prior.intermediate6000=importedPreviousBest.intermediate6000;}
            if(importedCourse&&race.sector>0&&race.sector<=3&&importedCoursePreviousBest.intermediate6000[race.sector-1]){
                displayRecords.differenceAvailable[0]=true;
                displayRecords.differences6000[0]=std::int32_t(race.sectionTimes6000[race.sector-1])-std::int32_t(importedCoursePreviousBest.intermediate6000[race.sector-1]);
            }
            if(race.sector>0&&race.sector<=3&&prior.intermediate6000[race.sector-1]){
                displayRecords.differenceAvailable[1]=true;
                displayRecords.differences6000[1]=std::int32_t(race.sectionTimes6000[race.sector-1])-std::int32_t(prior.intermediate6000[race.sector-1]);
            }
        }
        state.originalFinishOwner=originalOfflineFinishContext()&&race.phase==RacePhase::Finished&&offlineFinishParentStep<3;
        if(state.originalFinishOwner){
            state.originalFinishRecord=offlineFinish.visibleHudCode==7;
            displayRecords.recordFlags=state.originalFinishRecord?
                OriginalResultsState::newRecord|offlineFinish.visibleRecord:0;
        }
        state.results=(resultsReady||displayRecords.livePanel)?&displayRecords:nullptr;
        if(state.originalFinishOwner){
            const unsigned code=offlineFinish.visibleHudCode;
            if(code==3)state.finishBanner=OriginalHudState::FinishBanner::finish;
            else if(code==4)state.finishBanner=OriginalHudState::FinishBanner::win;
            else if(code==5)state.finishBanner=OriginalHudState::FinishBanner::lose;
            else if(code==6)state.finishBanner=OriginalHudState::FinishBanner::timeUp;
        }
        else if(multiplayerDisconnected())state.finishBanner=OriginalHudState::FinishBanner::finish;
        else if(multiplayer.active&&onlineResult.page==0){
            // Draw/double-timeout are EOS result policies. Retain their
            // explicit notices; ordinary linked outcomes use source+630.
            const unsigned code=multiplayer.finishWinner==2?3u:multiplayer.finishWinner<0?6u:onlineResult.finish.visibleHudCode;
            if(code==3)state.finishBanner=OriginalHudState::FinishBanner::finish;
            else if(code==4)state.finishBanner=OriginalHudState::FinishBanner::win;
            else if(code==5)state.finishBanner=OriginalHudState::FinishBanner::lose;
            else if(code==6)state.finishBanner=OriginalHudState::FinishBanner::timeUp;
        }
        else if(!multiplayer.active&&race.phase==RacePhase::Finished&&!finishBannerDone)
            state.finishBanner=finishBannerTicks<finishBannerSwap?OriginalHudState::FinishBanner::finish
                :race.timeUp?OriginalHudState::FinishBanner::timeUp
                :storyBlown()?OriginalHudState::FinishBanner::finish /* Engine Blow, by storyHudState. */ // Nobody wins or loses this one.
                :battle&&battleResult==original::OriginalLegendResult::Loss?OriginalHudState::FinishBanner::lose
                :battle?OriginalHudState::FinishBanner::win:OriginalHudState::FinishBanner::finish;
        state.battleResults=battleProgressApplied?&battleResults:nullptr;
        state.finishNoticeFrame=finishBannerTicks;
        state.battle=battle;state.battleWon=battle&&battleResult==original::OriginalLegendResult::Win;
        if(battle){
            state.battleEnemy=battleProfile.u(24);state.battleProfileMode=battleProfile.u(0);state.battleRivalCar=battleProfile.u(20);
            state.battleNameless=storyRace()&&storyNow().rivalPaint>=0;state.battleFace=storyOpponentFace();
            state.battleHudFrame=int(originalRaceOwnerFrame);
            state.battleAdvantage=battleProgressApplied?settledBattleAdvantage:battleMetrics.advantage(originalRace.state().progress,originalRace.state().rivalProgress);
            state.battleRivalPositionFraction=battleMetrics.positionFraction(rivalCoordinate);
        }else if(storyRace()&&displayRecords.livePanel&&(state.battleFace=storyOpponentFace()))state.battleHudFrame=int(originalRaceOwnerFrame); // Natsuki or Wataru in the passenger seat.
        if(storyDiscHud()){state.storyHud=&frontend.storyRaceHud();state.story=storyHudState();}
        if(multiplayer.active){
            auto& online=state.onlineBattleHud;online.active=true;
            online.opponentHeadlights=(multiplayer.remote.flags&Idas3MpHeadlights)!=0;
            online.playerName=multiplayer.localName;online.rivalName=multiplayer.remoteName;
            online.playerCar=multiplayer.config.localCar;online.rivalCar=multiplayer.config.remoteCar;
            online.frame=int(originalRaceOwnerFrame);
            // Network progress is the accumulated source path coordinate,
            // not metres. The original table preserves uneven cells, reverse
            // courses and complete laps in the displayed signed advantage.
            const auto index=std::int32_t(std::floor(multiplayer.remote.progress));
            const original::OriginalPathCoordinate remote{index,multiplayer.remote.progress-float(index)};
            multiplayer.hudLocalMetres=battleMetrics.distance(originalRace.state().progress);
            multiplayer.hudRemoteMetres=multiplayer.received?battleMetrics.distance(remote):multiplayer.hudLocalMetres;
            online.advantage=multiplayer.hudLocalMetres-multiplayer.hudRemoteMetres;
            // Source validity is separate from accumulated progress. A valid
            // packet before the start line must not turn its gap into dashes.
            online.rivalPositionFraction=multiplayer.received?0.f:-1.f;
        }
        if(replayOpponent){
            state.rival=&hudRival;
            state.onlineBattleHud.opponentHeadlights=replayRivalLights;
            if(loadedRivalEnemy>=0){state.battle=true;state.battleEnemy=unsigned(loadedRivalEnemy);state.battleProfileMode=0;state.battleRivalCar=unsigned(loadedRivalCar);state.battleHudFrame=int(race.ticks);state.battleAdvantage=replayAdvantage;state.battleRivalPositionFraction=0;}
            else {auto& online=state.onlineBattleHud;online.active=true;online.playerName=multiplayer.localName;online.rivalName=multiplayer.remoteName;online.playerCar=unsigned(frontend.car);online.rivalCar=unsigned(loadedRivalCar);online.frame=int(race.ticks);online.advantage=replayAdvantage;online.rivalPositionFraction=0;}
        }
        renderer.vehiclePosition=drawCar.position;const auto carForward=forward(drawCar.yaw);
        renderer.vehicleForward={carForward.x*std::cos(drawPitch),-std::sin(drawPitch),carForward.z*std::cos(drawPitch)};
        mesh.setRearBumper(playerCameraBounds.low.z,bodyPosition,renderer.vehiclePosition,renderer.vehicleForward);
        renderer.opponentLights=night&&rivalVisible;
        //Source projected geometry now supplies race headlights. Preserve
        //native vehicle/street lighting only for the development/attract path.
        if(originalHandling&&!replayPlaybackActive){renderer.vehicleLights=false;renderer.opponentLights=false;}
        renderer.courseLampPositions.clear();
        if(catalogScenery){const auto lamps=courseScene.lampPositions();renderer.courseLampPositions.assign(lamps.begin(),lamps.end());}
        renderer.supplementalCourseLampLighting=bool(importedCourse)&&night&&!menu;
        renderer.headlampsOn=(playerProjectedHeadlight.enabled()?2u:0u)|(rivalVisible&&rivalProjectedHeadlight.enabled()?4u:0u);
        if(importedCourse)renderer.courseLampPositions=importedCourse->lamps;
        renderer.opponentPosition=lerp(previousRival.position,rivalVehicle.position,paused?1.f:alpha);
        const auto lightPose=interpolateCarBodyAngles({previousRivalPitch,previousRivalRoll},{rivalPitch,rivalRoll},paused?1.f:alpha);
        const auto rivalForward=forward(lerpAngle(previousRival.yaw,rivalVehicle.yaw,paused?1.f:alpha));
        renderer.opponentForward={rivalForward.x*std::cos(lightPose.pitch),-std::sin(lightPose.pitch),rivalForward.z*std::cos(lightPose.pitch)};
        std::optional<OriginalRearViewFrame> rearView;
        if(state.rearView){
            rearView=rearCameraFrame;
            rearView->eye=lerp(previousRearCameraFrame.eye,rearCameraFrame.eye,poseAlpha);
            const float turn=replayPlaybackActive?0.f:rearTurn.offset(poseAlpha);
            rearView->target=interpolatedRaceCameraTarget(rearView->eye,previousRearCameraFrame,rearCameraFrame,poseAlpha,turn);
            rearView->up=rotateRaceCameraYaw(normalized(lerp(previousRearCameraFrame.up,rearCameraFrame.up,poseAlpha)),turn);
            if(protectDrivingCamera)
                rivalCameraBounds.protect(rearView->eye,rearView->target,rearView->nearClip,rearView->verticalFieldOfView,5.f,
                    rivalBodyAtFrame,rivalYawAtFrame,rivalAnglesAtFrame.pitch,rivalAnglesAtFrame.roll);
        }
        if(!menu&&!validationHideDrivingEffects){
            if(sourceCarSmokeDisplayed()||(replayPlaybackActive&&courseIndex==7&&!night&&!wet&&!importedCourse)){
                const float aspect=renderer.projectionAspect>0?renderer.projectionAspect:float(renderer.width)/float(std::max(renderer.height,1));
                // 0662AE..0662D2 registers one smoke view: the main camera.
                // Reprojecting this density mesh into the small rear viewport
                // created a dense pale cloud absent from the arcade mirror.
                // Keep source emission/RNG and the main-view material intact.
                if(sourceCarSmokeDisplayed())roadsideDust.appendSystem(displayedCarSmoke().system(),mesh,
                    camera,target,renderer.cameraUp,renderer.verticalFieldOfView,aspect,smokeTextureBase,1,480.f,authoredFieldOfView);
                else roadsideDust.append(mesh,camera,target,renderer.cameraUp,renderer.verticalFieldOfView,aspect,smokeTextureBase,1,480.f,authoredFieldOfView);
            }
            const bool playerLights=replayPlaybackActive?replayLights:originalHandling?playerProjectedHeadlight.enabled():night;
            if(drawPlayerBody)headlightGlare.append(mesh,unsigned(frontend.car),bodyPosition,drawCar.yaw,drawPitch,drawRoll,
                playerLights,carPresentation.headlightState().fraction,camera,target,renderer.cameraUp,headlightGlareTextureBase,1);
            if(rivalVisible){
                const auto body=lerp(previousRivalBodyWorld,rivalBodyWorld,poseAlpha);
                const float yaw=lerpAngle(previousRival.yaw,rivalVehicle.yaw,poseAlpha);
                const auto angles=interpolateCarBodyAngles({previousRivalPitch,previousRivalRoll},{rivalPitch,rivalRoll},poseAlpha);
                const bool lights=replayPlaybackActive?replayRivalLights:originalHandling?rivalProjectedHeadlight.enabled():night;
                const auto append=[&](Vec3 eye,Vec3 aim,Vec3 up,unsigned mask){
                    headlightGlare.append(mesh,unsigned(loadedRivalCar),body,yaw,angles.pitch,angles.roll,
                        lights,rivalPresentation.headlightState().fraction,eye,aim,up,headlightGlareTextureBase,mask);
                };
                // 05BBE0 switches the main view's glare off when the countdown
                // ends. While you drive only the mirror goes on showing it.
                if(replayPlaybackActive||vsActive||race.phase==RacePhase::Countdown)append(camera,target,renderer.cameraUp,1);
                if(rearView)append(rearView->eye,rearView->target,rearView->up,2);
            }
            // The same lamps can blind the camera until the race begins. Two
            // glowing cabinets leave it out.
            if(night&&originalHandling&&!replayPlaybackActive&&(vsActive||race.phase==RacePhase::Countdown)&&!showMultiplayerAura){
                const auto rivalBody=lerp(previousRivalBodyWorld,rivalBodyWorld,poseAlpha);
                const auto angles=interpolateCarBodyAngles({previousRivalPitch,previousRivalRoll},{rivalPitch,rivalRoll},poseAlpha);
                unsigned white=0;
                if(drawPlayerBody)white=headlightGlare.whiteout(unsigned(frontend.car),bodyPosition,drawCar.yaw,drawPitch,drawRoll,
                    playerLights,carPresentation.headlightState().fraction,camera,target,rivalVisible?&rivalBody:nullptr);
                if(rivalVisible)white+=headlightGlare.whiteout(unsigned(loadedRivalCar),rivalBody,lerpAngle(previousRival.yaw,rivalVehicle.yaw,poseAlpha),
                    angles.pitch,angles.roll,rivalProjectedHeadlight.enabled(),rivalPresentation.headlightState().fraction,camera,target,drawPlayerBody?&bodyPosition:nullptr);
                HeadlightGlare::appendWhiteout(mesh,std::min(white,143u),camera,target,renderer.cameraUp);
            }
        }
        renderer.courseFog=&raceFog;
        preparePresentedRaceLights();
        renderer.courseLighting=presentedRaceLightSets?&presentedRaceLightSets->course:raceLighting?&*raceLighting:nullptr;
        renderer.playerLighting=presentedRaceLightSets?&presentedRaceLightSets->player:nullptr;
        renderer.rivalLighting=presentedRaceLightSets&&presentedRaceLightSets->hasRival?&presentedRaceLightSets->rival:nullptr;
        const std::uint32_t* overlay=nullptr;
        if(vsActive&&renderer.width>0&&renderer.height>0){
            vsPixels.assign(std::size_t(renderer.width)*renderer.height,0u);
            unityUiClear(vsPixels.data(),renderer.width,renderer.height);
            vsBanner.paint(vsPixels,renderer.width,renderer.height);
            overlay=vsPixels.data();
        // The scene before 3-2-1 has no gauges. Nor has the one of our engine, which ends without a FINISH.
        }else if(!liveAttractPlayback&&(paused||(!storyScenic()&&(!(storyBlown()&&!menu&&!replayPlaybackActive)||(state.storyHud&&state.finishBanner!=OriginalHudState::FinishBanner::none)))))overlay=hud.paint(state);
        if(storyRace()&&!vsActive&&!paused&&(!storyScenic()||storyCrashShown())){
            const std::array<OverlayPass,1> story{{{paintStoryHud(),false,true}}};
            return renderer.draw(mesh,camera,target,night,rainNow(),overlay,false,nullptr,rearView?&*rearView:nullptr,story);
        }
        return renderer.draw(mesh,camera,target,night,rainNow(),overlay,false,nullptr,rearView?&*rearView:nullptr);
    }
};
#if !defined(IDAS3_PORTABLE_SCENE)
App* current=nullptr;
LRESULT CALLBACK windowProc(HWND h,UINT msg,WPARAM w,LPARAM l){
    if(!current)return DefWindowProcW(h,msg,w,l);
    if(msg==WM_CLOSE){current->running=false;return 0;}
    if(msg==WM_ACTIVATEAPP){current->active=w!=0;if(current->multiplayer.active)current->paused=false;else if(!w&&!current->menu){current->paused=true;current->clock.reset();}return 0;}
    if(msg==WM_SIZE){if(w!=SIZE_MINIMIZED){current->pendingWidth=LOWORD(l);current->pendingHeight=HIWORD(l);current->resizePending=true;}return 0;}
    if(msg==WM_GETMINMAXINFO){auto* info=reinterpret_cast<MINMAXINFO*>(l);info->ptMinTrackSize={960,580};return 0;}
    if((msg==WM_LBUTTONDOWN||msg==WM_MOUSEMOVE)&&current->menu){
        const int width=std::max(1,current->renderer.width),height=std::max(1,current->renderer.height);
        if(current->frontend.stage==FrontendStage::SaveSelect||current->frontend.coursePointerActive()){
            const float fit=std::min(width/640.f,height/480.f);
            const int drawWidth=int(640*fit),drawHeight=int(480*fit);
            const float x=(GET_X_LPARAM(l)-(width-drawWidth)/2)*640.f/std::max(1,drawWidth);
            const float y=(GET_Y_LPARAM(l)-(height-drawHeight)/2)*480.f/std::max(1,drawHeight);
            if(current->frontend.coursePointerActive())current->frontend.coursePointer(x,y,msg==WM_LBUTTONDOWN);
            else if(msg==WM_LBUTTONDOWN)current->frontend.clickSaveMenu(x,y);
            else current->frontend.hoverSaveMenu(x,y);
        }else if(msg==WM_LBUTTONDOWN){
            const float x=GET_X_LPARAM(l)*1280.f/width,y=GET_Y_LPARAM(l)*720.f/height;
            if(current->frontend.stage==FrontendStage::Title&&x>=194&&x<=804&&y>=649&&y<=690)current->mouseStart=true;
        }
        return 0;
    }
    return DefWindowProcW(h,msg,w,l);
}
#if defined(IDAS3_RIM_PREVIEW)
#include "../tests/garage_rims_app_tests.inl"
#endif
int runFactoryPaintPreview(App& app,const fs::path& output){
    fs::create_directories(output);
    std::ofstream report(output/"factory-paints.csv");report<<"car,color,assembly_instances,material_patches,selected_color,committed_color\n";
    for(unsigned car:{0u,9u,30u,33u,34u}){
        app.menu=true;app.frontend.stage=FrontendStage::Title;app.frontend.advance(0);
        for(int make=0;make<7;++make){const auto roster=Frontend::carsForMake(make);if(std::find(roster.begin(),roster.end(),int(car))!=roster.end())app.frontend.make=make;}
        app.frontend.car=int(car);app.frontend.battleProfile=original::makeOriginalFreshBattleProfile();
        app.frontend.battleProfile.setu(16,car);app.frontend.battleProfile.setu(1180,app.frontend.battleProfile.u(1180)|1u);
        app.frontend.stage=FrontendStage::Car;app.frontend.gameMode=original::OriginalGameMode::TimeAttack;
        app.frontend.advance(8./60.);
        const unsigned count=original::carPaintCount;
        for(unsigned color=0;color<count;++color){
            if(color)app.frontend.changeColor(1);
            if(!app.render(1./60))throw std::runtime_error(app.renderer.error);
            if(app.loadedCar!=int(car)||app.loadedColor!=int(color)||app.frontend.selectedColor()!=color)throw std::runtime_error("Factory paint input did not reach the live showroom");
            const auto stem="car-"+std::to_string(car)+"-color-"+std::to_string(color);
            if((color==0||color==original::originalCarColorCounts[car]||color==count-1)&&
                !app.renderer.saveBitmap((output/(stem+".bmp")).wstring()))throw std::runtime_error("Factory paint capture failed");
            report<<car<<','<<color<<','<<app.carPresentation.assembly().instances.size()<<','<<app.carPresentation.materialPatchCount()<<','<<app.frontend.selectedColor()<<','<<app.frontend.battleProfile.u(64)<<'\n';
        }
        app.frontend.confirm();app.frontend.advance(164./60.);
        if(app.frontend.stage!=FrontendStage::Transmission||app.frontend.battleProfile.u(64)!=count-1)throw std::runtime_error("Car confirmation did not commit selected paint");
        app.frontend.advance(16./60.);app.frontend.change(1);app.frontend.confirm();app.frontend.advance(142./60.);
        if(app.frontend.stage!=FrontendStage::Mode||app.frontend.battleProfile.u(68)!=1)throw std::runtime_error("Transmission owner failed to commit MT");
        app.frontend.advance(16./60.);app.frontend.change(1);app.frontend.advance(1./60.);
        app.courseIndex=3;app.reverse=false;app.wet=false;app.night=true;app.automatic=false;
        app.start();
        if(app.loadedColor!=int(count-1)||app.presentedSession().selection().physics.vehicleIndex!=car)throw std::runtime_error("Race discarded chosen factory appearance");
        for(unsigned frame=0;frame<300;++frame)app.simulate({});
        if(!app.render(1./60)||!app.renderer.saveBitmap((output/("car-"+std::to_string(car)+"-night-race.bmp")).wstring()))throw std::runtime_error("Factory paint night-race capture failed");
    }
    // The app must carry saved performance fields into the solver, even when
    // quick-run weather differs from the profile's last saved weather.
    for(unsigned car:{0u,9u})for(unsigned upgrade:{0u,5u,63u}){
        app.frontend.car=int(car);app.frontend.make=car==0?6:3;
        auto& p=app.frontend.battleProfile;p=original::makeOriginalFreshBattleProfile();p.setu(16,car);p.setByte(164,std::uint8_t(upgrade));p.setByte(152,0);p.setu(32,0);
        app.wet=true;app.start();
        const auto& selected=app.presentedSession().selection().physics;
        if(selected.vehicleIndex!=car||selected.upgradeIndex0C9015F0!=upgrade||selected.overrideMode0C9015F4!=unsigned(car==0&&upgrade>4)||selected.mode0C9015FC!=1)throw std::runtime_error("Saved profile tuning did not reach original race initialization");
    }
    report<<"PASS: showroom input, appearance commit, MT transition, night race and saved performance binding\n";
    return 0;
}
int runHeadless(App& app){
    app.validationMode=true;app.courseIndex=3;app.wet=false;app.profile=0;app.automatic=true;
    fs::create_directories(app.root/"verification");
    std::ofstream report(app.root/"verification"/"integration_smoke.txt");
    report<<"Native original-player integration smoke (CPU only)\nScripted test driver; not a matched arcade lap.\n";
    int failures=0;
    for(bool reverse:{false,true}){
    app.reverse=reverse;app.start();float steer=0;int wallTicks=0;float maxProgress=app.trackStart;
    for(int i=0;i<60*60;i++){
        auto projection=app.course.project(app.vehicle.position,app.segment);float speed=std::max(0.f,app.vehicle.speed);float lookahead=std::max(10.f,speed*.65f);
        Vec3 target=app.course.sample(projection.sample.distance+lookahead).center-app.vehicle.position;
        float angle=wrapAngle(std::atan2(target.x,target.z)-app.vehicle.yaw);
        float targetSteer=std::clamp(std::atan2(2*app.config.wheelbase*std::sin(angle),lookahead)/recoveredSteeringLimit,-.75f,.75f);
        steer+=std::clamp(targetSteer-steer,-.04f,.04f);
        DriverInput d;d.steer=-steer;d.throttle=speed<18?.7f:.05f;d.brake=speed>20?.3f:0;
        app.simulate(d);wallTicks+=app.vehicle.wallContact;maxProgress=std::max(maxProgress,app.progress);
        if(!std::isfinite(app.vehicle.speed)||!std::isfinite(app.vehicle.position.x)||!std::isfinite(app.vehicle.position.y)||!std::isfinite(app.vehicle.position.z)||!std::isfinite(app.vehicle.yaw))throw std::runtime_error("Non-finite headless simulation");
    }
    app.recording.save((app.root/"verification"/(reverse?"candidate_smoke_reverse.csv":"candidate_smoke.csv")).string());
    const float gained=maxProgress-app.trackStart;
    report<<"Akina dry "<<(reverse?"reverse":"forward")<<", car "<<app.frontend.car<<"\nTicks: "<<app.vehicle.tick<<"\nTravel: "<<app.vehicle.travel<<"\nCourse progress gained: "<<gained<<"\nWall contact ticks: "<<wallTicks<<"\nSpeed km/h: "<<app.vehicle.speedKmh()<<"\n";
    if(!app.originalHandling||gained<100.f||app.vehicle.travel<100.f)++failures;
    }
    return failures?2:0;
}
int runOriginalRouteSmoke(App& app){
    app.validationMode=true;app.wet=false;app.profile=0;app.automatic=true;
    fs::create_directories(app.root/"verification");std::ofstream report(app.root/"verification/original_route_smoke.csv");
    report<<"course,reverse,wet,original_handling,original_scenery,wet_scenery,ticks,travel,race_path_progress,wall_ticks\n";
    for(bool wet:{false,true})for(int index=0;index<9;++index)for(bool reverse:{false,true}){
        if(wet&&index==8)continue;
        app.courseIndex=index;app.reverse=reverse;app.wet=wet;app.start();int walls=0;
        for(int tick=0;tick<900;++tick){
            const auto projection=app.projectRacePosition(app.vehicle.position);
            const float look=std::max(10.f,std::max(0.f,app.vehicle.speed)*.65f);
            const auto target=app.sampleRaceDistance(projection.sample.distance+look).center-app.vehicle.position;
            const float angle=wrapAngle(std::atan2(target.x,target.z)-app.vehicle.yaw);
            DriverInput input;input.automatic=true;input.steer=-std::clamp(std::atan2(2*app.config.wheelbase*std::sin(angle),look)/recoveredSteeringLimit,-.75f,.75f);
            input.throttle=app.vehicle.speed<18?.7f:.05f;input.brake=app.vehicle.speed>20?.3f:0;
            app.simulate(input);walls+=app.vehicle.wallContact;
        }
        report<<app.course.name<<','<<reverse<<','<<app.wet<<','<<app.originalHandling<<','<<app.hasOriginalScenery<<','<<app.sceneWet<<','<<app.vehicle.tick<<','<<app.vehicle.travel<<','<<app.race.progress<<','<<walls<<'\n';report.flush();
        if(index==8&&(app.presentedSession().vehicle().drive.u(0x434)!=1||app.presentedSession().vehicle().drive.u(0x438)!=1))throw std::runtime_error("Original Snow must retain both wet and snow flags");
        if(!app.originalHandling||app.vehicle.travel<5)throw std::runtime_error("Original route launch did not advance: "+app.course.name);
    }
    app.courseIndex=3;app.reverse=false;app.wet=false;app.start();
    for(int tick=0;tick<10000&&app.race.phase!=RacePhase::Finished;++tick)app.simulate({});
    if(!app.race.timeUp||!app.originalSession.stoppedForRace())throw std::runtime_error("Original time-up did not stop and finish the race");
    std::ofstream timeout(app.root/"verification/original_timeout_smoke.txt");
    timeout<<"Natural original time-up; no forced timer/result writes\nElapsed6000: "<<app.race.elapsed6000<<"\nRemaining6000: "<<app.race.remaining6000<<"\nActor stopped: "<<app.originalSession.stoppedForRace()<<"\n";
    return 0;
}
// Drives the source post-result owner from a settled Legend result to the
// destination it hands back, exercising the same App entry points play uses.
void captureLegendVisitFrame(App& app,const fs::path& file,int width,int height){
    // The same buffer fill renderLegendVisit performs before it submits.
    app.legendVisitPixels.assign(std::size_t(width)*height,0xff000000u);
    unityUiClear(app.legendVisitPixels.data(),width,height,0xff000000u);
    app.legendVisit.paint(app.legendVisitPixels,width,height);
    if(const auto alpha=app.legendVisit.fadeArgb()>>24){
        for(auto& pixel:app.legendVisitPixels){
            const auto blend=[&](int shift){
                const auto source=(pixel>>shift)&0xffu;
                return std::uint32_t((source*(255u-alpha))/255u)<<shift;
            };
            pixel=0xff000000u|blend(16)|blend(8)|blend(0);
        }
    }
    std::ofstream out(file,std::ios::binary);
    out<<"P6\n"<<width<<" "<<height<<"\n255\n";
    for(const auto pixel:app.legendVisitPixels){
        const char rgb[3]={char((pixel>>16)&0xff),char((pixel>>8)&0xff),char(pixel&0xff)};
        out.write(rgb,3);
    }
}
// A whole Legend of the Streets run: every battle settled through the source
// progression, every post-result owner played, until the owner reports Ending.
// The race outcomes are supplied - each battle is settled as a win through
// recordOriginalLegendResult, the same call a finished race makes - so this
// establishes the mode's progression, the owner and the ending, not the driving.
// Which conditions each Legend rival is raced under, so a night pairing can be
// selected for presentation work.
int runLegendConditions(App& app){
    app.validationMode=true;
    fs::create_directories(app.root/"verification");
    std::ofstream report(app.root/"verification/legend_conditions.csv");
    report<<"rival,course,direction,weather,night\n";
    for(unsigned enemy=0;enemy<31;++enemy){
        auto profile=original::makeOriginalFreshBattleProfile();
        original::selectOriginalRival(profile,enemy);
        const auto s=original::originalBattleSelection(profile);
        report<<enemy<<','<<s.course<<','<<s.direction<<','<<s.weather<<','<<s.night<<"\n";
    }
    return 0;
}
// Paints the race-end announcement on its own so its artwork and authored
// placement can be compared with the cabinet.
int runFinishBannerSmoke(App& app){
    app.validationMode=true;
    fs::create_directories(app.root/"verification/finish-banner");
    const auto hud=OriginalRaceHud::load(app.root);
    constexpr int width=640,height=480;
    // The announcement must sit on the middle of the output at any shape.
    {
        std::ofstream centres(app.root/"verification/finish_banner_centres.csv");
        centres<<"width,height,banner_centre,frame_centre,offset\n";
        for(const auto [w,h]:std::initializer_list<std::pair<int,int>>{{640,480},{1280,720},{1600,700},{2560,1080},{900,1200}}){
            std::vector<std::uint32_t> shot(std::size_t(w)*h,0xff000000u);
            OriginalHudState state;state.finishBanner=OriginalHudState::FinishBanner::finish;state.edgeAnchored=true;
            hud.paint(std::span<std::uint32_t>(shot),w,h,state);
            int lo=w,hi=-1;
            for(int y=0;y<h;++y)for(int x=0;x<w;++x){
                const auto c=shot[std::size_t(y)*w+x];
                const int r=int((c>>16)&0xff),g=int((c>>8)&0xff),b=int(c&0xff);
                if(r>170&&g>60&&b<90&&r-b>90){lo=std::min(lo,x);hi=std::max(hi,x);}
            }
            if(hi<0){centres<<w<<','<<h<<",none\n";continue;}
            const double centre=(lo+hi)/2.0;
            centres<<w<<','<<h<<','<<centre<<','<<w/2.0<<','<<(centre-w/2.0)<<"\n";
        }
    }
    std::vector<std::uint32_t> pixels(std::size_t(width)*height);
    const std::array<std::pair<OriginalHudState::FinishBanner,const char*>,4> banners{{
        {OriginalHudState::FinishBanner::finish,"finish"},
        {OriginalHudState::FinishBanner::win,"win"},
        {OriginalHudState::FinishBanner::lose,"lose"},
        {OriginalHudState::FinishBanner::timeUp,"timeup"}}};
    for(const auto& [banner,name]:banners){
        std::fill(pixels.begin(),pixels.end(),0xff204060u);
        OriginalHudState state;state.finishBanner=banner;
        hud.paint(std::span<std::uint32_t>(pixels),width,height,state);
        std::ofstream out(app.root/"verification/finish-banner"/(std::string(name)+".ppm"),std::ios::binary);
        out<<"P6\n"<<width<<" "<<height<<"\n255\n";
        for(const auto pixel:pixels){
            const char rgb[3]={char((pixel>>16)&0xff),char((pixel>>8)&0xff),char(pixel&0xff)};
            out.write(rgb,3);
        }
    }
    std::ofstream report(app.root/"verification/finish_banner.txt");
    report<<"Painted the four race-end announcements from game2d chunks 182 to 185\n";

    // Drive a real race to its timeout and record which announcement is up.
    app.frontend.gameMode=original::OriginalGameMode::LegendOfTheStreets;
    app.frontend.battleProfile=original::makeOriginalFreshBattleProfile();
    app.frontend.battleProfile.setu(16,unsigned(app.frontend.car));
    original::selectOriginalRival(app.frontend.battleProfile,0);
    app.start();
    unsigned raced=0;
    while(raced<40000u&&app.race.phase!=RacePhase::Finished){app.simulate({});++raced;}
    report<<"race finished after "<<raced<<" updates, timeUp "<<app.race.timeUp<<"\n";
    const auto name=[&]{
        if(app.finishBannerDone)return "none";
        if(app.finishBannerTicks<120u)return "finish";
        if(app.race.timeUp)return "timeup";
        return app.battleResult==original::OriginalLegendResult::Loss?"lose":"win";
    };
    for(unsigned step=0;step<400u;++step){
        if(step==0||step==119||step==121||step==399)
            report<<"  after "<<app.finishBannerTicks<<" announcement updates: "<<name()<<"\n";
        app.simulate({});
    }
    report<<"final announcement ticks "<<app.finishBannerTicks<<", done "<<app.finishBannerDone<<"\n";
    return 0;
}
int runLegendRunSmoke(App& app,fs::path evidence={}){
    app.validationMode=true;app.legendVisitSmoke=true;
    app.frontend.gameMode=original::OriginalGameMode::LegendOfTheStreets;
    if(evidence.empty())evidence=app.root/"verification";
    fs::create_directories(evidence);
    std::ofstream report(evidence/"legend_run_smoke.txt");
    if(!original::OriginalLegendVisit::available(app.root)){
        report<<"Legend return artwork unavailable; the run was not played\n";
        return 0;
    }
    app.legendVisit.load(app.root);app.legendVisitLoaded=true;
    const fs::path frames=evidence/"legend-run-frames";
    fs::create_directories(frames);
    app.frontend.battleProfile=original::makeOriginalFreshBattleProfile();
    app.frontend.battleProfile.setu(16,unsigned(app.frontend.car));
    original::selectOriginalRival(app.frontend.battleProfile,0);
    report<<"battle,rival,course,owner_updates,destination,course_clear,points,result_music,next_music\n";
    unsigned battles=0,courseClears=0;
    auto destination=original::OriginalLegendReturnDestination::Select;
    while(battles<64u){
        app.start();
        const auto rival=app.battleProfile.u(24),course=app.battleProfile.u(4);
        // Settle the battle as a win through the source progression.
        app.battleResult=original::recordOriginalLegendResult(app.battleProfile,1u,0u);
        if(app.battleResult!=original::OriginalLegendResult::Win)
            throw std::runtime_error("A won Legend battle was not recorded as a win");
        app.battlePoints=original::awardOriginalLegendPoints(app.battleProfile,0u,0.f);
        app.race.phase=RacePhase::Finished;
        app.battleProgressApplied=true;
        app.battleResults={};app.battleResults.resultStatus=0;
        app.frontend.battleProfile=app.battleProfile;
        if(!app.beginLegendVisit())throw std::runtime_error("The post-result owner did not start");
        const bool clear=app.legendVisit.courseCleared();
        // The last rival's scene is the one that ends the run; play it whole and
        // keep frames from it rather than skipping through.
        const bool finalRival=rival==30u;
        unsigned ticks=0,resultMusic=0;
        while(!app.legendVisit.finished()&&ticks<60u*600u){
            app.legendSkipHeld=!finalRival&&!app.legendVisit.choiceVisible();
            if(app.legendVisit.choiceVisible()&&app.legendVisit.selectedIndex()==0)
                app.legendConfirmPending=true;
            app.advanceLegendVisit(1.0/60.0);
            ++ticks;
            // The result dialogue asks for its own track first; the
            // next-rival step then replaces it with that rival's theme.
            if(!resultMusic&&app.audio.selectionPlaying())resultMusic=app.audio.originalMusicCue();
            if(finalRival&&(ticks==600u||ticks==1500u||ticks==2400u))
                captureLegendVisitFrame(app,frames/("ending-tick"+std::to_string(ticks)+".ppm"),640,480);
        }
        app.legendSkipHeld=false;
        if(!app.legendVisit.finished())throw std::runtime_error("The owner never reached a destination");
        destination=app.legendVisit.destination();
        ++battles;if(clear)++courseClears;
        const auto nextMusic=app.audio.originalMusicCue();
        report<<battles<<','<<rival<<','<<course<<','<<ticks<<','<<unsigned(destination)
            <<','<<(clear?1:0)<<','<<app.battleProfile.u(72)<<','<<resultMusic<<','<<nextMusic<<"\n";report.flush();
        if(resultMusic<3u||resultMusic>=original::originalMusicCueCount)
            throw std::runtime_error("The result dialogue did not request its own music");
        if(destination==original::OriginalLegendReturnDestination::CourseLoad&&
           nextMusic!=app.battleProfile.u(24)+3u)
            throw std::runtime_error("The next-rival dialogue played the wrong rival theme");
        app.finishLegendVisit();
        if(destination!=original::OriginalLegendReturnDestination::CourseLoad)break;
    }
    unsigned beaten=0;for(unsigned i=0;i<31;++i)if(app.battleProfile.byte(116+i)>>4)++beaten;
    report<<"battles "<<battles<<", rivals beaten "<<beaten<<", course clears "<<courseClears
        <<", final destination "<<unsigned(destination)<<"\n";
    if(destination!=original::OriginalLegendReturnDestination::Ending)
        throw std::runtime_error("A won Legend run did not reach the ending");
    if(beaten!=31u)throw std::runtime_error("The ending was reached without beating every rival");
    if(!app.endingActive)throw std::runtime_error("The completed run bypassed the ending");
    for(unsigned tick=0;tick<5500&&app.endingActive;++tick)app.advanceEnding(1./60);
    if(!app.legendRunCompleted)throw std::runtime_error("The ending did not end the session");
    if(!app.menu||app.frontend.stage!=FrontendStage::Title)
        throw std::runtime_error("The completed run did not return the shell to its start");
    report<<"The run reached the source ending after beating all 31 rivals "
        <<"and returned the shell to the title\n";
    return 0;
}
// A losing run against every rival. The source picks the after-race track from
// its own loss table, so this plays each of the 31 losses twice, once finished
// and once timed out, and renders the first two seconds of each through the
// real mixer: a cue that is merely requested proves nothing about the track.
int runLegendLossRun(App& app){
    app.validationMode=true;app.legendVisitSmoke=true;
    app.frontend.gameMode=original::OriginalGameMode::LegendOfTheStreets;
    fs::create_directories(app.root/"verification");
    std::ofstream report(app.root/"verification/legend_loss_run.txt");
    if(!original::OriginalLegendVisit::available(app.root)){
        report<<"Legend return artwork unavailable; the losing run was not played\n";
        return 0;
    }
    app.legendVisit.load(app.root);app.legendVisitLoaded=true;
    app.audio.enabled=true;
    report<<"rival,status,course,owner_updates,destination,music,notes,peak,rendered\n";
    std::map<unsigned,unsigned> byTrack;unsigned visits=0;
    for(const unsigned status:{1u,2u})for(unsigned rival=0;rival<31u;++rival){
        app.frontend.battleProfile=original::makeOriginalFreshBattleProfile();
        app.frontend.battleProfile.setu(16,unsigned(app.frontend.car));
        original::selectOriginalRival(app.frontend.battleProfile,rival);
        app.start();
        const auto course=app.battleProfile.u(4);
        // Timeout records a loss even when ahead, which is the source rule the
        // result lifecycle applies at 05CFAC.
        app.battleResult=original::recordOriginalLegendResult(app.battleProfile,status==2u?0u:1u,1u);
        if(app.battleResult!=original::OriginalLegendResult::Loss)
            throw std::runtime_error("A lost Legend battle was not recorded as a loss");
        app.battlePoints=original::awardOriginalLegendPoints(app.battleProfile,status,0.f);
        app.battleProgressApplied=true;
        app.battleResults={};app.battleResults.resultStatus=status;
        app.frontend.battleProfile=app.battleProfile;
        if(!app.beginLegendVisit())throw std::runtime_error("The post-result owner did not start");
        const auto before=app.audio.selectionStatistics();
        const auto notesBefore=before.notesStarted;
        unsigned ticks=0,rendered=0,music=0;int peak=0;
        while(!app.legendVisit.finished()&&ticks<60u*600u){
            app.legendSkipHeld=!app.legendVisit.choiceVisible();
            app.advanceLegendVisit(1.0/60.0);
            ++ticks;
            if(!music&&app.audio.selectionPlaying())music=app.audio.originalMusicCue();
            // Two seconds of the track itself, through the mixer the game uses.
            if(music&&rendered<120u){
                ++rendered;
                for(unsigned sample=0;sample<735u;++sample){
                    const auto stereo=app.audio.renderStereo(0,0,0,0,false);
                    peak=std::max(peak,std::max(std::abs(int(stereo[0])),std::abs(int(stereo[1]))));
                }
            }
        }
        app.legendSkipHeld=false;
        if(!app.legendVisit.finished())throw std::runtime_error("The losing owner never reached a destination");
        const auto destination=app.legendVisit.destination();
        const auto notes=app.audio.selectionStatistics().notesStarted-notesBefore;
        report<<rival<<','<<status<<','<<course<<','<<ticks<<','<<unsigned(destination)
            <<','<<music<<','<<notes<<','<<peak<<','<<rendered<<"\n";report.flush();
        if(music!=original::originalLegendLossMusic(rival))
            throw std::runtime_error("The loss dialogue played the wrong after-race track");
        if(!notes||!peak)throw std::runtime_error("The loss after-race track produced no sound");
        ++byTrack[music];++visits;
        app.finishLegendVisit();
        app.audio.endResultMusic();
    }
    report<<"losing visits "<<visits;
    for(const auto& [track,plays]:byTrack)
        report<<", cue "<<track<<" ("<<original::originalMusicCueDescriptor(track).filename<<") "<<plays<<" times";
    report<<"\n";
    if(visits!=62u)throw std::runtime_error("The losing run did not cover every rival twice");
    if(byTrack.size()!=3u)throw std::runtime_error("The losing run did not reach all three after-race tracks");
    report<<"Every rival lost twice, finished and timed out; each after-race track "
          <<"was the one the source loss table names, and each one played."<<"\n";
    return 0;
}
// Drives the pre-race challenge headlessly for each of the three records the
// kind rule distinguishes, so the thing that could only be checked by playing has a
// check of its own.
// Reads the driver profiles this machine actually has and reports whether the
// pre-race challenge would run for each. Read-only: it loads them through the
// game's own loader and writes nothing back.
int runPreRaceGateCheck(App& app){
    app.validationMode=true;
    fs::create_directories(app.root/"verification");
    std::ofstream report(app.root/"verification/pre_race_gate.txt");
    const auto describe=[&](const char* where,int slot){
        app.useSaveSlot(slot);
        unsigned examined=0,eligible=0;
        for(unsigned car=0;car<40;++car){
            const auto stored=app.profiles.load(car);
            // Only profiles this machine actually wrote; a Fresh one is the
            // loader's default for a car that has never been played.
            if(stored.origin!=LocalDriverProfiles::Origin::Saved&&
               stored.origin!=LocalDriverProfiles::Origin::Backup)continue;
            ++examined;
            const auto& profile=stored.profile;
            const auto mode=profile.u(0),course=profile.u(4),enemy=profile.u(24);
            const bool ok=mode==0&&course<=8&&enemy<=30;
            if(ok)++eligible;
            const auto record=enemy<=30?profile.byte(116+enemy):0u;
            report<<where<<" car "<<car<<": mode "<<mode<<", course "<<course
                  <<", enemy "<<enemy<<" -> "<<(ok?"challenge runs":"CHALLENGE SKIPPED");
            if(ok)report<<", kind "<<((record>>4)?14:(record&15)?7:0);
            report<<char(10);
        }
        report<<where<<": "<<eligible<<" of "<<examined<<" profiles would show the challenge"<<char(10);
        return examined;
    };
    unsigned total=describe("default",-1);
    for(int slot=0;slot<5;++slot)total+=describe(("slot"+std::to_string(slot+1)).c_str(),slot);
    if(!total)report<<"no driver profiles on this machine"<<char(10);
    return 0;
}
#if defined(IDAS3_RIM_PREVIEW)
// SCENE_SKIP=1 --verify-pre-race-dialogue: Start tapped ten times a second through the real scenes.
int runSceneSkip(App& app){
    unsigned bad=0;std::ofstream out("scene-skip.txt");app.legendVisitSmoke=true;if(!app.renderer.initialize(nullptr,640,480,true))throw std::runtime_error(app.renderer.error);
    const auto tap=[&](int i){const bool down=i%6<3;app.input={};app.input.down[VK_ESCAPE]=down;app.input.pressed[VK_ESCAPE]=i%6==0;};
    const auto tell=[&](const char* name,int frame){const int fade=name[6]=='\''?120:0;const bool ok=frame>=59+fade&&frame<=80+fade;bad+=!ok;out<<(ok?"ok ":"BAD ")<<name<<" skipped at frame "<<frame<<std::endl;};
    const auto run=[&](const char* name,auto&& draw,auto&& skipped){for(int i=0;i<600;++i){tap(i);draw();if(skipped()){tell(name,i);return;}}tell(name,-1);};
    auto& f=app.frontend;
    f.battleProfile=original::makeOriginalFreshBattleProfile();f.battleProfile.setu(16,unsigned(f.car));original::selectOriginalRival(f.battleProfile,0);
    f.gameMode=original::OriginalGameMode::LegendOfTheStreets;
    if(!app.beginPreRaceDialogue())throw std::runtime_error("no rival talk");
    run("rival talk before",[&]{app.renderPreRaceDialogue(1/60.);},[&]{return app.preRaceDialogue.state().skip;});app.preRaceDialogueActive=false;
    app.battleProfile=f.battleProfile;app.battleProfile.setByte(116,0x10);app.battle=true;app.bunta=false;app.menu=false;app.paused=false;app.battleResults.resultStatus=0;
    if(!app.beginLegendVisit())throw std::runtime_error("no rival talk after");
    run("rival talk after",[&]{app.renderLegendVisit(1/60.);},[&]{return app.legendVisit.dialogueState().skip;});
    int i=0;for(;i<3000&&!(app.legendTalkOpen==false&&app.legendVisit.dialogueState().phase==0);++i){app.input={};if(app.legendVisit.choiceVisible())app.legendConfirmPending=true;app.renderLegendVisit(1/60.);if(!app.legendVisitActive)break;}
    if(app.legendVisitActive&&i<3000)run("next rival's talk",[&]{app.renderLegendVisit(1/60.);},[&]{return app.legendVisit.dialogueState().skip;});else out<<"no next talk reached "<<i<<std::endl;
    app.legendVisitActive=false;
    f.gameMode=original::OriginalGameMode::BuntaChallenge;
    if(!app.beginBuntaVisit(true))throw std::runtime_error("no Bunta");
    run("Bunta",[&]{app.renderBuntaVisit(1/60.);},[&]{return app.buntaVisit.dialogueState().skip;});app.buntaVisitActive=false;
    if(!f.storyAvailable())throw std::runtime_error("no story");
    app.storyStage=0;while(!f.story.stages[std::size_t(app.storyStage)].talks[2])++app.storyStage;
    app.playStory(App::StoryStep::Manga);
    run("story comic, then its fade",[&]{app.renderStoryVisit(1/60.);},[&]{return app.storyStep==App::StoryStep::Before;});
    app.playStory(App::StoryStep::Lost);
    run("story talk, then its fade",[&]{app.renderStoryVisit(1/60.);},[&]{return app.storyStep==App::StoryStep::Continue;});
    run("story rematch question",[&]{app.renderStoryVisit(1/60.);},[&]{return app.storyContinue.chosen;});
    app.closeStoryScene();
    app.beginEnding();
    run("ending",[&]{app.renderEnding(1/60.);},[&]{return app.ending.timeline.phase>=6;});
    run("ending's last card",[&]{app.renderEnding(1/60.);},[&]{return !app.endingActive||app.ending.timeline.finished;});
    out<<(bad?"FAILED":"PASS")<<std::endl;return bad?1:0;
}
#endif
int runPreRaceDialogueSmoke(App& app){
    app.validationMode=true;app.preRaceDialogueSmoke=true;
#if defined(IDAS3_RIM_PREVIEW)
    if(std::getenv("SCENE_SKIP"))return runSceneSkip(app);
#endif
    app.frontend.gameMode=original::OriginalGameMode::LegendOfTheStreets;
    fs::create_directories(app.root/"verification");
    std::ofstream report(app.root/"verification/pre_race_dialogue.txt");
    if(!original::OriginalRivalDialogScene::available(app.root)){
        report<<"Rival dialogue artwork unavailable; challenge not exercised"<<char(10);
        return 0;
    }
    const fs::path frames=app.root/"verification/pre-race-dialogue";
    fs::create_directories(frames);
    struct Case {const char* name;std::uint8_t record;unsigned expectedKind;};
    // wins ? 14 : losses ? 7 : 0, as original_legend_return.cpp selects it.
    const Case cases[]{{"unmet",0x00,0},{"beaten-me",0x01,7},{"i-beat-them",0x10,14}};
    unsigned checked=0;
    for(const auto& one:cases){
        app.frontend.battleProfile=original::makeOriginalFreshBattleProfile();
        app.frontend.battleProfile.setu(16,unsigned(app.frontend.car));
        original::selectOriginalRival(app.frontend.battleProfile,0);
        app.frontend.battleProfile.setByte(116,one.record);
        if(!app.beginPreRaceDialogue())
            throw std::runtime_error(std::string("The challenge did not start for ")+one.name);
        const auto kind=app.preRaceDialogue.state().kind;
        if(kind!=one.expectedKind)
            throw std::runtime_error(std::string("The challenge chose kind ")+std::to_string(kind)+
                " for "+one.name+" instead of "+std::to_string(one.expectedKind));
        unsigned ticks=0,lit=0;
        while(!app.preRaceDialogue.closed()&&ticks<60u*60u){
            app.advancePreRaceDialogue(FixedClock::step,false);
            if(ticks==120u){
                std::vector<std::uint32_t> canvas(std::size_t(640)*480,0xff000000u);
                unityUiClear(canvas.data(),640,480,0xff000000u);
                app.preRaceDialogue.paint(canvas,640,480);
                for(const auto pixel:canvas)if((pixel&0xffffffu)!=0)++lit;
                std::ofstream out(frames/(std::string(one.name)+".ppm"),std::ios::binary);
                out<<"P6"<<char(10)<<640<<" "<<480<<char(10)<<"255"<<char(10);
                for(const auto pixel:canvas){
                    const char rgb[3]{char(pixel>>16),char(pixel>>8),char(pixel)};out.write(rgb,3);}
            }
            ++ticks;
        }
        if(!app.preRaceDialogue.closed())
            throw std::runtime_error(std::string("The challenge never closed for ")+one.name);
        if(lit<2000u)
            throw std::runtime_error(std::string("The challenge painted almost nothing for ")+one.name);
        report<<one.name<<": started, kind "<<kind<<", closed after "<<ticks<<" ticks, "
              <<lit<<" pixels lit"<<char(10);
        ++checked;
        app.preRaceDialogueActive=false;
    }
    report<<"PASS the pre-race challenge starts, picks its kind and closes for all "
          <<checked<<" records"<<char(10);
    return 0;
}
int runLegendVisitSmoke(App& app){
    app.validationMode=true;app.legendVisitSmoke=true;
    app.frontend.gameMode=original::OriginalGameMode::LegendOfTheStreets;
    fs::create_directories(app.root/"verification");
    std::ofstream report(app.root/"verification/legend_visit_smoke.txt");
    if(!original::OriginalLegendVisit::available(app.root)){
        report<<"Legend return artwork unavailable; visit not exercised\n";
        return 0;
    }
    const fs::path frames=app.root/"verification/legend-visit-frames";
    fs::create_directories(frames);
    app.frontend.battleProfile=original::makeOriginalFreshBattleProfile();
    app.frontend.battleProfile.setu(16,unsigned(app.frontend.car));
    original::selectOriginalRival(app.frontend.battleProfile,0);app.start();
    app.multiplayer.active=true;
    if(app.retireLegendRace())throw std::runtime_error("Online retirement was accepted");
    app.multiplayer.active=false;app.paused=true;
    if(!app.retireLegendRace()||!app.race.timeUp||app.battleResults.resultStatus!=2||
            app.battleProfile.byte(116)!=1||!app.pendingResultSetup||app.paused||app.vsActive)
        throw std::runtime_error("Retire did not settle exactly one timeout loss");
    const auto retired=app.battleProfile.words;
    if(app.retireLegendRace())throw std::runtime_error("Retirement applied twice");
    app.settleBattleResult(false);
    if(app.battleProfile.words!=retired)throw std::runtime_error("Retirement points repeated");
    if(!app.beginLegendVisit()||app.legendVisit.dialogueState().kind!=21)
        throw std::runtime_error("Retirement did not select the timeout cutscene");
    app.legendVisitActive=false;
    report<<"PASS retirement timeout/loss/once-only/online guards and original kind21 cutscene\n";
    report<<"loading return artwork\n";report.flush();
    app.legendVisit.load(app.root);
    app.legendVisitLoaded=true;
    report<<"artwork loaded\n";report.flush();
    for(const unsigned status:{0u,1u})for(const bool accept:{false,true}){
        app.frontend.battleProfile=original::makeOriginalFreshBattleProfile();
        app.frontend.battleProfile.setu(16,unsigned(app.frontend.car));
        original::selectOriginalRival(app.frontend.battleProfile,0);
        app.battleProfile=app.frontend.battleProfile;
        app.battleProfile.setByte(116,std::uint8_t(status?0x01:0x10));
        app.battle=true;app.bunta=false;app.menu=false;app.paused=false;
        app.battleResults.resultStatus=status;
        if(!app.beginLegendVisit())throw std::runtime_error("Legend visit did not start after a settled result");
        unsigned ticks=0;
        int confirmedKind=-1;
        std::set<unsigned> seen;
        while(!app.legendVisit.finished()&&ticks<60u*240u){
            // One press per prompt, as a player gives it. Holding confirm every
            // frame is not how the owner is driven.
            const bool prompting=app.legendVisit.choiceVisible()&&app.legendVisit.selectedIndex()==0;
            const int kindNow=prompting?int(app.legendVisit.choiceKind()):-1;
            if(accept&&prompting&&kindNow!=confirmedKind){app.legendConfirmPending=true;confirmedKind=kindNow;}
            if(!prompting)confirmedKind=-1;
            app.advanceLegendVisit(1.0/60.0);
            ++ticks;
            // Unconditional stills, so a frame is kept whether or not a prompt
            // happens to be up at that tick.
            if(accept&&(ticks==600u||ticks==1800u||ticks==2600u||ticks==3000u||ticks==5000u||ticks==5900u||ticks==6300u))
                captureLegendVisitFrame(app,frames/("status"+std::to_string(status)
                    +"-t"+std::to_string(ticks)+(app.legendVisit.choiceVisible()?"-prompt":"-scene")+".ppm"),640,480);
            if(!app.legendVisit.choiceVisible())continue;
            // One capture the first time each distinct prompt appears.
            const auto kind=unsigned(app.legendVisit.choiceKind());
            if(!seen.count(kind)){
                seen.insert(kind);
                const char* names[]={"continue-after-loss","continue-after-win","rematch","new-challenger"};
                report<<"  status "<<status<<(accept?" accepted":" declined")<<" prompt "
                    <<(kind<4?names[kind]:"?")<<" at tick "<<ticks<<"\n";report.flush();
                captureLegendVisitFrame(app,frames/("status"+std::to_string(status)
                    +(accept?"-accept-":"-decline-")+(kind<4?names[kind]:"x")+".ppm"),640,480);
                // The same state at the player's resolution, to separate a
                // painter placement fault from a Unity presentation one.
                captureLegendVisitFrame(app,frames/("status"+std::to_string(status)
                    +(accept?"-accept-":"-decline-")+(kind<4?names[kind]:"x")+"-720p.ppm"),1280,720);
            }
        }
        if(!app.legendVisit.finished())throw std::runtime_error("Legend visit never reached a destination");
        const auto destination=app.legendVisit.destination();
        const auto rivalBefore=app.battleProfile.u(24);
        app.finishLegendVisit();
        if(app.legendVisitActive)throw std::runtime_error("Legend visit stayed active after it finished");
        if(destination==original::OriginalLegendReturnDestination::CourseLoad){
            if(app.menu||!app.battle)throw std::runtime_error("Accepted Legend visit did not race the next rival");
            if(app.battleProfile.u(24)!=rivalBefore)throw std::runtime_error("The raced rival is not the one the owner selected");
        }else if(!app.menu||app.frontend.stage!=FrontendStage::Course)
            throw std::runtime_error("Declined Legend visit did not hand control back to selection");
        if(accept&&destination!=original::OriginalLegendReturnDestination::CourseLoad
            &&destination!=original::OriginalLegendReturnDestination::Select)
            throw std::runtime_error("Accepted Legend visit did not continue the session");
        report<<"status "<<status<<(accept?" accepted":" declined")<<": "<<ticks
            <<" owner updates, destination "<<unsigned(destination)
            <<(destination==original::OriginalLegendReturnDestination::CourseLoad
                ?", racing rival "+std::to_string(app.battleProfile.u(24)):std::string(", back at selection"))<<"\n";
        report.flush();
    }
    // The start button the owner advertises must actually shorten the scripted
    // pages rather than only drawing the prompt.
    {
        app.frontend.battleProfile=original::makeOriginalFreshBattleProfile();
        app.frontend.battleProfile.setu(16,unsigned(app.frontend.car));
        original::selectOriginalRival(app.frontend.battleProfile,0);
        app.battleProfile=app.frontend.battleProfile;
        app.battleProfile.setByte(116,0x10);
        app.battle=true;app.bunta=false;app.menu=false;app.paused=false;
        app.battleResults.resultStatus=0;
        if(!app.beginLegendVisit())throw std::runtime_error("Legend visit did not start for the skip route");
        unsigned ticks=0;
        while(!app.legendVisit.finished()&&ticks<60u*240u){
            app.legendSkipHeld=!app.legendVisit.choiceVisible();
            if(app.legendVisit.choiceVisible()&&app.legendVisit.selectedIndex()==0)
                app.legendConfirmPending=true;
            app.advanceLegendVisit(1.0/60.0);
            ++ticks;
        }
        app.legendSkipHeld=false;
        if(!app.legendVisit.finished())throw std::runtime_error("Skipped Legend visit never reached a destination");
        const auto destination=app.legendVisit.destination();
        const auto rivalBefore=app.battleProfile.u(24);
        app.finishLegendVisit();
        if(ticks>=5751u)throw std::runtime_error("The start button did not skip the scripted dialogue");
        if(destination==original::OriginalLegendReturnDestination::CourseLoad
            &&(app.menu||!app.battle||app.battleProfile.u(24)!=rivalBefore))
            throw std::runtime_error("Skipped Legend visit did not race the next rival");
        report<<"skipped: "<<ticks<<" owner updates, destination "<<unsigned(destination)<<"\n";
    }
    report<<"All four post-result routes finished: declining ends the session at selection, ""accepting races the rival the owner selected, and the start button skips the dialogue\n";
    return 0;
}
int runLegendBattleSmoke(App& app){
    app.validationMode=true;app.frontend.gameMode=original::OriginalGameMode::LegendOfTheStreets;
    fs::create_directories(app.root/"verification");std::ofstream report(app.root/"verification/legend_battle_smoke.csv");
    report<<"enemy,model,condition,player_ticks,rival_ticks,player_travel,rival_displacement,remaining6000\n";
    for(unsigned enemy=0;enemy<31;++enemy){
        app.frontend.battleProfile=original::makeOriginalFreshBattleProfile();app.frontend.battleProfile.setu(16,unsigned(app.frontend.car));
        original::selectOriginalRival(app.frontend.battleProfile,enemy);app.start();
        const auto start=app.rivalVehicle.position;
        for(unsigned tick=0;tick<900;++tick){
            const auto projection=app.projectRacePosition(app.vehicle.position);
            const float look=std::max(10.f,std::max(0.f,app.vehicle.speed)*.65f);
            const auto target=app.sampleRaceDistance(projection.sample.distance+look).center-app.vehicle.position;
            const float angle=wrapAngle(std::atan2(target.x,target.z)-app.vehicle.yaw);
            DriverInput input;input.automatic=true;input.steer=-std::clamp(std::atan2(2*app.config.wheelbase*std::sin(angle),look)/recoveredSteeringLimit,-.75f,.75f);
            input.throttle=app.vehicle.speed<18?.7f:.05f;input.brake=app.vehicle.speed>20?.3f:0;
            app.simulate(input);
        }
        const float moved=length(app.rivalVehicle.position-start);
        const float gap=app.battleMetrics.advantage(app.originalRace.state().progress,app.originalRace.state().rivalProgress);
        report<<enemy<<','<<app.loadedRivalCar<<','<<app.presentedSession().selection().physics.conditionCode<<','<<app.vehicle.tick<<','<<app.originalSession.rivalFrameCounter()<<','<<app.vehicle.travel<<','<<moved<<','<<app.race.remaining6000<<'\n';report.flush();
        if(!app.battle||!app.rivalVisible||app.loadedRivalCar!=int(original::originalRival(enemy).car)||app.vehicle.travel<5||!std::isfinite(moved)||moved<5||!std::isfinite(gap))
            throw std::runtime_error("Original Legend battle did not advance enemy "+std::to_string(enemy));
    }
    app.frontend.battleProfile=original::makeOriginalFreshBattleProfile();app.frontend.battleProfile.setu(16,unsigned(app.frontend.car));
    original::selectOriginalRival(app.frontend.battleProfile,0);app.start();
    for(unsigned tick=0;tick<20000&&app.race.phase!=RacePhase::Finished;++tick)app.simulate({});
    if(!app.race.timeUp||!app.battleProgressApplied||app.battleProfile.byte(116)!=1||app.battleProfile.u(72)!=1000||app.battlePoints.total!=1000)throw std::runtime_error("Natural Legend timeout failed to record one loss and participation points");
    const auto settled=app.battleProfile.words;
    for(unsigned tick=0;tick<180;++tick)app.simulate({});
    if(app.battleProfile.words!=settled||app.frontend.battleProfile.words!=settled)throw std::runtime_error("Settled Legend result was applied more than once or lost before menu");
    std::ofstream timeout(app.root/"verification/legend_timeout_progress.txt");
    timeout<<"Natural Legend timeout; no forced timer/result writes\nElapsed6000: "<<app.race.elapsed6000<<"\nEnemy0 result byte: "<<unsigned(app.battleProfile.byte(116))<<"\nPoints awarded: "<<app.battlePoints.total<<"\nPoints balance: "<<app.battleProfile.u(72)<<"\nRepeated settled frames: 180\nUser profile writes disabled in diagnostic mode\n";
    return 0;
}
int runBuntaBattleSmoke(App& app){
    app.validationMode=true;app.frontend.gameMode=original::OriginalGameMode::BuntaChallenge;
    fs::create_directories(app.root/"verification");std::ofstream report(app.root/"verification/bunta_battle_smoke.csv");
    report<<"menu_course,level,course,enemy,model,condition,player_ticks,rival_ticks,player_travel,rival_displacement,initial6000\n";
    for(unsigned index=0;index<8;++index)for(unsigned level:{0u,10u,11u,15u,16u}){
        auto& p=app.frontend.battleProfile;p=original::makeOriginalFreshBattleProfile();p.setu(0,2);p.setu(16,unsigned(app.frontend.car));p.setu(72,10000);
        for(unsigned i=0;i<8;++i)p.setu(1080+i*4,level);
        original::selectOriginalBuntaCourse(p,index);const auto expected=original::makeOriginalBuntaRaceSetup(p,2);
        app.start();const auto rivalStart=app.rivalVehicle.position;const auto initial=app.race.remaining6000;
        if(initial!=std::int32_t(expected.initialTime6000)||!app.bunta||!app.battle||!app.rivalVisible)throw std::runtime_error("Bunta race did not bind its original opponent/timer");
        for(unsigned tick=0;tick<900;++tick){
            const auto projection=app.projectRacePosition(app.vehicle.position);const float look=std::max(10.f,std::max(0.f,app.vehicle.speed)*.65f);
            const auto target=app.sampleRaceDistance(projection.sample.distance+look).center-app.vehicle.position;
            const float angle=wrapAngle(std::atan2(target.x,target.z)-app.vehicle.yaw);
            DriverInput input;input.automatic=true;input.steer=-std::clamp(std::atan2(2*app.config.wheelbase*std::sin(angle),look)/recoveredSteeringLimit,-.75f,.75f);
            input.throttle=app.vehicle.speed<18?.7f:.05f;input.brake=app.vehicle.speed>20?.3f:0;app.simulate(input);
        }
        const auto moved=length(app.rivalVehicle.position-rivalStart);
        report<<index<<','<<level<<','<<app.courseIndex<<','<<app.loadedRivalEnemy<<','<<app.loadedRivalCar<<','<<app.presentedSession().selection().physics.conditionCode<<','<<app.vehicle.tick<<','<<app.originalSession.rivalFrameCounter()<<','<<app.vehicle.travel<<','<<moved<<','<<initial<<'\n';report.flush();
        if(app.vehicle.travel<5||!std::isfinite(moved)||moved<5)throw std::runtime_error("Bunta race did not advance both original actors");
    }
    auto& p=app.frontend.battleProfile;p=original::makeOriginalFreshBattleProfile();p.setu(0,2);p.setu(16,unsigned(app.frontend.car));p.setu(72,10000);
    original::selectOriginalBuntaCourse(p,0);app.start();
    for(unsigned tick=0;tick<20000&&app.race.phase!=RacePhase::Finished;++tick)app.simulate({});
    if(!app.race.timeUp||!app.battleProgressApplied||app.battleProfile.u(1080)!=0||app.battleProfile.u(72)!=9000||!app.buntaPoints.deduction)throw std::runtime_error("Bunta timeout did not apply original loss/points");
    const auto settled=app.battleProfile.words;for(unsigned i=0;i<180;++i)app.simulate({});
    if(app.battleProfile.words!=settled)throw std::runtime_error("Bunta settled result applied twice");
    std::ofstream timeout(app.root/"verification/bunta_timeout_progress.txt");timeout<<"Natural Bunta timeout, no forced result/timer writes\nLevel: "<<app.battleProfile.u(1080)<<"\nPoints deducted: "<<app.buntaPoints.total<<"\nBalance: "<<app.battleProfile.u(72)<<"\nUser profile writes disabled in diagnostic mode\n";
    return 0;
}

// Measures the three things a player actually feels: how hard the car
// accelerates, what a wall costs, and how much lateral grip it has. The
// solver is bit-exact against the original, so any complaint has to be
// answered with numbers rather than by re-reading the solver.
int runHandlingAudit(App& app){
    app.validationMode=true;app.wet=false;app.profile=0;app.automatic=true;
    fs::create_directories(app.root/"verification");
    std::ofstream report(app.root/"verification/handling_audit.csv");
    report<<"car,course,test,metric,value\n";
    const auto line=[&](int car,const char* course,const char* test,const char* metric,double value){
        report<<car<<','<<course<<','<<test<<','<<metric<<','<<value<<'\n';report.flush();
    };
    // Akina downhill, the course the game is known by.
    for(int car:{0,1,2}){
        app.frontend.car=car;app.courseIndex=3;app.reverse=false;app.start();
        while(app.race.phase==RacePhase::Countdown)app.simulate({});

        // ---- 1. straight-line acceleration, throttle pinned, line followed ----
        double t60=-1,t100=-1,t150=-1;float top=0;int tick=0;
        float steer=0;
        for(;tick<60*90&&app.race.phase!=RacePhase::Finished;++tick){
            const auto p=app.projectRacePosition(app.vehicle.position);
            const float speed=std::max(0.f,app.vehicle.speed);
            const float look=std::max(8.f,speed*.6f);
            const Vec3 aim=app.sampleRaceDistance(p.sample.distance+look).center-app.vehicle.position;
            const float angle=wrapAngle(std::atan2(aim.x,aim.z)-app.vehicle.yaw);
            const float demand=std::clamp(std::atan2(2*app.config.wheelbase*std::sin(angle),look)/recoveredSteeringLimit,-.9f,.9f);
            steer+=std::clamp(demand-steer,-.08f,.08f);
            DriverInput d;d.automatic=true;d.steer=-steer;d.throttle=1.f;d.brake=0.f;
            app.simulate(d);
            const float kmh=app.vehicle.speedKmh();top=std::max(top,kmh);
            if(t60<0&&kmh>=60)t60=tick/60.0;
            if(t100<0&&kmh>=100)t100=tick/60.0;
            if(t150<0&&kmh>=150)t150=tick/60.0;
            if(t150>=0)break;
        }
        // Tick-by-tick launch trace: a discontinuity means an impulse, a smooth
        // ramp means the solver really is producing this acceleration.
        if(car==0){
            app.start();
            std::ofstream trace(app.root/"verification/launch_trace.csv");
            trace<<"tick,phase,countdown,speed_kmh,rpm,gear,throttle,travel"<<char(10);
            float tstr=0;
            for(int i=0;i<60*60;++i){
                // follow the road so the run is not ended by a barrier, but
                // never lift: this is a full-throttle run to terminal speed
                const auto pp=app.projectRacePosition(app.vehicle.position);
                const float sp=std::max(0.f,app.vehicle.speed);
                const float lk=std::max(8.f,sp*.6f);
                const Vec3 am=app.sampleRaceDistance(pp.sample.distance+lk).center-app.vehicle.position;
                const float an=wrapAngle(std::atan2(am.x,am.z)-app.vehicle.yaw);
                const float dm=std::clamp(std::atan2(2*app.config.wheelbase*std::sin(an),lk)/recoveredSteeringLimit,-.9f,.9f);
                tstr+=std::clamp(dm-tstr,-.08f,.08f);
                DriverInput d;d.automatic=true;d.throttle=1.f;d.steer=-tstr;
                app.simulate(d);
                trace<<i<<','<<int(app.race.phase)<<','<<app.race.countdown<<','
                     <<app.vehicle.speedKmh()<<','<<app.vehicle.rpm<<','<<app.vehicle.gear<<','
                     <<app.vehicle.throttle<<','<<app.vehicle.travel<<char(10);
            }
        }
        // Cross-check the published speed against ground actually covered:
        // vehicle.speed is the solver's 0x238, vehicle.velocity is a position
        // delta, so a mismatch is a unit fault at the publish boundary.
        {
            app.start();while(app.race.phase==RacePhase::Countdown)app.simulate({});
            float st=0;double travelStart=app.vehicle.travel;int t0=int(app.vehicle.tick);
            for(int i=0;i<60*8;++i){
                const auto pp=app.projectRacePosition(app.vehicle.position);
                const float sp=std::max(0.f,app.vehicle.speed);
                const float lk=std::max(8.f,sp*.6f);
                const Vec3 am=app.sampleRaceDistance(pp.sample.distance+lk).center-app.vehicle.position;
                const float an=wrapAngle(std::atan2(am.x,am.z)-app.vehicle.yaw);
                const float dm=std::clamp(std::atan2(2*app.config.wheelbase*std::sin(an),lk)/recoveredSteeringLimit,-.9f,.9f);
                st+=std::clamp(dm-st,-.08f,.08f);
                DriverInput d;d.automatic=true;d.steer=-st;d.throttle=1.f;
                app.simulate(d);
            }
            const double seconds=double(int(app.vehicle.tick)-t0)/60.0;
            const double metres=app.vehicle.travel-travelStart;
            line(car,"akina","units","published_kmh",app.vehicle.speedKmh());
            line(car,"akina","units","position_delta_kmh",length(app.vehicle.velocity)*3.6);
            line(car,"akina","units","mean_kmh_from_travel",seconds>0?metres/seconds*3.6:-1);
            line(car,"akina","units","metres_in_8s",metres);
        }
        line(car,"akina","accel","sec_0_60kmh",t60);
        line(car,"akina","accel","sec_0_100kmh",t100);
        line(car,"akina","accel","sec_0_150kmh",t150);
        line(car,"akina","accel","top_kmh_90s",top);

        // ---- 2. what a wall costs: hold full lock into the barrier ----
        app.start();while(app.race.phase==RacePhase::Countdown)app.simulate({});
        // build speed on the racing line first
        steer=0;
        for(int i=0;i<60*12;++i){
            const auto p=app.projectRacePosition(app.vehicle.position);
            const float speed=std::max(0.f,app.vehicle.speed);
            const float look=std::max(8.f,speed*.6f);
            const Vec3 aim=app.sampleRaceDistance(p.sample.distance+look).center-app.vehicle.position;
            const float angle=wrapAngle(std::atan2(aim.x,aim.z)-app.vehicle.yaw);
            const float demand=std::clamp(std::atan2(2*app.config.wheelbase*std::sin(angle),look)/recoveredSteeringLimit,-.9f,.9f);
            steer+=std::clamp(demand-steer,-.08f,.08f);
            DriverInput d;d.automatic=true;d.steer=-steer;d.throttle=1.f;
            app.simulate(d);
        }
        const float approach=app.vehicle.speedKmh();
        float atContact=-1,lowest=1e9f,peakImpact=0;int contactTicks=0;
        for(int i=0;i<60*6;++i){
            DriverInput d;d.automatic=true;d.steer=1.f;d.throttle=1.f; // full lock into the wall, still on power
            app.simulate(d);
            if(app.vehicle.wallContact){
                if(atContact<0)atContact=app.vehicle.speedKmh();
                ++contactTicks;peakImpact=std::max(peakImpact,app.vehicle.wallImpactSpeed);
            }
            if(atContact>=0)lowest=std::min(lowest,app.vehicle.speedKmh());
        }
        line(car,"akina","wall","approach_kmh",approach);
        line(car,"akina","wall","speed_at_contact_kmh",atContact);
        line(car,"akina","wall","lowest_kmh_after_contact",lowest>1e8f?-1:lowest);
        line(car,"akina","wall","kmh_scrubbed",(atContact>=0&&lowest<1e8f)?atContact-lowest:-1);
        line(car,"akina","wall","contact_ticks",contactTicks);
        line(car,"akina","wall","peak_impact_value",peakImpact);

        // ---- 3. lateral grip: steady steer, peak sustained lateral g ----
        app.start();while(app.race.phase==RacePhase::Countdown)app.simulate({});
        for(int i=0;i<60*10;++i){DriverInput d;d.automatic=true;d.throttle=1.f;app.simulate(d);}
        float peakLat=0,peakSlip=0,latAtPeak=0;
        for(int i=0;i<60*8;++i){
            DriverInput d;d.automatic=true;d.steer=.55f;d.throttle=.35f;
            app.simulate(d);
            const float g=std::abs(app.vehicle.lateralAcceleration)/9.80665f;
            if(g>peakLat){peakLat=g;latAtPeak=app.vehicle.speedKmh();}
            peakSlip=std::max(peakSlip,std::abs(app.vehicle.slip));
        }
        line(car,"akina","grip","peak_lateral_g",peakLat);
        line(car,"akina","grip","kmh_at_peak_g",latAtPeak);
        line(car,"akina","grip","peak_slip",peakSlip);
    }
    return 0;
}

// Every physics table is indexed by selection.vehicleIndex. If the cars all
// drive the same, either these rows are identical or the index is wrong, so
// print what the session actually resolved rather than inferring it.
int runParameterDump(App& app){
    app.validationMode=true;app.wet=false;app.profile=0;app.automatic=true;
    fs::create_directories(app.root/"verification");
    std::ofstream report(app.root/"verification/vehicle_parameters.csv");
    report<<"car,folder,profileIndex,maximumGear,workingBase,lower,upper,divisor,"
            "lossCap,lossGrowth,frame451C,frame866C,angular08,angular0C,"
            "profileWord0,profileWord1,profileWord2,profileWord3\n";
    const auto hex=[](std::uint32_t v){std::ostringstream o;o<<"0x"<<std::hex<<v;return o.str();};
    for(int car=0;car<35;++car){
        app.frontend.car=car;app.courseIndex=3;app.reverse=false;
        try{ app.start(); }
        catch(const std::exception& e){ report<<car<<",<start failed: "<<e.what()<<">\n";report.flush();continue; }
        const auto& p=app.presentedSession().parameters();
        report<<car<<','<<originalCarFolders.at(std::size_t(car))<<','
              <<p.transmission.profileIndex<<','<<p.transmission.maximumGear<<','
              <<p.transmission.workingBase<<','<<p.transmission.lower<<','
              <<p.transmission.upper<<','<<p.transmission.divisor<<','
              <<p.loss.cap0C284F80<<','<<p.loss.growth0C284F84<<','
              <<p.frame.table0C28451C<<','<<p.frame.table0C28866C<<','
              <<p.angular.carRecord0C283F18_08<<','<<p.angular.carRecord0C283F18_0C<<','
              <<hex(p.profile.words[0])<<','<<hex(p.profile.words[1])<<','
              <<hex(p.profile.words[2])<<','<<hex(p.profile.words[3])<<'\n';
        report.flush();
    }
    return 0;
}
int runCourseMatrix(App& app){
    app.validationMode=true;app.wet=false;app.profile=0;app.automatic=true;fs::create_directories(app.root/"verification");
    std::ofstream report(app.root/"verification"/"course_drive_matrix.csv");report<<"course,reverse,finished,ticks,progress,length,wall_ticks,max_speed_kmh\n";int failures=0;
    for(int course=0;course<9;course++)for(bool reverse:{false,true}){
        app.courseIndex=course;app.reverse=reverse;app.start();float steer=0,maxSpeed=0;int walls=0;
        for(int i=0;i<60*1200&&app.race.phase!=RacePhase::Finished;i++){
            auto p=app.projectRacePosition(app.vehicle.position);float speed=std::max(0.f,app.vehicle.speed);float look=std::max(6.f,speed*.55f),targetSpeed=22;
            for(float offset:{8.f,18.f,32.f,50.f}){float curvature=std::abs(app.sampleRaceDistance(p.sample.distance+offset).curvature);targetSpeed=std::min(targetSpeed,std::sqrt(4.5f/std::max(.001f,curvature)));}
            targetSpeed=std::clamp(targetSpeed,7.f,22.f);
            Vec3 aim=app.sampleRaceDistance(p.sample.distance+look).center-app.vehicle.position;
            float angle=wrapAngle(std::atan2(aim.x,aim.z)-app.vehicle.yaw);
            float demand=std::clamp(std::atan2(2*app.config.wheelbase*std::sin(angle),look)/recoveredSteeringLimit,-.92f,.92f);
            steer+=std::clamp(demand-steer,-.07f,.07f);
            DriverInput d;d.steer=-steer;d.throttle=std::clamp((targetSpeed-speed)*.6f,0.f,.9f);d.brake=std::clamp((speed-targetSpeed)*.3f,0.f,.8f);
            app.simulate(d);walls+=app.vehicle.wallContact;maxSpeed=std::max(maxSpeed,app.vehicle.speedKmh());
            if(!std::isfinite(app.vehicle.position.x)||!std::isfinite(app.vehicle.yaw))break;
        }
        bool done=app.race.phase==RacePhase::Finished&&!app.race.timeUp;if(!done)++failures;
        report<<app.course.name<<','<<reverse<<','<<done<<','<<app.race.ticks<<','<<app.progress<<','<<app.course.length<<','<<walls<<','<<maxSpeed<<'\n';report.flush();
    }
    return failures?3:0;
}
#endif // desktop window and offline diagnostics
}
#if !defined(IDAS3_PORTABLE_SCENE)
int runEngineDrivingCheck(App& app,bool tireCheck=false){
    app.validationMode=true;app.courseIndex=3;app.reverse=false;app.wet=false;app.night=false;app.automatic=true;
    app.frontend.gameMode=original::OriginalGameMode::TimeAttack;
    const auto destination=app.root/(tireCheck?"verification/native-tire-live":"verification/native-tire-live/engine-regression");fs::create_directories(destination);
    std::ofstream report(destination/"application.csv");report<<"car,upgrade,condition,wet,simulation_frames,pcm_frames,dry_rms,mix_rms,clipped_samples,release_cues,backfire_cues,dropped_frames,underflow_frames,travel,tire_cues,tire_samples,tire_rms,tire_cue_mask,max_tire_strength,max_tire_speed\n";
    const std::vector<std::pair<unsigned,unsigned>> cases=tireCheck?std::vector<std::pair<unsigned,unsigned>>{{8,0},{8,1},{8,2}}:std::vector<std::pair<unsigned,unsigned>>{{0,0},{0,6},{8,2},{19,2}};
    for(auto [car,variant]:cases){
        const unsigned upgrade=tireCheck?2:variant;
        if(tireCheck){app.courseIndex=variant==2?8:3;app.wet=variant!=0;app.night=variant==2;}
        app.frontend.car=int(car);app.frontend.battleProfile=original::makeOriginalFreshBattleProfile();
        auto& profile=app.frontend.battleProfile;profile.setu(16,car);profile.setByte(164,std::uint8_t(upgrade));profile.setByte(162,1);profile.setByte(166,1);
        app.start();app.audio.enabled=true;app.audio.scene(false,false,false);
        const unsigned frameCount=tireCheck?1500:900;std::vector<short> recording;recording.reserve(frameCount*735*2);double energy=0;unsigned clipped=0;
        for(unsigned frame=0;frame<frameCount;++frame){
            DriverInput input;input.automatic=true;input.throttle=frame%180<130?1.f:0.f;input.brake=frame%180>=160?.4f:0.f;
            const auto projection=app.course.project(app.vehicle.position,app.segment);const float lookahead=std::max(12.f,app.vehicle.speed*.65f);
            const auto target=app.course.sample(projection.sample.distance+lookahead).center-app.vehicle.position;
            const float angle=wrapAngle(std::atan2(target.x,target.z)-app.vehicle.yaw);
            input.steer=-std::clamp(std::atan2(2*app.config.wheelbase*std::sin(angle),lookahead)/recoveredSteeringLimit,-.7f,.7f);
            if(tireCheck){input.throttle=1;input.brake=0;if(frame>430)input.steer=frame%240<100?.8f:frame%240<200?-.8f:0.f;}
            app.simulate(input);
            for(unsigned i=0;i<735;++i){const auto s=app.audio.renderStereo(0,0,0,0,true);for(auto value:s){recording.push_back(value);energy+=double(value)*value;if(value==32767||value==-32767)++clipped;}}
            if(frame==450){const auto before=app.audio.engineStatistics();app.audio.scene(false,false,true);
                for(unsigned i=0;i<2048;++i)if(app.audio.renderStereo(0,0,0,0,true)!=std::array<short,2>{})throw std::runtime_error("Paused game audio was not silent");
                if(app.audio.engineStatistics().pcmFrames!=before.pcmFrames)throw std::runtime_error("Pause advanced native engine");app.audio.scene(false,false,false);}
        }
        const auto& stats=app.audio.engineStatistics();const double dryRms=std::sqrt(stats.dryEnergy/double(stats.pcmFrames*2)),mixRms=std::sqrt(energy/double(recording.size()));
        report<<car<<','<<upgrade<<','<<app.courseIndex*2+int(app.reverse)<<','<<app.wet<<','<<stats.simulationFrames<<','<<stats.pcmFrames<<','<<dryRms<<','<<mixRms<<','<<clipped<<','<<stats.releaseCues<<','<<stats.backfireCues<<','<<stats.droppedFrames<<','<<stats.underflowFrames<<','<<app.vehicle.travel<<','<<stats.tireCues<<','<<stats.tireSamples<<','<<std::sqrt(stats.tireEnergy/double(stats.pcmFrames))<<','<<stats.tireCueMask<<','<<stats.maximumTireStrength<<','<<stats.maximumTireSpeed<<'\n';report.flush();
        if(!app.originalHandling||stats.simulationFrames<600||stats.pcmFrames!=stats.simulationFrames*735||dryRms<100||mixRms<100||clipped||stats.droppedFrames||stats.underflowFrames||app.vehicle.travel<10)
            throw std::runtime_error("Live engine driving/audio check failed for car "+std::to_string(car));
        if(tireCheck&&(!stats.tireCues||stats.tireEnergy<1e8||stats.tireRequests!=stats.simulationFrames||(stats.tireCueMask&~(3u<<(variant*2)))))throw std::runtime_error("Live tire trigger/surface/audio check failed");
        std::ofstream wav(destination/("car"+std::to_string(car)+"-variant"+std::to_string(variant)+"-driving.wav"),std::ios::binary);
        const auto u16=[&](unsigned value){wav.put(char(value));wav.put(char(value>>8));};const auto u32=[&](unsigned value){u16(value);u16(value>>16);};
        wav.write("RIFF",4);u32(36+unsigned(recording.size()*2));wav.write("WAVEfmt ",8);u32(16);u16(1);u16(2);u32(44100);u32(176400);u16(4);u16(16);wav.write("data",4);u32(unsigned(recording.size()*2));
        wav.write(reinterpret_cast<const char*>(recording.data()),std::streamsize(recording.size()*2));if(!wav)throw std::runtime_error("Could not save application sound check");
    }
    return 0;
}
#ifndef IDAS3_UNITY_PLUGIN
// Plays every cue the dialogue and post-race scenes can request, through the
// same manager, score reader and mixer the game uses. A cue that decodes but
// never starts a note, or starts notes and still renders silence, fails here.
int runDialogueMusicSmoke(App& app){
    app.audio.enabled=true;
    const auto report=app.root/"verification/original-music-cues.csv";
    fs::create_directories(report.parent_path());
    std::ofstream out(report);
    out<<"cue,bank,notes,peakVoices,samples,nonSilent,peak"<<char(10);
    unsigned played=0,total=0;
    for(unsigned cue=original::originalMusicMenuCues;cue<original::originalMusicCueCount;++cue){
        const auto& descriptor=original::originalMusicCueDescriptor(cue);
        const auto before=app.audio.selectionStatistics();
        const auto notesBefore=before.notesStarted,samplesBefore=before.samples;
        app.audio.beginOriginalMusicCue(cue);
        std::uint64_t nonSilent=0;int peak=0;
        // The source manager loads on the request and starts on a later
        // 60Hz service call, which is why the scene owners tick it.
        for(unsigned sample=0;sample<44100u*3u/2u;++sample){
            if(sample%735==0)app.audio.tickResultMusic();
            const auto stereo=app.audio.renderStereo(0,0,0,0,false);
            if(stereo[0]||stereo[1])++nonSilent;
            peak=std::max(peak,std::max(std::abs(int(stereo[0])),std::abs(int(stereo[1]))));
        }
        const auto& stats=app.audio.selectionStatistics();
        const auto notes=stats.notesStarted-notesBefore,samples=stats.samples-samplesBefore;
        out<<cue<<","<<descriptor.filename<<","<<notes<<","<<stats.peakVoices<<","
           <<samples<<","<<nonSilent<<","<<peak<<char(10);
        ++total;if(notes&&nonSilent)++played;
        app.audio.endResultMusic();
    }
    out.close();
    if(played!=total)throw std::runtime_error("Only "+std::to_string(played)+" of "+std::to_string(total)+" original music cues played");
    return 0;
}

// Renders one music cue to a WAV through the game's own manager, score reader
// and mixer, optionally one file per authored channel. Diagnostic only: a
// missing instrument can be named from a stem instead of guessed at.
void writeMusicWav(const fs::path& path,const std::vector<short>& pcm){
    const std::uint32_t bytes=std::uint32_t(pcm.size()*2),rate=44100,blockAlign=4;
    std::ofstream out(path,std::ios::binary);
    const auto u32=[&](std::uint32_t v){out.write(reinterpret_cast<const char*>(&v),4);};
    const auto u16=[&](std::uint16_t v){out.write(reinterpret_cast<const char*>(&v),2);};
    out.write("RIFF",4);u32(36+bytes);out.write("WAVEfmt ",8);u32(16);u16(1);u16(2);
    u32(rate);u32(rate*blockAlign);u16(blockAlign);u16(16);
    out.write("data",4);u32(bytes);
    out.write(reinterpret_cast<const char*>(pcm.data()),bytes);
}
// The ARM harness verifies the driver's own sixty-four channel records at each
// loop boundary, so those records are ground truth for what every voice should
// be set to. Nothing checks what the native player then makes of them. This
// renders up to the traced boundary tick and writes our live voices out beside
// it, so the two can be compared field by field instead of by ear.
int runMusicVoiceDump(App& app,unsigned cue,unsigned tick){
    app.audio.enabled=true;
    const auto directory=app.root/"verification/music";
    fs::create_directories(directory);
    app.audio.endResultMusic();
    app.audio.setDiagnosticMusicChannel(~0u);
    app.audio.beginOriginalMusicCue(cue);
    // One tick is forty-four sample clocks, exactly as the harness records.
    const std::uint64_t target=std::uint64_t(tick)*44ull;
    for(std::uint64_t sample=0;sample<target;++sample){
        if(sample%735==0)app.audio.tickResultMusic();
        app.audio.renderStereo(0,0,0,0,false);
    }
    const auto voices=app.audio.selectionVoices();
    const std::string file(original::originalMusicCueDescriptor(cue).filename);
    std::ofstream report(directory/(file.substr(0,file.rfind('.'))+"-voices.csv"));
    report<<"channel,key,layer,pitch,envelope1,envelope2,lfo,totalLevel,pan,directLevel,"
          <<"effectSend,filter,filterEnv1,filterEnv2,flags0,flags1,releasing"<<char(10);
    for(const auto& v:voices){
        report<<v.channel<<','<<v.key<<','<<v.layer<<','<<v.parameters.pitch<<','
              <<v.parameters.envelope1<<','<<v.parameters.envelope2<<','<<v.parameters.lfo<<','
              <<unsigned(v.parameters.totalLevel)<<','<<unsigned(v.parameters.pan)<<','
              <<unsigned(v.parameters.directLevel)<<','<<unsigned(v.parameters.effectSend)<<','
              <<unsigned(v.parameters.filter)<<','<<v.parameters.filterEnvelope1<<','
              <<v.parameters.filterEnvelope2<<','<<v.voiceFlags0<<','<<v.voiceFlags1<<','
              <<int(v.releasing)<<char(10);
    }
    return 0;
}
int runMusicRender(App& app,unsigned cue,double seconds,bool stems){
    app.audio.enabled=true;
    const auto directory=app.root/"verification/music";
    fs::create_directories(directory);
    const std::string file(original::originalMusicCueDescriptor(cue).filename);
    const std::string name=file.substr(0,file.rfind('.'));
    const unsigned total=unsigned(seconds*44100.0);
    std::ofstream report(directory/(name+".txt"));
    report<<"cue "<<cue<<" "<<file<<", "<<seconds<<" seconds"<<"\n";
    report<<"stem,notes,peak,rms,retunes,chokes,peakVoices,unmatched,flagRejected,noChannel,cfgSeen,cfgMatched,cfgApplied,tlChecked,tlMismatch,tlRawMatch"<<"\n";
    const auto render=[&](unsigned channel,const std::string& label){
        app.audio.endResultMusic();
        app.audio.setDiagnosticMusicChannel(channel);
        const auto before=app.audio.selectionStatistics().notesStarted;
        app.audio.beginOriginalMusicCue(cue);
        std::vector<short> pcm;pcm.reserve(std::size_t(total)*2);
        double energy=0;int peak=0;
        for(unsigned sample=0;sample<total;++sample){
            if(sample%735==0)app.audio.tickResultMusic();
            const auto stereo=app.audio.renderStereo(0,0,0,0,false);
            pcm.push_back(stereo[0]);pcm.push_back(stereo[1]);
            peak=std::max(peak,std::max(std::abs(int(stereo[0])),std::abs(int(stereo[1]))));
            energy+=double(stereo[0])*stereo[0]+double(stereo[1])*stereo[1];
        }
        writeMusicWav(directory/(name+"-"+label+".wav"),pcm);
        const auto& after=app.audio.selectionStatistics();
        const auto notes=after.notesStarted-before;
        report<<label<<','<<notes<<','<<peak<<','<<int(std::sqrt(energy/(2.0*total)))
              <<','<<after.legatoRetunes<<','<<after.percussionChokes<<','<<after.peakVoices<<','<<after.retunesUnmatched<<','<<after.retunesFlagRejected<<','<<after.retunesNoChannel<<','<<after.configuresSeen<<','<<after.configuresApplied<<','<<after.parameterChanges<<','<<after.levelChecked<<','<<after.levelMismatched<<','<<after.levelRawMatches<<char(10);
        report.flush();
    };
    app.audio.dspWetEnergy=app.audio.dspInputEnergy=0;
    render(~0u,"mix");
    {const auto& st=app.audio.selectionStatistics();report<<"manager sourceLevel="<<st.sourceLevel<<" fadeLevel="<<st.fadeLevel<<char(10);report<<"total-level delta (ours minus driver) per channel:"<<char(10);for(unsigned c=0;c<16;++c)if(st.levelMismatchPerChannel[c])report<<"  ch"<<c<<": n="<<st.levelMismatchPerChannel[c]<<" mean="<<double(st.levelDeltaSum[c])/st.levelMismatchPerChannel[c]<<" min="<<st.levelDeltaMin[c]<<" max="<<st.levelDeltaMax[c]<<char(10);}
    report<<"dsp input energy "<<app.audio.dspInputEnergy<<", wet energy "<<app.audio.dspWetEnergy<<char(10);
    // Energy alone does not say whether the authored reverb is the one
    // running. Registration installs muted 0x10 routes, so a scene select
    // that quietly finds nothing leaves the sends going nowhere.
    if(const auto* dsp=app.audio.dspRuntime()){
        const auto d=dsp->diagnostics();
        report<<"dsp program active="<<d.activeProgram<<" bank="<<d.activeBank<<" preset="<<d.activePreset
              <<" loads="<<d.loadCount<<" clears="<<d.clearCount<<" ringCode="<<d.ringCode<<char(10);
        report<<"dsp effect routes:";
        for(const auto route:dsp->processor().program().effectRoutes)report<<" 0x"<<std::hex<<route<<std::dec;
        report<<char(10);
        const auto& program=dsp->processor().program();
        unsigned instructions=0;for(const auto& word:program.instructions)if(word[0]||word[1]||word[2]||word[3])++instructions;
        unsigned coefficients=0;for(const auto value:program.coefficients)if(value)++coefficients;
        report<<"dsp program steps="<<instructions<<" coefficients="<<coefficients
              <<" ringWords="<<program.ringLengthWords<<char(10);
    }
    if(stems)for(unsigned channel=0;channel<16;++channel)render(channel,"ch"+std::to_string(channel));
    app.audio.setDiagnosticMusicChannel(~0u);app.audio.endResultMusic();
    return 0;
}

// Writes every race HUD bank chunk as its own image so an element that is not
// ported yet can be found by eye. Development diagnostic; nothing ships.
int runHudChunkDump(App& app,int w=192,int h=144){
    const auto directory=app.root/(w==192&&h==144?"verification/hud-chunks"
        :"verification/hud-chunks-"+std::to_string(w)+"x"+std::to_string(h));
    fs::create_directories(directory);
    std::vector<std::uint32_t> argb(std::size_t(w)*h);
    const unsigned count=app.hud.originalBank().chunkCount();
    unsigned drawn=0;
    std::ofstream bounds(directory/"authored-bounds.csv");
    bounds<<"chunk,x,y,width,height\n";
    for(unsigned chunk=0;chunk<count;++chunk){
        std::fill(argb.begin(),argb.end(),0xff101418u);
        app.hud.originalBank().paintChunk(argb,w,h,chunk);
        bool any=false;for(const auto pixel:argb)if((pixel&0xffffffu)!=0x101418u){any=true;break;}
        if(any)++drawn;
        // Second pass at the authored position, in original 640x480 pixels.
        std::vector<std::uint32_t> placed(640u*480u,0xff101418u);
        app.hud.originalBank().paintAuthoredChunk(placed,640,480,chunk);
        int x0=640,y0=480,x1=-1,y1=-1;
        for(int y=0;y<480;++y)for(int x=0;x<640;++x)if((placed[std::size_t(y)*640+x]&0xffffffu)!=0x101418u){
            x0=std::min(x0,x);y0=std::min(y0,y);x1=std::max(x1,x);y1=std::max(y1,y);}
        if(x1>=0)bounds<<chunk<<","<<x0<<","<<y0<<","<<(x1-x0+1)<<","<<(y1-y0+1)<<"\n";
        else bounds<<chunk<<",,,,\n";
        std::ofstream out(directory/("chunk_"+std::string(3-std::to_string(chunk).size(),'0')+std::to_string(chunk)+".ppm"),std::ios::binary);
        out<<"P6"<<char(10)<<w<<" "<<h<<char(10)<<"255"<<char(10);
        for(const auto pixel:argb){const char rgb[3]{char(pixel>>16),char(pixel>>8),char(pixel)};out.write(rgb,3);}
    }
    std::ofstream report(directory/"chunks.txt");
    report<<count<<" chunks, "<<drawn<<" with visible geometry"<<"\n";
    return 0;
}

// Paints the race HUD at several points along a course so the course map can
// be looked at: it turns with the car, so a straight and a hairpin should not
// look alike. Development preview; no graphics device is used.
int runMapPreview(App& app){
    app.hud.resize(1280,720);
    const auto directory=app.root/"verification/map";
    fs::create_directories(directory);
    RaceClock clock{};clock.phase=RacePhase::Running;
    unsigned written=0;
    for(const float fraction:{.06f,.18f,.30f,.42f,.54f,.66f}){
        const float distance=app.course.length*fraction;
        const auto here=app.course.sample(distance);
        // A racing gap, not a lap: the opponent is normally close.
        const auto ahead=app.course.sample(std::min(app.course.length,distance+34.f));
        VehicleState car{};car.position=here.center;
        car.yaw=std::atan2(here.tangent.x,here.tangent.z);
        VehicleState rival{};rival.position=ahead.center;rival.yaw=car.yaw;
        UiState state;state.menu=false;state.course=&app.course;state.car=&car;
        state.race=&clock;state.rival=&rival;state.progress=distance;state.battle=true;
        const auto* argb=app.hud.paint(state);
        if(!argb)throw std::runtime_error("The HUD produced no image");
        // Raw RGBA: the field is translucent, so the alpha has to survive.
        std::ofstream out(directory/("map_"+std::to_string(unsigned(fraction*100))+".rgba"),std::ios::binary);
        for(int i=0;i<1280*720;++i){const auto p=argb[i];
            const char rgba[4]{char(p>>16),char(p>>8),char(p),char(p>>24)};out.write(rgba,4);}
        ++written;
    }
    // Unity does not read the pixel buffer: it collects UI triangles. Paint the
    // same frame with that capture on and report what the map actually emits,
    // because a map that only writes pixels is invisible in the player.
    const auto here=app.course.sample(app.course.length*.3f);
    VehicleState car{};car.position=here.center;
    car.yaw=std::atan2(here.tangent.x,here.tangent.z);
    VehicleState rival{};rival.position=app.course.sample(app.course.length*.3f+34.f).center;
    UiState state;state.menu=false;state.course=&app.course;state.car=&car;
    RaceClock running{};running.phase=RacePhase::Running;
    state.race=&running;state.rival=&rival;state.battle=true;
    Idas3UiEnable(1);Idas3UiBeginFrame(1280,720);
    app.hud.paint(state);
    idas3::unityUiSubmit(app.hud.overlayPixels(),1280,720,false,false,false);
    idas3::UnityUiFrame frame{sizeof(idas3::UnityUiFrame)};
    Idas3UiGetFrame(&frame);
    std::vector<idas3::UnityUiVertex> vertices(frame.vertexCount);
    Idas3UiCopyVertices(vertices.data(),int(vertices.size()));
    std::vector<idas3::UnityUiDraw> draws(frame.drawCount);
    Idas3UiCopyDraws(draws.data(),int(draws.size()));
    // The map occupies the bottom-left of the source canvas.
    unsigned inMap=0;float mapLeft=1e9f,mapTop=1e9f,mapRight=-1e9f,mapBottom=-1e9f;
    for(const auto& v:vertices)if(v.x>=20.f&&v.x<=190.f&&v.y>=527.f&&v.y<=697.f){
        ++inMap;mapLeft=std::min(mapLeft,v.x);mapTop=std::min(mapTop,v.y);
        mapRight=std::max(mapRight,v.x);mapBottom=std::max(mapBottom,v.y);
    }
    Idas3UiEnable(0);
    std::ofstream report(directory/"map.txt");
    report<<written<<" course map frames, course "<<app.course.name<<", length "<<app.course.length<<"\n";
    report<<"unity ui draws "<<frame.drawCount<<", vertices "<<frame.vertexCount
        <<", in the map corner "<<inMap<<" spanning "<<mapLeft<<","<<mapTop<<" to "<<mapRight<<","<<mapBottom<<"\n";
    // What covers the middle of the field has to be see-through, or the panel
    // reads as solid however the colours are chosen.
    std::map<unsigned,unsigned> alphas;
    const float midX=20.f+(190.f-20.f)*.25f,midY=527.f+(697.f-527.f)*.25f;
    for(unsigned d=0;d<frame.drawCount;++d){
        const auto& draw=draws[d];
        for(unsigned t=draw.first;t+2<draw.first+draw.count;t+=3){
            float lo=1e9f,hi=-1e9f,lo2=1e9f,hi2=-1e9f;
            for(unsigned k=0;k<3;++k){const auto& v=vertices[t+k];
                lo=std::min(lo,v.x);hi=std::max(hi,v.x);lo2=std::min(lo2,v.y);hi2=std::max(hi2,v.y);}
            if(lo<=midX&&hi>=midX&&lo2<=midY&&hi2>=midY)++alphas[vertices[t].argb>>24];
        }
    }
    report<<"covering the centre of the field:";
    for(const auto& [alpha,count]:alphas)report<<" alpha "<<alpha<<" x"<<count;
    report<<"\n";
    if(!inMap)throw std::runtime_error("The course map emitted no Unity draws");
    return 0;
}

// Walks the save-file screen and writes what it draws, so the five files, the
// selection and the empty state can be looked at without a cabinet.
// Proves the pre-save-file driver directory is carried into save files without
// the shared directory being touched. It runs entirely inside a private save
// root that this check makes and removes; no real driver save is read.
int runSaveMigrationCheck(App& app){
    const auto sandbox=app.root/"verification/save-migration";
    fs::remove_all(sandbox);
    fs::create_directories(sandbox);
    app.saveRoot=sandbox;app.settings();
    const auto legacy=sandbox/"driver_profiles_v1";
    fs::create_directories(legacy);
    const LocalDriverProfiles seeded(legacy);
    const LocalDriverSetup seededSetup(legacy);
    for(const unsigned car:{9u,22u}){
        auto profile=original::makeOriginalFreshBattleProfile();
        profile.setu(16,car);profile.setu(76,3);
        for(unsigned i=0;i<3;++i)profile.setu(44+4*i,30+i);
        if(!seeded.save(car,profile)||!seededSetup.markComplete(car))
            throw std::runtime_error("Could not seed a pre-save-file driver");
    }
    std::map<std::string,std::string> before;
    const auto scan=[&](std::map<std::string,std::string>& into){
        for(const auto& entry:fs::recursive_directory_iterator(legacy)){
            if(!entry.is_regular_file())continue;
            std::ifstream in(entry.path(),std::ios::binary);
            into[entry.path().filename().string()]=std::string(std::istreambuf_iterator<char>(in),{});
        }
    };
    scan(before);
    app.refreshSaveFiles();
    if(app.frontend.saveFiles[0].car!=App::originalCarName(9))
        throw std::runtime_error("The first driver did not become the first save file");
    if(app.frontend.saveFiles[1].car!=App::originalCarName(22))
        throw std::runtime_error("The second driver did not become the second save file");
    if(app.frontend.saveFiles[2].used)throw std::runtime_error("A third file appeared from nowhere");
    if(app.saveSlots.at(0).nameLength!=3||app.saveSlots.at(0).nameGlyphs[0]!=30)
        throw std::runtime_error("The carried file lost the driver's name");
    // Its own profile must be readable from the new file's directory.
    const LocalDriverProfiles carried(app.saveSlots.profileDirectory(0));
    if(carried.load(9).origin!=LocalDriverProfiles::Origin::Saved)
        throw std::runtime_error("The carried file cannot read its own driver profile");
    std::map<std::string,std::string> after;scan(after);
    if(before!=after)throw std::runtime_error("Migration modified the shared driver directory");
    fs::create_directories(app.root/"verification");
    std::ofstream(app.root/"verification/save-migration.txt")<<"PASS save migration: "<<before.size()<<" shared files unchanged, two drivers carried into files 1 and 2 with their names and profiles."<<char(10);
    fs::remove_all(sandbox);
    return 0;
}
// Renders the pre-race loading screen so its authored layout can be checked.
// Paints the start banner for a spread of configurations so the authored
// selection can be looked at. The two day/night chunks and the two weather
// chunks share a rectangle and a texture and differ only in the sub-rectangle
// their own UVs pick, so which is which is settled by looking, not by reading
// the manifest -- it records vertex counts, not UVs.
int runVsBannerPreview(App& app){
    const auto directory=app.root/"verification/vs-banner";
    fs::create_directories(directory);
    if(!OriginalVsBanner::available(app.root))throw std::runtime_error("Start banner assets are not imported");
    OriginalVsBanner banner;banner.load(app.root);
    std::ofstream report(directory/"vs-banner.txt");
    struct Case {const char* name;OriginalVsBannerSetup setup;};
    const Case cases[]{
        {"akina-uphill-day-dry",{3,0,true,false,false,false,1,false}},
        {"akina-downhill-night-wet",{3,1,true,true,true,false,2,false}},
        {"akinasnow-outbound-night-snow",{8,2,true,true,false,true,3,false}},
        {"myogi-inbound-day-dry-final",{0,3,true,false,false,false,0,false}},
        {"tsuchisaka-clockwise-day-dry-extra",{7,4,true,false,false,false,1,true}},
        {"irohazaka-counter-night-dry",{5,5,true,true,false,false,5,false}},
        {"usui-reverse-day-wet",{1,6,true,false,true,false,4,false}},
        {"happogahara-uphill-day-dry",{4,0,true,false,false,false,2,false}}};
    for(const auto& one:cases){
        banner.begin(one.setup);
        std::vector<std::uint32_t> canvas(640*480,0xff000000u);
        unityUiClear(canvas.data(),640,480,0xff000000u);
        banner.paint(canvas,640,480);
        std::ofstream out(directory/(std::string(one.name)+".ppm"),std::ios::binary);
        out<<"P6"<<char(10)<<640<<" "<<480<<char(10)<<"255"<<char(10);
        for(int i=0;i<640*480;++i){const auto pixel=canvas[std::size_t(i)];
            const char rgb[3]{char(pixel>>16),char(pixel>>8),char(pixel)};out.write(rgb,3);}
        report<<one.name<<" chunks";
        for(const auto chunk:banner.chunks())report<<" "<<chunk;
        report<<char(10);
    }
    report<<"unsequenced VS zoom placements: "<<banner.unsequencedZoomChunks().size()<<char(10);
    return 0;
}
int runLoadingPreview(App& app){
    const auto directory=app.root/"verification/loading";
    fs::create_directories(directory);
    OriginalLoadingScreen screen;
    if(!OriginalLoadingScreen::available(app.root))throw std::runtime_error("Loading screen assets are not imported");
    screen.load(app.root);
    std::ofstream report(directory/"loading.txt");
    report<<"artwork banks decoded: "<<screen.artworkCount()<<char(10);
    for(std::uint32_t shot=0;shot<screen.artworkCount();++shot){
        screen.begin(shot);
        std::vector<std::uint32_t> canvas(640*480,0xff000000u);
        unityUiClear(canvas.data(),640,480,0xff000000u);
        screen.paint(canvas,640,480);
        std::ofstream out(directory/("loading_"+std::to_string(screen.artwork())+".ppm"),std::ios::binary);
        out<<"P6"<<char(10)<<640<<" "<<480<<char(10)<<"255"<<char(10);
        for(int i=0;i<640*480;++i){const auto p=canvas[std::size_t(i)];
            const char rgb[3]{char(p>>16),char(p>>8),char(p)};out.write(rgb,3);}
        report<<"painted artwork "<<screen.artwork()<<char(10);
    }
    return 0;
}
// The delivery target draws the UI as a triangle list, not as pixels, so a
// screen built out of raw pixel writes renders as nothing there while looking
// perfect in this renderer. This paints the save screen with the capture on and
// checks it actually produced geometry.
int runSaveFileUiCheck(App& app){
    app.frontend.stage=FrontendStage::SaveSelect;
    app.refreshSaveFiles();
    app.frontend.saveFiles[0]={true,"TAKUMI",App::originalCarName(0),App::originalCarGrade(0),
                               "2026/09/04",169928,31};
    app.frontend.saveSelected=0;
    app.frontend.advance(0);
    // Paint once so the cached canvas belongs to a different selection, then
    // capture the repaint that a real selection change would cause.
    app.frontend.paint(640,480);
    Idas3UiEnable(1);
    Idas3UiBeginFrame(640,480);
    app.frontend.saveSelected=1;
    app.frontend.advance(0);
    const auto& canvas=app.frontend.paint(640,480);
    unityUiSubmit(canvas.data(),640,480,false,false,true);
    UnityUiFrame frame{};
    frame.size=sizeof(frame);   // the accessor refuses a struct that does not declare its size
    if(!Idas3UiGetFrame(&frame))throw std::runtime_error("The host UI frame could not be read");
    const auto stageAfter=int(app.frontend.stage);
    const auto selected=app.frontend.saveSelected;
    std::size_t painted=0;
    for(const auto pixel:canvas)if((pixel&0xffffffu)!=0x0e1a36u)++painted;
    fs::create_directories(app.root/"verification");
    std::ofstream report(app.root/"verification/save-file-ui.txt");
    report<<"draws "<<frame.drawCount<<" vertices "<<frame.vertexCount
          <<" textures "<<frame.textureCount<<" unresolved "<<frame.unresolvedSurfaces
          <<" stage "<<stageAfter<<" selected "<<selected
          <<" canvas pixels touched "<<painted<<char(10);
    if(frame.unresolvedSurfaces)throw std::runtime_error("The save screen referenced a surface the host never saw");
    // A screen of plates, captions and a control strip is hundreds of quads.
    // The pixel-write version of this screen produced a handful.
    if(frame.drawCount<200)
        throw std::runtime_error("The save screen produced almost no UI geometry; it is drawing pixels the host cannot see");
    if(frame.textureCount<2)
        throw std::runtime_error("The save screen bound no glyph atlas, so its text cannot appear");
    // Counting draws proves the screen produced geometry; it does not prove the
    // geometry looks like anything. Replay the captured triangles the way the
    // host would and write the result out, so the Unity path can actually be
    // looked at instead of inferred.
    std::vector<UnityUiDraw> draws(frame.drawCount);
    std::vector<UnityUiVertex> vertices(frame.vertexCount);
    if(Idas3UiCopyDraws(draws.data(),int(draws.size()))!=int(draws.size())||
       Idas3UiCopyVertices(vertices.data(),int(vertices.size()))!=int(vertices.size()))
        throw std::runtime_error("The captured UI geometry could not be read back");
    std::vector<std::vector<std::uint32_t>> images(frame.textureCount);
    std::vector<std::pair<unsigned,unsigned>> sizes(frame.textureCount);
    for(unsigned t=0;t<frame.textureCount;++t){
        UnityUiTextureInfo info{};info.size=sizeof(info);
        if(!Idas3UiGetTextureInfo(t,&info))throw std::runtime_error("A bound UI texture could not be described");
        sizes[t]={info.width,info.height};
        std::vector<std::uint8_t> rgba(info.bytes);
        if(Idas3UiCopyTextureRGBA(t,rgba.data(),int(rgba.size()))!=int(rgba.size()))
            throw std::runtime_error("A bound UI texture could not be read");
        images[t].resize(std::size_t(info.width)*info.height);
        for(std::size_t i=0;i<images[t].size();++i)
            images[t][i]=(std::uint32_t(rgba[i*4+3])<<24)|(std::uint32_t(rgba[i*4])<<16)|
                         (std::uint32_t(rgba[i*4+1])<<8)|rgba[i*4+2];
    }
    std::vector<std::uint32_t> replay(std::size_t(640)*480,0xff000000u);
    const auto sample=[&](unsigned texture,float u,float v){
        if(texture>=images.size()||images[texture].empty())return 0xffffffffu;
        const auto [w,h]=sizes[texture];
        const auto x=std::min(w-1,unsigned(std::max(0.f,u)*float(w)));
        const auto y=std::min(h-1,unsigned(std::max(0.f,v)*float(h)));
        return images[texture][std::size_t(y)*w+x];
    };
    for(const auto& draw:draws){
        for(unsigned i=draw.first;i+2<draw.first+draw.count;i+=3){
            const auto& a=vertices[i];const auto& b=vertices[i+1];const auto& c=vertices[i+2];
            const float area=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
            if(std::abs(area)<1e-6f)continue;
            const int x0=std::max(0,int(std::floor(std::min({a.x,b.x,c.x}))));
            const int x1=std::min(640,int(std::ceil(std::max({a.x,b.x,c.x}))));
            const int y0=std::max(0,int(std::floor(std::min({a.y,b.y,c.y}))));
            const int y1=std::min(480,int(std::ceil(std::max({a.y,b.y,c.y}))));
            for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x){
                const float px=float(x)+.5f,py=float(y)+.5f;
                float w0=((b.x-a.x)*(py-a.y)-(b.y-a.y)*(px-a.x))/area;
                float w1=((c.x-b.x)*(py-b.y)-(c.y-b.y)*(px-b.x))/area;
                float w2=((a.x-c.x)*(py-c.y)-(a.y-c.y)*(px-c.x))/area;
                if(w0<0||w1<0||w2<0)continue;
                const float la=w1,lb=w2,lc=w0;
                const auto texel=sample(draw.texture,la*a.u+lb*b.u+lc*c.u,la*a.v+lb*b.v+lc*c.v);
                const auto tint=a.argb;
                unsigned alpha=((texel>>24)&255)*((tint>>24)&255)/255;
                alpha=unsigned(float(alpha)*draw.opacity);
                if(!alpha)continue;
                auto& destination=replay[std::size_t(y)*640+x];
                const auto mix=[&](unsigned shift){
                    const unsigned over=((texel>>shift)&255)*((tint>>shift)&255)/255;
                    const unsigned under=(destination>>shift)&255;
                    return ((over*alpha+under*(255-alpha))/255)<<shift;
                };
                destination=0xff000000u|mix(16)|mix(8)|mix(0);
            }
        }
    }
    std::ofstream out(app.root/"verification/save-file-ui.ppm",std::ios::binary);
    out<<"P6"<<char(10)<<640<<" "<<480<<char(10)<<"255"<<char(10);
    for(const auto pixel:replay){const char rgb[3]{char(pixel>>16),char(pixel>>8),char(pixel)};out.write(rgb,3);}
    Idas3UiEnable(0);
    report<<"PASS the save screen reaches the host as geometry"<<char(10);
    return 0;
}
int runSaveFilePreview(App& app){
    const auto directory=app.root/"verification/save-files";
    fs::create_directories(directory);
    app.frontend.stage=FrontendStage::SaveSelect;
    app.refreshSaveFiles();
    // With a save root supplied the real files are what is being looked at, so
    // the stand-ins stay out of the way.
    const bool fixtures=app.saveRoot.empty();
    // Fill two files in so a populated row and an empty one both appear.
    if(fixtures)app.frontend.saveFiles[0]={true,"TAKUMI",App::originalCarName(0),App::originalCarGrade(0),"2026/09/04",169928,31};
    if(fixtures)app.frontend.saveFiles[1]={true,"AAAAA",App::originalCarName(22),App::originalCarGrade(22),"2026/09/06",45655,9};
    if(fixtures)app.frontend.saveFiles[2]={true,"KEI",App::originalCarName(8),App::originalCarGrade(8),"2026/09/07",14241,2};
    std::ofstream report(directory/"save-files.txt");
    for(int slot=0;slot<int(LocalSaveSlots::count);++slot){
        app.frontend.saveSelected=slot;
        app.frontend.advance(0);
        const auto& canvas=app.frontend.paint(640,480);
        std::ofstream out(directory/("slot_"+std::to_string(slot+1)+".ppm"),std::ios::binary);
        out<<"P6"<<char(10)<<640<<" "<<480<<char(10)<<"255"<<char(10);
        for(int i=0;i<640*480;++i){const auto p=canvas[std::size_t(i)];
            const char rgb[3]{char(p>>16),char(p>>8),char(p)};out.write(rgb,3);}
        report<<"slot "<<(slot+1)<<" used "<<app.frontend.saveFiles[std::size_t(slot)].used<<"\n";
    }
    return 0;
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int show){
    SetProcessDPIAware();App app;wchar_t executable[32768]{};GetModuleFileNameW(nullptr,executable,32768);app.root=fs::path(executable).parent_path().parent_path();
    int argc=0;wchar_t** argv=CommandLineToArgvW(GetCommandLineW(),&argc);bool smoke=false,headless=false,matrix=false,nightSmoke=false,reverseSmoke=false,wetSmoke=false,routeSmoke=false,menuMotion=false,menuFlow=false,legendPreview=false,legendSmoke=false,legendVisitSmoke=false,legendRunSmoke=false,legendConditions=false,finishBanner=false,dialogueMusic=false,legendLossRun=false,musicStems=false,hudChunkDump=false,mapPreview=false,saveFilePreview=false,buntaPreview=false,buntaSmoke=false,resultPreview=false,handlingAudit=false,parameterDump=false;int smokeCourse=3,smokeRival=0,smokeBuntaLevel=0,musicRenderCue=-1,previewWidth=1280,previewHeight=720,hudChunkWidth=192,hudChunkHeight=144;double musicSeconds=45;fs::path smokePath;
    for(int i=1;i<argc;i++){std::wstring arg=argv[i];if(arg==L"--root"&&i+1<argc)app.root=argv[++i];else if(arg==L"--render-smoke"||arg==L"--menu-motion-preview"||arg==L"--menu-flow-preview"){smoke=true;menuMotion=arg==L"--menu-motion-preview";menuFlow=arg==L"--menu-flow-preview";if(i+1<argc)smokePath=argv[++i];}else if(arg==L"--night-preview")nightSmoke=true;else if(arg==L"--wet-preview")wetSmoke=true;else if(arg==L"--reverse-preview")reverseSmoke=true;else if(arg==L"--preview-course"&&i+1<argc)smokeCourse=std::clamp(std::stoi(argv[++i]),0,8);else if(arg==L"--headless-smoke")headless=true;else if(arg==L"--verify-courses")matrix=true;else if(arg==L"--verify-original-routes")routeSmoke=true;else if(arg==L"--preview-size"&&i+2<argc){previewWidth=std::clamp(std::stoi(argv[i+1]),320,7680);previewHeight=std::clamp(std::stoi(argv[i+2]),240,4320);i+=2;}}
    bool engineDrivingCheck=false,tireDrivingCheck=false;
    for(int i=1;i<argc;i++){
        const std::wstring arg=argv[i];
        if(arg==L"--legend-preview")legendPreview=true;
        else if(arg==L"--verify-legend-battles")legendSmoke=true;
        else if(arg==L"--verify-legend-visit")legendVisitSmoke=true;
        else if(arg==L"--verify-legend-run")legendRunSmoke=true;
        else if(arg==L"--verify-legend-conditions")legendConditions=true;
        else if(arg==L"--verify-finish-banner")finishBanner=true;
        else if(arg==L"--verify-legend-loss-run")legendLossRun=true;
        else if(arg==L"--render-music"&&i+1<argc)musicRenderCue=int(std::stoi(argv[++i]));
        else if(arg==L"--music-seconds"&&i+1<argc)musicSeconds=std::stod(argv[++i]);
        else if(arg==L"--music-stems")musicStems=true;
        else if(arg==L"--dump-hud-chunks")hudChunkDump=true;
        else if(arg==L"--hud-chunk-size"&&i+2<argc){hudChunkWidth=_wtoi(argv[i+1]);hudChunkHeight=_wtoi(argv[i+2]);i+=2;}
        else if(arg==L"--map-preview")mapPreview=true;
        else if(arg==L"--save-file-preview")saveFilePreview=true;
        else if(arg==L"--verify-dialogue-music")dialogueMusic=true;
        else if(arg==L"--bunta-preview")buntaPreview=true;
        else if(arg==L"--result-preview")resultPreview=true;
        else if(arg==L"--verify-bunta-battles")buntaSmoke=true;
        else if(arg==L"--preview-bunta-level"&&i+1<argc)smokeBuntaLevel=std::clamp(std::stoi(argv[++i]),0,16);
        else if(arg==L"--preview-rival"&&i+1<argc)smokeRival=std::clamp(std::stoi(argv[++i]),0,5);
        else if(arg==L"--chase-preview")app.drivingView=OriginalDrivingView::Chase;
        else if(arg==L"--engine-driving-check")engineDrivingCheck=true;
        else if(arg==L"--handling-audit")handlingAudit=true;
        else if(arg==L"--parameter-dump")parameterDump=true;
        else if(arg==L"--tire-driving-check")engineDrivingCheck=tireDrivingCheck=true;
    }
    bool factoryPaintPreview=false;
    bool saveMigrationCheck=false,loadingPreview=false,saveFileUiCheck=false,vsBannerPreview=false,preRaceDialogueCheck=false,preRaceGateCheck=false;
    int voiceDumpCue=-1,voiceDumpTick=0;
    for(int i=1;i<argc;++i){
        if(std::wstring(argv[i])==L"--verify-save-migration")saveMigrationCheck=true;
        else if(std::wstring(argv[i])==L"--loading-preview")loadingPreview=true;
        else if(std::wstring(argv[i])==L"--verify-save-file-ui")saveFileUiCheck=true;
        else if(std::wstring(argv[i])==L"--vs-banner-preview")vsBannerPreview=true;
        else if(std::wstring(argv[i])==L"--verify-pre-race-dialogue")preRaceDialogueCheck=true;
        else if(std::wstring(argv[i])==L"--report-pre-race-gate")preRaceGateCheck=true;
        else if(std::wstring(argv[i])==L"--music-voice-dump"&&i+2<argc){
            voiceDumpCue=std::stoi(argv[i+1]);voiceDumpTick=std::stoi(argv[i+2]);i+=2;
        }
        // A private save root, so a diagnostic never touches a driver's files.
        else if(std::wstring(argv[i])==L"--saves"&&i+1<argc)app.saveRoot=argv[++i];
    }
    for(int i=1;i<argc;++i)if(std::wstring(argv[i])==L"--factory-paint-preview"){
        factoryPaintPreview=true;smoke=true;if(i+1<argc)smokePath=argv[++i];
    }
    LocalFree(argv);
    try{
        app.validationMode=smoke||headless||matrix||routeSmoke||legendSmoke||legendVisitSmoke||legendRunSmoke||legendConditions||finishBanner||dialogueMusic||legendLossRun||musicRenderCue>=0||hudChunkDump||mapPreview||saveFilePreview||saveMigrationCheck||loadingPreview||saveFileUiCheck||vsBannerPreview||preRaceDialogueCheck||preRaceGateCheck||voiceDumpCue>=0||buntaSmoke||engineDrivingCheck||handlingAudit||parameterDump;
        app.settings();app.originalCamera=OriginalChaseCamera::load(app.root);app.bumperCamera=OriginalChaseCamera::load(app.root,OriginalDrivingView::Bumper);app.frontend.initialize(app.root,true);if(OriginalLoadingScreen::available(app.root))app.loadingScreen.load(app.root);if(OriginalVsBanner::available(app.root)){app.vsBanner.load(app.root);app.vsBannerLoaded=true;}app.hud.loadOriginal(app.root);app.frontend.course=app.courseIndex;app.frontend.reverse=app.reverse;app.frontend.wet=app.wet;app.frontend.night=app.night;app.frontend.automatic=app.automatic;
        {std::ifstream saved(app.userdataRoot()/"native_selection.txt");int make,car;if(saved>>make>>car){app.frontend.make=std::clamp(make,0,6);app.frontend.car=std::clamp(car,0,34);}}
        app.load();app.audio.configure(app.root);
        if(saveMigrationCheck)return runSaveMigrationCheck(app);
        if(loadingPreview)return runLoadingPreview(app);
        if(saveFileUiCheck)return runSaveFileUiCheck(app);
        if(vsBannerPreview)return runVsBannerPreview(app);
        if(preRaceDialogueCheck)return runPreRaceDialogueSmoke(app);
        if(preRaceGateCheck)return runPreRaceGateCheck(app);
        if(voiceDumpCue>=0)return runMusicVoiceDump(app,unsigned(voiceDumpCue),unsigned(voiceDumpTick));
        if(engineDrivingCheck)return runEngineDrivingCheck(app,tireDrivingCheck);
        if(headless)return runHeadless(app);if(matrix)return runCourseMatrix(app);if(routeSmoke)return runOriginalRouteSmoke(app);if(legendSmoke)return runLegendBattleSmoke(app);if(legendVisitSmoke)return runLegendVisitSmoke(app);if(legendRunSmoke)return runLegendRunSmoke(app);if(legendConditions)return runLegendConditions(app);if(finishBanner)return runFinishBannerSmoke(app);if(dialogueMusic)return runDialogueMusicSmoke(app);if(legendLossRun)return runLegendLossRun(app);if(musicRenderCue>=0)return runMusicRender(app,unsigned(musicRenderCue),musicSeconds,musicStems);if(parameterDump)return runParameterDump(app);if(handlingAudit)return runHandlingAudit(app);if(hudChunkDump)return runHudChunkDump(app,hudChunkWidth,hudChunkHeight);if(mapPreview)return runMapPreview(app);if(saveFilePreview)return runSaveFilePreview(app);if(buntaSmoke)return runBuntaBattleSmoke(app);
        if(smoke){
            app.validationMode=true;app.frontend.car=0;app.frontend.make=6;app.courseIndex=smokeCourse;app.reverse=reverseSmoke;app.profile=0;app.night=nightSmoke;app.wet=wetSmoke;app.load();
            if(!app.renderer.initialize(nullptr,previewWidth,previewHeight,true))throw std::runtime_error(app.renderer.error);
#if defined(IDAS3_RIM_PREVIEW)
            if(const char* wanted=std::getenv("RIM_PREVIEW"))return runRimPreview(app,smokePath,wanted);
#endif
            if(factoryPaintPreview)return runFactoryPaintPreview(app,smokePath.empty()?app.root/"verification/factory-paints":smokePath);
            if(menuFlow){
                if(smokePath.empty())smokePath=app.root/"verification/menu-flow/preview.bmp";
                fs::create_directories(smokePath.parent_path());
                std::ofstream flow(smokePath.parent_path()/"flow.csv");flow<<"stage,confirmation_frames,next_stage,in_menu\n";
                app.frontend.stage=FrontendStage::Title;app.frontend.gameMode=buntaPreview?original::OriginalGameMode::BuntaChallenge:legendPreview?original::OriginalGameMode::LegendOfTheStreets:original::OriginalGameMode::TimeAttack;
                if(buntaPreview){
                    auto& p=app.frontend.battleProfile;p=original::makeOriginalFreshBattleProfile();p.setu(16,unsigned(app.frontend.car));p.setu(72,10000);p.setu(1180,p.u(1180)|1u);
                    for(unsigned i=0;i<8;++i)p.setu(1080+i*4,unsigned(smokeBuntaLevel));
                }
                app.frontend.course=smokeCourse;app.frontend.reverse=reverseSmoke;app.frontend.wet=wetSmoke;app.frontend.night=nightSmoke;
                for(int transition=0;app.menu&&transition<12;++transition){
                    const auto stage=app.frontend.stage;
                    // Let the ordinary screen owner accept input after its
                    // entry fade; diagnostics use the same navigation gate.
                    for(unsigned entry=0;!app.frontend.inputReady()&&entry<32;++entry)
                        if(!app.render(1./60))throw std::runtime_error(app.renderer.error);
                    if(stage==FrontendStage::Mode){
                        const auto desired=buntaPreview?original::OriginalGameMode::BuntaChallenge:legendPreview?original::OriginalGameMode::LegendOfTheStreets:original::OriginalGameMode::TimeAttack;
                        app.frontend.change(int(desired)-int(app.frontend.gameMode));
                    }
                    if(stage==FrontendStage::Rival&&smokeRival)app.frontend.change(smokeRival);
                    if(!app.render(1./60))throw std::runtime_error(app.renderer.error);
                    const auto stem="stage-"+std::to_string(int(stage));
                    if(!app.renderer.saveBitmap((smokePath.parent_path()/(stem+".bmp")).wstring()))throw std::runtime_error("Menu flow capture failed");
                    if(app.frontend.confirm())app.start();
                    unsigned frames=0;
                    while(app.menu&&app.frontend.stage==stage&&frames<181){
                        ++frames;if(!app.render(1./60))throw std::runtime_error(app.renderer.error);
                        if(frames==18&&!app.renderer.saveBitmap((smokePath.parent_path()/(stem+"-confirm.bmp")).wstring()))throw std::runtime_error("Menu confirmation capture failed");
                    }
                    flow<<int(stage)<<','<<frames<<','<<int(app.frontend.stage)<<','<<app.menu<<'\n';
                    if(app.menu&&app.frontend.stage==stage)throw std::runtime_error("Menu confirmation did not advance");
                }
                if(app.menu||!app.originalHandling||app.race.phase!=RacePhase::Countdown||app.battle!=(legendPreview||buntaPreview)||app.bunta!=buntaPreview)throw std::runtime_error("Menu flow failed to start selected original mode");
                std::ofstream launched(smokePath.parent_path()/"launch.txt");
                launched<<"Course: "<<app.course.name<<"\nWet: "<<app.wet<<"\nNight: "<<app.night<<"\nOriginal wet flag: "<<app.presentedSession().vehicle().drive.u(0x434)<<"\nOriginal snow flag: "<<app.presentedSession().vehicle().drive.u(0x438)<<"\nRemaining6000: "<<app.race.remaining6000<<'\n';
                launched<<"Battle: "<<app.battle<<"\nRival model: "<<app.loadedRivalCar<<"\nEnemy: "<<app.loadedRivalEnemy<<'\n';
                if(!app.renderer.saveBitmap((smokePath.parent_path()/"race.bmp").wstring()))throw std::runtime_error("Menu-to-race capture failed");
                if(legendPreview||buntaPreview){
                    for(unsigned tick=0;tick<360;++tick){DriverInput input;input.throttle=.5f;input.automatic=true;app.simulate(input);}
                    if(!app.render(1./60)||!app.renderer.saveBitmap((smokePath.parent_path()/"race-moving.bmp").wstring()))throw std::runtime_error("Legend moving capture failed");
                    if(resultPreview){
                        for(unsigned tick=0;tick<30000&&app.race.phase!=RacePhase::Finished;++tick)app.simulate({});
                        if(app.race.phase!=RacePhase::Finished||!app.battleProgressApplied)throw std::runtime_error("Natural battle result did not settle");
                        // Result Init prepares the card candidate once, before
                        // the visible count; subsequent no-child paints are inert.
                        if(!app.render(0))throw std::runtime_error(app.renderer.error);
                        const auto committedProfile=app.battleProfile.words;
                        std::ofstream animation(smokePath.parent_path()/"result-animation.csv");
                        animation<<"frame,phase,displayed_balance,committed_balance,fade_alpha,in_menu\n";
                        for(unsigned frame=0;frame<427;++frame){
                            if(!app.render(1./60))throw std::runtime_error(app.renderer.error);
                            animation<<frame<<','<<app.resultAnimationFrame.sourcePhase<<','<<app.battleResults.points[4]<<','<<app.battleProfile.u(72)<<','<<app.resultAnimationFrame.fadeAlpha<<','<<app.menu<<'\n';
                            if(app.battleProfile.words!=committedProfile)throw std::runtime_error("Result animation changed committed driver profile");
                            if(frame==0||frame==15||frame==31||frame==61||frame==92||frame==407){
                                const auto file=frame==92?"result.bmp":"result-frame-"+std::to_string(frame)+".bmp";
                                if(!app.renderer.saveBitmap((smokePath.parent_path()/file).wstring()))throw std::runtime_error("Result animation capture failed");
                            }
                            if(frame<426&&app.menu)throw std::runtime_error("Result owner finished before its source boundary");
                        }
                        if(!app.menu||app.frontend.stage!=FrontendStage::Course)throw std::runtime_error("Result owner failed to return to course selection");
                        launched<<"Result: "<<(app.battleResult==original::OriginalLegendResult::Win?"Win":"Loss")<<"\nTime up: "<<app.race.timeUp<<"\nBalance: "<<app.battleProfile.u(72)<<'\n';
                    }
                }
                return 0;
            }
            if(menuMotion){
                if(smokePath.empty())smokePath=app.root/"verification/menu-motion/preview.bmp";
                fs::create_directories(smokePath.parent_path());
                std::ofstream timings(smokePath.parent_path()/"frame-times.csv");timings<<"stage,frame,render_ms\n";
                for(auto stage:{FrontendStage::Make,FrontendStage::Car,FrontendStage::Transmission,FrontendStage::Mode,FrontendStage::Course,FrontendStage::Route,FrontendStage::Weather,FrontendStage::Time}){
                    app.frontend.stage=stage;
                    for(int frame=0;frame<=120;++frame){
                        if(frame==60)app.frontend.change(1);
                        const auto before=std::chrono::steady_clock::now();
                        if(!app.render(1./60))throw std::runtime_error(app.renderer.error);
                        timings<<int(stage)<<','<<frame<<','<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-before).count()<<'\n';
                        if(frame%30==0){const auto file=smokePath.parent_path()/("stage-"+std::to_string(int(stage))+"-frame-"+std::to_string(frame)+".bmp");if(!app.renderer.saveBitmap(file.wstring()))throw std::runtime_error("Menu motion capture failed");}
                    }
                }
                return 0;
            }
            if(!app.render(1./60))throw std::runtime_error(app.renderer.error);
            if(smokePath.empty())smokePath=app.root/"verification/menu.bmp";
            fs::create_directories(smokePath.parent_path());if(!app.renderer.saveBitmap(smokePath.wstring()))throw std::runtime_error("Unable to save diagnostic frame");
            app.start();app.best=Replay{};app.bestTime=0;for(int i=0;i<300;i++)app.simulate({});app.hud.resize(1280,720);
            if(!app.render(1./60))throw std::runtime_error(app.renderer.error);
            if(!app.renderer.saveBitmap((smokePath.parent_path()/"race.bmp").wstring()))throw std::runtime_error("Unable to save race diagnostic frame");return 0;
        }
        WNDCLASSW wc{};wc.lpfnWndProc=windowProc;wc.hInstance=instance;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.lpszClassName=L"IDAS3GroundUpNativeWindow";RegisterClassW(&wc);
        RECT rect{0,0,1280,720};AdjustWindowRect(&rect,WS_OVERLAPPEDWINDOW,FALSE);current=&app;
        app.window=CreateWindowExW(0,wc.lpszClassName,L"Initial D Arcade Stage 3 - Visual Fidelity 0.3.29 | Enter: Start | C: Camera",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,instance,nullptr);
        if(!app.window)throw std::runtime_error("Window creation failed");
        if(!app.renderer.initialize(app.window,1280,720))throw std::runtime_error(app.renderer.error);
        if(!app.audio.open())app.status("Audio output unavailable; driving remains available");
        ShowWindow(app.window,show);auto last=std::chrono::steady_clock::now();
        while(app.running){
            MSG msg;while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){if(msg.message==WM_QUIT)app.running=false;TranslateMessage(&msg);DispatchMessageW(&msg);}
            if(!app.running)break;auto now=std::chrono::steady_clock::now();double dt=std::chrono::duration<double>(now-last).count();last=now;
            app.input.poll(app.active);app.commands(dt);
            if((!app.active||IsIconic(app.window))&&!app.multiplayer.active){app.clock.reset();app.updateAudioScene(true);app.audio.update(0,0,0,0,false);Sleep(20);continue;}
            if(app.resizePending){app.resizePending=false;if(!app.renderer.resize(app.pendingWidth,app.pendingHeight))throw std::runtime_error(app.renderer.error);}
            if(app.hostDrivingClockMayAdvance())app.advanceHostClock(dt,[&]{app.simulate(app.driver());});else app.clock.reset();
            if(app.messageSeconds>0){app.messageSeconds-=float(dt);if(app.messageSeconds<=0)app.message.clear();}
            if(dt>0)app.renderFps+=(float(1/dt)-app.renderFps)*.025f;
            if(!app.render(dt))throw std::runtime_error(app.renderer.error);
            // The post-result owner is its own scene, not the menu; treating it
            // as one would end the music it just asked for, every frame.
            app.updateAudioScene();
            app.audio.update(app.vehicle.rpm,app.vehicle.throttle,app.vehicle.speed,app.originalHandling?0.f:app.vehicle.slip,!app.menu&&!app.paused&&app.race.phase!=RacePhase::Finished);
        }
        app.saveSettings();DestroyWindow(app.window);current=nullptr;return 0;
    }catch(const std::exception& e){std::ofstream report(app.root/"startup_error.txt");report<<e.what()<<'\n';if(!smoke&&!headless&&!matrix&&!routeSmoke&&!legendSmoke&&!buntaSmoke&&!engineDrivingCheck)MessageBoxA(nullptr,e.what(),"Initial D remake could not start",MB_OK|MB_ICONERROR);current=nullptr;return 1;}
}
#endif
#endif // desktop-only entry points
