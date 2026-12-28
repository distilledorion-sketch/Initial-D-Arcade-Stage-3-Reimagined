// RIM_PREVIEW="car:part,car:part…" : the garage's wheels page as the game draws it, and the race after buying the last one.
int runRimPreview(App& app,const fs::path& output,const std::string& wanted){
    if(wanted.rfind("lights",0)==0){ // "lights COURSE STEER": into the guardrail at night.
        fs::create_directories(output);std::istringstream in(wanted.substr(6));int course=3;float steer=1;in>>course>>steer;auto& f=app.frontend;app.menu=true;f.car=0;
        f.battleProfile=original::makeOriginalFreshBattleProfile();f.battleProfile.setu(16,0);app.loadedProfileCar=0;app.battleProfile=f.battleProfile;
        app.courseIndex=course;app.reverse=false;app.wet=false;app.night=true;app.automatic=true;app.start();
        for(unsigned i=0;i<520;++i){DriverInput input;input.throttle=i<330?.7f:.25f;input.automatic=true;input.steer=i<230?0.f:steer*.35f;app.simulate(input);
            if(i>=250&&i%45==0){for(int k=0;k<2;++k)if(!app.render(1./60))throw std::runtime_error(app.renderer.error);app.renderer.saveBitmap((output/("light-"+std::to_string(i)+".bmp")).wstring());
                std::ofstream o(output/"parts.txt",std::ios::app);o<<i;for(const auto& r:app.playerProjectedHeadlight.projection().records())o<<" ("<<std::bit_cast<float>(r[1])<<','<<std::bit_cast<float>(r[2])<<','<<std::bit_cast<float>(r[3])<<' '<<std::hex<<r[6]<<std::dec<<')';o<<"\n";}}
        return 0;
    }
    fs::create_directories(output);std::istringstream list(wanted);std::string one;double slowest=0;const int kind=std::getenv("RIM_KIND")?std::atoi(std::getenv("RIM_KIND")):4;
    while(std::getline(list,one,',')){
        const unsigned car=unsigned(std::stoi(one)),row=unsigned(std::stoi(one.substr(one.find(':')+1)));auto& f=app.frontend;
        if(f.car!=int(car)||f.stage!=FrontendStage::Garage){
            setCustomMenuLanguage(std::getenv("RIM_JAPANESE")?1:0);f.garageAvailable();app.menu=true;f.car=int(car);f.make=app.originalCarMake(car);f.battleProfile=original::makeOriginalFreshBattleProfile();
            f.battleProfile.setu(16,car);f.battleProfile.setu(1180,0x401);f.battleProfile.setu(72,80000);app.loadedProfileCar=int(car);app.battleProfile=f.battleProfile;
            if(!app.tuningTables)app.tuningTables=original::OriginalTuningData::load(app.root);
            f.garageCurrent=car;f.garageCars={car};f.garageCarName=app.originalCarName(car);f.stage=FrontendStage::Garage;app.listGarageParts();
            f.garagePage=Frontend::GaragePage::Tuning;f.openGaragePage(Frontend::GaragePage::Parts);while(f.garageKind!=kind)f.change(1);
            for(int i=0;i<240;++i)if(!app.render(1./60))throw std::runtime_error(app.renderer.error); // Turned to its side.
        }
        f.garagePart=int(row);const auto began=std::chrono::steady_clock::now();if(!app.render(1./60))throw std::runtime_error(app.renderer.error);
        slowest=std::max(slowest,std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-began).count());
        if(!app.render(1./60)||!app.renderer.saveBitmap((output/("garage-"+std::to_string(car)+"-"+std::to_string(row)+".bmp")).wstring()))throw std::runtime_error("Garage picture");
        const auto part=*f.garageShownPart();std::ofstream(output/"parts.txt",std::ios::app)<<car<<' '<<row<<'/'<<f.garageParts[std::size_t(kind)].size()<<" rim "<<part.rim<<" spoiler "<<part.spoiler<<" price "<<part.price<<" value "<<part.value<<" "<<part.name<<" from "<<part.from<<" fitted "<<part.fitted<<"\n";
        App::wearGaragePart(f.battleProfile,part);
        auto bought=f.battleProfile;app.listGarageParts();if(!f.garageParts[std::size_t(kind)][row].fitted)throw std::runtime_error("The bought rims are not fitted");
        if(list.peek()==EOF||!list){
            app.courseIndex=3;app.reverse=false;app.wet=false;app.night=false;app.automatic=true;f.battleProfile=app.battleProfile=bought;app.start();
            f.battleProfile=app.battleProfile=bought;app.loadSelectedCar();
            for(unsigned i=0;i<200;++i){DriverInput input;input.throttle=.6f;input.automatic=true;app.simulate(input);}
            app.drivingView=OriginalDrivingView::Chase;if(!app.render(1./60)||!app.renderer.saveBitmap((output/"race.bmp").wstring()))throw std::runtime_error(app.renderer.error);
            std::ofstream(output/"parts.txt",std::ios::app)<<"race rim "<<app.fittedParts.rim<<" spoiler "<<app.fittedParts.spoiler<<" pictures "<<app.originalTextures.size()<<"/"<<app.originalTextures.ownSize()<<"\n";
        }
    }
    std::ofstream(output/"parts.txt",std::ios::app)<<"slowest change "<<slowest<<" ms\n";return 0;
}
