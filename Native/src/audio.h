#pragma once
#if !defined(IDAS3_PORTABLE_SCENE)
#include <windows.h>
#include <mmsystem.h>
#endif
#include <array>
#include <deque>
#include "audio_peak_limiter.h"
#include "original_audio.h"
#include "music_catalog.h"
#include "original_menu_audio.h"
#include "original_engine_playback.h"
#include "original_sfx_sequence.h"
#include "original_dynamics.h"
#include "original_attract_audio.h"
#include "original_stream_fade.h"
#include "original_legend_return.h"
#include "original_music_playback.h"
#include "original_audio_dsp_runtime.h"
#include "original_oneshot_playback.h"
#include <string>
#include <vector>
namespace idas3 {
struct OriginalEngineAudioStatistics {
    std::uint64_t simulationFrames=0,pcmFrames=0,releaseCues=0,backfireCues=0,droppedFrames=0,underflowFrames=0;
    double dryEnergy=0;
    double effectSendEnergy=0;
    std::uint64_t tireRequests=0,tireCues=0,tireSamples=0;
    double tireEnergy=0;
    unsigned tireCueMask=0;
    float maximumTireStrength=0,maximumTireSpeed=0;
};
struct AudioOutputGains {
    float master=1,music=1,engine=1,effects=1,tires=1;
};
// Original SPSD music, race effects and native ICS engine playback.
class EngineAudio {
public:
    ~EngineAudio();
    bool open();
    void update(float rpm,float throttle,float speed,float slip,bool active);
    void configure(const std::filesystem::path& root);
    enum class FinishOutcome { Win, Loss, Pending, Draw };
    void scene(bool menu,bool finished,bool paused,bool timeUp=false,bool holdRaceMusic=false,bool muteVehicle=false,FinishOutcome outcome=FinishOutcome::Win);
    struct RaceTimingStatistics {
        unsigned flags=0; //1 held,2 source idle,4 paused,8 race stream loaded,16 hidden vehicle muted
        int scene=-1,track=-1;
        double streamFrame=0;
        std::uint64_t idlePcmFrames=0,idleControlFrames=0,drivingControlFrames=0;
    };
    RaceTimingStatistics raceTimingStatistics()const;
    // Call for each60Hz frontend tick, using the source counter BEFORE update.
    // Repeated render/capture calls at the same source counter are harmless.
    void attract(unsigned child,std::uint32_t sourceFrame,bool demoFinished=false,bool soundEnabled=true);
    struct AttractStatistics{std::uint64_t plays{},stops{},volumeChanges{};int stream=-1;double frame=0;unsigned volume=127;};
    AttractStatistics attractStatistics()const;
    void selection(const original::OriginalSelectionMusicCommand& command);
    const OriginalMusicPlaybackStatistics& selectionStatistics()const;
    // Diagnostic: the music voices sounding right now.
    std::vector<OriginalMusicPlayback::LiveVoice> selectionVoices()const;
    std::uint64_t selectionSamplePosition()const;
    bool selectionPlaying()const{return nativeMusic&&nativeMusic->playing();}
    // The race-end WIN/LOSE/TIMEUP stream plays once and stops; the announcement
    // holds the road view until it runs out. No clip loaded counts as over.
    bool raceMusicFinished()const{return music.frames()==0||musicFrame>=double(music.frames());}
    //141D80 at source Finish completion: stop stream, independent of PCM length.
    void stopOriginalFinishStream();
    const OriginalAudioDspRuntime* dspRuntime()const{return nativeDsp.get();}
    // Diagnostic: how much the DSP wet return actually contributes.
    double dspWetEnergy=0,dspInputEnergy=0;
    void nextMusic();
    // Changes the race selection; menu/attract/result owners keep their music.
    // Valid same-track requests are no-ops. Invalid indices leave state intact.
    bool selectMusicTrack(int index);
    void playMenuCue(OriginalMenuCue cue);
    void playOriginalMenuCue(unsigned sourceCueId);
    void playTuningCue(unsigned sourceCueId);
    // The common result owner can explicitly skip its sound block. Preserve
    // the preceding stream/manager/sound set in that source branch.
    // The result screen was the first owner outside the menus to drive the
    // sequenced music; the dialogue scenes drive the same manager with their
    // own cue, so it takes the cue rather than assuming Result.
    void beginResultMusic(bool requestSoundSet=true){beginOriginalMusicCue(2,requestSoundSet);}
    void beginOriginalMusicCue(unsigned cue,bool requestSoundSet=true,int soundSet=1);
    void prepareMusicCue(unsigned cue); // Loads a song without touching what is playing.
    void tickResultMusic();
    // Post-race Legend stream commands are separate from sequenced rival music.
    void applyLegendStreamCommand(const original::OriginalLegendReturnEvent&);
    void tickLegendStream();
    // A story voice: played once, on the same owner as the Legend streams.
    void playStory(const std::filesystem::path& file);
    void playStoryClip(OriginalAudioClip clip);
    void playStorySilence(); // A scene without a recording: the music before it ends all the same.
    void stopStory(){if(legendStreamStats.stream==storyStream)stopLegendStream();}
    // The race song from its first note, when the same race begins again.
    void restartRaceMusic();
    // Something said during a story race, over the music and the engine.
    void loadStoryLines(const std::vector<std::filesystem::path>& files);
    void playStoryLine(int clip){storyLine_=clip;storyLineFrame_=0;}
    void stopStoryLine(){storyLine_=-1;}
    // The passenger meter's sound: runs round and round while it rises.
    void loadStoryAlarm(const std::filesystem::path& file);
    void storyAlarm(bool on){storyAlarmOn_=on;}
    bool storyLinePlaying()const{return storyLine_>=0;}
    double storySeconds()const{return legendStreamOwner&&legendStreamStats.stream==storyStream&&music.sampleRate&&musicFrame+1<double(music.frames())?musicFrame/music.sampleRate:-1.;}
    struct LegendStreamStatistics {int stream=-1;unsigned volume=127;bool playing=false;double frame=0;std::uint64_t starts=0,stops=0;};
    LegendStreamStatistics legendStreamStatistics()const{auto out=legendStreamStats;out.frame=musicFrame;return out;}

    void endResultMusic();
    // 1431E0 at the dialogue's exit: the source asks for a fade, not a stop.
    void fadeOriginalMusicCue();
    unsigned originalMusicCue()const{return originalMusicCue_;}
    // Development diagnostic only; ~0u is every channel, which is the game.
    void setDiagnosticMusicChannel(unsigned channel){if(nativeMusic)nativeMusic->setDiagnosticChannel(channel);}
    void playRaceCue(unsigned bank,unsigned cue);
    // Presentation reads the accepted misfire cue; no extra driving RNG or
    // sound request. The recovered flash uses two original 60 Hz frames.
    int backfireFrame()const{return backfireFrames_?int(2-backfireFrames_):-1;}
    // Interrupt owner16CCC4 calls141F40(3,1): persistent PACK20 A9 cue3.
    // Stop the preceding score/SFX and key off its continuous engine voices.
    // Preserve suspended clocks so a failed handshake can resume offline play.
    void beginChallenger();
    void playChallengerNotice();
    void playAttractStart();
    void endChallenger();
    bool challengerActive()const{return challengerActive_;}
    void resetRaceEffects();
    void selectOriginalEngine(const std::filesystem::path& root,const original::OriginalBattleProfile& profile);
    bool cardRaceMusicOff=false; // Saved Data BGM OFF; preserves output/mute preferences.
    // Replay controls drive the existing car instrument on its audio clock,
    // independently of physics and the gameplay random seed.
    void setReplayEngine(const original::OriginalEngineControlInput& input){replayEngineInput=input;replayEngineEnabled=true;}
    void setShowcaseEngine(const original::OriginalEngineControlInput& input){showcaseEngineInput=input;}
    void useDrivingEngineForShowcase(bool useDriving){showcaseDrivingEngine=useDriving;}
    // Read-only diagnostic for comparing presentation with source driving audio.
    const original::OriginalEngineControlInput& showcaseEngineControl()const{return showcaseEngineInput;}
    void useDevelopmentEngine(){nativeEngine.reset();presentationEngine.reset();nativeTire.reset();onlineEngineOutput=false;resetEngineVoiceHistory();}
    void stepOriginalEngine(const original::OriginalEngineControlInput& input,std::uint32_t& sharedSeed);
    // 1427E0: stop the four engine voices and latch31DE55. The local
    // finish child owns this gate; it is not the earlier automatic brake.
    void stopOriginalDriving();
    bool originalDrivingStopped()const{return originalDrivingStopped_;}
    void requestOriginalTire(const original::OriginalAngularResult& feedback);
    void finishSoundFrame(std::uint32_t& sharedSeed);
    void applyConfirmedOnlineAudio(std::span<const original::OriginalEngineCommand> engine,
        std::span<const original::OriginalTireCommand> tires,std::span<const std::uint32_t> contactCues={});
    // Same mixer used by waveOut and bounded offline application checks.
    std::array<short,2> renderStereo(float rpm,float throttle,float speed,float slip,bool active);
    // Host output controls, not the original instrument/manager volume state.
    // Engine and tire PCM have independent gains. Shared wet tails remain until they decay;
    // master controls the final mix including those tails. No clock resets.
    void setOutputGains(const AudioOutputGains& gains);
    AudioOutputGains outputGains()const{return outputGains_;}
    // Host output queues follow exactly the existing stream/score reset cuts.
    std::uint64_t outputResetSerial()const{return outputResetSerial_;}
    const OriginalEngineAudioStatistics& engineStatistics()const{return engineStats;}
    OriginalOneShotStatistics oneShotStatistics()const{return nativeOneShots?nativeOneShots->statistics():OriginalOneShotStatistics{};}
    std::string musicName()const;
    int musicTrack=0;
    // The story drives the car to its start behind the loading picture: no sound from there.
    bool hushed=false;
    // Next-race host music, already decoded before selection. The running
    // race owns its own music buffer, so an idle lobby never changes it.
    std::shared_ptr<const OriginalAudioClip> customRaceMusic;
    bool enabled=true;
private:
    std::vector<OriginalAudioClip> storyLines_;std::vector<float> storyLineGains_;int storyLine_=-1;double storyLineFrame_=0;
    OriginalAudioClip storyAlarm_;bool storyAlarmOn_=false;double storyAlarmFrame_=0;float storyAlarmGain_=0;
    AudioPeakLimiter outputLimiter_;
    bool challengerActive_=false;
    std::unique_ptr<OriginalOneShotPlayback> challengerCue_;
    OriginalAudioDsp challengerDsp_;
    std::unique_ptr<OriginalIcsPlayer> challengerEngine_;
    AudioPeakLimiter challengerLimiter_;
    std::array<short,2> renderChallenger();
    unsigned backfireFrames_=0;
    // Four short buffers keep menu feedback below the previous93ms queue.
    static constexpr int samples=512,buffers=4;
#if !defined(IDAS3_PORTABLE_SCENE)
    HWAVEOUT output=nullptr;
    std::array<WAVEHDR,buffers> headers{};
    std::array<std::array<short,samples*2>,buffers> data{};
#endif
    double phase=0;unsigned noise=912381;
    std::filesystem::path streamRoot;
    OriginalAudioClip music;
    double musicFrame=0;
    int musicScene=-1,loadedTrack=-1;
    bool musicPaused=false;
    bool raceMusicHeld=false;
    bool vehicleMuted=false;
    float musicGain=1;
    unsigned attractChild=~0u;
    std::uint32_t attractFrame=~0u;
    bool attractFinished=false,attractSoundEnabled=true;
    AttractStatistics attractStats;
    LegendStreamStatistics legendStreamStats;
    original::OriginalStreamFade legendStreamFade;
    static constexpr int storyStream=1000;
    bool legendStreamOwner=false;
    void stopLegendStream();
    std::unique_ptr<OriginalOneShotPlayback> nativeOneShots;
    std::unique_ptr<OriginalEnginePlayback> nativeEngine;
    // The showcase cannot tick the live engine controller: that consumes the
    // gameplay RNG. This separate source instrument has only an audio clock.
    std::unique_ptr<OriginalEnginePlayback> presentationEngine;
    bool replayEngineEnabled=false;
    bool showcaseDrivingEngine=false;
    original::OriginalEngineControlInput replayEngineInput{};
    original::OriginalEngineControlInput showcaseEngineInput{800.f,0,0,true};
    std::uint32_t presentationSeed=1;
    std::uint64_t presentationPcmFrames=0,presentationControlFrames=0;
    std::unique_ptr<OriginalTirePlayback> nativeTire;
    std::unique_ptr<OriginalMusicPlayback> nativeMusic;
    std::unique_ptr<OriginalAudioDspRuntime> nativeDsp;
    int originalSoundSet=0;
    bool originalResultOwner=false;
    bool resultMusicRequested=false;
    unsigned originalMusicCue_=2;
    original::OriginalSelectionMusicState resultMusicManager;
    original::OriginalTireAudioState tireState;
    bool pendingEngineFrame=false;
    bool originalDrivingStopped_=false;
    std::unique_ptr<OriginalIcsPlayer> stoppedEngine_;
    // Confirmations update instrument controls, not the output clock. A late
    // peer must not drain a fixed amount of pre-rendered engine PCM.
    bool onlineEngineOutput=false;
    // Engine and tire samples follow the arcade video period at 44100 Hz.
    // Bounded queue prevents diagnostics or a stalled output from growing RAM.
    // Keep the source DSP sends on the same clock as their dry samples. The
    // larger frames live on the heap instead of consuming the window stack.
    std::vector<OriginalIcsMixFrame> engineFrames=std::vector<OriginalIcsMixFrame>(8820);
    std::vector<std::int32_t> tireFrames=std::vector<std::int32_t>(8820);
    std::size_t engineRead=0,engineCount=0;
    std::uint32_t engineSampleRemainder_=0;
    // One voice checkpoint per driving tick, retaining the block
    // at the output head. Reconstruct only when interrupted, not per sample.
    struct EngineVoiceCheckpoint {
        std::uint64_t firstSample;
        OriginalIcsPlayer voices;
    };
    std::deque<EngineVoiceCheckpoint> engineVoiceCheckpoints_;
    std::uint64_t engineSamplesWritten_=0;
    enum class EngineOutputSource { None, Presentation, Online, Queued, Stopped };
    EngineOutputSource lastEngineOutputSource_=EngineOutputSource::None;
    void resetEngineVoiceHistory();
    std::unique_ptr<OriginalIcsPlayer> snapshotOutputEngine()const;
    bool enginePrimed=false;
    OriginalEngineAudioStatistics engineStats;
    void appendEngineFrame(const OriginalIcsMixFrame& frame,std::int32_t tire=0);
    void renderOriginalEngineFrame();
    void clearOriginalDspSends();
    void selectOriginalSoundSet(int soundSet);
    void loadMusic();
    std::uint64_t outputResetSerial_=0;
    AudioOutputGains outputGains_;
    void resetOutputQueue();
};
}
