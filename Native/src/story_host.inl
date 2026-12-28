    // ---- Story: scenes and races around the Story page. Included inside the application class. ----
    // A story race runs on borrowed settings. validationMode is this program's
    // existing "write nothing" switch: profiles, records, ghosts, wins and
    // replays all stay as they were, and endStoryRace gives everything back.
    enum class StoryStep{Manga,Before,Result,Continue,After,Lost};
    struct StoryBorrowed{original::OriginalBattleProfile profile,battle;int car,make,course,loadedCar;original::OriginalGameMode mode;bool automatic,reverse,wet,night,validation;};
    StoryScene storyScene;StoryCup storyCup;StoryThrill storyThrill;NativeTextureBank storyFaces;float storyLock=1;
    // The rival is out, or the passenger: a moment for the last words, then the race ends there.
    int storyWonTicks=-1;std::uint32_t storyWonTime=0;float storyRivalLimit=0;
    StoryRaceTalk storyTalk;int storySaid=-1,storyFace=0,storyFaceHold=0;OriginalDrivingClock storyClock;
    std::optional<StoryBorrowed> storyBorrowed;
    StoryStep storyStep=StoryStep::Manga;
    int storyStage=0,storyRetry=-1,storySaveShown=-1,storyFailTicks=-1;
    bool storyRaceDone=false;
    // The disc's running start (SLPM_652.68 0015e790, 00199830).
    original::OriginalRaceStart storyCount;
    static constexpr int storySceneFrames=360; // 0019b9d0: 1.5 s on the first car, 3 s across, 1.5 s behind ours.
    int storyScene360=0;
    // After a race: Stage 3's own moving backdrop, the song of its points page, its after-loss song, and its Continue question.
    FileWarmer fileWarmer;int storyWarmed=-1;
    static constexpr unsigned storyResultSong=2,storyLossSong=35; // The arcade's points page (beginResultMusic); 0F1AD8, original_bunta_visit.cpp
    original::OriginalRivalDialogScene storyQuestion;NativeImage storyBackdrop;unsigned storyBackdropFrame=0;
    struct StoryContinue{unsigned selected=0,timer=879,frame=0;bool chosen=false;} storyContinue;
    struct StoryOutcome{StoryWords failure;bool battle=false,water=false,thrill=false,joy=false,won=false;int rank=0;float cup=0,gap=0;std::uint32_t ticks6000=0;std::array<std::uint32_t,4> sections{};int fade=0;bool leaving=false;} storyOutcome;
    bool storyTrailed=false;float storyPress=0; // He has been in front; seconds he spent on our bumper.
    bool storyRolling=false,storyPassed=false,storyLed=false;float storyYaw=0,storySteer=0,storyTurnRate=0,storyPedal=0;std::int32_t storyKept=0;
    std::vector<std::uint32_t> storyHud;NativeImage storyBar;std::vector<int> storyHudKey;
    // Some stages are several races in a row: the run we are in, and the time of those before it.
    std::size_t storyRound=0;std::uint32_t storyRoundsTime=0;mutable StoryStage storyRun;mutable int storyRunStage=-1;mutable std::size_t storyRunRound=0;
    int storyRoundGoal=0,storyRoundTicks=-1,storyRainTicks=0;bool storyAhead=false,storyOvertaken=false,storyTooSoon=false,storyDry=false,storyDarkened=false;float storyTyres=1;
    const StoryStage& storyWhole()const{if(storyStage>=passStage)return fourPassRuns().at(std::size_t(storyStage-passStage));return frontend.story.stages.at(std::size_t(storyStage));}
    const StoryStage& storyNow()const{
        if(storyWhole().rounds.empty())return storyWhole();
        if(storyRunStage!=storyStage||storyRunRound!=storyRound){storyRun=storyWhole().round(storyRound);storyRunStage=storyStage;storyRunRound=storyRound;}
        return storyRun;
    }
    bool storyResting()const{return storyRace()&&storyRoundTicks>=0;} // Rolling out between two runs.
    bool storyMoreRounds()const{return storyRound<storyWhole().rounds.size();}
#if defined(IDAS3_RIM_PREVIEW)
    bool rainNow()const{static const char* at=std::getenv("RAIN_FROM");return wet&&!(at&&int(vehicle.tick)<std::atoi(at))&&!(storyDry&&storyRace());}
#else
    bool rainNow()const{return wet&&!(storyDry&&storyRace());} // The road is dry until the rain begins.
#endif
    bool storyRace()const{return storyBorrowed.has_value();}
    // Called from the menu loop. True when a stage has begun.
    bool advanceStory(){
        if(frontend.stage!=FrontendStage::Replays)replaysListed=false;
        if(frontend.stage==FrontendStage::Passes)return advancePasses();
        if(frontend.stage==FrontendStage::Replays){advanceReplays();return false;}
        if(frontend.stage==FrontendStage::Course){if(frontend.passesOffered())showPassBests();return false;} // Its tile shows them.
        if(frontend.stage!=FrontendStage::Story){storySaveShown=-1;return false;}
        if(activeSaveSlot<0){frontend.stage=FrontendStage::Mode;return false;}
        if(storySaveShown!=activeSaveSlot){
            storySaveShown=activeSaveSlot;storyRetry=-1;frontend.storyNote={};
            const auto kept=loadStoryProgress(saveSlots.profileDirectory(unsigned(activeSaveSlot)));frontend.storyCleared=kept.cleared;frontend.storyRanks=kept.ranks;
            frontend.storyChosen=0;while(frontend.storyChosen+1<int(frontend.story.stages.size())&&(frontend.storyCleared>>frontend.storyChosen&1u))++frontend.storyChosen;
        }
        if(storyWarmed!=frontend.storyChosen&&std::size_t(frontend.storyChosen)<frontend.story.stages.size()){
            storyWarmed=frontend.storyChosen;const auto& next=frontend.story.stages[std::size_t(storyWarmed)];const auto& folder=frontend.story.folder;
            std::vector<std::filesystem::path> files{folder/next.manga.pictures,folder/next.manga.sound};
            for(const auto& talk:next.talks)if(talk){files.push_back(folder/talk->pictures);files.push_back(folder/talk->sound);}
            if(!next.faces.empty())files.push_back(folder/next.faces);
            for(const auto& clip:next.clips)files.push_back(folder/clip.sound);
            fileWarmer.add(std::move(files));
        }
        const int request=std::exchange(frontend.storyRequest,-1);
        if(request<0||request>=int(frontend.story.stages.size()))return false;
        if(const int road=frontend.story.stages[std::size_t(request)].course;Frontend::isImportedCourse(road)&&importedRoot(road).empty()){
            frontend.storyNote={"This stage needs the Special Stage courses in Mods/Maps.","このステージのコースがMods/Mapsにありません。"};return false;
        }
        if(!flushPendingDriverWrites()){frontend.storyNote={"Your save could not be written, so the stage did not start.","セーブできないため開始できません。"};return false;}
        storyStage=request;storyRound=0;storyRoundsTime=0;frontend.storyNote={};
        frontend.endSelectionMusic();
        for(const auto& command:frontend.takeSelectionMusicCommands())audio.selection(command);
        // A second try goes straight back to the start line.
        if(storyRetry==request)beginStoryRace();
        else playStory(StoryStep::Manga);
        return true;
    }
    void playStory(StoryStep step){
        storyStep=step;storyVisitActive=true;paused=false;storyClock.reset();sceneSkip.begin();
        const auto& now=storyNow();const auto& talk=now.talks[step==StoryStep::After?1:step==StoryStep::Lost?2:0];
        try{
            if(step==StoryStep::Manga)storyScene.begin(frontend.story,now.manga);else storyScene.begin(frontend.story,*talk);
            const auto& sound=step==StoryStep::Manga?now.manga.sound:talk->sound;
            if(sound.empty())audio.playStorySilence();else audio.playStory(frontend.story.folder/sound);
        }catch(const std::exception& e){std::cerr<<"Story scene: "<<e.what()<<'\n';storyScene.close();}
    }
    void closeStoryScene(){storyScene.close();audio.stopStory();storyVisitActive=false;}
    bool renderStoryVisit(double dt){
        if(storyStep==StoryStep::Result)return renderStoryResult(dt);
        if(storyStep==StoryStep::Continue)return renderStoryContinue(dt);
        sceneSkip.advance(dt);
        if(sceneSkip.ready()&&(input.key(VK_ESCAPE)||input.key(VK_RETURN)||input.button(XINPUT_GAMEPAD_START)||input.button(XINPUT_GAMEPAD_A)))storyScene.skip();
        input={};
        if(storyScene.active())storyScene.advance(dt,audio.storySeconds());
        if(!storyScene.active()||storyScene.finished()){
            const auto step=storyStep;closeStoryScene();
            if(step==StoryStep::Manga&&storyNow().talks[0]){playStory(StoryStep::Before);return renderStoryVisit(0);}
            if(step==StoryStep::Lost){askStoryContinue();return renderStoryContinue(0);}
            if(step!=StoryStep::After){beginStoryRace();return loadingActive?renderLoading(0):menu?renderMenu(0):render(0);}
            frontend.fadeInGarage();return renderMenu(0);
        }
        modeVisitPixels.assign(std::size_t(renderer.width)*renderer.height,0xff000000u);
        unityUiClear(modeVisitPixels.data(),renderer.width,renderer.height,0xff000000u);
        storyScene.paint(modeVisitPixels,renderer.width,renderer.height,frontend.storyJapanese(),frontend.storyFont(),&frontend.storyArt());
        return paintModeVisit(storyScene.fadeArgb(),dt,true);
    }
    void loadStoryAfterRace(){
        if(!storyBackdrop.argb.empty())return;
        const auto select=root/"data/original_assets/name_entry/select";
        const auto model=NativeModel::load(select/"select.idasmesh");const auto textures=NativeTextureBank::load(select/"textures/textures.idastex");
        if(!storyQuestion.loaded())storyQuestion.load(root);
        storyBackdrop=original::buildMenuLogoBackdrop(textures,model.chunks.at(45));
    }
    void paintStoryBackdrop(){
        modeVisitPixels.assign(std::size_t(renderer.width)*renderer.height,0xff000000u);unityUiClear(modeVisitPixels.data(),renderer.width,renderer.height,0xff000000u);
        original::paintMenuLogoBackdrop(modeVisitPixels,renderer.width,renderer.height,storyBackdrop,storyBackdropFrame);
    }
    void askStoryContinue(){storyVisitActive=true;storyStep=StoryStep::Continue;storyContinue={};storyClock.reset();sceneSkip.begin();loadStoryAfterRace();audio.beginOriginalMusicCue(storyLossSong);}
    void leaveStoryRace(){storyVisitActive=false;audio.endResultMusic();storyStep=StoryStep::Manga;}
    // The arcade's Continue page (081180): fifteen seconds, Yes first, and 40 frames on the answer.
    bool renderStoryContinue(double dt){
        auto& c=storyContinue;
        const auto stick=input.connected?input.pad.Gamepad.sThumbLX:0;
        const bool yes=input.key(VK_LEFT)||input.button(XINPUT_GAMEPAD_DPAD_LEFT)||stick<-16000,no=input.key(VK_RIGHT)||input.button(XINPUT_GAMEPAD_DPAD_RIGHT)||stick>16000;
        bool confirm=input.key(VK_RETURN)||input.button(XINPUT_GAMEPAD_A)||input.button(XINPUT_GAMEPAD_START);bool back=input.key(VK_ESCAPE)||input.button(XINPUT_GAMEPAD_B);
        input={};
        sceneSkip.advance(dt);if(!sceneSkip.ready())confirm=back=false; // A press meant for the scene before is no answer.
        if(!c.chosen){
            const auto before=c.selected;if(yes)c.selected=0;if(no)c.selected=1;
            if(before!=c.selected)audio.playOriginalMenuCue(2);
            if(back){c.selected=1;confirm=true;}
        }
        storyClock.advance(dt,[&]{
            ++c.frame;++storyBackdropFrame;audio.tickResultMusic();
            if(c.chosen)return;
            if(c.timer)--c.timer;
            if(!c.timer)c.selected=1;
            if(confirm||!c.timer){c.chosen=true;c.frame=0;audio.playOriginalMenuCue(3);}
        });
        if(c.chosen&&c.frame>40){
            const bool again=c.selected==0;leaveStoryRace();
            if(!again){frontend.fadeInGarage();return renderMenu(0);}
            frontend.storyNote={};
            if(!flushPendingDriverWrites()){frontend.storyNote={"Your save could not be written, so the stage did not start.","セーブできないため開始できません。"};return renderMenu(0);}
            frontend.endSelectionMusic();for(const auto& command:frontend.takeSelectionMusicCommands())audio.selection(command);
            beginStoryRace();return loadingActive?renderLoading(0):menu?renderMenu(0):render(0);
        }
        paintStoryBackdrop();
        storyQuestion.paintChoice(modeVisitPixels,renderer.width,renderer.height,storyStage<passStage?original::OriginalLegendChoiceKind::Rematch:original::OriginalLegendChoiceKind::Continue,c.selected,c.timer,c.chosen,c.frame);
        return paintModeVisit(0,dt,true);
    }
    // The disc's Result sheet: clear or failed, the time, its sections, water or gap, and the rank.
    bool renderStoryResult(double dt){
        auto& o=storyOutcome;
        if(o.fade>=15&&(input.key(VK_ESCAPE)||input.key(VK_RETURN)||input.button(XINPUT_GAMEPAD_START)||input.button(XINPUT_GAMEPAD_A)))o.leaving=true;
        input={};
        storyClock.advance(dt,[&]{o.fade=std::clamp(o.fade+(o.leaving?-1:1),0,15);++storyBackdropFrame;audio.tickResultMusic();});
        if(o.leaving&&o.fade<=0){
            if(!o.won){
                if(storyNow().talks[2]){leaveStoryRace();playStory(StoryStep::Lost);return renderStoryVisit(0);}
                askStoryContinue();return renderStoryContinue(0);
            }
            leaveStoryRace();
            if(storyNow().talks[1]){playStory(StoryStep::After);return renderStoryVisit(0);}
            frontend.fadeInGarage();return renderMenu(0);
        }
        const int width=renderer.width,height=renderer.height;
        paintStoryBackdrop();
        const float fit=std::min(width/640.f,height/480.f),left=(width-640*fit)*.5f,top=(height-480*fit)*.5f;const auto& art=frontend.storyArt();
        const auto piece=[&](int index,float x,float y){const auto& image=art.at(std::uint32_t(index));compositeImage(modeVisitPixels,width,height,image,left+x*fit,top+y*fit,image.width*fit,image.height*fit);};
        const bool passes=storyStage>=passStage;const float x=passes?10.f:154.f,y=passes?120.f:78.f,right=x+318; // Four Passes has its best times beside the sheet.
        if(passes)paintPassBoard([&](const NativeImage& image,float px,float py,float wide){compositeImage(modeVisitPixels,width,height,image,left+px*fit,top+py*fit,wide*fit,image.height*fit);},fit,left,top,x,y);
        else piece(o.water?StoryResultWater:o.battle&&!o.thrill?StoryResultBattle:StoryResultTime,x,y);
        const auto number=[&](const std::string& text,float row){ // The sheet's digits stand 14 apart.
            float at=right;static const std::string known="0123456789'\"%m-+.";
            for(auto c=text.rbegin();c!=text.rend();++c){const bool thin=*c=='\''||*c=='"'||*c=='.';at-=thin?8.f:14.f;if(const auto i=known.find(*c);i!=std::string::npos)piece(StoryResultDigits+int(i),at,y+row);}
        };
        const auto time=[&](std::uint32_t ticks,float row){char text[24];const auto ms=ticks/6;std::snprintf(text,sizeof text,"%u'%02u\"%03u",ms/60000,ms/1000%60,ms%1000);number(text,row);};
        const auto& result=art.at(o.won?StoryResultClear:StoryResultFailed);piece(o.won?StoryResultClear:StoryResultFailed,right-float(result.width),y+42);
        time(o.ticks6000,73);
        float row=99;for(const auto section:o.sections)if(section){time(section,row);row+=26;}
        char text[24];
        if(o.water){std::snprintf(text,sizeof text,"%d%%",int(o.cup));number(text,209);}
        else if(o.thrill){std::snprintf(text,sizeof text,"%d%%",int(o.cup));number(text,209);
            frontend.storyFont().paint(modeVisitPixels,width,height,o.joy?(frontend.storyJapanese()?"夏希メーター":"Natsuki"):frontend.storyJapanese()?"池谷メーター":"Iketani",left+(x+7)*fit,top+(y+208)*fit,15*fit,0xffffffffu,0xff000000u,1.5f*fit);
        }
        else if(o.battle){std::snprintf(text,sizeof text,"%c%.1fm",o.gap<0?'-':'+',std::abs(o.gap));number(text,209);}
        if(!passes)piece(StoryRankS+(o.won?4-o.rank:4),right-46,y+276);
        const auto& font=frontend.storyFont();std::string say=o.failure[frontend.storyJapanese()?1:0];std::erase(say,'*');
        if(!say.empty())font.paint(modeVisitPixels,width,height,say,left+(320-font.width(say,15)*.5f)*fit,top+408*fit,15*fit,0xffffd600u,0xff000000u,1.5f*fit);
        return paintModeVisit(std::uint32_t(255-o.fade*17)<<24,dt,true);
    }
    void beginStoryRace(){
        const auto& now=storyNow();
        storyBorrowed=StoryBorrowed{frontend.battleProfile,battleProfile,frontend.car,frontend.make,frontend.course,loadedProfileCar,frontend.gameMode,
            frontend.automatic,frontend.reverse,frontend.wet,frontend.night,validationMode};
        validationMode=true;storyRaceDone=false;
        if(now.ownCar){beginPassRace();return;}
        auto profile=original::makeOriginalFreshBattleProfile();
        for(unsigned i=0;i<5;++i)profile.setu(44+4*i,frontend.battleProfile.u(44+4*i));
        profile.setu(76,frontend.battleProfile.u(76));
        original::applyOriginalAcceptedCardFlag(profile);original::finishOriginalDriverSetupFlag(profile);
        // The driver's own race options, with the arcade's PAPER CUP in the
        // navigation window when there is water to carry and no window of the disc's to show it in.
        for(unsigned at:{1184u,1188u})profile.setu(at,frontend.battleProfile.u(at));
        if(now.rule==StoryStage::Rule::Water&&!frontend.storyRaceHud().ready())profile.setu(1184,(profile.u(1184)&0xff00ffffu)|0x20000u);
        const bool rival=now.enemy>=0;
        const auto car=originalRivalAppearances.at(std::size_t(now.driver)).car; // The disc gives every stage its own car.
        frontend.car=int(car);frontend.make=originalCarMake(car);loadedProfileCar=int(car);
        frontend.course=now.course;courseIndex=Frontend::isImportedCourse(now.course)?3:now.course;frontend.reverse=reverse=!now.downhill;frontend.wet=wet=now.wet;frontend.night=night=now.night;
        frontend.gameMode=rival?original::OriginalGameMode::LegendOfTheStreets:original::OriginalGameMode::TimeAttack;
        profile.setu(0,rival?0u:1u);profile.setu(4,unsigned(courseIndex));profile.setu(8,unsigned(now.night));profile.setu(12,unsigned(!now.downhill));
        profile.setu(16,car);profile.setu(32,unsigned(now.wet));if(now.driverPaint>=0){profile.setu(64,unsigned(now.driverPaint));loadedCar=-1;}profile.setu(68,frontend.automatic?0u:1u);
        // The disc's own tune (002a3770, byte 15) on the arcade's scale: step 1 of 5 at first, 4 with the new engine, 5 in Project D.
        profile.setByte(164,std::uint8_t(now.tune));profile.setByte(162,1); // Byte 10: the exhaust is fitted, so the engine has the first tuned sound (00189c18).
        if(rival){profile.setu(20,originalRivalAppearances.at(std::size_t(now.enemy)).car);profile.setu(24,unsigned(now.enemy));profile.setu(28,0);}
#if defined(IDAS3_STORY_TEST)
        if(const char* level=std::getenv("STORY_LEVEL"))profile.setByte(164,std::uint8_t(std::atoi(level)));
        if(const char* enemy=std::getenv("STORY_ENEMY");enemy&&rival){profile.setu(24,unsigned(std::atoi(enemy)));if(const char* car=std::getenv("STORY_ECAR"))profile.setu(20,unsigned(std::atoi(car)));}
#endif
#if defined(IDAS3_STORY_TEST)
        if(std::getenv("STORY_MANUAL")){frontend.automatic=false;profile.setu(68,1);}
#endif
        frontend.battleProfile=profile;automatic=frontend.automatic;
        {std::vector<std::filesystem::path> files;for(const auto& clip:now.clips)files.push_back(frontend.story.folder/clip.sound);audio.loadStoryLines(files);}
        audio.loadStoryAlarm(now.rule==StoryStage::Rule::Thrill&&!now.joy?frontend.story.folder/"alarm.adx":std::filesystem::path{});
        dropStoryFaces();if(!now.faces.empty())storyFaces=NativeTextureBank::load(frontend.story.folder/now.faces);
        loadStoryAfterRace();audio.prepareMusicCue(storyResultSong);audio.prepareMusicCue(storyLossSong); // The results must not stop the picture.
        enterRaceAfterPrompt();
    }
    // The driver's own car, paint, tuning and gearbox on the next road of a four-pass run.
    void beginPassRace(){
        const auto& now=storyNow();auto profile=frontend.battleProfile;
        frontend.course=courseIndex=now.course;frontend.reverse=reverse=!now.downhill;frontend.wet=wet=now.wet;frontend.night=night=now.night;frontend.gameMode=original::OriginalGameMode::TimeAttack;
        profile.setu(0,1);profile.setu(4,unsigned(courseIndex));profile.setu(8,unsigned(now.night));profile.setu(12,unsigned(!now.downhill));profile.setu(16,unsigned(frontend.car));profile.setu(32,unsigned(now.wet));
        loadedProfileCar=frontend.car;frontend.battleProfile=profile;automatic=frontend.automatic;
        audio.loadStoryLines({});audio.loadStoryAlarm({});dropStoryFaces();
        loadStoryAfterRace();audio.prepareMusicCue(storyResultSong);audio.prepareMusicCue(storyLossSong);
        enterRaceAfterPrompt();
    }
    int storySong()const{return storyRace()?findMusicTrack(storyNow().song):-1;}
    // The disc plays the fully tuned engine from stage 15 on, whatever the car's step (00189b00). Sound only.
    original::OriginalBattleProfile engineSoundProfile(){auto profile=frontend.battleProfile;if(storyRace()&&(storyNow().raceSound||storyNow().tune>=4))profile.setByte(164,5);return profile;}
    // The disc's racing engine (002a3770, byte 12): in the Eight-Six from stage 15 on, a tuning step before the arcade has it.
    bool storyRacingEngine()const{return storyRace()&&frontend.car==0&&storyNow().tune>=4;}
    // Its limits in stages 15 and 27 (001517b0) hold only the needle, which shakes there. The engine revs on.
    // One step (60 a second) of the disc's own needle: it closes a twentieth of the gap, and past the limit it is thrown around it.
    float storyTach=0,storyTachBefore=0,storyTachPhase=0;
    void stepStoryTach(float engine){
        const float limit=storyRace()?float(storyNow().revLimit):0.f;storyTachBefore=storyTach;if(limit<=0)return;
        storyTach+=(std::max(engine,800.f)+100.f-storyTach)*.05f;const float over=storyTach-limit;if(over<=50)return;
        storyTachPhase=std::fmod(storyTachPhase+std::max(over,4000.f),2*pi);storyTach=limit+100.f+std::sin(storyTachPhase)*std::min(over/2,200.f);
    }
    float storyNeedle(float rpm)const{return storyRace()&&storyNow().revLimit?storyTachBefore+(storyTach-storyTachBefore)*std::clamp(racePresentationAlpha(),0.f,1.f):rpm;}
    // -1: the car's own dial. Stage 15 still has the old engine's dial, which ends at 8000.
    int storyDial()const{return !storyRacingEngine()?-1:storyNow().revLimit==8000?0:3;}
    void dropStoryFaces(){for(std::uint32_t i=0;i<storyFaces.size();++i)unityUiForgetTexture(storyFaces.at(i));storyFaces={};}
    // The gum tape of the disc's deathmatch (001517b0): at full throttle the wheel turns only half as far.
    float storyTapedSteer(float steer,float throttle){
        if(!storyRace()||storyRolling||race.phase!=RacePhase::Running)return steer;
        if(storyNow().fadeAt)return steer*(.6f+.4f*storyTyres); // The disc's worn front tyres (rule 10).
        if(!storyNow().taped)return steer;
        storyLock=1-.5f*std::clamp(throttle,0.f,1.f);return std::clamp(steer,-storyLock,storyLock);
    }
    // The stage's own car as its owner in the arcade has it: Takumi's Eight-Six (rival 13) with the shop's name on
    // the door; with the parts the disc gives it in this stage.
    void dressStoryCar(){
        if(!storyRace()||storyNow().ownCar)return;
        auto parts=storyNow().parts;auto sticker=storyNow().sticker;
#if defined(IDAS3_STORY_TEST)
        if(const char* word=std::getenv("STORY_PARTS")){parts=std::uint32_t(std::strtoul(word,nullptr,16));if(std::getenv("STORY_PLAIN"))sticker=false;}
#endif
        if(storyNow().driverPaint>=0){ // A factory car: the ordinary start has dressed it, but for its parts.
            if(!parts)return;
            const std::string folder(originalCarFolders.at(std::size_t(frontend.car)));
            originalModel=NativeModel::load(root/"data/original_models"/folder/(folder+".idasmesh"));
            carPresentation=CarPresentation::loadPlayerWithParts(root,frontend.battleProfile,parts);carPresentation.applyMaterials(originalModel);return;
        }
        const auto takumi=unsigned(storyNow().driver),car=originalRivalAppearances.at(takumi).car;
        if(unsigned(frontend.car)!=car)return;
        auto profile=frontend.battleProfile;profile.setu(16,car);
        const std::string folder(originalCarFolders.at(car));
        originalModel=NativeModel::load(root/"data/original_models"/folder/(folder+".idasmesh")); // Paint only goes on a fresh one.
        carPresentation=CarPresentation::loadPlayerAsRival(root,profile,takumi,parts,sticker);carPresentation.applyMaterials(originalModel);
        numberPlate.setDigits(originalRivalAppearances[takumi].digits);
    }
    // A rival the arcade does not know: its own car of that model from the factory, in the disc's colour.
    void dressStoryRival(){
        if(!storyRace()||storyNow().enemy<0)return;
        const auto car=originalRivalAppearances.at(std::size_t(storyNow().enemy)).car;
        if(storyNow().rivalPaint<0){ // The arcade's own rival, but for the parts the disc gives him here. His plate stays.
            if(!storyNow().rivalParts)return;
            auto his=original::makeOriginalFreshBattleProfile();his.setu(16,car);his.setu(32,unsigned(wet));
            const std::string name(originalCarFolders.at(car));
            rivalModel=NativeModel::load(root/"data/original_models"/name/(name+".idasmesh"));
            rivalPresentation=CarPresentation::loadPlayerAsRival(root,his,unsigned(storyNow().enemy),storyNow().rivalParts);rivalPresentation.applyMaterials(rivalModel);
            loadedRivalEnemy=-3;texturesPending=true;return;
        }
        auto profile=original::makeOriginalFreshBattleProfile();profile.setu(16,car);profile.setu(32,unsigned(wet));profile.setu(64,unsigned(storyNow().rivalPaint));
        const std::string folder(originalCarFolders.at(car));
        rivalModel=NativeModel::load(root/"data/original_models"/folder/(folder+".idasmesh"));
        rivalPresentation=CarPresentation::loadPlayerProfile(root,profile);rivalPresentation.applyMaterials(rivalModel);
        rivalPlate=OriginalNumberPlate::load(root,car);rivalPlate.setPlayerProfile(profile);
        cacheRivalCameraBounds(rivalPresentation.profilePlateAssembly());loadedRivalEnemy=-3;texturesPending=true; // The next race loads its own.
    }
    // The disc's line for a road the arcade never raced, with room after its end for the rival's look ahead.
    original::OriginalRivalPath storyRivalPath()const{
        const auto& line=storyNow().rivalLine;if(!storyRace()||line.empty())throw std::runtime_error("No rival line for this road");
        original::OriginalRivalPath out;out.inclusiveLastIndex=unsigned(line.size())-1;
        for(const auto& p:line){out.points.push_back({p[0],p[1],p[2]});out.hostSpeeds.push_back(p[3]);}
        const auto a=out.points[line.size()-2],b=out.points.back();
        for(int i=1;i<=12;++i)out.points.push_back({b[0]+(b[0]-a[0])*i,b[1]+(b[1]-a[1])*i,b[2]+(b[2]-a[2])*i});
        return out;
    }
    int storyBlow=-1;bool storyLeft=false; // Frames since our engine gave up; or he got too far ahead.
    bool storyBlown()const{return storyRace()&&storyBlow>=0;}
    bool storyScenic()const{if(storyBlown()&&race.phase==RacePhase::Running)return true;return (storyRolling&&storyScene360>0&&!audio.hushed)||storyCrashShown();}
    bool storyScenicView()const{return storyScenic()||(storyBlown()&&!menu&&!replayPlaybackActive);} // FINISH appears over the stopped car, too.
    // The disc's camera before 3-2-1 (0019b9d0, 0019bcc0): close on the car in front, swinging round to behind ours.
    void placeStoryCamera(Vec3& camera,Vec3& target,float at){
        if(storyCrashShown()){placeStoryCrashCamera(camera,target,at);return;}
        if(storyBlown()){ // Past the front wing of our car, as it rolls out under its own smoke.
            const Vec3 us=lerp(previousPlayerBodyWorld,playerBodyWorld,at);const float turn=lerpAngle(previous.yaw,vehicle.yaw,at)+pi-(38-float(storyBlow)*.07f)*pi/180;
            target=us+Vec3{0,.55f,0};camera=target-forward(turn)*(5.2f-float(storyBlow)*.004f)+Vec3{0,.95f,0};
            renderer.cameraUp={0,1,0};renderer.projectionAspect=0;renderer.nearClip=.15f;renderer.verticalFieldOfView=ChaseCamera::verticalFieldOfView;return;
        }
        const float frame=std::clamp(float(storySceneFrames-storyScene360)-1+at,0.f,float(storySceneFrames));
        const float weight=frame<90?1.f:frame>270?0.f:std::sin((270-frame)*.5f*pi/180.f); // 1 = the first car.
        const Vec3 ours=lerp(previousPlayerBodyWorld,playerBodyWorld,at),theirs=battle&&rivalVisible?lerp(previousRival.position,rivalVehicle.position,at):ours;
        const float yawOurs=lerpAngle(previous.yaw,vehicle.yaw,at),yawTheirs=battle&&rivalVisible?lerpAngle(previousRival.yaw,rivalVehicle.yaw,at):yawOurs;
        const float yaw=lerpAngle(yawOurs,yawTheirs,weight)-weight*120*pi/180,pitch=12*pi/180,away=4.5f-1.5f*weight;
        target=lerp(ours,theirs,weight)+Vec3{0,.7f,0};
        camera=target-forward(yaw)*(away*std::cos(pitch))+Vec3{0,away*std::sin(pitch)+.01f*std::sin(frame*96*pi/180),0};
        renderer.cameraUp={0,1,0};renderer.projectionAspect=0;renderer.nearClip=.15f;renderer.verticalFieldOfView=ChaseCamera::verticalFieldOfView;
    }
    float storyGap()const{return battle?battleMetrics.advantage(originalRace.state().progress,originalRace.state().rivalProgress):0.f;}
    // Drives the middle of the road at a speed this game's grip can hold (the disc's recorded line is faster
    // than an Eight-Six can take here, and ran it along the walls), and keeps the disc's distance to the rival.
    DriverInput storyApproachDriver(){
        // Before GO both cars should glide past as if on a rail (they crawled, and it looked weird): brisk in the bends,
        // with a calm wheel and calm pedals. After the race the old careful driver is enough.
        const bool glide=storyRolling;
        DriverInput d;d.automatic=true;float grip=glide?15.f:6.f,feedback=1.5f,forward=1.f,top=30.5f;
#if defined(IDAS3_STORY_TEST)
        const auto knob=[](const char* name,float& value){if(const char* text=std::getenv(name))value=float(std::atof(text));};
        knob("STORY_AGRIP",grip);knob("STORY_AFEED",feedback);knob("STORY_AFORWARD",forward);knob("STORY_ATOP",top);
#endif
        const auto here=projectRacePosition(vehicle.position);const float v=std::max(0.f,vehicle.speed),look=std::max(9.f,v*.55f);
        const auto to=sampleRaceDistance(here.sample.distance+look).center-vehicle.position;
        const float turn=wrapAngle(std::atan2(to.x,to.z)-vehicle.yaw);
        // The turn wanted, and what is missing of it in the turn the car really makes.
        const float wanted=2*v*std::sin(turn)/look,turned=wrapAngle(vehicle.yaw-storyYaw)*60;storyYaw=vehicle.yaw;
        storyTurnRate+=(turned-storyTurnRate)*(glide?.25f:1.f);const float real=storyTurnRate;
        const float demand=std::clamp((forward*std::atan2(2*config.wheelbase*std::sin(turn),look)+feedback*(wanted-real)*config.wheelbase/std::max(8.f,v)*4)/recoveredSteeringLimit,-.9f,.9f);
        storySteer+=glide?std::clamp((demand-storySteer)*.2f,-.05f,.05f):std::clamp(demand-storySteer,-.08f,.08f);d.steer=-storySteer;
        float target=top;
        for(float s=5;s<130;s+=5){
            const auto a=sampleRaceDistance(here.sample.distance+s).tangent,b=sampleRaceDistance(here.sample.distance+s+12).tangent;
            const float bend=std::abs(wrapAngle(std::atan2(b.x,b.z)-std::atan2(a.x,a.z)))/12,corner=std::sqrt(grip/std::max(bend,.0005f));
            target=std::min(target,std::sqrt(corner*corner+2*5.f*std::max(0.f,s-v*.2f)));
        }
        if(battle&&storyRolling){ // He waits for us, so both arrive as far apart as on the disc.
            const float apart=-storyGap(),wide=float(storyNow().gap);
            originalSession.limitRivalSpeed(std::max(15.f,(v+(wide-apart)*.5f)*3.6f));
            if(wide>0&&apart<wide*.4f&&originalRace.state().progress.index>20)target=std::min(target,std::max(8.f,v-2));
        }
        if(glide){
            storyPedal+=std::clamp(std::clamp((target-v)*.35f+.3f,-1.f,1.f)-storyPedal,-.06f,.06f);
            d.throttle=std::max(0.f,storyPedal);d.brake=std::max(0.f,-storyPedal-.05f);return d;
        }
        d.throttle=v<target?1.f:0.f;d.brake=v>target+1.5f?std::min(1.f,(v-target)*.2f):0.f;return d;
    }
    // OURS: the arcade's rival has one speed for each piece of road and reacts only when 100 to 990 m apart, so a race
    // was won or lost in its first minute. Here he learns how fast the player is (level, over about twenty seconds) and
    // eases off or pushes with the gap. The pace in story.txt says where he likes to be: 92 is level, 85 is 10 m behind.
    float storyLevel=1;
    // The last race is the arcade's own Bunta: his star level comes from the difficulty setting, and nothing here holds him close.
    bool storyBunta()const{return storyRace()&&storyNow().enemy==30;}
    int storyDifficulty()const{
#if defined(IDAS3_STORY_TEST)
        if(const char* set=std::getenv("STORY_DIFF"))return std::atoi(set);
#endif
        return aiDifficulty;
    }
    void stepStoryPace(){
        if(!battle||storyWonTicks>=0||storyBunta())return;
        if(storyOvertaken){originalSession.setRivalPace(1.1f);return;} // He got by and drives on.
        const auto& now=storyNow();const float base=storyPaceShare(),gap=storyGap();
        const float goal=now.finish?float(now.finish):float(originalRace.rules().goalIndex),done=(float(originalRace.state().progress.index)-float(now.from))/std::max(1.f,goal-float(now.from));
        // Passed, and the player still has to pull away: he only starts to fight back beyond that lead.
        const bool away=(now.pass6000||now.lead)&&storyPassed;
        const float wish=away?float(now.lead)+15.f:(92.f-base*100.f)*1.4f;
        // The player may lead by up to 25 m before he pushes; between that and his own place he just holds his speed.
        const float most=std::max(wish,25.f),off=std::clamp(gap<wish?gap-wish:gap>most?gap-most:0.f,-120.f,120.f);
        const bool learning=done<.75f&&!away&&!(now.pass6000&&race.elapsed6000>now.pass6000/2); // With a time to get past, he stops at half of it.
        if(learning)storyLevel=std::clamp(storyLevel+off*.00008f/60.f,.5f,1.4f); // The last quarter is the player's to win or lose.
        // A long lead to open (the disc's 200 m) needs him to fall back faster than a short one.
        float push=away?std::max(0.f,off)*.003f-(now.lead>100?.10f:.04f):off*(learning?.003f:.0015f);
        if(away&&!now.pass6000&&now.lead<=150){ // Toru (he did not keep up). He fights all the way: the lead he allows grows with the road; far below it he eases off at half the strength, so mistakes cost.
            const float allowed=25.f+(float(now.lead)-10.f)*std::clamp(done/.8f,0.f,1.f),least=allowed-40.f,miss=std::clamp(gap>allowed?gap-allowed:gap<least?(gap-least)*.5f:0.f,-60.f,60.f);
            if(done<.75f)storyLevel=std::clamp(storyLevel+miss*.00016f/60.f,.5f,1.4f);
            push=std::max(-.12f,miss*.003f-.045f);
        }
        if(now.fadeAt){ // Daiki (way too easy to pass). He wants to be 8 m in front and, once passed, comes straight back. He never runs away either: his tyres go too,
            // so over the last four tenths he learns nothing more, has less to answer a pass with and stays within reach.
            const bool late=done>=.6f;const float nearest=late?-4.f:-8.f,farthest=late?-9.f:-16.f;
            const float miss=std::clamp(gap>nearest?gap-nearest:gap<farthest?gap-farthest:0.f,-60.f,60.f);
            if(!late)storyLevel=std::clamp(storyLevel+miss*.0004f/60.f,.5f,1.4f);
            push=std::clamp(miss*.006f,late?-.25f:-.15f,late?.05f:.2f);
            // After test drives: still too fast at the end. Our steering fades with the tyres, so his pace does too, while he is in front.
            if(late)push-=.12f*std::clamp((done-.6f)/.25f,0.f,1.f)*std::clamp((2.f-gap)/6.f,0.f,1.f);
            // Over the last quarter he goes no faster than we do while he is in front (he shot away there and could not be caught).
            if(done>=.75f&&!storyCrash.active()&&storyWonTicks<0)originalSession.limitRivalSpeed(gap<-4?std::max(60.f,vehicle.speedKmh()*.97f):0.f);
        }
        if(now.stay||now.noPassBefore){ // He may not get by, or not be passed yet: OURS, he sits on the bumper and never slips past by speed alone.
            const bool early=now.noPassBefore&&!storyAhead,before=early&&int(originalRace.state().progress.index)<now.noPassBefore;
            const float least=before?-16.f:early?3.f:8.f,most=before?-9.f:early?14.f:14.f,miss=gap<least?gap-least:gap>most?gap-most:0.f;
            if(learning)storyLevel=std::clamp(storyLevel+(std::clamp(miss,-60.f,60.f)-off)*.00008f/60.f,.5f,1.4f);
            if(!early&&gap>20)storyLevel=std::min(1.4f,storyLevel+.0001f);
            push=std::clamp(miss,-60.f,60.f)*(early&&!before?.006f:.003f);if(!early&&gap<6)push-=(6-std::max(gap,-6.f))*.02f;if(before&&gap>-7)push+=(7+std::min(gap,8.f))*.02f;
        }
        else if(now.hold)push=std::max(push,-.05f-std::clamp((-gap-35.f)/50.f,0.f,1.f)*.2f); // He hardly waits until we are about to lose him: falling behind is how this one is lost.
        // five seconds into the rain he drives 10% slower.
        float pace=std::clamp(storyLevel+push,.45f,1.45f)*(storyRainTicks<0?.9f:1.f);
#if defined(IDAS3_STORY_TEST)
        if(const char* slower=std::getenv("STORY_HANDI"))pace*=float(std::atof(slower)); // As if we drove that much faster.
        if(const char* late=std::getenv("STORY_LATE");late&&done>=.7f)pace*=float(std::atof(late)); // As if we stepped up near the end.
#endif
        originalSession.setRivalPace(pace);
    }
    float storyPaceShare()const{
#if defined(IDAS3_STORY_TEST)
        if(const char* pace=std::getenv("STORY_PACE"))return float(std::atof(pace))*.01f;
#endif
        return float(storyNow().pace)*.01f;
    }
    void setStoryPace(){
        if(!battle)return;
        storyLevel=.85f; // The same first guess for everyone; his number is where he sits, not how fast he is.
        originalSession.limitRivalSpeed(0);originalSession.setRivalPace(storyLevel);originalSession.keepRivalClose(true);
        if(storyBunta()){originalSession.setRivalPace(1);originalSession.keepRivalClose(false);}
#if defined(IDAS3_STORY_TEST)
        if(std::getenv("STORY_OLD"))originalSession.keepRivalClose(false);
        if(const char* slow=std::getenv("STORY_SLOW"))originalSession.limitRivalSpeed(float(std::atof(slow)));
#endif
    }
    // Runs the race unseen up to the disc's starting point, then waits for 3-2-1.
    void approachStoryStart(){
        storyRolling=false;storyScene360=0;
        if(!storyRace()||!originalHandling)return;
        if(storyNow().from<=0){ // From the grid, after the arcade's own line-up of both cars.
            storyCount.reset(0);while(storyCount.remaining())storyCount.step();
            if(storyNow().finish)originalRace.setGoal(storyNow().finish);
            holdStoryGoal();
            audio.restartRaceMusic();setStoryPace();
            if(importedCourse){ // The disc has no clock in its battles; its own roads get a little more than the arcade's allowance.
                auto state=originalRace.state();state.remaining.value+=30*6000u;originalRace.restoreNumericalState(state);race.remaining6000=std::int32_t(state.remaining.value);raceFeedback.reset(race.remaining6000);
            }
            if(const auto limit=storyNow().limit6000){
                auto state=originalRace.state();state.remaining.value=limit;state.extensionCounter=6;originalRace.restoreNumericalState(state);
                race.remaining6000=std::int32_t(limit);raceFeedback.reset(race.remaining6000);
            }
            return;
        }
        const auto& now=storyNow();const bool capture=std::exchange(diagnosticCaptureOff,true);
        storyYaw=vehicle.yaw;storySteer=storyTurnRate=storyPedal=0;storyRolling=true;audio.hushed=true;
        if(battle){originalSession.setRivalPace(1);originalSession.keepRivalClose(false);} // His own pace begins at GO, so he starts as far ahead as on the disc.
#if defined(IDAS3_STORY_TEST)
        const auto began=std::chrono::steady_clock::now();
#endif
        // In one go behind the loading picture; far above the longest run-up (108 s).
        for(int tick=0;tick<60*240&&race.phase!=RacePhase::Finished&&race.progress<float(now.from);++tick){
            // The disc's clock starts at GO: the run-up costs nothing, extensions still count.
            const auto before=originalRace.state().remaining.value;simulate(storyApproachDriver());
            if(auto now=originalRace.state();race.phase==RacePhase::Running&&now.remaining.value<before){now.remaining.value=before;originalRace.restoreNumericalState(now);}
#if defined(IDAS3_STORY_TEST)
            if(std::getenv("STORY_TRACE")&&tick%180==0)std::cout<<"   run-up "<<tick/60<<" s point "<<race.progress<<" kmh "<<vehicle.speedKmh()<<" "<<" gap "<<storyGap()<<" thr "<<vehicle.throttle<<" brk "<<vehicle.brake<<" wall "<<vehicle.wallContact<<" gear "<<vehicle.gear<<std::endl;
#endif
        }
        const bool there=race.phase==RacePhase::Running&&race.progress>=float(now.from);
        // Every try, restarts too, begins with both cars on camera and the song from its first note.
        storyScene360=storySceneFrames;audio.restartRaceMusic();
        audio.hushed=false;diagnosticCaptureOff=capture;
        if(!there)throw std::runtime_error("The story car did not reach its start");
        auto state=originalRace.state();storyKept=std::bit_cast<std::int32_t>(state.remaining.value);
        state.elapsed.value=0;state.previousSampleTime=0;state.times={};
        // A stage with a time to beat shows that time, with no arcade extensions.
        if(importedCourse){state.remaining.value+=30*6000u;storyKept=std::bit_cast<std::int32_t>(state.remaining.value);} // As from the grid.
        if(const auto limit=now.limit6000?now.limit6000:now.pass6000){state.remaining.value=limit;state.extensionCounter=6;storyKept=std::int32_t(limit);}
        originalRace.restoreNumericalState(state);
        if(now.finish)originalRace.setGoal(now.finish);
        holdStoryGoal();
        race.ticks=0;race.elapsed6000=0;race.remaining6000=storyKept;race.sectionTimes6000={};race.splits={};raceFeedback.reset(race.remaining6000);
        arcadeEffects.reset();arcadeSkidMarks.reset();drivingEffects.reset();roadsideDust.reset();carSmoke.reset(wet?1u:0u,courseIndex==8);skids.clear();
        previous=vehicle;previousPitch=bodyPitch;previousRoll=bodyRoll;previousWheelPose=wheelPose;
        previousRival=rivalVehicle;previousRivalPitch=rivalPitch;previousRivalRoll=rivalRoll;previousRivalWheels=rivalWheels;previousRivalBodyWorld=rivalBodyWorld;
        results.bestTimes6000={}; // Part of a course has no record to chase.
        originalRaceOwnerFrame=1; // The gauges slide in as at any start.
        storyCount.reset(battle?0u:2u);
#if defined(IDAS3_STORY_TEST)
        std::cout<<"  start: point "<<originalRace.state().progress.index<<" kmh "<<vehicle.speedKmh()<<" gap "<<storyGap()<<" clock "<<storyKept/6000.<<" gear "<<vehicle.gear<<" at "<<vehicle.position.x<<' '<<vehicle.position.z<<" song "<<audio.musicName()<<" night "<<night<<" wall "<<vehicle.wallContact<<" took "<<std::chrono::duration<double>(std::chrono::steady_clock::now()-began).count()<<" s"<<std::endl;
#endif
    }
    // 3-2-1 over the moving car; the clock stands until GO.
    void stepStoryCount(){
        if(!storyCount.remaining())return;
        if(storyScene360>0){
            holdStoryClock();
            if(--storyScene360==0)originalRaceOwnerFrame=1;
            return;
        }
        const auto frame=storyCount.step();
        race.originalStartDigit=frame.countdownDigit;race.originalStartElapsed=240-frame.countdownRemaining;
        if(frame.cue2)audio.playRaceCue(4,2);
        if(frame.cue3)audio.playRaceCue(4,3);
        if(frame.go){storyRolling=false;setStoryPace();}
        if(storyRolling||frame.go)holdStoryClock();
    }
    void holdStoryClock(){
        auto state=originalRace.state();state.elapsed.value=0;state.previousSampleTime=0;state.remaining.value=std::uint32_t(storyKept);
        originalRace.restoreNumericalState(state);race.ticks=0;race.elapsed6000=0;race.remaining6000=storyKept;raceFeedback.reset(storyKept);
    }
#include "story_crash.inl"
    // The disc ends some races on the way (0019b560): past a certain corner with this much of a lead the rival
    // is beaten there and then. And stage 5 ends when the meter is full.
    void stepStoryEarlyWin(){
        const auto& now=storyNow();
        if(now.hold){ // The disc's rule 4: hang on to him until the engine gives up.
            if(storyBlow>=0){if(++storyBlow==270)originalRace.setGoal(originalRace.state().progress.index);return;}
            if(storyLeft)return;
            if(storyGap()<-float(now.hold)){storyLeft=true;return;}
            if(!now.blow||int(originalRace.state().progress.index)<=now.blow)return;
            storyBlow=0;audio.stopStoryLine();storySaid=-1;storyWonTicks=0;storyWonTime=race.elapsed6000;storyYaw=vehicle.yaw;storySteer=0;audio.playRaceCue(2,2);audio.playRaceCue(2,4);
            auto state=originalRace.state();state.remaining.value=std::max(state.remaining.value,99u*6000u);originalRace.restoreNumericalState(state);
            return;
        }
        if(now.rule==StoryStage::Rule::Thrill){storyThrill.step(now,vehicle.speedKmh(),vehicle.slip<0?-vehicle.slip:vehicle.slip,vehicle.wallContact);if(!now.joy)audio.storyAlarm(storyThrill.rising()&&storyWonTicks<0);}
        if(storyWonTicks<0){
            const int place=int(originalRace.state().progress.index);
#if defined(IDAS3_STORY_TEST)
            if(const char* early=std::getenv("STORY_EARLY"))frontend.story.stages[std::size_t(storyStage)].earlyFrom=std::atoi(early);
#endif
            const bool beaten=now.earlyLead>0&&place>now.earlyFrom&&(!now.earlyTo||place<now.earlyTo)&&storyGap()>now.earlyLead;
            const bool full=storyThrill.level()>=100&&(!now.joy||storyGap()>0);
            if((!beaten&&!full)||race.elapsed6000==0)return;
            storyWonTicks=0;storyWonTime=race.elapsed6000;storyRivalLimit=storyRivalSpeed()*3.6f;
            auto state=originalRace.state();state.remaining.value=std::max(state.remaining.value,99u*6000u);originalRace.restoreNumericalState(state);
        }
        if(storyMayCrash()&&!storyCrash.active()){
            // He pushes on behind the player through his last words. Should they be missing, or the goal be near, he goes at once.
            const int place=int(originalRace.state().progress.index);
            originalSession.limitRivalSpeed(storyGap()<9?std::max(30.f,vehicle.speedKmh()*.97f):0.f);
            if(!audio.storyLinePlaying())++storyWonTicks;
            if(storyShouting()||storyWonTicks>=140||place>storyLastPlace){storyRivalLimit=storyRivalSpeed()*3.6f;beginStoryCrash();}
            return;
        }
        if(battle){storyRivalLimit=std::max(4.f,storyRivalLimit*(storyCrash.active()?.95f:.985f));originalSession.limitRivalSpeed(storyRivalLimit);} // He is off the road or out of tyres.
        if(storyCrash.active()){if(!storyCrash.showing())originalRace.setGoal(originalRace.state().progress.index);return;}
        if(!audio.storyLinePlaying())++storyWonTicks;
        if(storyWonTicks==150)originalRace.setGoal(originalRace.state().progress.index);
    }
    // Disc rule 6/3: get past in time, then open the gap; that ends the race.
    void stepStoryBattle(){
        const auto& now=storyNow();if(!now.pass6000&&!now.lead)return;
        const float gap=storyGap();
        if(!now.pass6000)storyPassed=race.elapsed6000>10*6000&&gap>(storyPassed?-20.f:10.f); // No time to get past, only the lead to open; he can take the front back.
        else if(!storyPassed&&gap>0&&race.elapsed6000<=now.pass6000){
            storyPassed=true; // The time to beat is beaten; the road ahead has none.
            auto state=originalRace.state();state.remaining.value=std::max(state.remaining.value,99u*6000u);originalRace.restoreNumericalState(state);
        }
        if(storyPassed&&!storyLed&&gap>=float(now.lead)){storyLed=true;originalRace.setGoal(originalRace.state().progress.index);}
    }
    // Before the last of several runs nobody wins or loses: that run ends at this point, just before the arcade's own finish.
    void holdStoryGoal(){storyRoundGoal=storyMoreRounds()?int(originalRace.rules().goalIndex)-4:0;
#if defined(IDAS3_STORY_TEST)
        if(const char* brief=std::getenv("STORY_SHORT");brief&&passRun()){const int at=int(originalRace.state().progress.index)+std::atoi(brief);if(storyMoreRounds())storyRoundGoal=at;else originalRace.setGoal(at);}
#endif
    }
    // Rain, tyres and lamps, and the disc's rules about who may be in front (types 2 and 13).
    void stepStoryRules(){
        const auto& now=storyNow();const int place=int(originalRace.state().progress.index);const float gap=storyGap();
        if(now.delay&&race.ticks<=now.delay)originalSession.limitRivalSpeed(race.ticks<now.delay?.01f:0.f);
#if defined(IDAS3_STORY_TEST)
        if(const char* at=std::getenv("STORY_RAINAT");at&&storyDry&&place>=std::atoi(at)){storyDry=false;storyRainTicks=300;originalSession.setWetRoad(true);wetWeather.reset();}
#endif
        if(storyDry&&place>=now.rainAt){storyDry=false;storyRainTicks=300;originalSession.setWetRoad(true);wetWeather.reset();}
        // The disc wears them only after 105 s and above 100 km/h, in 29 s: a quick race never saw the meter move.
        // OURS: they wear from the start, evenly, and are gone when the disc's would be.
        if(now.fadeAt&&vehicle.speedKmh()>=40)storyTyres=std::max(0.f,storyTyres-1.f/(float(now.fadeAt+29)*60.f));
        if(now.dark){
            const bool dark=gap>-20&&gap<3&&gap!=0;
            if(dark!=storyDarkened){
                storyDarkened=dark;const auto& actor=presentedSession().actor();
                playerProjectedHeadlight.request(!dark,presentedSession().collision(),playerBody.query(),{actor.f(0),actor.f(4),actor.f(8)});composeRaceCarLights();
            }
        }
        // OURS: on the bumper he can go no faster than we do, for twelve seconds in all; a gap of ten metres gives them back,
        // and all the while he learns that he need not drive so hard.
        // So he does not simply drive past, but whoever stays slow, or nearly stops, still loses the place.
        const bool guard=!storyOvertaken&&(now.stay||(storyAhead&&now.noPassBefore));if(storyOvertaken)originalSession.limitRivalSpeed(0);
        if(guard&&race.ticks>now.delay){
            if(gap<6){storyPress=std::min(12.f,storyPress+1/60.f);storyLevel=std::max(.5f,storyLevel-.00035f);}else if(gap>10)storyPress=std::max(0.f,storyPress-1/60.f);
            const bool held=gap<9&&gap>0&&storyPress<12; // Once his nose is in front nothing holds him back: he gets away, or we take the place back.
            originalSession.limitRivalSpeed(held?std::max(12.f,std::abs(vehicle.speed)+(gap-6)*.7f)*3.6f:0.f);
        }
#if defined(IDAS3_STORY_TEST)
        if(now.stay&&std::getenv("STORY_LOST")){static float least=0;static int front=0;static bool told=false;least=std::min(least,gap);front+=gap<-1;if(!told&&(gap<-4||race.ticks%600==0)){told=gap<-4;std::cout<<"  stay "<<race.ticks<<" place "<<place<<" gap "<<gap<<" least "<<least<<" steps in front "<<front<<(told?" LOST":"")<<std::endl;}}
#endif
        if(now.stay&&gap<-float(now.stay)*.1f)storyOvertaken=true;
        if(storyRainTicks>0&&--storyRainTicks==0)storyRainTicks=-1; // -1: the rain has been falling for five seconds.
        if(now.noPassBefore){
            if(gap<-4.3f)storyTrailed=true;
            if(place<now.noPassBefore&&gap>4.3f&&(storyTrailed||place>200))storyTooSoon=true; // Off the grid either may be in front for a moment.
            if(place>=now.noPassBefore&&gap>4.3f)storyAhead=true;
            if(storyAhead&&gap<-4.3f)storyOvertaken=true;
        }
    }
    // One run is done and another follows: a moment to breathe, then the next grid.
    bool stepStoryRound(){
        if(storyRoundTicks<0){
            if(!storyRoundGoal||storyFailTicks>=0||int(originalRace.state().progress.index)<storyRoundGoal)return false;
            if(storyNow().win&&storyGap()<=0){storyOvertaken=true;return false;}
            storyRoundTicks=0;storyWonTime=race.elapsed6000;storyYaw=vehicle.yaw;storySteer=0;audio.stopStoryLine();storySaid=-1;
        }
        if(++storyRoundTicks>=110)storyRaceDone=true;
        return true;
    }
    bool nextStoryRound(){
        if(passRun()){storyWonTime+=passCarry;passTimes[storyRound]=storyWonTime;passCarry=passLive=0;}
        storyRoundsTime+=storyWonTime;++storyRound;const auto& now=storyNow();
        if(passRun()){frontend.course=courseIndex=now.course;frontend.battleProfile.setu(4,unsigned(courseIndex));}
        frontend.reverse=reverse=!now.downhill;frontend.battleProfile.setu(12,unsigned(!now.downhill));
        storyRaceDone=false;storyRoundTicks=-1;menu=true;
        return enterRaceAfterPrompt();
    }
    // From start(): a new run, also after a restart from the pause menu.
    void resetStoryRace(){storyWrong=0;storyRolling=storyPassed=storyLed=storyLeft=storyAhead=storyOvertaken=storyTooSoon=storyDry=storyDarkened=storyTrailed=false;storyPress=0;storyTach=storyTachBefore=800;storyTachPhase=0;storyTyres=1;storyRoundGoal=0;storyRoundTicks=-1;storyRainTicks=0;storyBlow=-1;if(!storyRace())return;beginPassTry();
        if(originalSession.ready()){storyDry=storyNow().rainAt>0;if(storyDry)originalSession.setWetRoad(false);}
        storyCup.reset();storyThrill.reset();storyLock=1;storyWonTicks=-1;storyWonTime=0;storyCrash={};audio.storyAlarm(false);storyFailTicks=-1;storyRaceDone=false;storyHudKey.clear();storyTalk.reset(storyNow().lines);storySaid=-1;audio.stopStoryLine();}
    StoryWords storyFailure()const{
        const auto& now=storyNow();
        if(storyWonTicks>=0)return {};
#if defined(IDAS3_STORY_TEST)
        if(std::getenv("STORY_EASY")&&race.phase==RacePhase::Finished)return {};
#endif
        if(now.rule==StoryStage::Rule::Water&&storyCup.level()<=0)return {"You spilled the water.","水がこぼれた。"};
        if(storyLeft)return {"You were left behind.","置き去りにされた。"};
        if(storyTooSoon)return {"You passed him before the rain.","雨が降る前に抜いてしまった。"};
        if(storyOvertaken)return {"He got past you.","抜かれてしまった。"};
        if(now.pass6000&&!storyPassed&&(race.timeUp||race.elapsed6000>now.pass6000))return {"You did not get past in time.","時間切れ。"};
        if(now.lead&&!storyLed&&race.phase==RacePhase::Finished)return {"You did not pull away.","引き離せなかった。"};
        if(now.joy&&race.phase==RacePhase::Finished&&!race.timeUp){if(storyThrill.level()<100)return {"Natsuki's meter was not full.","夏希メーターが足りなかった。"};return {"You lost.","負けてしまった。"};}
        if(now.rule==StoryStage::Rule::Thrill&&race.phase==RacePhase::Finished&&!race.timeUp)return {"Iketani did not faint.","池谷は失神しなかった。"};
        if(race.timeUp||(now.limit6000&&race.elapsed6000>now.limit6000))return {"Out of time.","時間切れ。"};
        if(now.rule==StoryStage::Rule::Battle&&now.win&&race.phase==RacePhase::Finished&&battleResult!=original::OriginalLegendResult::Win)return {"You lost.","負けてしまった。"};
        return {};
    }
    // The disc has no clock in any battle; ours use the arcade's. But Wataru calls his "a deathmatch with no time limit".
    bool storyNoLimit()const{return storyRace()&&storyStage==15;}
    void stopStoryLimit(){
        if(!storyNoLimit())return;
        auto state=originalRace.state();state.remaining.value=99*6000u;state.extensionCounter=6;originalRace.restoreNumericalState(state);
        race.remaining6000=99*6000;raceFeedback.reset(race.remaining6000);
    }
    // After every driving step.
    void stepStoryRace(){
        if(!storyRace()||race.phase!=RacePhase::Running||audio.hushed){if(storyRace())audio.storyAlarm(false);return;}
#if defined(IDAS3_STORY_TEST)
        if(storyRolling&&std::getenv("STORY_ROLL")){
            const auto here=projectRacePosition(vehicle.position);const auto apart=vehicle.position-here.sample.center;
            std::cout<<"  roll "<<storyScene360+storyCount.remaining()<<" song "<<audio.legendStreamStatistics().frame/44100.<<" kmh "<<vehicle.speedKmh()<<" off "<<apart.x*here.sample.tangent.z-apart.z*here.sample.tangent.x<<" width "<<here.sample.width<<" wall "<<int(vehicle.wallContact)<<" gap "<<storyGap()<<" his "<<storyRivalSpeed()*3.6f<<" turn "<<wrapAngle(vehicle.yaw-previous.yaw)*60<<" point "<<originalRace.state().progress.index<<" steer "<<vehicle.steering<<" thr "<<vehicle.throttle<<" brk "<<vehicle.brake<<'\n';
        }
#endif
        if(passRun()&&storyRoundTicks<0)passLive=race.elapsed6000;
        stepStoryCount();if(storyRolling)return;
        if(stepStoryRound())return;
        stopStoryLimit();
        stepStoryBattle();stepStoryPace();stepStoryEarlyWin();stepStoryRules();
#if defined(IDAS3_STORY_TEST)
        if(std::getenv("STORY_WALL")){
            const auto here=projectRacePosition(vehicle.position);const auto& road=here.sample;const float along=std::atan2(road.tangent.x,road.tangent.z),off=dot(vehicle.position-road.center,right(along));
            if(vehicle.wallContact)std::cout<<"  touch wall "<<storyWall(road.center,right(along)*(off<0?-1.f:1.f),road.width*.5f)<<" place "<<originalRace.state().progress.index<<" off "<<off<<" half "<<road.width*.5f<<" turn "<<wrapAngle(vehicle.yaw-along)*180/pi<<" kmh "<<vehicle.speedKmh()<<std::endl;
        }
        if(std::getenv("STORY_TILT")&&battle&&!storyCrash.active()&&race.ticks%30==0){
            const auto y=[&](Vec3 at){return storyRoadHeight(rivalVehicle.position+at,rivalVehicle.position.y);};const Vec3 f=forward(rivalVehicle.yaw)*1.25f,r=right(rivalVehicle.yaw)*.72f;
            std::cout<<"  tilt "<<std::atan2(y(r)-y(r*-1.f),1.44f)<<" roll "<<rivalRoll<<" slope "<<std::atan2(y(f)-y(f*-1.f),2.5f)<<" pitch "<<rivalPitch<<std::endl;
        }
#endif
        {
            StoryRaceTalk::Race now;now.section=race.sector;now.place=int(originalRace.state().progress.index);now.gap=battle?storyGap():0;now.kmh=vehicle.speedKmh();now.wall=vehicle.wallContact;now.won=storyWonTicks>=0;
            now.meter=storyThrill.level();if(storyNow().rule==StoryStage::Rule::Thrill&&!storyNow().joy)now.fast=100;
            const bool quiet=storyNow().blow>0&&now.place>storyNow().blow-25; // Nobody talks into the scene of the engine.
            storyFaceHold=audio.storyLinePlaying()?120:std::max(0,storyFaceHold-1); // The disc leaves a face up for two seconds after its line (0016d5c0).
            const int line=quiet?-1:storyTalk.step(storyNow().lines,now,audio.storyLinePlaying());
            if(line>=0){storySaid=storyNow().lines[std::size_t(line)].clip;storyFace=storyNow().lines[std::size_t(line)].face;audio.playStoryLine(storySaid);
#if defined(IDAS3_STORY_TEST)
                std::cout<<"  said "<<race.elapsed6000/6000.<<" event "<<storyNow().lines[std::size_t(line)].event<<" gap "<<now.gap<<" kmh "<<now.kmh<<" place "<<now.place<<" section "<<now.section<<" "<<storyNow().clips[std::size_t(storySaid)].words<<std::endl;
#endif
            }
        }
#if defined(IDAS3_STORY_TEST)
        storyTestLine();
#endif
#if defined(IDAS3_STORY_TEST)
        if(std::getenv("STORY_EASY")&&storyStage<passStage)frontend.story.stages[std::size_t(storyStage)].limit6000=0;
        else
#endif
        if(race.phase==RacePhase::Running)stepStoryWrongWay();else storyWrong=0;
        if(storyNow().rule==StoryStage::Rule::Water)storyCup.step(vehicle.speedKmh(),vehicle.wallContact);
        // Nothing left to win: show why for two seconds, then stop the run.
        if(storyFailTicks>=0||!storyFailure()[0].empty())if(++storyFailTicks>=135)storyRaceDone=true;
    }
    void endStoryRace(){
        if(!storyBorrowed)return;
        const auto kept=*storyBorrowed;storyBorrowed.reset();
        audio.loadStoryLines({});audio.loadStoryAlarm({});dropStoryFaces();storySaid=-1;storyWonTicks=-1;storyBlow=-1;storyCrash={};
        storyRolling=false;loadedCar=-1; // Dress the driver's own car again.
        validationMode=kept.validation;frontend.battleProfile=kept.profile;battleProfile=kept.battle;
        frontend.car=kept.car;frontend.make=kept.make;frontend.course=kept.course;loadedProfileCar=kept.loadedCar;frontend.gameMode=kept.mode;
        frontend.automatic=automatic=kept.automatic;frontend.reverse=reverse=kept.reverse;frontend.wet=wet=kept.wet;frontend.night=night=kept.night;
        courseIndex=Frontend::isImportedCourse(kept.course)?3:kept.course;
        battle=bunta=battleProgressApplied=resultsReady=rivalVisible=storyRaceDone=false;hostRetireWaitForStop=false;
        battleResult=original::OriginalLegendResult::NotLegend;pendingResultSetup.reset();resultVisit={};offlineFinish={};offlineFinishParentStep=0;
        race.phase=RacePhase::Countdown;finishedSaved=true;storyFailTicks=-1;
        audio.resetRaceEffects();audio.useDevelopmentEngine();if(originalSession.ready())originalSession.setEngineOutput({});
    }
    bool finishStoryRace(){
        if(storyRoundTicks>=0&&storyMoreRounds())return nextStoryRound();
        const auto failure=storyFailure();const int stage=storyStage;const bool passes=passRun();
        StoryOutcome outcome;outcome.failure=failure;outcome.won=failure[0].empty();outcome.battle=battle;outcome.water=storyNow().rule==StoryStage::Rule::Water;outcome.thrill=storyNow().rule==StoryStage::Rule::Thrill;outcome.joy=storyNow().joy;const bool blown=storyBlown();
        outcome.cup=outcome.thrill?storyThrill.level():storyCup.level();outcome.gap=storyGap();outcome.ticks6000=storyRoundsTime+race.elapsed6000;outcome.sections=race.sectionTimes6000;
        if(passes){passTimes[storyRound]=passCarry+race.elapsed6000;outcome.ticks6000+=passCarry;outcome.sections=passTimes;if(!outcome.won)passLive=race.elapsed6000;}
        if(outcome.won)outcome.rank=storyRank(storyNow(),outcome.cup,float(outcome.ticks6000)/6000.f);
        if(storyWonTicks>=0){ // The clock stopped there; and beating him early is the disc's S (0019b3e0).
            outcome.ticks6000=storyWonTime;outcome.rank=outcome.thrill||blown?storyRank(storyNow(),0,float(storyWonTime)/6000.f):4;
        }
        returnToCourseSelection(); // Gives everything back and opens the Story page.
        if(passes)finishPassRun(outcome);else{storyRetry=failure[0].empty()?-1:stage;frontend.storyNote=failure;}
        if(!passes&&failure[0].empty()){
            frontend.storyCleared|=1u<<stage;
            auto& best=frontend.storyRanks[std::size_t(stage)];best=std::uint8_t(std::max<int>(best,outcome.rank));
            if(!saveStoryProgress(saveSlots.profileDirectory(unsigned(activeSaveSlot)),{frontend.storyCleared,frontend.storyRanks}))
                frontend.storyNote={"Your story progress could not be saved.","ストーリーの記録をセーブできませんでした。"};
            const bool last=stage+1>=int(frontend.story.stages.size());
            if(!last)frontend.storyChosen=stage+1;
            else if(frontend.storyNote[0].empty())frontend.storyNote={"Chapter clear!","この章をクリア！"};
        }
        frontend.endSelectionMusic();for(const auto& command:frontend.takeSelectionMusicCommands())audio.selection(command);
        storyOutcome=outcome;storyStep=StoryStep::Result;storyVisitActive=true;storyClock.reset();loadStoryAfterRace();storyBackdropFrame=0;
        {unsigned song=storyResultSong;
#if defined(IDAS3_STORY_TEST)
            if(std::getenv("STORY_SONG"))song=unsigned(std::atoi(std::getenv("STORY_SONG")));
#endif
            audio.beginOriginalMusicCue(song);}
        return renderStoryResult(0);
    }
    // The water meter and the goal, on their own layer over the race. The cup
    // itself is the arcade's own, in the navigation window (see beginStoryRace).
    // The rival's window on the disc: whoever is talking, on either side; otherwise the rival, calm. Natsuki has it
    // while the rival is silent, with the face her meter gives her; Iketani, who has no rival, sits at the left.
    const NativeImage* storyOpponentFace(){
        if(!storyRace()||!storyFaces.size())return nullptr;
        const auto& theirs=storyNow().opponentFaces;if(theirs.empty())return nullptr;
        const bool says=race.phase!=RacePhase::Finished&&(audio.storyLinePlaying()||(storyFaceHold>0&&!storyNow().joy))&&storySaid>=0&&std::uint32_t(storyFace)<storyFaces.size()&&(storyNow().rule!=StoryStage::Rule::Thrill||theirs.find(char('0'+storyFace))!=std::string::npos);
        if(storyNow().joy&&race.phase!=RacePhase::Finished&&(!says||theirs.find(char('0'+storyFace))==std::string::npos))
            return &storyFaces.at(std::min<std::uint32_t>(std::uint32_t(audio.storyLinePlaying()&&storySaid>=0?storyFace:storyThrill.face(true)),std::uint32_t(storyFaces.size())-1));
        auto index=std::uint32_t(says?storyFace:theirs.front()-'0');if(!index&&storyNow().lateFace&&race.sector>=2)index=std::uint32_t(storyNow().lateFace);
        return index<storyFaces.size()?&storyFaces.at(index):nullptr;
    }
    // The disc's own race display. Four Passes is not one of its races and keeps the arcade's.
    bool storyDiscHud()const{return storyRace()&&!passRun()&&frontend.storyRaceHud().ready();}
    int storyWrong=0; // Frames of facing, and not moving, against the road (0016b380).
    void stepStoryWrongWay(){
        auto road=projectRacePosition(vehicle.position).sample.tangent;
#if defined(IDAS3_STORY_TEST)
        if(std::getenv("STORY_WRONG"))road=road*-1.f;if(std::getenv("STORY_MAPCUP"))hud.setMapDisplay(1);
#endif
       const Vec3 facing{std::sin(vehicle.yaw),0,std::cos(vehicle.yaw)};
        storyWrong=dot(facing,road)<0&&(length(vehicle.velocity)<.01f||dot(vehicle.velocity,road)<0)?storyWrong+1:0;
    }
    StoryHudState storyHudState(){
        // Whose name each window carries (RACEWORDS_STxx.BIN, byte 8 of a line); +32: on our side, the lamp is green.
        static constexpr signed char names[31][7]={{33,33},{33,33},{10,10},{10,10,33},{45,45,45,45},{12,12,45,45},{3,3},{2,2,33,33,2},{11,11,33},{6,6,6,6},{8,8,32},
            {19,19,33},{56,56,56,56,56,57},{20,20,33},{46,46},{14,14,33},{20,20,33},{21,21,33},{56},{3,3,42},{3,3,42},{19,19,42},{20,20,43,43},{14,14,42},{15,15},
            {23,23,42},{16,16,33},{16,16,33,33},{18,18,42,42},{17,17,33,33},{26,33,33}};
        StoryHudState out;const auto& now=storyNow();
        out.battle=battle;out.advantage=storyGap();out.laps=frontend.course==0||frontend.course==1; // The short circuits.
        out.cleared=race.phase==RacePhase::Finished&&!battle&&finishBannerTicks>=finishBannerSwap;out.failed=storyFailTicks>=0&&race.phase!=RacePhase::Finished;
        out.wrong=race.phase==RacePhase::Running&&storyWrong>60&&storyWrong%60>=15;
        out.blown=storyBlown();out.retired=battle&&storyWonTicks>=0&&!out.blown&&now.earlyLead>0;
        if(race.phase==RacePhase::Finished)return out;
        out.cup=now.rule==StoryStage::Rule::Water&&!(storySaid>=0&&(audio.storyLinePlaying()||storyFaceHold>0));
        if(!storyFaces.size())return out;
        const bool speaking=storySaid>=0&&(audio.storyLinePlaying()||storyFaceHold>0)&&std::uint32_t(storyFace)<storyFaces.size();
        int face=storyFace;
        if(!speaking){
            face=now.opponentFaces.empty()?0:now.opponentFaces.front()-'0';
            if(now.rule==StoryStage::Rule::Thrill&&(now.joy||now.opponentFaces.empty()))face=storyThrill.face(now.joy); // Her, or his, mood by the meter.
            else if(!face&&now.lateFace&&race.sector>=2)face=now.lateFace;
        }
        if(std::uint32_t(face)>=storyFaces.size())face=0;
        out.face=&storyFaces.at(std::uint32_t(face));
        if(storyStage>=0&&storyStage<31&&face<7){const int name=names[storyStage][face];out.name=name&31;out.mine=(name&32)!=0;}
        return out;
    }
    const std::uint32_t* paintStoryHud(){
        const auto& now=storyNow();const bool water=now.rule==StoryStage::Rule::Water,thrill=now.rule==StoryStage::Rule::Thrill;const bool japanese=frontend.storyJapanese();
        const int width=std::clamp(int((water?storyCup.shown():thrill?storyThrill.shown():(now.fadeAt?storyTyres:storyLock)*100)*2.56f+.5f),0,256),pulse=water?int(storyCup.pulse()*16.f):0;
        const unsigned meter=race.phase==RacePhase::Finished?0:water?StoryMeterFrame:now.joy?StoryJoyFrame:thrill?StoryThrillFrame:now.taped||now.fadeAt?StoryTapeFrame:0;
        const bool over=race.phase==RacePhase::Finished; // FINISH and YOU WIN stand alone, as in the arcade.
        const bool talking=!over&&audio.storyLinePlaying()&&storySaid>=0;
        // Only a passenger's window, which belongs to the meter. The rival's is under OPPONENT (storyOpponentFace); nobody else pops up.
        const bool passenger=talking&&storyWonTicks<0&&now.opponentFaces.find(char('0'+storyFace))==std::string::npos;
        const int face=over||!storyFaces.size()||!thrill||now.joy||storyDiscHud()?-1:passenger?storyFace:storyThrill.face();
        const bool goal=race.phase==RacePhase::Countdown||(race.phase==RacePhase::Running&&race.ticks<240);
        // Passing the GT-R before the rain loses at once, and the rain only comes near the end: say so once, as the race starts.
        const int rain=race.phase!=RacePhase::Running||storyFailTicks>=0||!now.rainAt||goal?0:storyRainTicks>0?2:storyDry&&race.ticks<540?1:0;
        const std::vector<int> key{rain,int(water),width,pulse,int(goal),int(storyFailTicks>=0),int(japanese),talking?storySaid:-1,face,int(over),storyRoundTicks>=0?int(storyRound)+1:0};
        if(key==storyHudKey&&!storyHud.empty())return storyHud.data();
        storyHudKey=key;storyHud.assign(640*480,0);unityUiClear(storyHud.data(),640,480);
        const auto& font=frontend.storyFont();
        const auto middle=[&](std::string text,float y,float size,std::uint32_t color){std::erase(text,'*');size=std::min(size,size*300/std::max(1.f,font.width(text,size)));font.paint(storyHud,640,480,text,320-font.width(text,size)*.5f,y,size,color,0xff000000u,1.5f);};
        if(face>=0&&std::uint32_t(face)<storyFaces.size()){const auto& image=storyFaces.at(std::uint32_t(face));compositeImage(storyHud,640,480,image,14,228,float(image.width),float(image.height));}
        if(meter){
            const auto& art=frontend.storyArt();constexpr float x=192,y=104;
            const auto piece=[&](unsigned index){const auto& image=art.at(index);compositeImage(storyHud,640,480,image,x,y,float(image.width),float(image.height));};
            piece(now.fadeAt?StoryGripFrame:meter);
            if(width){ // The bar is cut, not squeezed: its blue belongs to the place.
                const auto& full=art.at(meter+1);unityUiForgetTexture(storyBar);
                storyBar.width=unsigned(width);storyBar.height=full.height;storyBar.argb.resize(std::size_t(width)*full.height);
                const int shift=pulse*8;
                for(unsigned row=0;row<full.height;++row)for(int column=0;column<width;++column){
                    const auto p=full.argb[std::size_t(row)*full.width+unsigned(column)];
                    const auto scaled=[&](unsigned at,int times){return std::uint32_t(std::clamp(int(p>>at&255u)*times/128,0,255))<<at;};
                    storyBar.argb[std::size_t(row)*unsigned(width)+unsigned(column)]=(p&0xff000000u)|scaled(16,128+shift)|scaled(8,128-shift)|scaled(0,128-shift);
                }
                compositeImage(storyHud,640,480,storyBar,x,y,float(width),float(storyBar.height));
            }
            piece(meter+2);
        }
        if(storyFailTicks>=0){auto why=storyFailure()[japanese?1:0];why=why.substr(0,why.find(japanese?"。":"."));middle(why,274,26,0xffff5a30u);}
        else if(storyRoundTicks>=0)middle(japanese?std::to_string(storyRound+1)+"本目 クリア":(now.ownCar?"PASS ":"RUN ")+std::to_string(storyRound+1)+" CLEAR",146,26,0xffffd600u);
        else if(goal)middle(now.goal[japanese?1:0],146,19,0xffffffffu);
        else if(rain)middle(rain==2?japanese?"雨だ！ 今だ、抜け！":"It's raining! Pass him now!":japanese?"雨が降るまで抜くな。":"Stay behind until it rains.",146,19,rain==2?0xffffd600u:0xffffffffu);
        if(now.ownCar&&storyFailTicks<0){ // The time of the passes already driven.
            const auto sum=storyRoundsTime+passCarry+(storyRoundTicks>=0?storyWonTime:0);char text[40];
            if(sum&&(goal||storyRoundTicks>=0)){std::snprintf(text,sizeof text,"%s %u'%02u\"%03u",japanese?"合計":"TOTAL",sum/360000,sum/6000%60,sum/6%1000);middle(text,storyRoundTicks>=0?178.f:170.f,17,0xffffd600u);}
        }
        if(!japanese&&talking&&std::size_t(storySaid)<now.clips.size()){
            const std::string_view words=now.clips[std::size_t(storySaid)].words;const auto cut=words.find('|');
            if(cut==std::string_view::npos)middle(std::string(words),400,17,0xffffffffu);
            else{middle(std::string(words.substr(0,cut)),380,17,0xffffffffu);middle(std::string(words.substr(cut+1)),401,17,0xffffffffu);}
        }
        return storyHud.data();
    }
#if defined(IDAS3_STORY_TEST)
    // Private measuring build only (Tools/special-stage/build-test.cmd): drives the story races by itself.
    DriverInput storyTestDriver(){
        if(std::getenv("STORY_CALM"))return storyApproachDriver(); // Middle of the road, corners at grip 6.
        static const float grip=std::getenv("STORY_GRIP")?float(std::atof(std::getenv("STORY_GRIP"))):7.f;
        const auto here=projectRacePosition(vehicle.position);const float v=std::max(0.f,vehicle.speed);
        const auto aim=[&](float look){const auto d=sampleRaceDistance(here.sample.distance+look).center-vehicle.position;return wrapAngle(std::atan2(d.x,d.z)-vehicle.yaw);};
        const float look=std::max(9.f,v*.55f);DriverInput d;d.automatic=automatic;
        static float steer=0;const float demand=std::clamp(std::atan2(2*config.wheelbase*std::sin(aim(look)),look)/recoveredSteeringLimit,-.9f,.9f);
        steer+=std::clamp(demand-steer,-.08f,.08f);d.steer=-steer;
        float target=90;
        for(float s=5;s<150;s+=5){
            const auto a=sampleRaceDistance(here.sample.distance+s).tangent,b=sampleRaceDistance(here.sample.distance+s+12).tangent;
            const float bend=std::abs(wrapAngle(std::atan2(b.x,b.z)-std::atan2(a.x,a.z)))/12;
            const float corner=std::sqrt(grip/std::max(bend,.0005f));target=std::min(target,std::sqrt(corner*corner+2*5.5f*std::max(0.f,s-v*.15f)));
        }
        d.throttle=v<target?1.f:0.f;d.brake=v>target+1.5f?1.f:0.f;
        if(const char* drift=std::getenv("STORY_DRIFT")){ // Throws the car in: too much lock, held on the gas, caught when it goes too far.
            static int hold=0;const float slip=std::abs(vehicle.slip);const auto a=sampleRaceDistance(here.sample.distance+v*.35f).tangent,b=sampleRaceDistance(here.sample.distance+v*.35f+14).tangent;
            const float turn=wrapAngle(std::atan2(b.x,b.z)-std::atan2(a.x,a.z));
            if(hold==0&&std::abs(turn)>.12f&&v>27)hold=50;
            if(hold>0){--hold;if(slip<float(std::atof(drift))){d.steer=std::clamp(d.steer*2.6f,-1.f,1.f);d.brake=hold>42?.6f:0.f;d.throttle=hold>42?0.f:1.f;}else d.throttle=1;}
        }
        return d;
    }
    void storyTestLine(){
        // Endless time, so a slow robot still reaches the goal.
        if(std::getenv("STORY_ENDLESS")&&race.remaining6000<20*6000)const_cast<std::uint32_t&>(originalRace.state().remaining.value)+=60*6000;
        static std::ofstream log(std::getenv("STORY_LOG")?std::getenv("STORY_LOG"):"story_log.txt");
        static float most=0;static int over=0,fast=0;if(vehicle.speedKmh()>100){++fast;const float slip=std::abs(vehicle.slip);most=std::max(most,slip);if(slip>.15f)++over;}
        if(race.ticks%600==0&&storyNow().rule==StoryStage::Rule::Thrill)std::cout<<"  slides: most "<<most<<" frames over .15 "<<over<<" of "<<fast<<" above 100 km/h, meter "<<storyThrill.level()<<std::endl;
        if(race.ticks%(originalRace.state().progress.index>1000?30:120)==0){log<<storyStage+1<<" t "<<race.elapsed6000/6000.<<" left "<<race.remaining6000/6000.<<" y "<<vehicle.position.y<<" kmh "<<vehicle.speedKmh()<<" cup "<<(storyNow().rule==StoryStage::Rule::Thrill?storyThrill.level():storyCup.level())<<" wall "<<vehicle.wallContact
            <<" gear "<<vehicle.gear<<" progress "<<race.progress<<" gap "<<(battle?battleMetrics.advantage(originalRace.state().progress,originalRace.state().rivalProgress):0.f)<<" level "<<storyLevel<<" rpm "<<vehicle.rpm<<" needle "<<storyNeedle(vehicle.rpm)<<" his "<<storyLevel*(storyRainTicks<0?.9f:1.f)<<" tyres "<<storyTyres<<" hiskmh "<<storyRivalSpeed()*3.6f<<" goal "<<originalRace.rules().goalIndex<<" from "<<storyNow().from<<" place "<<originalRace.state().progress.index<<" raining "<<storyRainTicks<<" rain "<<rainNow()<<" drops "<<arcadeWeatherCount<<std::endl;}
    }
#endif
