    // ---- Garage: the open save's cars. Included inside the application class. ----
    bool saveInUse()const{
        return activeSaveSlot>=0&&!browsingSaveFiles&&!validationMode&&!replayPlaybackActive&&!multiplayer.active&&!inspectionVisit&&
            !fullTuneSelecting&&!fullTuneActive&&saveSlots.at(unsigned(activeSaveSlot)).used;
    }
    bool garageOffered()const{return saveInUse()&&!hostDrivingControlsBlocked;} // Not under a window, such as the music list.
    void showGarageCar(unsigned car){
        if(frontend.car==int(car)&&loadedProfileCar==int(car))return;
        frontend.car=int(car);frontend.make=originalCarMake(car);
        if(car!=frontend.garageCurrent&&personalRecordProfiles[car]){
            // Only looking: show the stored parts without opening or saving it.
            frontend.battleProfile=*personalRecordProfiles[car];loadedProfileCar=int(car);
        }else{loadedProfileCar=-1;loadSelectedProfile();}
        frontend.automatic=frontend.battleProfile.u(68)==0;
        frontend.garageCarName=originalCarName(car);
    }
    // What a tuning visit would offer now, worked out on a copy.
    original::OriginalResultTuningVisit garageTuningOffer(original::OriginalGarageTuning kind,original::OriginalBattleProfile copy){
        if(!tuningTables)tuningTables=original::OriginalTuningData::load(root);
        original::OriginalResultTuningVisit visit;std::uint32_t seed=1;std::vector<std::uint8_t> offers;
        original::beginOriginalResultTuningVisit(visit,copy,*tuningTables,seed,{0,copy.u(72),false},&offers,kind);
        return visit;
    }
    void refreshGarage(){
        garageShown=true;
        frontend.garageNewCar=frontend.garageCourse=false;
        frontend.garageCurrent=saveSlots.at(unsigned(activeSaveSlot)).car;
        frontend.garageCars.clear();
        for(unsigned car=0;car<35;++car)if(car==frontend.garageCurrent||
            (personalRecordProfiles[car]&&driverSetup.load(car).status==LocalDriverSetup::Status::Complete))frontend.garageCars.push_back(car);
        frontend.garageCar=std::clamp(frontend.garageCar,0,int(frontend.garageCars.size())-1);
        // Previews and unfinished choices must not stay behind as the open car.
        loadedProfileCar=-1;frontend.car=int(frontend.garageCurrent);
        frontend.make=originalCarMake(frontend.garageCurrent);loadSelectedProfile();
        frontend.automatic=frontend.battleProfile.u(68)==0;battleProfile=frontend.battleProfile;
        frontend.garageCarName=originalCarName(frontend.garageCurrent);
        using Kind=original::OriginalGarageTuning;using Child=original::OriginalTuningChildKind;
        if(!tuningTables)tuningTables=original::OriginalTuningData::load(root);
        listGarageParts();
        const auto& p=frontend.battleProfile;const auto points=p.u(72);
        frontend.garagePoints="YOUR POINTS  *"+std::to_string(points)+"*";
        const auto tune=garageTuningOffer(Kind::TuneUp,p);
        frontend.garageCanFit={needsFullTuneCourseSelection()||tune.tuning.kind!=Child::none,
            garageTuningOffer(Kind::Exterior,p).tuning.kind!=Child::none||((p.u(1180)&0x400u)&&points>=sharedRimPrice)};
        frontend.garageInfo[0]=needsFullTuneCourseSelection()?"Choose this car's customization option first.":
            tune.tuning.kind!=Child::none?"A new part is ready to fit.":
            (p.u(1180)&0xc00u)==0xc00u?"This car is fully tuned.":
            "The next part comes at *"+std::to_string(tune.tuning.threshold)+" POINTS*.";
        frontend.garageInfo[1]=frontend.garageCanFit[1]?"Parts are ready to buy with your *POINTS*.":
            !(p.u(1180)&0x400u)?"You can look now. Parts are sold after this car's first set of tune ups.":garageExteriorLeft(p);
    }
    // The arcade writes the names in two-byte Latin letters.
    static std::string garagePartName(const std::string& text,const std::string& fallback){
        std::string_view bare=text;while(!bare.empty()&&bare.back()==' ')bare.remove_suffix(1);
        for(const auto& row:garagePartNamesJapanese)if(bare==row[0])return std::string(row[1]);
        std::string out;
        for(std::size_t i=0;i<text.size();){
            const auto a=std::uint8_t(text[i]);if(a<0x80){out+=char(a);++i;continue;}
            if(i+1>=text.size())return fallback;
            const auto b=std::uint8_t(text[i+1]);i+=2;
            if(a==0xa1&&b==0xa1)out+=' ';else if(a==0xa3&&b>=0xb0)out+=char(b-0x80);else return fallback;
        }
        while(!out.empty()&&out.back()==' ')out.pop_back();
        return out.empty()?fallback:out;
    }
    void listGarageParts(){
        static constexpr std::array<unsigned,Frontend::garageKinds> slots{1,2,5,6,7,9};
        // The one hood row left in Japanese is an air scoop set.
        static constexpr std::array<const char*,Frontend::garageKinds> names{"AIR SCOOP SET","MIRRORS","REAR SPOILER","MUFFLER","WHEELS","STICKER"};
        const auto& p=frontend.battleProfile;const auto& optional=tuningTables->car(frontend.garageCurrent).optional;
        for(auto& list:frontend.garageParts)list.clear();
        frontend.garageRoof=false;frontend.garagePartsOpen=(p.u(1180)&0x400u)!=0;frontend.garageBalance=p.u(72);
        for(unsigned i=0;i<optional.size();++i){
            const auto& row=optional[i].words;
            const auto kind=std::size_t(std::find(slots.begin(),slots.end(),row[1])-slots.begin());if(kind>=slots.size())continue;
            Frontend::GaragePart part;part.index=i;part.slot=row[1];part.value=row[0];part.price=row[3];
            part.fitted=original::wornPart(p,row[1])==row[0];
            part.logo=row[2]<=41?int(row[2])+8:-1;part.type=OriginalTuningUi::extraPicture(row[5]);
            const auto text=tuningTables->descriptions.find(row[4]);
            part.name=garagePartName(text==tuningTables->descriptions.end()?std::string{}:text->second,names[kind]);
            if(kind==0&&part.name.find("TOP")!=std::string::npos)frontend.garageRoof=true;
            frontend.garageParts[kind].push_back(std::move(part));
        }
        listSharedRims();
        listSharedSpoilers();
        listGarageSticker();
    }
    // Behind the car's own wheels: every design the other cars have, under the name and badge it is sold with there.
    static constexpr unsigned sharedRimPrice=15000; // What every set costs at the arcade's shop.
    void listSharedRims(){
        const auto& p=frontend.battleProfile;const auto car=frontend.garageCurrent;auto& list=frontend.garageParts[4];
        std::vector<unsigned> sold;for(const auto& part:list)sold.push_back(part.value);
        for(const auto rim:original::sharedRimsFor(car,sold)){
            const auto source=original::sharedRimSources[rim-1];
            Frontend::GaragePart part;part.index=128+rim;part.slot=7;part.price=sharedRimPrice;part.name="WHEELS";
            const auto& own=original::ownRimDesigns[car];const auto mine=std::find(own.begin(),own.end(),rim-1);
            if(mine!=own.end())part.value=unsigned(mine-own.begin()); // Its own, but the arcade never sells it.
            else{part.rim=rim;part.from=originalCarName(source.car);}
            part.fitted=original::wornPart(p,7)==(part.rim?original::sharedRimSetter+rim-1:part.value);
            for(const auto& step:tuningTables->car(source.car).optional)if(step.words[1]==7&&step.words[0]==source.value){
                const auto& row=step.words;part.logo=row[2]<=41?int(row[2])+8:-1;part.type=OriginalTuningUi::extraPicture(row[5]);
                if(const auto text=tuningTables->descriptions.find(row[4]);text!=tuningTables->descriptions.end())part.name=garagePartName(text->second,part.name);
            }
            list.push_back(std::move(part));
        }
    }
    // Another car's name, badge and price for a part it sells.
    void nameFromSeller(Frontend::GaragePart& part,unsigned seller,unsigned value){
        for(const auto& step:tuningTables->car(seller).optional)if(step.words[1]==part.slot&&step.words[0]==value){
            const auto& row=step.words;part.price=row[3];part.logo=row[2]<=41?int(row[2])+8:-1;part.type=OriginalTuningUi::extraPicture(row[5]);
            if(const auto text=tuningTables->descriptions.find(row[4]);text!=tuningTables->descriptions.end())part.name=garagePartName(text->second,part.name);
        }
    }
    // Then the other cars' spoilers that stand well on this one's boot, and the way back to the car's standard look.
    void listSharedSpoilers(){
        const auto& p=frontend.battleProfile;const auto car=frontend.garageCurrent;auto& list=frontend.garageParts[2];
        for(unsigned one=1;one<=original::sharedSpoilerSources.size();++one)if(original::sharedSpoilerFits(car,one)){
            const auto& source=original::sharedSpoilerSources[one-1];
            Frontend::GaragePart part;part.index=256+one;part.slot=5;part.price=sharedRimPrice;part.name="REAR SPOILER";part.spoiler=one;part.from=originalCarName(source.car);
            nameFromSeller(part,source.car,source.value);part.fitted=original::sharedSpoiler(p)==one;list.push_back(std::move(part));
        }
        if(list.empty()||std::any_of(list.begin(),list.end(),[](const auto& part){return !part.spoiler&&!part.value;}))return;
        Frontend::GaragePart own;own.index=255;own.slot=5;own.name="STANDARD";own.fitted=!original::wornPart(p,5);list.push_back(std::move(own));
    }
    // Puts a listed part on: to look at it, or for good.
    static void wearGaragePart(original::OriginalBattleProfile& profile,const Frontend::GaragePart& part){
        if(part.rim)original::setSharedRim(profile,part.rim);else if(part.slot==7)original::setOwnRim(profile,part.value);
        else if(part.spoiler)original::setSharedSpoiler(profile,part.spoiler);else if(part.slot==5)original::setOwnSpoiler(profile,part.value);
        else profile.setByte(156+part.slot,std::uint8_t(part.value));
    }
    // A sticker can also come off. Some cars only get theirs from tune ups.
    void listGarageSticker(){
        const auto& p=frontend.battleProfile;const auto& packages=tuningTables->car(frontend.garageCurrent).packages;
        auto& list=frontend.garageParts.back();const auto owned=original::ownedSticker(p);
        if(packages.empty()||(list.empty()&&!owned))return;
        const auto& steps=packages.front().steps;unsigned step=0,seen=0;
        for(unsigned i=0;i<steps.size();++i)if(steps[i].words[0]==9&&(!seen||owned==3)){step=i;++seen;}
        if(list.empty()){
            Frontend::GaragePart part;part.index=64;part.slot=9;part.value=owned;part.name="STICKER";
            if(seen){const auto& row=steps[step].words;part.logo=row[1]<=41?int(row[1])+8:-1;part.type=OriginalTuningUi::extraPicture(row[4]);
                const auto text=tuningTables->descriptions.find(row[3]);if(text!=tuningTables->descriptions.end())part.name=garagePartName(text->second,part.name);}
            list.push_back(std::move(part));
        }
        list.front().step=step;list.front().fitted=p.byte(165)!=0;
        if(owned){list.front().value=owned;list.front().price=0;} // Already paid for.
        Frontend::GaragePart none;none.index=65;none.slot=9;none.step=step;none.removes=true;
        none.fitted=original::stickerDeclined(p);none.name="NO STICKER";
        list.push_back(std::move(none));
    }
    // Where the shop turns the car for a part. Stickers use their tune up step.
    unsigned garagePartFocus(const Frontend::GaragePart& part)const{
        if(part.slot==7||part.slot==5)return part.slot;
        using Child=original::OriginalTuningChildKind;auto copy=frontend.battleProfile;
        if(part.slot!=9)copy.setByte(154,std::uint8_t(part.index));
        else{copy.setu(1180,copy.u(1180)&~0x400u);copy.setByte(152,0);copy.setByte(153,std::uint8_t(part.step));copy.setByte(165,std::uint8_t(original::ownedSticker(copy)>>1));}
        return original::originalTuningPreviewFocus(copy,*tuningTables,part.slot!=9?Child::optionalPart:Child::basic).value_or(11);
    }
    // Buys the shown part exactly as the arcade's shop does, then saves.
    void buyGaragePart(){
        const auto* shown=frontend.garageShownPart();
        if(!shown||shown->fitted||!frontend.garagePartsOpen||frontend.battleProfile.u(72)<shown->price)return;
        const auto part=*shown;const auto car=frontend.garageCurrent;
        if(!flushPendingDriverWrites()){frontend.garageNote="Your save could not be written. Nothing was bought.";return;}
        auto profile=frontend.battleProfile;const auto candidate=profile.byte(154);
        if(part.removes)original::removeSticker(profile);
        else if(part.slot==9&&!part.price)original::restoreSticker(profile);
        else if(part.index>=128){
            profile.setu(72,profile.u(72)-part.price);
            wearGaragePart(profile,part);
        }
        else{
            profile.setByte(154,std::uint8_t(part.index));
            original::applyOriginalTuningCommand(profile,*tuningTables,3);
            profile.setByte(154,candidate);
        }
        pendingProfiles.at(car)=profile;
        if(!flushPendingDriverWrites()){
            pendingProfiles.at(car).reset();
            frontend.garageNote="Your save could not be written. Nothing was bought.";return;
        }
        refreshGarage();frontend.garageNote=part.removes?"No sticker. It will not be offered after races.":part.name+" is now fitted.";
        audio.playTuningCue(6); // The shop's own sound for a fitted part.
    }
    std::string garageExteriorLeft(const original::OriginalBattleProfile& p)const{
        std::uint32_t cheapest=sharedRimPrice; // There is always another set of wheels.
        for(const auto& part:tuningTables->car(frontend.garageCurrent).optional)
            if(original::wornPart(p,part.words[1])!=part.words[0]&&!(part.words[1]==9&&original::stickerDeclined(p)))cheapest=std::min(cheapest,part.words[3]);
        return "The cheapest part costs *"+std::to_string(cheapest)+" POINTS*.";
    }
    bool beginGarageTuning(original::OriginalGarageTuning kind){
        if(kind==original::OriginalGarageTuning::TuneUp&&needsFullTuneCourseSelection()){
            frontend.garageCourse=true;frontend.selectSavedCarTuningCourse();return true;
        }
        if(garageTuningOffer(kind,frontend.battleProfile).tuning.kind==original::OriginalTuningChildKind::none){
            frontend.garageNote="Nothing can be fitted right now.";return true;
        }
        if(!flushPendingDriverWrites()){frontend.garageNote="Your save could not be written. Please try again.";return true;}
        // The arcade's own upgrade screens, entered as Full Tune enters them
        // but with the points this car really has.
        returnToCourseSelection(true);battleProfile=frontend.battleProfile;
        fullTuneActive=true;garageTuning=kind;garageShopTicks=0;garageLeaveTicks=-1;fullTuneOffers.clear();
        menu=false;paused=false;race.phase=RacePhase::Finished;
        battle=bunta=false;finishBannerDone=timeSummaryDone=timeAttackLectureDone=true;
        battleResults={};battleResultsClock.reset();resultConfirmPending=false;resultSelectionAxis=.5f;
        releaseMenuMusic();
        beginResultVisit({0,battleProfile.u(72),false});
        if(resultVisit.tuning.kind==original::OriginalTuningChildKind::none)finishFullTune();
        return false;
    }
    void deleteGarageCar(unsigned car){
        frontend.openGaragePage(Frontend::GaragePage::Delete);
        finishPendingRaceSave(true);
        if(car==frontend.garageCurrent||!flushPendingDriverWrites()||!saveSlots.removeCar(unsigned(activeSaveSlot),car)){
            frontend.garageNote="The car could not be deleted. Nothing was changed.";return;
        }
        // Forget it everywhere, so no later save can bring it back.
        pendingProfiles[car].reset();pendingSetupCompletion[car]=false;acceptedCards.erase({activeSaveSlot,car});
        personalRecordProfiles[car].reset();personalRecordsDirty=true;
        const auto name=originalCarName(car);
        refreshGarage();frontend.garageNote=name+" was deleted.";
    }
    // Returns false when the menu has handed over to the upgrade screens.
    bool advanceGarage(){
        if(frontend.stage!=FrontendStage::Garage){garageShown=false;return true;}
        if(activeSaveSlot<0||!saveSlots.at(unsigned(activeSaveSlot)).used){frontend.stage=FrontendStage::Mode;return true;}
        using Request=Frontend::GarageRequest;
        const auto request=frontend.takeGarageRequest();
        if(request==Request::CarChosen){
            // The gear screen just queued this car's color and gears.
            const auto chosen=unsigned(frontend.car);
            const bool saved=flushPendingDriverWrites()&&rememberSaveCar(activeSaveSlot,chosen);
            refreshGarage();frontend.openGaragePage(Frontend::GaragePage::Select);
            frontend.fadeInGarage();
            frontend.garageNote=saved?"This is now your current car.":"The car could not be saved. Please try again.";
        }
        if(!garageShown)refreshGarage();
        const auto car=unsigned(frontend.garageShownCar());
        switch(request){
        case Request::None:break;
        case Request::SelectCar:
            if(!flushPendingDriverWrites()){
                frontend.garageNote="The car could not be selected. Please try again.";break;
            }
            // Open its own save; nothing is chosen until the gears are.
            frontend.car=int(car);frontend.make=originalCarMake(car);loadedProfileCar=-1;loadSelectedProfile();
            frontend.automatic=frontend.battleProfile.u(68)==0;
            frontend.selectGarageTransmission();garageShown=false;return true;
        case Request::CarChosen:break; // Done above.
        case Request::TuneUp:return beginGarageTuning(original::OriginalGarageTuning::TuneUp);
        case Request::BuyPart:buyGaragePart();break;
        case Request::NewCar:
            if(!flushPendingDriverWrites()){frontend.garageNote="Your save could not be written. Please try again.";break;}
            savedDriverTransmission=frontend.battleProfile.u(68);
            frontend.garageNewCar=frontend.changingSavedCar=true;frontend.stage=FrontendStage::Make;return true;
        case Request::DeleteCar:deleteGarageCar(car);break;
        }
        showGarageCar(unsigned(frontend.garageShownCar()));
        return true;
    }
