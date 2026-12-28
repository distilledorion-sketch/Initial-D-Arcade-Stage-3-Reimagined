    // ---- The four-pass run and the replay list. Included inside the application class, after the story it borrows from. ----
    static constexpr std::uint32_t passSheetRows=232,passPlateFrom=130; // Where the sheet's Rank part begins, and where its words end.
    static constexpr int passStage=100; // storyStage from here on: fourPassRuns(). Below: the story's own.
    std::uint32_t passCarry=0,passLive=0;std::array<std::uint32_t,4> passTimes{}; // Tries given up on this pass, the try now, and the passes done.
    bool passRun()const{return storyRace()&&storyStage>=passStage;}
    // The best five totals of each run. Up to 26 December 2026 a file held one time and a rank; that file stays as it was.
    std::filesystem::path passFile(bool old=false)const{return saveSlots.profileDirectory(unsigned(activeSaveSlot))/(old?"four-pass-v1.txt":"four-pass-v2.txt");}
    void addPassTime(int run,Frontend::PassBest time){ // passNew: its place, -1 when it is not among the best.
        auto& board=frontend.passBoards[std::size_t(run)];const auto at=std::find_if(board.begin(),board.end(),[&](const auto& t){return time.ticks<t.ticks;});
        frontend.passNew=int(at-board.begin());board.insert(at,time);
        if(board.size()>Frontend::passBoardRows)board.pop_back();
        if(frontend.passNew>=int(board.size()))frontend.passNew=-1;
    }
    void loadPassBests(){
        frontend.passBoards={};std::string word;
        if(std::ifstream file(passFile());file>>word&&word=="passes2"){
            int run=0,car=0;std::uint32_t ticks=0;while(file>>run>>ticks>>car)if(run>=0&&run<2&&ticks)addPassTime(run,{ticks,car});
        }else{
            std::ifstream first(passFile(true));int rank=0,car=0;std::uint32_t ticks=0;
            if(first>>word&&word=="passes")for(int run=0;run<2&&first>>ticks>>rank>>car;++run)if(ticks)addPassTime(run,{ticks,car});
        }
        frontend.passNew=-1;
    }
    bool savePassBests()const{
        std::error_code ec;auto fresh=passFile();fresh.replace_extension(".new");
        {std::ofstream file(fresh,std::ios::trunc);file<<"passes2\n";for(int run=0;run<2;++run)for(const auto& time:frontend.passBoards[std::size_t(run)])file<<run<<' '<<time.ticks<<' '<<time.car<<'\n';if(!file.flush())return false;}
        std::filesystem::rename(fresh,passFile(),ec);return !ec;
    }
    // True when a run has begun.
    void showPassBests(){if(activeSaveSlot>=0&&storySaveShown!=passStage+activeSaveSlot){storySaveShown=passStage+activeSaveSlot;loadPassBests();}}
    bool advancePasses(){
        if(activeSaveSlot<0){frontend.stage=FrontendStage::Mode;return false;}
        showPassBests();
        const int request=std::exchange(frontend.passRequest,-1);if(request<0||request>1)return false;
        if(!flushPendingDriverWrites()){frontend.moreNote={"Your save could not be written, so the run did not start.","セーブできないため開始できません。"};return false;}
        storyStage=passStage+request;storyRound=0;storyRoundsTime=0;passCarry=passLive=0;passTimes={};frontend.moreNote={};
        frontend.endSelectionMusic();for(const auto& command:frontend.takeSelectionMusicCommands())audio.selection(command);
        beginStoryRace();return true;
    }
    // Restarting or continuing a pass does not give its time back.
    void beginPassTry(){if(passRun())passCarry+=std::exchange(passLive,0);}
    void finishPassRun(const StoryOutcome& outcome){
        frontend.passChosen=storyStage-passStage;storySaveShown=passStage+activeSaveSlot;frontend.moreNote={};
        frontend.passNew=-1;if(!outcome.won)return;
        addPassTime(frontend.passChosen,{outcome.ticks6000,frontend.car});if(frontend.passNew<0)return;
        if(!savePassBests())frontend.moreNote={"Your time could not be saved.","記録をセーブできませんでした。"};
        else if(!frontend.passNew)frontend.moreNote={"New best time!","ベストタイム更新！"};
    }
    // The end of a run: the disc's sheet without its rank on the left, the best times beside it on the same plate.
    std::array<std::array<NativeImage,2>,2> passSheets; // By language: the sheet, and its right side alone, which has no words.
    template<class Place> void paintPassBoard(Place&& place,float fit,float left,float top,float x,float y){
        const bool japanese=frontend.storyJapanese();const std::size_t words=japanese?1:0;auto& sheets=passSheets[words];
        if(!sheets[0].width){
            const auto& whole=frontend.storyArt().at(StoryResultTime);const std::uint32_t rows=std::min<std::uint32_t>(whole.height,passSheetRows),from=passPlateFrom;
            const auto cut=[&](std::uint32_t first){NativeImage out;out.width=whole.width-first;out.height=rows;out.argb.reserve(std::size_t(out.width)*rows);
                for(std::uint32_t r=0;r<rows;++r)out.argb.insert(out.argb.end(),whole.argb.begin()+std::ptrdiff_t(r*whole.width+first),whole.argb.begin()+std::ptrdiff_t((r+1)*whole.width));return out;};
            sheets={cut(0),cut(from)};
        }
        constexpr float gap=10,room=292;const float bx=x+318+gap;
        place(sheets[0],x,y,318.f);place(sheets[1],bx,y,room);
        const auto& font=frontend.storyFont();
        const auto say=[&](const std::string& text,float at,float row,float size,std::uint32_t color){font.paint(modeVisitPixels,renderer.width,renderer.height,text,left+at*fit,top+(y+row)*fit,size*fit,color,0xff000000u,1.5f*fit);};
        say(japanese?"ベストタイム":"Best Times",bx+10,7,20,0xffffffffu);
        const auto run=std::size_t(storyStage-passStage);say(fourPassRuns()[run].name[words],bx+10,44,15,0xffc4c6ccu);
        const auto& board=frontend.passBoards[run];
        for(std::size_t i=0;i<Frontend::passBoardRows;++i){
            const float row=74.f+26.f*float(i);const bool fresh=int(i)==frontend.passNew;const auto color=fresh?0xffffd600u:0xffffffffu;
            say(std::to_string(i+1),bx+10,row,16,fresh?color:0xff8c909cu);
            if(i>=board.size()){say("-'--\"---",bx+36,row,16,0xff8c909cu);continue;}
            say(Frontend::passTime(board[i].ticks),bx+36,row,16,color);
            const auto car=Frontend::passCar(board[i].car);const float size=std::min(13.f,13.f*150.f/std::max(1.f,font.width(car,13)));say(car,bx+128,row+2,size,color);
        }
    }
    // ---- Replays: the recordings the game keeps by itself. Its own viewer opens the one named in a request file. ----
    static int replayNumber(const std::string& head,const char* name,int missing){
        const auto at=head.find("\""+std::string(name)+"\":");return at==std::string::npos?missing:std::atoi(head.c_str()+at+std::strlen(name)+3);
    }
    static std::string replayText(const std::string& head,const char* name){
        auto at=head.find("\""+std::string(name)+"\":\"");if(at==std::string::npos)return {};
        std::string out;for(at+=std::strlen(name)+4;at<head.size()&&head[at]!='"';++at){if(head[at]=='\\'&&++at>=head.size())break;if(head[at]!='*')out+=head[at];}
        return out;
    }
    void listReplays(){
        std::vector<std::pair<std::int64_t,Frontend::ReplayRow>> found;std::error_code ec;
        for(std::filesystem::directory_iterator at(userdataRoot()/"replays",ec),end;!ec&&at!=end;at.increment(ec)){
            if(at->path().extension()!=".idreplay")continue;
            struct _stat64 about{};if(_wstat64(at->path().c_str(),&about))continue;
            std::ifstream file(at->path(),std::ios::binary);std::int32_t size=0;file.read(reinterpret_cast<char*>(&size),4);if(!file||size<2||size>8192)continue;
            std::string head(std::size_t(size),'\0');if(!file.read(head.data(),size))continue;
            Frontend::ReplayRow row;const auto path=std::filesystem::absolute(at->path()).u8string();row.path.assign(path.begin(),path.end());
            row.condition=replayNumber(head,"condition",-1);if(row.condition<0)continue;
            row.weather=replayNumber(head,"weather",0);row.night=replayNumber(head,"night",0);row.car=replayNumber(head,"car",-1);row.manual=replayNumber(head,"manual",0);row.mode=replayNumber(head,"mode",0);
            row.ticks=std::uint32_t(std::max(0,replayNumber(head,"ticks6000",0)));row.opponentCar=replayNumber(head,"opponentCar",-1);row.player=replayText(head,"playerName");row.opponent=replayText(head,"opponentName");
            std::tm day{};const std::time_t when=about.st_mtime;if(!localtime_s(&day,&when)){char text[24];std::strftime(text,sizeof text,"%Y-%m-%d %H:%M",&day);row.date=text;}
            found.emplace_back(std::int64_t(when),std::move(row));
        }
        std::stable_sort(found.begin(),found.end(),[](const auto& a,const auto& b){return a.first>b.first;}); // Newest first.
        const auto kept=std::size_t(frontend.replayChosen)<frontend.replayRows.size()?frontend.replayRows[std::size_t(frontend.replayChosen)].path:std::string{};
        frontend.replayRows.clear();frontend.replayChosen=0;
        for(auto& [when,row]:found){if(row.path==kept)frontend.replayChosen=int(frontend.replayRows.size());frontend.replayRows.push_back(std::move(row));}
    }
    bool replaysListed=false;
    void advanceReplays(){
        if(!std::exchange(replaysListed,true))listReplays();
        const int request=std::exchange(frontend.replayRequest,-1);if(request<0||std::size_t(request)>=frontend.replayRows.size())return;
        frontend.moreNoteFrames=120;
        try{
            wchar_t program[32768]{};GetModuleFileNameW(nullptr,program,32768);
            const auto folder=std::filesystem::path(program).parent_path()/"UserData"/"Temp",name=folder/("replay-"+std::to_string(GetCurrentProcessId()));
            std::error_code ec;std::filesystem::create_directories(folder,ec);
            // Written aside and renamed: the game looks twice a second and must not find half a name.
            auto fresh=name,ready=name;fresh+=".new";ready+=".request";
            {std::ofstream file(fresh,std::ios::binary|std::ios::trunc);file<<frontend.replayRows[std::size_t(request)].path;if(!file.flush())throw std::runtime_error("replay request");}
            std::filesystem::rename(fresh,ready);frontend.moreNote={"Opening the replay...","リプレイを開いています。"};
        }catch(const std::exception&){frontend.moreNote={"The replay could not be opened.","リプレイを開けませんでした。"};}
    }
