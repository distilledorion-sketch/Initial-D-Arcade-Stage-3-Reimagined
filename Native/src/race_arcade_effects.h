#pragma once
#include "original_rain_presentation.h"
#include "original_snow_presentation.h"
#include "original_ending_leaves.h"
#include "original_tire_marks.h"
#include "renderer.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <vector>

// Live-race presentation built on the recovered arcade owners. The ending
// replay already used these; races had host approximations instead. Everything
// here is presentation only: a private random stream, no writes to handling,
// race rules, replays or the online simulation.
namespace idas3 {

// One car as it is drawn. `position` is the actor point, `world` its visual
// matrix (2 cm lower, turned half round) as the arcade publishes it.
struct RaceEffectCar {
    bool visible=false;
    unsigned model=0;
    Vec3 position{};
    float yaw=0,pitch=0,roll=0;
    bool lights=false,braking=false;
    std::array<std::array<float,3>,4> origins{};
    std::array<std::uint8_t,4> surfaces{};
};
struct RaceEffectFrame {
    Vec3 eye{},target{};
    float verticalFieldOfView=.8f;
    std::array<RaceEffectCar,2> cars{};
    unsigned course=0;
    bool night=false,wet=false;
};

inline original::OriginalMatrix raceEffectWorld(Vec3 position,float yaw,float pitch,float roll,const original::OriginalFscaTable& trig){
    // The host's heading is half a turn from the arcade's, with pitch and roll
    // the other way round (see App::projectOriginalPose).
    auto matrix=original::originalActorMatrix({position.x,position.y-.02f,position.z},{-pitch,wrapAngle(yaw-pi),-roll},trig);
    original::rotateOriginalMatrixPhase(matrix,1,0x8000,trig);return matrix;
}
inline float raceEffectAngle(float a,float b,float t){
    float d=std::remainder(b-a,2.f*pi);return a+d*t;
}

// Runs the 60 Hz effect owners at any display rate. The host may show two
// frames per update or two updates per frame, so each update sees the pose at
// its own moment and speeds stay even.
class RaceArcadeEffects {
public:
    static constexpr double period=1./60;
    void reset(){
        rain_.reset();snow_.reset();for(auto& l:leaves_)l.reset();
        ready_=false;accumulator_=0;ticks_=0;
    }
    const OriginalRainPresentation& rain()const{return rain_;}
    const OriginalSnowPresentation& snow()const{return snow_;}
    unsigned leafCount()const{return unsigned(leaves_[0].order().size()+leaves_[1].order().size());}
    std::uint64_t ticks()const{return ticks_;}
    // `each` is called once per update with the interpolated frame.
    template<class Each> void advance(double dt,bool paused,const std::filesystem::path& root,const RaceEffectFrame& frame,
            bool leaves,const original::OriginalCollisionData& collision,const original::OriginalFscaTable& trig,Each&& each){
        const bool raining=frame.wet&&frame.course!=8,snowing=frame.wet&&frame.course==8;
        if(ready_&&(frame.course!=last_.course||frame.wet!=last_.wet||frame.night!=last_.night||
                frame.cars[0].model!=last_.cars[0].model||length(frame.cars[0].position-last_.cars[0].position)>12.f))reset();
        if(!ready_){
            if(raining){if(!rain_.loaded())rain_.load(root);rain_.beginRace(rainCars(frame,trig),unsigned(frame.night));}
            if(snowing)snow_.begin();
            last_=frame;tickPosition_={frame.cars[0].position,frame.cars[1].position};ready_=true;
        }
        if(paused||!std::isfinite(dt)||dt<=0){last_=frame;return;}
        accumulator_+=std::min(dt,.1);
        const double total=accumulator_;
        unsigned count=0;while(accumulator_+1e-9>=period){accumulator_-=period;++count;}
        for(unsigned n=0;n<count;++n){
            // Moment of this update between the previous picture and this one.
            const double before=accumulator_+period*double(count-1-n);
            const float t=float(std::clamp(1.-before/std::min(total,std::max(dt,period)),0.,1.));
            tick(between(last_,frame,t),raining,snowing,leaves,collision,trig,each);
        }
        last_=frame;
    }
    float substep()const{return accumulator_>1e-9?float(accumulator_/period):0.f;}
    void appendLeaves(Mesh& mesh,const NativeModel& model,unsigned textureBase,const original::OriginalFscaTable& trig)const{
        NativeAssembly assembly;const float ahead=substep();
        for(const auto& system:leaves_)for(auto index:system.order()){
            const auto& p=system.particle(index);auto& instance=assembly.instances.emplace_back();instance.chunk=p.model;
            auto position=p.position,angles=p.angles;
            for(unsigned i=0;i<3;++i)position[i]+=p.velocity[i]*ahead;
            position[1]=std::max(position[1],p.origin[1]);
            const auto matrix=original::originalActorMatrix(position,angles,trig);
            for(unsigned row=0;row<4;++row)for(unsigned col=0;col<4;++col)instance.transform[row*4+col]=matrix.elements[col*4+row];
        }
        if(assembly.instances.empty())return;
        const auto first=mesh.ranges.size();mesh.originalCar(model,assembly,{},0,textureBase);
        for(auto i=first;i<mesh.ranges.size();++i)mesh.ranges[i].viewMask=1; // the arcade mirror has none
    }
    unsigned appendWeather(Mesh& mesh,unsigned textureBase,const RaceEffectFrame& frame,const original::OriginalFscaTable& trig,bool reduced=false)const{
        OriginalRainPresentation::Drift drift;drift.updates=substep();drift.stride=reduced?2u:1u;
        for(unsigned i=0;i<2;++i)drift.cars[i]=frame.cars[i].position-tickPosition_[i];
        const auto rain=rain_.append(mesh,textureBase,trig,drift);
        return rain.streaks+rain.splashes+rain.mist+rain.glare+snow_.append(mesh,textureBase,drift.stride);
    }
private:
    static RaceEffectFrame between(const RaceEffectFrame& a,const RaceEffectFrame& b,float t){
        auto out=b;out.eye=lerp(a.eye,b.eye,t);out.target=lerp(a.target,b.target,t);
        for(unsigned i=0;i<2;++i)if(a.cars[i].visible&&b.cars[i].visible&&length(b.cars[i].position-a.cars[i].position)<12.f){
            auto& c=out.cars[i];const auto& from=a.cars[i];const auto& to=b.cars[i];
            c.position=lerp(from.position,to.position,t);c.yaw=raceEffectAngle(from.yaw,to.yaw,t);
            c.pitch=raceEffectAngle(from.pitch,to.pitch,t);c.roll=raceEffectAngle(from.roll,to.roll,t);
        }
        return out;
    }
    static std::array<OriginalRainPresentation::Car,2> rainCars(const RaceEffectFrame& f,const original::OriginalFscaTable& trig){
        std::array<OriginalRainPresentation::Car,2> out;
        for(unsigned i=0;i<2;++i){const auto& c=f.cars[i];auto& o=out[i];
            o.available=c.visible;if(!c.visible)continue;
            o.model=c.model;o.world=raceEffectWorld(c.position,c.yaw,c.pitch,c.roll,trig);
            o.actorPosition={c.position.x,c.position.y,c.position.z};o.effectOrigins=c.origins;o.wheelSurfaces=c.surfaces;
            o.blindAttack=!c.lights;o.braking=c.braking;
        }
        return out;
    }
    float next(){random_=random_*0x41c64e6du+12345u;return float((random_>>16)&32767u)/32768.f;}
    template<class Each> void tick(const RaceEffectFrame& f,bool raining,bool snowing,bool leaves,
            const original::OriginalCollisionData& collision,const original::OriginalFscaTable& trig,Each&& each){
        std::array<Vec3,2> moved{};
        for(unsigned i=0;i<2;++i){
            if(f.cars[i].visible&&length(f.cars[i].position-tickPosition_[i])<12.f)moved[i]=f.cars[i].position-tickPosition_[i];
            tickPosition_[i]=f.cars[i].position;
        }
        // 06A540: your wheels throw up leaves on every update and your slipstream
        // carries them. The arcade loses the opponent's (it leaves them in the
        // middle of the map); his keep a slipstream of their own here.
        for(unsigned i=0;i<2;++i){
            const auto& c=f.cars[i];
            if(!leaves||!c.visible){if(!leaves_[i].order().empty())leaves_[i].reset();continue;}
            const auto input=original::originalReplayLeafFrame(raceEffectWorld(c.position,c.yaw,c.pitch,c.roll,trig),
                c.origins,c.surfaces,{moved[i].x,moved[i].y,moved[i].z},trig);
            leaves_[i].advance(input,trig,[&]{return next();});
        }
        if(raining||snowing){
            const auto view=original::originalCameraWorldToView(original::originalLookAtCameraWorld(
                {f.eye.x,f.eye.y,f.eye.z},{f.target.x,f.target.y,f.target.z}));
            const auto phase=std::uint16_t(std::lround(double(f.verticalFieldOfView)*65536./(2.*double(pi))));
            if(raining)rain_.advance(view,phase,rainCars(f,trig),collision,random_);
            else snow_.advance(view,random_,0);
        }
        each(f,moved);++ticks_;
    }
    OriginalRainPresentation rain_;
    OriginalSnowPresentation snow_;
    // Race pools hold 80 leaves (06A540's owner); the replay's hold 300.
    std::array<original::OriginalReplayLeafSystem,2> leaves_{original::OriginalReplayLeafSystem{80},original::OriginalReplayLeafSystem{80}};
    RaceEffectFrame last_{};
    std::array<Vec3,2> tickPosition_{};
    bool ready_=false;
    double accumulator_=0;
    std::uint64_t ticks_=0;
    unsigned random_=0x37c778u;
};

// 0610C0: all four wheels of ONE car draw: yours seen from outside or in a time
// attack, otherwise the opponent's, fainter on most courses. None in the rain.
class RaceSkidMarks {
public:
    static constexpr unsigned capacity=50;
    static constexpr std::array<float,9> threshold{80,40,80,60,30,80,50,70,100};
    static constexpr std::array<float,9> gain{2,2,2,2,2,1.5f,1.5f,1,0};
    static constexpr std::array<float,9> insideGain{1,1,.2f,.3f,.2f,.3f,.2f,.3f,.3f};
    static unsigned darkness(std::uint8_t strength,unsigned course,bool outside){
        const float limit=threshold.at(course);
        float value=(float(strength)-limit)*255.f/(255.f-limit)*gain[course];
        if(!outside)value*=insideGain[course];
        return unsigned(std::clamp(value,0.f,255.f));
    }
    void reset(){for(auto& s:strokes_)s.reset();order_.clear();drawing_={};handle_={};}
    unsigned strips()const{unsigned n=0;for(auto slot:order_)n+=unsigned(strokes_[slot].strips().size());return n;}
    void advance(unsigned course,bool wet,bool outside,bool ownOnly,
            const std::array<original::OriginalTireCar,2>& cars,bool rivalVisible,bool brown){
        if(wet||course>=9)return;
        const bool own=outside||ownOnly;const unsigned first=own?0u:4u;
        for(unsigned i=0;i<4;++i)drawing_[4-first+i]=false;
        if(!own&&!rivalVisible){for(unsigned i=0;i<4;++i)drawing_[4+i]=false;return;}
        const auto& car=cars[own?0:1];
        for(unsigned wheel=0;wheel<4;++wheel){
            const unsigned n=first+wheel;const auto strength=car.intensity[wheel];
            if(!drawing_[n]&&strength){handle_[n]=acquire();drawing_[n]=true;}
            if(drawing_[n]&&!strength)drawing_[n]=false;
            if(drawing_[n])strokes_[handle_[n]].advance(original::originalTireContact(car,wheel),darkness(strength,course,outside),brown);
        }
    }
    void append(Mesh& mesh,Vec3 eye,Vec3 target,float verticalFieldOfView,float aspect)const{
        if(order_.empty())return;
        const auto phase=std::uint16_t(std::lround(double(verticalFieldOfView)*65536./(2.*double(pi))));
        const auto view=original::originalSmokeView(original::originalCameraWorldToView(original::originalLookAtCameraWorld(
            {eye.x,eye.y,eye.z},{target.x,target.y,target.z})),phase,480.f,aspect);
        const auto vertex=[](const original::OriginalTireSample& s,unsigned edge){
            const auto& p=s.edges[edge];const auto& n=s.normal;const auto c=s.color;
            return Vertex{{p[0],p[1],p[2]},{n[0],n[1],n[2]},
                {float((c>>16)&255)/255.f,float((c>>8)&255)/255.f,float(c&255)/255.f,float(c>>24)/255.f}};
        };
        bool open=false;
        for(auto slot:order_)for(const auto& strip:strokes_[slot].strips()){
            if(strip.samples.size()<2||!original::originalTireStripVisible(strip,view,{eye.x,eye.y,eye.z}))continue;
            if(std::none_of(strip.samples.begin(),strip.samples.end(),[](const auto& s){return (s.color>>24)!=0;}))continue;
            if(!open){mesh.beginRange(0xffffffff,original::tireMarkTsp,original::tireMarkPcw,original::tireMarkIsp,
                original::tireMarkGmp,true,false,0,false,std::nullopt,false,1);open=true;}
            for(std::size_t i=strip.samples.size()-1;i>0;--i){
                const auto a=vertex(strip.samples[i],0),b=vertex(strip.samples[i],1),c=vertex(strip.samples[i-1],0),d=vertex(strip.samples[i-1],1);
                mesh.vertices.insert(mesh.vertices.end(),{a,b,c,b,d,c});mesh.ranges.back().count+=6;
            }
        }
    }
private:
    unsigned acquire(){
        unsigned slot=unsigned(order_.size());
        if(slot==capacity){slot=order_.back();order_.pop_back();
            for(unsigned i=0;i<8;++i)if(drawing_[i]&&handle_[i]==slot)drawing_[i]=false;}
        strokes_[slot].reset();order_.insert(order_.begin(),slot);return slot;
    }
    std::array<original::OriginalTireStroke,capacity> strokes_;
    std::vector<unsigned> order_;
    std::array<bool,8> drawing_{};
    std::array<unsigned,8> handle_{};
};

// 048700/048A60/0693C0, the arcade's `envfake`: a 64x32 picture of a box around
// the car. Four painted strips slide past at road speed, and the course says
// for every point of the road which strip each wall shows.
class CourseReflection {
public:
    static constexpr int width=64,height=32,cells=width*height;
    enum Wall {Above,Below,Left,Right,Walls};
    // Strips and walls come from the player's disc. Older caches have none;
    // then cars simply keep the plain paint they had before.
    bool load(const std::filesystem::path& root,unsigned course,bool night,bool elsewhere=false){ // Elsewhere: an added road, which has no list of its own.
        if(ready_&&course==course_&&night==night_&&elsewhere==elsewhere_)return true;
        ready_=false;
        if(!read(root,course,night,walls_,strips_))return false;
        if(night)moonlight(root,course);
        // Tsuchisaka asks for a sixth strip below the car where its file has
        // five; the arcade reads whatever memory follows. Show the last one.
        for(auto& p:walls_)for(unsigned w=0;w<Walls;++w)
            p[w]=std::int8_t(std::clamp<int>(p[w],0,int(strips_[w].size()/cells)-1));
        if(elsewhere){ // Then every wall keeps the strip this course shows most.
            std::array<std::int8_t,Walls> usual{};
            for(unsigned w=0;w<Walls;++w){std::array<unsigned,128> seen{};for(const auto& p:walls_)++seen[std::size_t(p[w])];usual[w]=std::int8_t(std::max_element(seen.begin(),seen.end())-seen.begin());}
            walls_.assign(1,usual);
        }
        if(table_.empty())makeTable();
        elsewhere_=elsewhere;course_=course;night_=night;ready_=true;reset();return true;
    }
    void reset(){slide_=0;wipe_={};strip_={};started_=false;}
    bool ready()const{return ready_;}
    // OURS: the arcade course whose surroundings an added road is most like. Courses 9 to 17: Hakone, Sadamine,
    // Enna, Myogi and Usui of Special Stage, Momiji, Tsubaki, Gunsai, Odawara.
    static unsigned likeness(int course){
        static constexpr std::array<unsigned,9> like{2,6,2,0,1,5,7,3,4};
        return course>=9&&course<18?like[std::size_t(course-9)]:3;
    }
    std::uint64_t revision()const{return revision_;}
    const std::vector<std::uint32_t>& pixels()const{return pixels_;}
    std::size_t points()const{return walls_.size();}
    // `road` points towards rising path numbers; `point` is absolute too.
    void advance(std::size_t point,Vec3 road,Vec3 camera,Vec3 car,Vec3 displacement){
        if(!ready_)return;
        point=std::min(point,walls_.size()-1);road=normalized(road);
        const auto& wanted=walls_[point];
        if(!started_){for(unsigned w=0;w<Walls;++w)strip_[w].shown=strip_[w].next=wanted[w];started_=true;}
        const float step=dot(displacement,road)*21.6f/700.f;
        for(unsigned w=0;w<Walls;++w){
            auto& s=strip_[w];
            if(s.shown!=wanted[w]&&s.direction==0){s.next=wanted[w];s.direction=step<0?-1:1;wipe_[w]=0;}
        }
        paint(road,camera-car,step);
    }
private:
    using Strips=std::array<std::vector<std::uint32_t>,Walls>;
    static bool read(const std::filesystem::path& root,unsigned course,bool night,std::vector<std::array<std::int8_t,4>>& walls,Strips& strips){
        const auto name="course_"+std::to_string(course)+(night?"_night.bin":"_day.bin");
        std::filesystem::path path;
        for(const char* folder:{"data/original_assets/reflections","reflections","../ArcadeAccuracy/reflections"}){
            const auto candidate=root/folder/name;std::error_code error;
            if(std::filesystem::is_regular_file(candidate,error)){path=candidate;break;}
        }
        if(path.empty())return false;
        std::ifstream file(path,std::ios::binary);
        const auto take=[&](void* p,std::size_t n){if(!file.read(static_cast<char*>(p),std::streamsize(n)))throw std::runtime_error("Truncated course reflection data");};
        std::array<char,8> magic{};take(magic.data(),8);unsigned points=0;take(&points,4);
        if(std::string(magic.data(),7)!="ID3REF1"||!points||points>20000)throw std::runtime_error("Invalid course reflection data");
        walls.resize(points);take(walls.data(),std::size_t(points)*4);
        std::vector<std::uint16_t> packed;
        for(auto& strip:strips){unsigned count=0;take(&count,4);if(!count||count>64)throw std::runtime_error("Invalid course reflection strips");
            packed.resize(std::size_t(count)*cells);take(packed.data(),packed.size()*2);strip.resize(packed.size());
            for(std::size_t i=0;i<packed.size();++i){const unsigned c=packed[i],r=(c>>11)&31,g=(c>>5)&63,b=c&31;strip[i]=0xff000000u|((r<<3|r>>2)<<16)|((g<<2|g>>4)<<8)|(b<<3|b>>2);}}
        if(file.peek()!=std::char_traits<char>::eof())throw std::runtime_error("Trailing course reflection data");
        return true;
    }
    // OURS: cars show their reflections at night as clearly as by day. The disc's night strips are its day
    // strips painted about four times darker, so each is lifted to its own day strip in moonlight; lamps stay as bright as
    // they are. Happogahara has no day of its own, and its strips are the ones Myogi, Usui and Akina have.
    void moonlight(const std::filesystem::path& root,unsigned course){
        std::array<unsigned,3> tint{200,225,256}; // Of 256: red, green, blue.
#if defined(IDAS3_RIM_PREVIEW)
        if(const char* set=std::getenv("REFLECT_NIGHT")){std::istringstream words(set);words>>tint[0]>>tint[1]>>tint[2];}
#endif
        std::vector<std::array<std::int8_t,4>> walls;
        const std::vector<unsigned> from=course==4?std::vector<unsigned>{3,0,1}:std::vector<unsigned>{course};
        const auto dark=strips_;
        for(const auto source:from){
            Strips night,day;if(!read(root,source,true,walls,night)||!read(root,source,false,walls,day))continue;
            for(unsigned w=0;w<Walls;++w)for(std::size_t i=0;i<dark[w].size();i+=cells){
                std::size_t at=i;
                if(course==4)for(at=0;at<night[w].size()&&!std::equal(dark[w].begin()+std::ptrdiff_t(i),dark[w].begin()+std::ptrdiff_t(i+cells),night[w].begin()+std::ptrdiff_t(at));)at+=cells;
                if(at>=day[w].size()||(course==4&&at>=night[w].size()))continue;
                for(std::size_t k=0;k<cells;++k){
                    const auto a=dark[w][i+k],b=day[w][at+k];unsigned out=0xff000000u;
                    for(unsigned c=0;c<3;++c){const unsigned shift=16-8*c;out|=std::max(a>>shift&255u,(b>>shift&255u)*tint[c]/256u)<<shift;}
                    strips_[w][i+k]=out;
                }
            }
        }
    }
    struct Strip {int shown=0,next=0,direction=0;};
    struct Source {std::int16_t x=0,y=0;std::uint8_t region=0;};
    void makeTable(){
        table_.resize(std::size_t(4*cells));
        const int w=width,h=height,halfW=w/2,halfH=h/2;
        const auto orOne=[](int v,int sign=1){return v?v:sign;};
        for(int y=0;y<2*h;++y)for(int x=0;x<2*w;++x){
            const int dx=(x&(w-1))-halfW,dy=(y&(h-1))-halfH;
            const float side=float(h)/float(w)*float(dx),up=float(dy);
            const bool low=up-side<0,left=side+up<0;
            const int triangle=low?(left?3:2):(left?1:0);
            const bool behind=x>=w,under=y>=h;int sx,sy;
            if(triangle==0||triangle==3){
                const bool upper=triangle==0;
                if(upper)sx=(behind?-dx:dx)*halfH/orOne(dy)+halfW;
                else sx=behind?dx*halfH/orOne(dy,-1)+halfW:dx*halfH/-orOne(dy,-1)+halfW;
                sy=upper?(behind?h-dy:dy):(behind?-dy:h+dy);
            }else{
                const bool leftward=triangle==1;const int across=under==leftward?dy:-dy;
                sy=across*halfW/orOne(dx,leftward?-1:1)+halfH;
                sx=leftward?(under?-dx:w+dx):(under?w-dx:dx);
            }
            if(sx==w)--sx;if(sy==h)--sy;
            table_[std::size_t(y*2*w+x)]={std::int16_t(sx),std::int16_t(sy),std::uint8_t(((behind?2:0)+(under?1:0))*4+triangle)};
        }
    }
    static float halfTurns(float cosine){return std::acos(std::clamp(cosine,-1.f,1.f))/pi;}
    void paint(Vec3 road,Vec3 camera,float step){
        for(unsigned w=0;w<Walls;++w){auto& s=strip_[w];if(!s.direction)continue;
            wipe_[w]+=s.direction==1?step:-step;
            if(wipe_[w]>=1){s.direction=0;s.shown=s.next;}else if(wipe_[w]<0){s.direction=0;s.next=s.shown;}
        }
        slide_+=step;slide_-=std::floor(slide_);
        // Where the camera is, seen from the car and measured from the road:
        // left, up and ahead. The height counts only a tenth.
        camera.y*=.1f;if(length(camera)==0)camera={0,1,-1};camera=normalized(camera);
        const Vec3 left=normalized(cross({0,1,0},road)),above=cross(road,left);
        const Vec3 local{dot(camera,left),dot(camera,above),dot(camera,road)};
        const float flat=std::sqrt(local.x*local.x+local.z*local.z);
        float turn=flat>0?halfTurns(-local.z/flat):0;if(local.x>0)turn=-turn;
        const int turned=(int(turn*float(width))+2*width)&(2*width-1);
        const int raised=int(float(height/2)*(halfTurns(-local.y)*2.f-1.f));
        const int slideX=int(float(width)*slide_),slideY=int(float(height)*slide_);
        std::array<int,Walls> edge{};int picture[Walls][2];
        for(unsigned w=0;w<Walls;++w){const auto& s=strip_[w];const int extent=w<Left?height:width;
            const int reached=int(wipe_[w]*float(extent))&(extent-1);
            const bool fromEnd=(w==Above||w==Right)==(s.direction==1);
            edge[w]=fromEnd?extent-reached:reached;
            picture[w][0]=(s.direction&&!fromEnd?s.next:s.shown)*cells;picture[w][1]=(s.direction&&fromEnd?s.next:s.shown)*cells;
        }
        static constexpr std::uint8_t wallOf[16]={Above,Left,Right,Below,Below,Left,Right,Above,Above,Right,Left,Below,Below,Right,Left,Above};
        pixels_.resize(cells);
        for(int y=0;y<height;++y)for(int x=0;x<width;++x){
            const auto& s=table_[std::size_t(((y+raised)&(2*height-1))*2*width+((x+turned)&(2*width-1)))];
            const unsigned wall=wallOf[s.region];const bool rows=wall<Left;
            const int from=picture[wall][(rows?s.y:s.x)>=edge[wall]?1:0];int row=s.y,column=s.x;
            if(wall==Above)row=(row+slideY)&(height-1);else if(wall==Below)row=(row-slideY)&(height-1);
            else if(wall==Left)column=(column-slideX)&(width-1);else column=(column+slideX)&(width-1);
            pixels_[std::size_t(y*width+x)]=strips_[wall][std::size_t(from+row*width+column)];
        }
        ++revision_;
    }
    std::vector<std::array<std::int8_t,4>> walls_;
    Strips strips_;
    std::vector<Source> table_;
    std::vector<std::uint32_t> pixels_;
    std::array<Strip,Walls> strip_{};
    std::array<float,Walls> wipe_{};
    float slide_=0;
    unsigned course_=0;
    bool night_=false,elsewhere_=false,ready_=false,started_=false;
    std::uint64_t revision_=0;
};
}
