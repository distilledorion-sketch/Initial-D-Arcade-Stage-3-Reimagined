// The garage: Tuning, Select a Car, New Car and Delete a Car for the driver in
// the open save. It follows Street Stage's garage and is drawn with this
// game's own layers plus garage/garage.idastex (Tools/garage-concept/pack.py).
// The menu only shows and chooses. The host owns every save.
namespace {
enum MoreArt { MorePassTile=0,MoreReplayTile=6,MoreGarageDim=12,MoreArtCount=13 }; // Each tile: lit, plain, burning, heading, details box, dimmed. Then Garage's, dimmed.
enum StoryTileArt { StoryTile=2,StoryTilePlain=3 }; // The rest is in story_page.inl.
enum GarageArt { GaragePageArt=0,GaragePlate=1,GaragePlateLit=5,GarageArrow=9,GarageHead=10,GarageCurrentTag=14,
    GarageTuneUp=15,GarageExterior=17,GarageYesArt=19,GarageNoArt=21,GarageBox=23,
    GaragePlatePlain=24,GarageWordPlain=28,GarageTile=32,GarageTilePlain=33,GarageTileUp=34,GarageTileDown=35,
    SaveHead=36,SaveSlotOff=37,SaveSlotLit=38,SaveSlotPlain=39,SaveDetails=40,SaveBox=41,SaveDeleteHint=42,
    PartHead=43,PartBox=44,PartTile=45,PartTileLit=51,PartTileGrey=57,GarageTileBurning=63,GarageArtCount=64 };
constexpr float garagePx=1.f/2.25f; // The layout was drawn at 1440x1080.
}
bool Frontend::garageAvailable(){
    if(!garageArtChecked){
        garageArtChecked=true;
        // The last one stays put when the launcher swaps the English and Japanese discs' folders.
        for(const char* folder:{"garage","data/original_assets/garage","../ArcadeAccuracy/garage"}){
            const auto file=projectRoot/folder/"garage.idastex";
            std::error_code ec;if(!std::filesystem::is_regular_file(file,ec))continue;
            // Missing or damaged art leaves the arcade menus as they were.
            try{auto art=NativeTextureBank::load(file);if(art.size()!=GarageArtCount)continue;garageArt=std::move(art);garageArtReady=true;}
            catch(const std::exception&){continue;}
            // Without the Japanese set the garage simply stays in English.
            const auto japanese=projectRoot/folder/"garage-ja.idastex";
            if(std::filesystem::is_regular_file(japanese,ec))try{
                auto art=NativeTextureBank::load(japanese);auto words=MenuFont::load(projectRoot/folder,"garage-ja-font.bin");
                if(art.size()==GarageArtCount&&words.ready()){garageArtJapanese=std::move(art);garageFontJapanese=std::move(words);garageJapaneseReady=true;}
            }catch(const std::exception&){}
            break;
        }
    }
    return garageArtReady;
}
bool Frontend::openGarage(){
    if(stage!=FrontendStage::Mode||!garageOffered||!inputReady()||inspectionActive||!garageAvailable())return false;
    // The view button takes the same way in as the fourth tile.
    if(!garageTile||storyTile||moreTile)chooseGarageTile();
    carConfirmationFrame=0;return true;
}
void Frontend::chooseGarageTile(){
    garageTile=true;storyTile=false;moreTile=0;modeState.selectedFrames=0;
    modeTransition.pointsWarning520=modeTransition.cardWarning528=0;
}
void Frontend::changeMode(int delta){
    const bool garage=garageOffered&&garageAvailable();const int stories=garage&&storyAvailable()?1:0,more=garage&&moreAvailable()?1:0; // Garage, then Story, then Replays; the last two each only if its files are there.
    const int next=wrapped((moreTile?4+stories:storyTile?4:garageTile?3:int(gameMode))+delta,3+int(garage)+stories+more);
    if(next>=3){chooseGarageTile();storyTile=stories&&next==4;moreTile=next==4+stories?1:0;return;}
    garageTile=storyTile=false;moreTile=0;gameMode=original::OriginalGameMode(next);
    if(modeState.selected==gameMode){modeState.focusFrames[std::size_t(next)]=0;modeState.selectedFrames=0;}
    original::selectOriginalGameMode(modeState,gameMode);
}
// The mode owner's countdown and choices wait while the garage tile is chosen.
bool Frontend::advanceGarageTile(){
    original::stepOriginalModeMenu(modeState);original::advanceOriginalModeMenuDraw(modeTransition);
    if(carConfirmationFrame<0)return false;
    ++carConfirmationFrame;modeConfirmationPhase=std::min(float(carConfirmationFrame)/float(modeConfirmFrames),1.f);
    if(carConfirmationFrame<=modeConfirmFrames+modeFadeFrames)return false;
    if(moreTile){replayRequest=-1;moreNote={};moreNoteFrames=0;stage=FrontendStage::Replays;synchronizeStage();return true;}
    if(storyTile){storyRequest=-1;storyNote={};stage=FrontendStage::Story;synchronizeStage();return true;}
    garagePage=GaragePage::Menu;garageItem=1;garageNote.clear();garageRequest=GarageRequest::None;
    stage=FrontendStage::Garage;synchronizeStage();return true;
}
// Leaving a page fades to black and the next one fades in, as on the arcade's
// own menus. A choice that stays on its page does not fade.
std::uint32_t Frontend::garageFadeArgb()const{
    const auto black=[](int step){return std::uint32_t(std::clamp(step,0,garageFadeFrames)*255/garageFadeFrames)<<24;};
    if(garageBackFrame>=0)return black(garageBackFrame+1);
    if(stage==FrontendStage::Mode)return std::uint32_t(std::clamp(carConfirmationFrame-modeConfirmFrames,0,modeFadeFrames)*255/modeFadeFrames)<<24;
    const bool leaves=stage==FrontendStage::Story||stage==FrontendStage::Passes||(stage==FrontendStage::Garage&&(garagePage==GaragePage::Menu||garagePage==GaragePage::Select))||
        (stage==FrontendStage::Garage&&garagePage==GaragePage::Tuning&&(garageExterior||garageCanFit[0]));
    if(carConfirmationFrame>=0&&leaves)return black(carConfirmationFrame-(garageConfirmFrames-garageFadeFrames)+1);
    return stage==FrontendStage::Garage||stage==FrontendStage::Story||morePage()?black(garageFadeFrames-int(std::min(carFrame,8u))):0u;
}
void Frontend::openGaragePage(GaragePage page){
    if(garagePage!=GaragePage::Confirm||page!=GaragePage::Delete)garageNote.clear();
    if(page==GaragePage::Parts&&garagePage!=GaragePage::PartConfirm){
        int first=0;while(first<garageKinds&&garageParts[std::size_t(first)].empty())++first;
        selectGarageKind(first<garageKinds?first:-1);
    }
    garagePage=page;garageYes=false;garagePaint=-1;carConfirmationFrame=-1;carFrame=std::max(carFrame,8u);
    if(page==GaragePage::Select||page==GaragePage::Delete){
        if(page==GaragePage::Select||garageCar>=int(garageCars.size())){
            const auto found=std::find(garageCars.begin(),garageCars.end(),garageCurrent);
            garageCar=found==garageCars.end()?0:int(found-garageCars.begin());
        }
    }
}
// Opens a kind on the part the car already wears.
void Frontend::selectGarageKind(int kind){
    garageKind=kind;garagePart=0;if(kind<0)return;
    const auto& list=garageParts[std::size_t(kind)];
    for(int i=0;i<int(list.size());++i)if(list[std::size_t(i)].fitted)garagePart=i;
}
void Frontend::changeGaragePart(int delta){
    garageNote.clear();if(garageKind<0)return;
    garagePart=wrapped(garagePart+delta,int(garageParts[std::size_t(garageKind)].size()));
}
void Frontend::selectGarageTransmission(){
    selectSavedCarTransmission(false);garageTransmission=true;
}
int Frontend::garageShownCar()const{
    if((garagePage==GaragePage::Select||garagePage==GaragePage::Delete||garagePage==GaragePage::Confirm)&&
        garageCar>=0&&garageCar<int(garageCars.size()))return int(garageCars[std::size_t(garageCar)]);
    return int(garageCurrent);
}
void Frontend::changeGarage(int delta){
    garageNote.clear();
    switch(garagePage){
    case GaragePage::Menu:garageItem=wrapped(garageItem+delta,4);break;
    case GaragePage::Tuning:garageExterior=wrapped(int(garageExterior)+delta,2)!=0;break;
    case GaragePage::Confirm:case GaragePage::PartConfirm:garageYes=wrapped(int(garageYes)+delta,2)!=0;break;
    case GaragePage::Parts:{
        if(garageKind<0)break;
        int next=garageKind; // Greyed kinds are stepped over.
        do next=wrapped(next+delta,garageKinds);while(garageParts[std::size_t(next)].empty());
        if(next!=garageKind)selectGarageKind(next);
        break;}
    case GaragePage::Select:case GaragePage::Delete:
        garagePaint=-1;
        if(!garageCars.empty())garageCar=wrapped(garageCar+delta,int(garageCars.size()));break;
    }
}
void Frontend::backGarage(){
    if(carConfirmationFrame>=0||garageBackFrame>=0||garageRequest!=GarageRequest::None)return;
    if(garagePage==GaragePage::Confirm){openGaragePage(GaragePage::Delete);return;}
    if(garagePage==GaragePage::PartConfirm){openGaragePage(GaragePage::Parts);return;}
    garageBackFrame=0;
}
void Frontend::confirmGarage(){
    if(garageBackFrame>=0||garageRequest!=GarageRequest::None)return;
    garageNote.clear();
    if((garagePage==GaragePage::Select||garagePage==GaragePage::Delete)&&garageCars.empty())return;
    if(garagePage==GaragePage::Delete&&unsigned(garageShownCar())==garageCurrent){
        garageNote=garageCars.size()<2?"This is your only car, so it cannot be deleted.":"This is your current car. Select another car first.";
        return;
    }
    if(garagePage==GaragePage::Parts){
        const auto* part=garageShownPart();
        if(!part)garageNote="There are no exterior parts for this car.";
        else if(part->fitted)garageNote=part->removes?"This car has no sticker.":"This part is already fitted.";
        else if(!garagePartsOpen)garageNote=part->price?"Parts are sold after this car's first set of tune ups.":"This opens after this car's first set of tune ups.";
        else if(part->price>garageBalance)garageNote="You need "+std::to_string(part->price-garageBalance)+" more points.";
        if(!garageNote.empty())return;
    }
    carConfirmationFrame=0;
}
void Frontend::finishGarageConfirm(){
    carConfirmationFrame=-1;
    switch(garagePage){
    case GaragePage::Menu:
        if(garageItem==0){garageExterior=false;openGaragePage(GaragePage::Tuning);}
        else if(garageItem==1)openGaragePage(GaragePage::Select);
        else if(garageItem==2)garageRequest=GarageRequest::NewCar;
        else openGaragePage(GaragePage::Delete);
        carFrame=0;break;
    case GaragePage::Tuning:
        if(garageExterior){openGaragePage(GaragePage::Parts);carFrame=0;}
        else garageRequest=GarageRequest::TuneUp;
        break;
    case GaragePage::Parts:
        if(const auto* part=garageShownPart();part&&!part->price)garageRequest=GarageRequest::BuyPart; // Free, and easily undone.
        else openGaragePage(GaragePage::PartConfirm); // Always opens on No.
        break;
    case GaragePage::PartConfirm:
        if(garageYes)garageRequest=GarageRequest::BuyPart;
        openGaragePage(GaragePage::Parts);break;
    case GaragePage::Select:garageRequest=GarageRequest::SelectCar;break;
    case GaragePage::Delete:openGaragePage(GaragePage::Confirm);break; // Always opens on No.
    case GaragePage::Confirm:
        if(garageYes)garageRequest=GarageRequest::DeleteCar;else openGaragePage(GaragePage::Delete);
        break;
    }
}
bool Frontend::advanceGarage(){
    if(garageBackFrame>=0&&++garageBackFrame>=garageFadeFrames){
        garageBackFrame=-1;
        if(garagePage!=GaragePage::Menu){openGaragePage(garagePage==GaragePage::Parts?GaragePage::Tuning:GaragePage::Menu);carFrame=0;return false;}
        stage=FrontendStage::Mode;synchronizeStage();return true;
    }
    if(carConfirmationFrame>=0&&++carConfirmationFrame>=garageConfirmFrames)finishGarageConfirm();
    return false;
}
// Sentences are kept in English and turned over here, so a change of language
// shows at once. Names of cars and parts pass through unchanged.
std::string Frontend::garageWords(std::string_view english)const{
    if(!garageJapanese())return std::string(english);
    for(const auto& row:garageWordsJapanese){
        std::array<std::string_view,2> kept{};std::size_t held=0;auto rest=english;auto pattern=row[0];bool match=true;
        while(match){
            const auto hole=pattern.find('%');const auto fixed=pattern.substr(0,hole);
            if(!rest.starts_with(fixed)){match=false;break;}
            rest.remove_prefix(fixed.size());
            if(hole==std::string_view::npos){match=rest.empty();break;}
            pattern.remove_prefix(hole+1);const auto next=pattern.substr(0,pattern.find('%'));
            const auto end=next.empty()?rest.size():pattern.size()==next.size()?(rest.ends_with(next)?rest.size()-next.size():std::string_view::npos):rest.find(next);
            if(end==std::string_view::npos||!end||held==kept.size()){match=false;break;}
            kept[held++]=rest.substr(0,end);rest.remove_prefix(end);
        }
        if(!match)continue;
        std::string out;
        for(std::size_t i=0;i<row[1].size();++i)
            if(row[1][i]=='%'&&i+1<row[1].size())out+=garageWords(kept[std::size_t(row[1][++i]-'1')]);else out+=row[1][i];
        return out;
    }
    if(english.size()>2&&english.front()=='*'&&english.back()=='*'&&english.substr(1,english.size()-2).find('*')==std::string_view::npos)
        return "*"+garageWords(english.substr(1,english.size()-2))+"*";
    return std::string(english);
}
void Frontend::drawGarageArt(std::vector<std::uint32_t>& target,int index,float x,float y,float opacity){
    const auto& image=(garageJapanese()?garageArtJapanese:garageArt).at(std::uint32_t(index));
    compositeImage(target,640,480,image,x,y,float(image.width),float(image.height),opacity);
}
void Frontend::drawGarageCentered(std::vector<std::uint32_t>& target,int index,float x,float y){
    const auto& image=(garageJapanese()?garageArtJapanese:garageArt).at(std::uint32_t(index));
    drawGarageArt(target,index,x-image.width*.5f,y-image.height*.5f);
}
// '*' switches between white and the yellow the game uses for POINTS.
void Frontend::drawGarageText(std::vector<std::uint32_t>& target,std::string_view english,float x,float y,float size,float maxWidth){
    const auto& font=garageFont();const std::string words=garageWords(english);std::string_view text=words;
    std::string plain;for(char c:text)if(c!='*')plain+=c;
    const float full=font.width(plain,size);if(full>maxWidth)size*=maxWidth/full;
    bool yellow=false;
    while(!text.empty()){
        const auto end=text.find('*');const auto part=text.substr(0,end);
        if(!part.empty()){
            font.paint(target,640,480,part,x,y,size,yellow?0xffffd600u:0xffffffffu,0xff000000u,1.f);
            x+=font.width(part,size);
        }
        if(end==std::string_view::npos)break;
        text.remove_prefix(end+1);yellow=!yellow;
    }
}
const std::vector<std::uint32_t>& Frontend::paintGarage(){
    const bool lit=carConfirmationFrame<0||(carConfirmationFrame&6);
    const bool cars=garagePage==GaragePage::Select||garagePage==GaragePage::Delete||garagePage==GaragePage::Confirm;
    std::vector<int> key{int(stage),int(garageJapanese()),int(garagePage),garageItem,garageCar,int(garageExterior),int(garageYes),int(lit),
        int(garageCurrent),int(garageCars.size()),garagePage==GaragePage::Menu?int((carFrame/16)&1):0,
        movingPage()&&!unityUiEnabled()?int(menuBackdropFrame):0,
        choosingGarageColor()?int(selectedColor()):-1,garagePaint,car,garageKind,garagePart,int(garageBalance),int(garagePartsOpen)};
    for(const auto& list:garageParts){key.push_back(int(list.size()));for(const auto& part:list)key.push_back(int(part.index*2+unsigned(part.fitted)+part.price*2048));}
    for(const auto& text:{garageNote,garageInfo[0],garageInfo[1],garagePoints})key.push_back(int(std::hash<std::string>{}(text)));
    if(key==previousKey)return pixels;
    previousKey=key;previousMotionKey.clear();++canvasRevision;
    constexpr int width=640,height=480;
    if(garagePage!=GaragePage::Menu){pixels.assign(std::size_t(width)*height,0xff000000u);unityUiClear(pixels.data(),width,height,0xff000000u);}
    else{
        beginMovingPage();
        drawGarageArt(pixels,GaragePageArt,135,383);
        for(int i=0;i<4;++i){
            const float y=float(236+i*152)*garagePx;
            if(i==garageItem){
                drawGarageArt(pixels,(lit?GaragePlateLit:GaragePlatePlain)+i,140*garagePx,y-60*garagePx);
                drawGarageArt(pixels,GarageArrow,((carFrame/16)&1?88:82)*garagePx,y+6*garagePx);
            }else drawGarageArt(pixels,GaragePlate+i,200*garagePx,y);
        }
        static constexpr std::array<std::array<const char*,2>,4> details{{
            {"Fit new parts to your current car.","Tune Up needs enough *POINTS*. Exterior parts cost *POINTS*."},
            {"Choose which of your cars to drive.","Each car keeps its own *PARTS* and *POINTS*."},
            {"Add another car to your garage.","Pick a make, a model and a body color."},
            {"Remove a car you no longer want.","Its *PARTS* and *POINTS* go with it."}}};
        for(int i=0;i<2;++i)drawGarageText(pixels,details[std::size_t(garageItem)][std::size_t(i)],151,float(406+i*16),11.5f,346);
        if(!garageNote.empty())drawGarageText(pixels,"*"+garageNote+"*",151,440,11.f,346);
        drawGarageArt(pixels,GarageHead,0,0);
        return pixels;
    }
    draw("v3sS00common",46,width,height);draw("v3sS00common",20,width,height);draw("v3sS00common",54,width,height);draw("v3sS05cars",42,width,height);
    const bool paints=garagePage==GaragePage::Select&&!garageCars.empty();
    if(paints)draw("v3sS05cars",43,width,height); // The arcade's BODY COLOR strip.
    draw("v3sS05cars",0,width,height);draw("v3sS05cars",carNameChunk(garageShownCar()),width,height);
    if(paints)drawCarColorIndicator(width,height,selectedColor(),original::carPaintCount);
    if(garagePage==GaragePage::Parts||garagePage==GaragePage::PartConfirm){drawGarageParts();return pixels;}
    drawGarageArt(pixels,GarageHead+(garagePage==GaragePage::Select?1:garagePage==GaragePage::Tuning?2:3),0,0);
    const float noteX=paints?85.f:27.f; // Clear of the strip.
    if(cars){
        const int count=int(garageCars.size()),visible=std::min(count,5);
        const int first=std::clamp(garageCar-2,0,count-visible);
        float x=26;
        for(int row=0;row<visible;++row){
            const int index=first+row;const bool selected=index==garageCar;const float half=selected?64.f:56.f;
            x+=half;
            if(selected&&lit)draw("v3sS05cars",36,width,height,x,126);
            draw("v3sS00minicar",carImageChunk(int(garageCars[std::size_t(index)])),width,height,x,128,selected?1.f:.7f);
            x+=half;
        }
        if(count)drawGarageText(pixels,"CAR "+std::to_string(garageCar+1)+" / "+std::to_string(count),noteX,178,13,200);
        if(count&&garageCars[std::size_t(garageCar)]==garageCurrent)drawGarageArt(pixels,GarageCurrentTag,480,165);
    }else{
        drawGarageCentered(pixels,garageExterior?GarageTuneUp:lit?GarageTuneUp+1:GarageWordPlain,187,127);
        drawGarageCentered(pixels,!garageExterior?GarageExterior:lit?GarageExterior+1:GarageWordPlain+1,458,128);
        drawGarageText(pixels,garagePoints,27,178,13,400);
        drawGarageText(pixels,garageInfo[garageExterior?1:0],27,197,12,586);
    }
    if(!garageNote.empty())drawGarageText(pixels,"*"+garageNote+"*",noteX,cars?197.f:216.f,12,430);
    else if(paints&&garagePaint>=0)drawGarageText(pixels,"Press *OK* to keep this color.",noteX,197,12,430);
    return pixels;
}
void Frontend::drawGarageParts(){
    static constexpr std::array<const char*,garageKinds> kinds{"HOOD","MIRRORS","SPOILER","MUFFLER","WHEELS","STICKER"};
    const auto kindName=[&](int kind){return kind==0&&garageRoof?"ROOF":kinds[std::size_t(kind)];};
    const bool lit=carConfirmationFrame<0||(carConfirmationFrame&6);
    drawGarageArt(pixels,PartHead,0,0);
    for(int pass=0;pass<2;++pass)for(int i=0;i<garageKinds;++i){ // The chosen one last: its glow lies over its neighbours.
        const bool chosen=i==garageKind,none=garageParts[std::size_t(i)].empty();if(chosen!=(pass==1))continue;
        const float x=float(24+i*100),y=98;
        if(chosen&&lit)drawGarageArt(pixels,PartTileLit+i,x-60*garagePx,y-60*garagePx);
        else drawGarageArt(pixels,(none?PartTileGrey:PartTile)+i,x,y);
        const std::string word=garageWords(kindName(i));
        garageFont().paint(pixels,640,480,word,x+46-garageFont().width(word,11)*.5f,149,11,none?0xff60626au:chosen?0xffffd600u:0xffffffffu,0xff000000u,1.f);
    }
    const auto* part=garageShownPart();
    if(!part){
        drawGarageText(pixels,"There are no exterior parts for this car.",27,178,13,400);
        return;
    }
    drawGarageText(pixels,garageWords(kindName(garageKind))+" "+std::to_string(garagePart+1)+" / "+std::to_string(garageParts[std::size_t(garageKind)].size()),27,178,13,200);
    drawGarageText(pixels,part->from.empty()?part->name:"FROM  *"+part->from+"*",27,197,part->from.empty()?15.f:13.f,250); // Another car's wheels.
    // The maker's badge and "... TYPE" words the arcade's shop shows for this part.
    if(part->logo>=0)draw("v3sS07tune",part->logo,640,480,91,240);
    if(part->type>=0)draw("v3sK12shop",part->type,640,480,26,268);
    float y=304;
    if(part->removes)drawGarageText(pixels,"It will not be offered after races.",27,219,12,200);
    drawGarageText(pixels,part->fitted?part->removes?"*CHOSEN NOW*":"*FITTED NOW*":part->price?"PRICE  *"+std::to_string(part->price)+"*":"PRICE  *FREE*",27,y,13,200);
    drawGarageText(pixels,"YOUR POINTS",27,y+18,13,100);drawGarageText(pixels,"*"+std::to_string(garageBalance)+"*",27,y+34,13,100); // Two lines: long cars reach the text.
    if(!garageNote.empty())drawGarageText(pixels,"*"+garageNote+"*",250,178,13,370);
}
void Frontend::paintGarageRoom(std::vector<std::uint32_t>& target,int width,int height){
    pixels.swap(target);pixels.assign(std::size_t(width)*height,0xff000000u);unityUiClear(pixels.data(),width,height,0xff000000u);
    draw("v3sS00common",46,width,height,-22,-180,1.07f);pixels.swap(target);   // the room starts below the menus' header
}
// Drawn over the live car, on its own 640x480 layer.
const std::vector<std::uint32_t>& Frontend::paintGarageQuestion(){
    const bool lit=carConfirmationFrame<0||(carConfirmationFrame&6);
    const auto* part=garagePage==GaragePage::PartConfirm?garageShownPart():nullptr;
    const std::vector<int> key{int(garageJapanese()),garageShownCar(),int(garageYes),int(lit),part?int(part->index):-1};
    if(key==garageQuestionKey&&!garageQuestion.empty())return garageQuestion;
    garageQuestionKey=key;garageQuestion.assign(640*480,0);unityUiClear(garageQuestion.data(),640,480);
    menuRect(garageQuestion,640,480,0,88,640,392,0x9000000a);
    drawGarageArt(garageQuestion,part?PartBox:GarageBox,190*garagePx,400*garagePx);
    const std::string name=garageWords(part?part->name:garageCarName);
    drawGarageText(garageQuestion,name,320-garageFont().width(name,15)*.5f,246,15,420);
    const std::string warning=garageWords(part?"It costs "+std::to_string(part->price)+" of your "+std::to_string(garageBalance)+" points.":"Its parts and points will be lost.");
    drawGarageText(garageQuestion,"*"+warning+"*",320-garageFont().width(warning,12)*.5f,270,12,420);
    drawGarageCentered(garageQuestion,!garageYes?GarageYesArt:lit?GarageYesArt+1:GarageWordPlain+2,227,322);
    drawGarageCentered(garageQuestion,garageYes?GarageNoArt:lit?GarageNoArt+1:GarageWordPlain+3,404,321);
    return garageQuestion;
}
// The fourth tile and the arrows that show the list goes on.
const std::vector<std::uint32_t>& Frontend::paintGarageTile(const std::vector<std::uint32_t>& mode){
    if(!garageOffered||!garageAvailable())return mode;
    garageModeCanvas=mode;unityUiCopy(garageModeCanvas.data(),mode.data(),640,480);
    if(!garageTile){drawGarageArt(garageModeCanvas,GarageTileDown,600,358);return garageModeCanvas;}
    if(moreTile){paintMoreTile();return garageModeCanvas;}
    if(storyTile){
        if(const float dim=1.f-2.f*modeConfirmationPhase;dim>0)drawMoreArt(garageModeCanvas,MoreGarageDim,0,183,dim);
        drawStoryArt(garageModeCanvas,modeTileLit()?StoryTile:StoryTilePlain,0,279);
        if(const float burns=modeTileBurns();burns>0)drawStoryArt(garageModeCanvas,StoryTileBurning,0,279,1,burns);
        drawGarageArt(garageModeCanvas,GarageTileUp,600,90);if(moreAvailable())drawGarageArt(garageModeCanvas,GarageTileDown,600,358);
        const bool japanese=storyJapanese();
        drawStoryText(garageModeCanvas,japanese?"拓海のハチロクで原作の*名場面*を走る。":"Race the manga's story in *Takumi's Eight-Six*.",151,404,13.f,346,0xffffffffu);
        drawStoryText(garageModeCanvas,japanese?"クリアした記録はセーブごとに残る。":"Each save keeps its own progress.",151,419,13.f,346,0xffffffffu);
        return garageModeCanvas;
    }
    drawGarageArt(garageModeCanvas,modeTileLit()?GarageTile:GarageTilePlain,0,279);
    if(const float burns=modeTileBurns();burns>0)drawGarageArt(garageModeCanvas,GarageTileBurning,0,279,burns);
    drawGarageArt(garageModeCanvas,GarageTileUp,600,90);
    if(storyAvailable()||moreAvailable())drawGarageArt(garageModeCanvas,GarageTileDown,600,358);
    drawGarageText(garageModeCanvas,"*Tune up* your cars and fit new *PARTS*.",151,404,13.f,346);
    drawGarageText(garageModeCanvas,"You can also add another car or delete one.",151,419,13.f,346);
    return garageModeCanvas;
}
// Unity draws the pattern once under the whole screen (Frontend::paint), so
// the page itself starts empty. The pixel path keeps its copy in the page.
void Frontend::beginMovingPage(){
    pixels.assign(640*480,0xff000000u);unityUiClear(pixels.data(),640,480);
    if(!unityUiEnabled()&&gasstandLoaded)gasstand.paintMenuBackdrop(pixels,640,480,menuBackdropFrame);
}
// Select a Save: five slots with the drivers' names. Cars belong to the garage.
const std::vector<std::uint32_t>& Frontend::paintSaves(){
    const int language=addedLanguage();const bool translated=language&&localizedMenuFonts[language-1].ready();
    const auto& font=translated?localizedMenuFonts[language-1]:menuFont;
    const bool lit=garageTileLit(),art=garageAvailable();
    std::vector<int> key{int(stage),language,int(garageJapanese()),saveSelected,int(lit),int(saveDeleteEnabled),int(saveDeleteOpen),saveDeleteSelected,int(saveDeleteFailed),
        int((carFrame/16)&1),unityUiEnabled()?0:int(menuBackdropFrame)};
    for(const auto& file:saveFiles){key.push_back(int(file.used));key.push_back(int(file.level));key.push_back(int(file.playedSeconds));
        key.push_back(int(std::hash<std::string>{}(file.name+file.car+file.lastPlayed)));}
    if(key==previousKey)return pixels;
    previousKey=key;previousMotionKey.clear();++canvasRevision;
    constexpr int width=640,height=480;
    constexpr std::uint32_t white=0xffffffffu,yellow=0xffffd600u,grey=0xff8c909cu;
    beginMovingPage();
    const auto piece=[&](int index,float x,float y,float w,float h){
        if(art)drawGarageArt(pixels,index,x,y);
        else menuRect(pixels,width,height,int(x),int(y),int(w),int(h),index==SaveSlotLit?menuRaised:menuInk);
    };
    const auto text=[&](std::string_view value,float x,float y,float size,std::uint32_t color,float room=1000.f){
        const float full=font.width(value,size);if(full>room)size*=room/full;
        font.paint(pixels,width,height,value,x,y,size,color,0xff000000u,1.f);return x+font.width(value,size);
    };
    const auto label=[&](std::string_view english,std::string_view translation){return translated?customMenuText(translation,language):english;};
    const auto name=[&](const std::string& value,float x,float y,float size,float room){
        if(paintSaveName)paintSaveName(pixels,width,height,value,x,y,size,room);else text(value,x,y,size,white,room);
    };
    for(int i=0;i<int(saveFiles.size());++i){
        const auto& file=saveFiles[std::size_t(i)];const bool selected=i==saveSelected&&!saveDeleteOpen;const float y=float(saveRowTop+i*saveRowPitch);
        if(selected&&art){
            drawGarageArt(pixels,lit?SaveSlotLit:SaveSlotPlain,89-60*garagePx,y-60*garagePx);
            drawGarageArt(pixels,GarageArrow,(carFrame/16)&1?39.f:36.f,y);
        }else piece(selected?SaveSlotLit:SaveSlotOff,89,y,462,44);
        text(std::to_string(i+1),160,y+11,20,selected?yellow:grey);
        if(file.used)name(file.name,196,y+11,22,280);
        else text(label("EMPTY SLOT","EMPTY SLOT"),196,y+14,15,grey,280);
    }
    const auto& chosen=saveFiles[std::size_t(std::clamp(saveSelected,0,int(saveFiles.size())-1))];
    piece(SaveDetails,135,383,373,78);
    if(chosen.used){
        float x=text(label("Car","LAST USED CAR"),151,406,12,white);text(chosen.car,x+7,406,12,yellow,180);
        x=text(label("Play time","PLAY TIME"),151,421,12,white);x=text(formatPlayTime(chosen.playedSeconds),x+7,421,12,yellow);
        if(chosen.level){x=text(label("Level","LEVEL"),x+18,421,12,white);text(std::to_string(chosen.level),x+7,421,12,yellow);}
        x=text(label("Last played","LAST PLAYED"),151,436,12,white);text(chosen.lastPlayed.empty()?std::string("----/--/--"):chosen.lastPlayed,x+7,436,12,yellow);
        if(saveDeleteEnabled&&!saveDeleteOpen&&art)drawGarageArt(pixels,SaveDeleteHint,355,432);
    }else text(label("Start here with a new driver.","NEW DRIVER"),151,406,12,white);
    piece(SaveHead,0,0,640,88);
    if(!art)text(label("SAVE SELECT","SAVE SELECT"),42,31,30,white);
    if(saveDeleteOpen){
        piece(SaveBox,190*garagePx,400*garagePx,471,191);
        const auto middle=[&](std::string_view value,float y,float size,std::uint32_t color){text(value,320-font.width(value,size)*.5f,y,size,color);};
        const float size=20,wide=float(chosen.name.size())*size;
        if(paintSaveName&&std::none_of(chosen.name.begin(),chosen.name.end(),[](unsigned char c){return c>=128;}))name(chosen.name,320-wide*.5f,243,size,300);
        else if(paintSaveName)name(chosen.name,270,243,size,100);
        else middle(chosen.name,243,size,white);
        if(saveDeleteFailed)middle(label("The save could not be deleted.","COULD NOT DELETE SAVE"),270,12,yellow);
        else middle(label("Every car in it will be lost. This cannot be undone.","ARE YOU SURE?"),270,12,yellow);
        if(art){
            drawGarageCentered(pixels,saveDeleteSelected==1?GarageYesArt+1:GarageYesArt,227,322);
            drawGarageCentered(pixels,saveDeleteSelected==0?GarageNoArt+1:GarageNoArt,404,321);
        }else{text(label("YES","YES"),205,310,22,saveDeleteSelected==1?yellow:grey);text(label("NO","NO"),390,310,22,saveDeleteSelected==0?yellow:grey);}
    }
    return pixels;
}
