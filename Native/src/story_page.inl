// The Story page: the PS2 chapter's stages on this game's own plates. It only
// shows and chooses; story_host.inl plays the scenes and the races.
// Pictures: story/story.idastex (Tools/special-stage/art.py).
namespace {
constexpr float storyRowTop=97,storyRowPitch=49,storyDetailsTop=302;
}
bool Frontend::storyAvailable(){
    if(!moreAvailable())return false;
    if(!storyChecked){
        storyChecked=true;
        for(const char* folder:{"story","data/original_assets/story","../ArcadeAccuracy/story"}){
            const auto at=projectRoot/folder;std::error_code ec;
            if(!std::filesystem::is_regular_file(at/"story.txt",ec))continue;
            // Anything missing or damaged leaves the menus without a story.
            try{
                auto chapter=StoryChapter::load(at);auto art=NativeTextureBank::load(at/"story.idastex");
                auto japanese=NativeTextureBank::load(at/"story-ja.idastex");
                if(art.size()!=StoryArtCount||japanese.size()!=StoryArtCount)continue;
                story=std::move(chapter);storyArts={std::move(art),std::move(japanese)};storyReady=true;
                if(std::filesystem::is_regular_file(at/"hud.idastex",ec))try{storyDisplay.load(at/"hud.idastex");}catch(const std::exception&){}
                break;
            }catch(const std::exception&){}
        }
    }
    return storyReady;
}
bool Frontend::openStory(){
    if(stage!=FrontendStage::Mode||!storyTile||!inputReady())return false;
    carConfirmationFrame=0;return true;
}
void Frontend::changeStory(int delta){storyNote={};storyChosen=wrapped(storyChosen+delta,int(story.stages.size()));}
bool Frontend::storyOpen(int index)const{return index==0||(storyCleared>>(index-1)&1u);}
void Frontend::confirmStory(){
    if(garageBackFrame>=0)return;
    if(!storyOpen(storyChosen)){storyNote={"Clear the stage before this one first.","前のステージをクリアするとひらく。"};return;}
    carConfirmationFrame=0;
}
bool Frontend::advanceStoryPage(){
    if(garageBackFrame>=0&&++garageBackFrame>=garageFadeFrames){garageBackFrame=-1;stage=FrontendStage::Mode;synchronizeStage();return true;}
    if(carConfirmationFrame>=0&&++carConfirmationFrame>=garageConfirmFrames){storyRequest=storyChosen;carConfirmationFrame=-1;return true;}
    return false;
}
void Frontend::drawStoryArt(std::vector<std::uint32_t>& target,int index,float x,float y,float scale,float opacity){
    const auto& image=storyArt().at(std::uint32_t(index));
    compositeImage(target,640,480,image,x,y,float(image.width)*scale,float(image.height)*scale,opacity);
}
// '*' switches to yellow, as on the garage pages.
float Frontend::drawStoryText(std::vector<std::uint32_t>& target,std::string_view text,float x,float y,float size,float room,std::uint32_t color){
    const auto& font=storyFont();std::string plain;for(char c:text)if(c!='*')plain+=c;
    const float full=font.width(plain,size);if(full>room)size*=room/full;
    bool yellow=false;
    while(!text.empty()){
        const auto end=text.find('*');const auto part=text.substr(0,end);
        if(!part.empty()){font.paint(target,640,480,part,x,y,size,yellow?0xffffd600u:color,0xff000000u,1.f);x+=font.width(part,size);}
        if(end==std::string_view::npos)break;
        text.remove_prefix(end+1);yellow=!yellow;
    }
    return x;
}
const std::vector<std::uint32_t>& Frontend::paintStory(){
    const bool lit=garageTileLit(),japanese=storyJapanese();const std::size_t words=japanese?1:0;
    std::vector<int> key{int(stage),int(japanese),storyChosen,int(lit),int(storyCleared),int((carFrame/16)&1),unityUiEnabled()?0:int(menuBackdropFrame),
        int(std::hash<std::string>{}(storyNote[words]))};
    if(key==previousKey)return pixels;
    previousKey=key;previousMotionKey.clear();++canvasRevision;beginMovingPage();
    const auto say=[&](const char* english,const char* translation){return std::string(japanese?translation:english);};
    const int count=int(story.stages.size()),first=std::clamp(storyChosen-2,0,std::max(0,count-4));
    for(int row=0;row<4&&first+row<count;++row){
        const int i=first+row;const float y=storyRowTop+float(row)*storyRowPitch;const bool chosen=i==storyChosen,open=storyOpen(i);
        if(chosen){
            drawGarageArt(pixels,lit?SaveSlotLit:SaveSlotPlain,89-60*garagePx,y-60*garagePx);
            drawGarageArt(pixels,GarageArrow,(carFrame/16)&1?39.f:36.f,y);
        }else drawGarageArt(pixels,SaveSlotOff,89,y);
        const auto color=!open?0xff60626au:chosen?0xffffffffu:0xffc4c6ccu;
        drawStoryText(pixels,std::to_string(i+1),158,y+12,19,30,chosen&&open?0xffffd600u:!open?0xff60626au:0xff8c909cu);
        drawStoryText(pixels,open?story.stages[std::size_t(i)].name[words]:say("LOCKED","未クリア"),184,y+13,17,238,color);
        if(const int rank=storyRanks[std::size_t(i)];(storyCleared>>i&1u)&&rank)drawStoryArt(pixels,StoryRankS+4-rank,440,y+8,.85f);
        else if(storyCleared>>i&1u)drawStoryText(pixels,say("*CLEAR*","*クリア*"),430,y+15,13,52,0xffffd600u);
    }
    const auto& chosen=story.stages[std::size_t(storyChosen)];const bool open=storyOpen(storyChosen);const float y=storyDetailsTop;
    drawStoryArt(pixels,StoryDetails,89,y);
    drawStoryText(pixels,story.name[words],258,y+6,12,280,0xffc4c6ccu);
    const auto& map=storyArt().at(StoryMap);constexpr float scale=.36f;const float mx=404,my=y+30;
    if(open){
        drawStoryText(pixels,chosen.goal[words],103,y+29,14,300,0xffffffffu);
        const float gap=japanese?58.f:52.f;float line=y+57;
        const auto fact=[&](const std::string& name,const std::string& value){drawStoryText(pixels,name,103,line,12,gap,0xffc4c6ccu);drawStoryText(pixels,"*"+value+"*",103+gap,line,12,240,0xffffd600u);line+=18;};
        fact(say("Course","コース"),[&]{switch(chosen.course){case 4:return say("Happogahara","八方ヶ原");case 5:return say("Irohazaka","いろは坂");case 6:return say("Shomaru","正丸");case 11:return say("Enna","塩那");case 14:return say("Momiji Line","もみじライン");case 13:return say("Usui Pass","碓氷峠");case 12:return say("Myogi","妙義");case 2:return say("Akagi","赤城");default:return say("Akina","秋名");}}()+(chosen.downhill?say(" Downhill"," 下り"):say(" Uphill"," 上り"))+(chosen.night?say(" / Night"," ／ 夜"):say(" / Day"," ／ 昼"))+(chosen.wet?say(" / Rain"," ／ 雨"):""));
        fact(say("Car","車"),chosen.driver==1?say("Tsukamoto's 180SX","塚本の１８０ＳＸ"):chosen.driver==8||chosen.driver==28?say("Keisuke's RX-7 FD3S","啓介のＦＤ"):chosen.driver==12?say("Ryosuke's RX-7 FC3S","涼介のＦＣ"):say("Takumi's AE86 Trueno","拓海のハチロク"));
        if(chosen.enemy>=0){
            const auto who=[&]{switch(chosen.enemy){
                case 1:return say("Kenji, 180SX","健二 １８０ＳＸ");case 2:return say("Shingo Shoji, EG6","庄司慎吾 ＥＧ６");
                case 3:return say("Toru Suetsugu, Roadster","末次トオル ロードスター");case 4:return say("Atsuro Kawai, R34 GT-R","川井淳郎 Ｒ３４ＧＴ－Ｒ");
                case 16:return say("Kai Kogashiwa, MR2","小柏カイ ＭＲ２");case 18:return say("Daiki Ninomiya, Civic","二宮大輝 シビック");
                case 19:return say("Sakai, Integra","酒井 インテグラ");case 20:return say("Tomoyuki Tachi, Civic","舘智幸 シビック");
                case 23:return say("Wataru Akiyama, Levin","秋山渉 レビン");case 30:return say("Bunta Fujiwara, Impreza","藤原文太 インプレッサ");
                case 10:return say("Takeshi Nakazato, R32 GT-R","中里毅 Ｒ３２ＧＴ－Ｒ");case 12:return say("Ryosuke Takahashi, FC3S","高橋涼介 ＦＣ");
                case 5:return say("Mako & Sayuki, Sil-80","真子と沙雪 シルエイティ");case 7:return say("Kenta Nakamura, S14","中村賢太 Ｓ１４");
                case 9:return say("Black S13 Silvia","黒のＳ１３シルビア");case 11:case 15:return say("Kyoichi Sudo, Evo III","須藤京一 エボＩＩＩ");
                case 14:return say("Seiji Iwaki, Evo IV","岩城清次 エボＩＶ");
                default:return say("Keisuke Takahashi, FD3S","高橋啓介 ＦＤ");}}();
            fact(chosen.rule==StoryStage::Rule::Time?say("Leading","先導"):say("Rival","相手"),who);
        }
        const int road=chosen.course==13?0:chosen.course==12?1:chosen.course==2?2:chosen.course==5?3:chosen.course==6?4:chosen.course==4?5:chosen.course==11?6:chosen.course==14?7:-1;
        drawStoryArt(pixels,road<0?int(StoryMap):StoryRoadMaps+road,mx,my,scale);
        // The road's two ends on the disc's map: the foot is on the left, the lake at the top.
        float footX=mx-10,footY=my+float(map.height)*scale*.92f,lakeX=mx+float(map.width)*scale-14,lakeY=my-6;
        if(road>=0){ // Top and foot of the other roads, in their pictures (art.py prints them); the words go beside them.
            static constexpr std::array<std::array<float,4>,8> ends{{{15,213,345,106},{22,200,228,55},{306,15,44,275},{15,215,345,206},{56,261,305,67},{15,192,345,69},{296,68,58,208},{264,15,134,295}}};const auto& e=ends[std::size_t(road)];
            const auto beside=[&](float x,float y,float& outX,float& outY){outX=std::clamp(mx+x*scale+(x<180?-34.f:6.f),mx-34.f,mx+128.f);outY=my+y*scale-6;};
            beside(e[0],e[1],lakeX,lakeY);beside(e[2],e[3],footX,footY);
        }
        drawStoryText(pixels,chosen.downhill?"*START*":"*GOAL*",std::min(lakeX,518.f),lakeY,10,40,0xffffd600u);
        drawStoryText(pixels,chosen.downhill?"*GOAL*":"*START*",std::min(footX,518.f),footY,10,40,0xffffd600u);
    }else drawStoryText(pixels,say("This stage is still locked.","このステージはまだひらいていません。"),103,y+29,14,300,0xffffffffu);
    if(!storyNote[words].empty())drawStoryText(pixels,"*"+storyNote[words]+"*",103,y+130,12,430,0xffffd600u);
    else drawStoryText(pixels,say("*START* skips a scene.","*スタート*でシーンをスキップ"),103,y+130,12,300,0xffc4c6ccu);
    drawStoryArt(pixels,StoryHead,0,0);
    return pixels;
}
