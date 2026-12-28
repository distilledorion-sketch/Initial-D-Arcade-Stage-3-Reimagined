// Two more pages: the four-pass run (four roads one after another in the driver's own car, one total time, after
// Street Stage's), from Time Attack's course selector, and the saved replays, from Select Game Mode. The pages only show and choose; story_host.inl does the rest.
// Pictures: garage/more.idastex (Tools/special-stage/more_art.py), on the Story page's plates and lettering.
namespace {
StoryWords moreCourseName(int course){
    static const std::array<StoryWords,18> names{{{"Myogi","妙義"},{"Usui","碓氷"},{"Akagi","赤城"},{"Akina","秋名"},{"Happogahara","八方ヶ原"},{"Irohazaka","いろは坂"},
        {"Shomaru","正丸"},{"Tsuchisaka","土坂"},{"Akina Snow","秋名 雪"},{"Hakone","箱根"},{"Sadamine","定峰"},{"Enna Skyline","塩那"},{"Myogi (Special Stage)","妙義 スペシャルステージ"},
        {"Usui (Special Stage)","碓氷峠 スペシャルステージ"},{"Momiji Line","もみじライン"},{"Tsubaki Line","椿ライン"},{"Gunsai","群サイ"},{"Odawara","小田原"}}};
    return course>=0&&course<int(names.size())?names[std::size_t(course)]:StoryWords{"Added road","追加コース"};
}
StoryWords moreDirection(int course,bool reverse){ // As the replay viewer names them.
    if(course==17)return reverse?StoryWords{"Counterclockwise","左周り"}:StoryWords{"Clockwise","右周り"};
    if(course<2)return reverse?StoryWords{"Clockwise","右周り"}:StoryWords{"Counterclockwise","左周り"};
    if(course==4||course==6||course==7||course==16)return reverse?StoryWords{"Inbound","復路"}:StoryWords{"Outbound","往路"};
    if(course==5&&reverse)return {"Reverse","逆走"};
    return reverse?StoryWords{"Uphill","上り"}:StoryWords{"Downhill","下り"};
}
std::string moreTime(std::uint32_t ticks){char text[24];const auto ms=ticks/6;std::snprintf(text,sizeof text,"%u'%02u\"%03u",ms/60000,ms/1000%60,ms%1000);return text;}
std::string moreCar(int car){return car>=0&&car<int(originalCarNames.size())?std::string(originalCarNames[std::size_t(car)]):std::string("?");}
}
std::string Frontend::passTime(std::uint32_t ticks){return moreTime(ticks);}
std::string Frontend::passCar(int car){return moreCar(car);}
bool Frontend::moreAvailable(){
    if(!garageAvailable())return false;
    if(!moreChecked){
        moreChecked=true;
        for(const char* folder:{"garage","data/original_assets/garage","../ArcadeAccuracy/garage"}){
            const auto at=projectRoot/folder;std::error_code ec;
            if(!std::filesystem::is_regular_file(at/"more.idastex",ec))continue;
            try{
                auto art=NativeTextureBank::load(at/"more.idastex"),japanese=NativeTextureBank::load(at/"more-ja.idastex");
                auto font=MenuFont::load(at,"story-ja-font.bin");
                if(art.size()!=MoreArtCount||japanese.size()!=MoreArtCount||!font.ready())continue;
                moreArts={std::move(art),std::move(japanese)};storyFontJapanese=std::move(font);moreReady=true;break;
            }catch(const std::exception&){}
        }
    }
    return moreReady;
}
void Frontend::drawMoreArt(std::vector<std::uint32_t>& target,int index,float x,float y,float opacity){
    const auto& image=moreArts[storyJapanese()?1:0].at(std::uint32_t(index));compositeImage(target,640,480,image,x,y,float(image.width),float(image.height),opacity);
}
// The last tile, with the two before it turned down above. Without a story those are the arcade's own third and Garage.
void Frontend::paintMoreTile(){
    auto& target=garageModeCanvas;const bool japanese=storyJapanese();
    const float dim=1.f-2.f*modeConfirmationPhase;
    if(storyAvailable()){
        menuRect(target,640,480,0,88,640,191,0xff000000u); // The arcade's own tile must not show through while these go dark.
        if(dim>0){drawMoreArt(target,MoreGarageDim,0,87,dim);drawStoryArt(target,StoryDim,0,183,1,dim);}
    }else if(dim>0)drawMoreArt(target,MoreGarageDim,0,183,dim);
    drawMoreArt(target,modeTileLit()?MoreReplayTile:MoreReplayTile+1,0,279);
    if(const float burns=modeTileBurns();burns>0)drawMoreArt(target,MoreReplayTile+2,0,279,burns);
    drawGarageArt(target,GarageTileUp,600,90);
    drawStoryText(target,japanese?"セーブした*リプレイ*をもう一度見る。":"Watch your saved *REPLAYS* again.",151,404,13.f,346,0xffffffffu);
    drawStoryText(target,japanese?"走りは自動で記録される。":"Races are recorded by themselves.",151,419,13.f,346,0xffffffffu);
}
// Four small maps in the place of one.
void Frontend::drawPassTile(int w,int h,float x,float y,float scale){
    const auto& run=fourPassRuns()[0];const bool japanese=storyJapanese();
    menuRect(pixels,w,h,int(x-48*scale),int(y-32*scale),int(96*scale),int(64*scale),menuPanel);
    for(int i=0;i<4;++i)draw("v3sK01course",courseThumbnailChunk[std::size_t(run.round(std::size_t(i)).course)],w,h,x+(i%2?24.f:-24.f)*scale,y+(i/2?16.f:-16.f)*scale,scale*.5f);
    const std::string text=japanese?"四つの峠":"4 PASSES";const float size=16*scale;
    menuRect(pixels,w,h,int(x-48*scale),int(y-11*scale),int(96*scale),int(22*scale),menuInk);
    storyFont().paint(pixels,w,h,text,x-storyFont().width(text,size)*.5f,y-size*.56f,size,menuWhite,0xff000000u,2*scale);
}
// Both runs: their roads in order, and the best time of each.
void Frontend::drawPassPreview(int w,int h){
    const std::size_t words=storyJapanese()?1:0;const auto& font=storyFont();
    menuRect(pixels,w,h,40,202,560,206,menuInk);menuBorder(pixels,w,h,40,202,560,206,menuAccent);
    font.paint(pixels,w,h,words?"四つの峠を続けて走る":"FOUR PASSES IN A ROW",62,212,22,menuWhite);
    for(std::size_t row=0;row<2;++row){
        const auto& run=fourPassRuns()[row];const float top=246.f+80.f*float(row);
        font.paint(pixels,w,h,run.name[words],62,top+8,20,menuWhite);
        font.paint(pixels,w,h,passBoards[row].empty()?"-'--\"---":passTime(passBoards[row][0].ticks),62,top+34,15,passBoards[row].empty()?menuMuted:0xffffd600u);
        for(int i=0;i<4;++i){
            const int road=run.round(std::size_t(i)).course;const float x=228.f+97.f*float(i);const auto name=moreCourseName(road)[words];
            draw("v3sK01course",courseThumbnailChunk[std::size_t(road)],w,h,x,top+28,.88f);
            if(words)font.paint(pixels,w,h,name,x-font.width(name,12)*.5f,top+59,12,menuWhite);
        }
    }
}
void Frontend::changeMore(int delta){
    moreNote={};
    if(stage==FrontendStage::Passes)passChosen=wrapped(passChosen+delta,2);
    else if(!replayRows.empty())replayChosen=wrapped(replayChosen+delta,int(replayRows.size()));
}
void Frontend::confirmMore(){
    if(garageBackFrame>=0||carConfirmationFrame>=0||(stage==FrontendStage::Replays&&(replayRows.empty()||moreNoteFrames>0)))return;
    carConfirmationFrame=0;
}
bool Frontend::advanceMorePage(){
    if(garageBackFrame>=0&&++garageBackFrame>=garageFadeFrames){garageBackFrame=-1;moreNote={};moreNoteFrames=0;stage=stage==FrontendStage::Passes?FrontendStage::Course:FrontendStage::Mode;synchronizeStage();return true;}
    if(moreNoteFrames>0&&--moreNoteFrames==0)moreNote={};
    if(carConfirmationFrame>=0&&++carConfirmationFrame>=garageConfirmFrames){
        carConfirmationFrame=-1;(stage==FrontendStage::Passes?passRequest:replayRequest)=stage==FrontendStage::Passes?passChosen:replayChosen;return true;
    }
    return false;
}
const std::vector<std::uint32_t>& Frontend::paintMore(){
    const bool lit=garageTileLit(),japanese=storyJapanese(),passes=stage==FrontendStage::Passes;const std::size_t words=japanese?1:0;
    const int count=passes?2:int(replayRows.size()),picked=passes?passChosen:replayChosen,tile=passes?MorePassTile:MoreReplayTile;
    std::vector<int> key{int(stage),int(japanese),picked,count,int(lit),int((carFrame/16)&1),unityUiEnabled()?0:int(menuBackdropFrame),car,int(std::hash<std::string>{}(moreNote[words]))};
    if(!passes&&count)key.push_back(int(std::hash<std::string>{}(replayRows[std::size_t(picked)].path)));
    for(const auto& board:passBoards){key.push_back(int(board.size()));for(const auto& time:board){key.push_back(int(time.ticks));key.push_back(time.car);}}
    if(key==previousKey)return pixels;
    previousKey=key;previousMotionKey.clear();++canvasRevision;beginMovingPage();
    const auto say=[&](const StoryWords& text){return text[words];};
    const int first=std::clamp(picked-2,0,std::max(0,count-4));
    for(int row=0;row<4&&first+row<count;++row){
        const int i=first+row;const float y=storyRowTop+float(row)*storyRowPitch;const bool chosen=i==picked;const auto color=chosen?0xffffffffu:0xffc4c6ccu;
        if(chosen){drawGarageArt(pixels,lit?SaveSlotLit:SaveSlotPlain,89-60*garagePx,y-60*garagePx);drawGarageArt(pixels,GarageArrow,(carFrame/16)&1?39.f:36.f,y);}
        else drawGarageArt(pixels,SaveSlotOff,89,y);
        drawStoryText(pixels,std::to_string(i+1),158,y+12,19,30,chosen?0xffffd600u:0xff8c909cu);
        if(passes){
            drawStoryText(pixels,say(fourPassRuns()[std::size_t(i)].name),190,y+13,17,130,color);
            if(const auto& board=passBoards[std::size_t(i)];!board.empty())drawStoryText(pixels,moreTime(board[0].ticks),398,y+14,15,86,chosen?0xffffd600u:color);
        }else{
            const auto& r=replayRows[std::size_t(i)];
            drawStoryText(pixels,say(moreCourseName(r.condition/2))+" "+say(moreDirection(r.condition/2,r.condition&1)),190,y+13,16,190,color);
            drawStoryText(pixels,moreTime(r.ticks),398,y+14,15,86,chosen?0xffffd600u:color);
        }
    }
    const float y=storyDetailsTop;drawMoreArt(pixels,tile+4,89,y);
    const float gap=japanese?64.f:72.f;float line=y+57;
    const auto fact=[&](const StoryWords& name,const std::string& value,float x,float room){drawStoryText(pixels,say(name),x,line,12,gap,0xffc4c6ccu);drawStoryText(pixels,"*"+value+"*",x+gap,line,12,room,0xffffd600u);line+=18;};
    if(passes){
        const auto& run=fourPassRuns()[std::size_t(picked)];
        drawStoryText(pixels,say({"Drive all four in your *"+moreCar(car)+"*.","*"+moreCar(car)+"*で四つの峠を続けて走りきれ。"}),103,y+29,14,420,0xffffffffu);
        for(int i=0;i<4;++i)fact({"Pass "+std::to_string(i+1),std::to_string(i+1)+"本目"},say(moreCourseName(run.round(std::size_t(i)).course)),103,130);
        const auto& board=passBoards[std::size_t(picked)];line=y+57;
        for(std::size_t i=0;i<passBoardRows;++i,line+=18){
            const bool set=i<board.size();drawStoryText(pixels,std::to_string(i+1),290,line,12,14,0xffc4c6ccu);
            drawStoryText(pixels,set?"*"+moreTime(board[i].ticks)+"*":std::string("-'--\"---"),308,line,12,80,set?0xffffd600u:0xffc4c6ccu);
            if(set)drawStoryText(pixels,moreCar(board[i].car),382,line,12,140,0xffffffffu);
        }
    }else if(count){
        const auto& r=replayRows[std::size_t(picked)];
        const bool faced=r.opponentCar>=0||!r.opponent.empty();
        drawStoryText(pixels,r.mode==1?say({"Online battle","オンラインバトル"}):r.mode==2?say({"Legend of the Street","公道最速伝説"}):say({"Time Attack","タイムアタック"}),103,y+29,14,300,0xffffffffu);
        fact({"Driver","ドライバー"},r.player.empty()?"-":r.player,103,130);fact({"Car","車"},moreCar(r.car),103,130);
        fact({"Road","路面"},(r.night?say({"Night","夜"}):say({"Day","昼"}))+" / "+(r.condition/2==8?say({"Snow","雪"}):r.weather?say({"Rain","雨"}):say({"Dry","晴れ"})),103,130);fact({"Gears","ギア"},r.manual?"MT":"AT",103,130);
        line=y+57;
        if(faced){fact({"Opponent","相手"},r.opponent.empty()?"-":r.opponent,310,140);fact({"Car","車"},moreCar(r.opponentCar),310,140);}
        fact({"Date","日付"},r.date,310,140);
    }else{
        drawStoryText(pixels,say({"There are no replays yet.","リプレイはまだありません。"}),103,y+29,14,420,0xffffffffu);
        drawStoryText(pixels,say({"Drive a Time Attack and it is saved here.","タイムアタックを走るとここに残ります。"}),103,y+57,12,420,0xffc4c6ccu);
    }
    if(!moreNote[words].empty())drawStoryText(pixels,"*"+moreNote[words]+"*",103,y+133,12,430,0xffffd600u);
    drawMoreArt(pixels,tile+3,0,0);
    return pixels;
}
