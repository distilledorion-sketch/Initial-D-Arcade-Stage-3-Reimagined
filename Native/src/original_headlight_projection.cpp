#include "original_headlight_projection.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>

namespace idas3::original {
namespace {
float f(unsigned word){return std::bit_cast<float>(word);}
unsigned word(float x){return std::bit_cast<unsigned>(x);}
std::array<float,3> position(const OriginalHeadlightProjection::Matrix&m,float x,float y,float z){
    std::array<float,3> result{};
    for(unsigned i=0;i<3;++i){double value=double(m[i])*x;value+=double(m[4+i])*y;value+=double(m[8+i])*z;value+=m[12+i];result[i]=float(value);}
    return result;
}
template<class T>void readExact(const std::filesystem::path&p,T&out){
    std::ifstream in(p,std::ios::binary);in.read(reinterpret_cast<char*>(&out),sizeof(out));
    if(!in||in.peek()!=std::char_traits<char>::eof())throw std::runtime_error("Original headlight asset size mismatch");
}
}
void OriginalHeadlightProjection::load(const std::filesystem::path&root){
    const auto dir=root/"data/original_assets/headlight_projection";
    auto bank=NativeModel::load(dir/"lightobj.idasmesh");
    if(bank.chunks.size()!=8)throw std::runtime_error("Original lightobj bank shape");
    originalModel_.chunks={bank.chunks[7]};const auto&c=originalModel_.chunks[0];
    if(c.index!=7||c.batches.size()!=1||c.batches[0].vertices.size()!=12||c.batches[0].ich[6]!=0x4a)
        throw std::runtime_error("Original projected headlight model shape");
    readExact(dir/"k_light_test8.bin",authored_);readExact(dir/"k_light_test8.tbl",vertexOffsets_);
    for(unsigned i=0;i<9;++i){if(authored_[i][0]!=((i*4+1)/3))throw std::runtime_error("Original headlight point mapping");
        for(unsigned j=1;j<6;++j)if(!std::isfinite(f(authored_[i][j])))throw std::runtime_error("Invalid original headlight coordinate");}
    for(auto offset:vertexOffsets_)if(offset<192||offset>=576||offset%32)throw std::runtime_error("Original headlight vertex offset");
    loaded_=true;reset();
}
void OriginalHeadlightProjection::reset(){
    if(!loaded_)throw std::logic_error("Original headlight projection is not loaded");
    model_=originalModel_;records_=authored_;queries_={};
    for(auto&q:queries_){q.setf(4,1.f);q.setu(56,~0u);q.setu(60,~0u);}
}
void OriginalHeadlightProjection::bindRoad(const OriginalCollisionQuery&road){for(auto&q:queries_)q=road;}
void OriginalHeadlightProjection::publish(){
    if(!loaded_)throw std::logic_error("Original headlight projection is not loaded");
    auto&vertices=model_.chunks[0].batches[0].vertices;unsigned group=0;
    for(unsigned i=0;i<12;++i){while(group+1<9&&i>=records_[group+1][0])++group;
        const auto&r=records_[group];auto&v=vertices[(vertexOffsets_[i]-192)/32];
        v.position={f(r[1]),f(r[2]),f(r[3])};v.u=f(r[4]);v.v=f(r[5]);v.color0=r[6];v.color1=r[7];}
}
unsigned OriginalHeadlightProjection::advance(const Matrix&car,const Query&query){
    if(!loaded_||!query)throw std::logic_error("Original headlight projection lacks assets/query");
    for(float v:car)if(!std::isfinite(v))throw std::invalid_argument("Nonfinite headlight world matrix");
    Matrix local=car;const auto anchor=position(car,0.f,0.f,1.5f);
    local[12]=anchor[0];local[13]=anchor[1]+6.f;local[14]=anchor[2];
    unsigned calls=0;
    for(unsigned i=0;i<9;++i){const auto&a=authored_[i];auto&r=records_[i];auto&q=queries_[i];
        const auto p=position(local,f(a[1])*7.f,f(a[2]),f(a[3])*20.f);
        for(unsigned j=0;j<3;++j)q.setf(32+4*j,p[j]);++calls;
        const bool hit=query(q);for(unsigned j=0;j<3;++j)r[j+1]=word(p[j]);
        r[4]=a[4];r[5]=a[5];
        if(!hit){r[2]=word(car[13]);r[6]=r[7]=0;i=(i/3+1)*3-1;continue;}
        const float correction=-q.f(24)+.1f;r[2]=word(p[1]+correction);
        if(!evenLight&&(q.u(28)&0x8000))r[6]=r[7]=0x007f7f7f;
        else{r[6]=a[6];r[7]=a[7];}
    }
    return calls;
}
bool OriginalHeadlightProjection::leavesRoad()const{
    const auto y=[&](unsigned i){return f(records_[i][2]);};
    for(unsigned i=0;i<9;++i)if(!(records_[i][6]|records_[i][7]))return true;
    for(unsigned depth=0;depth<3;++depth)for(unsigned side:{0u,6u})if(std::abs(y(side+depth)-y(3+depth))>.35f)return true;
    return std::abs(y(4)-y(3))>2.f||std::abs(y(5)-y(4))>2.f||std::abs(y(5)-2.f*y(4)+y(3))>.8f;
}
bool OriginalHeadlightProjection::endAtRoadEdge(const Matrix&car,const Query&query){
    if(!loaded_||!query)throw std::logic_error("Original headlight projection lacks assets/query");
    Matrix local=car;const auto anchor=position(car,0.f,0.f,1.5f);
    local[12]=anchor[0];local[13]=anchor[1]+6.f;local[14]=anchor[2];
    struct Point{float x,z;OriginalCollisionQuery road;std::array<float,3> at;float height;}; // x -.5 to .5 across, z 0 to 1 ahead, as authored.
    const auto look=[&](float x,float z,const OriginalCollisionQuery&near,Point&out){
        out={x,z,near,position(local,x*7.f,0.f,z*20.f),0.f};
        for(unsigned j=0;j<3;++j)out.road.setf(32+4*j,out.at[j]);
        if(!query(out.road))return false;
        out.height=out.at[1]-out.road.f(24)+.1f;return true;
    };
    // Steps from a place on the road towards another, as far as the ground goes on without a drop or a bank.
    const auto last=[&](Point from,float x,float z){
        const float x0=from.x,z0=from.z,length=std::hypot((x-x0)*7.f,(z-z0)*20.f);const unsigned steps=unsigned(std::ceil(length/.5f));
        const auto along=[&](float t,Point&out){
            if(!look(x0+(x-x0)*t,z0+(z-z0)*t,from.road,out))return false;
            const float moved=std::hypot((out.x-from.x)*7.f,(out.z-from.z)*20.f);return std::abs(out.height-from.height)<=.05f+.3f*moved;
        };
        for(unsigned i=1;i<=steps;++i){Point one;
            if(along(float(i)/float(steps),one)){from=one;continue;}
            float good=float(i-1)/float(steps),bad=float(i)/float(steps);
            for(unsigned k=0;k<4;++k){const float t=(good+bad)*.5f;if(along(t,one)){from=one;good=t;}else bad=t;}
            break;
        }
        return from;
    };
    Point centre;if(!look(0.f,-.075f,queries_[3],centre))return false;
    std::array<Point,9> points;
    for(unsigned depth=0;depth<3;++depth){ // The middle line first, then out to both sides from it.
        centre=last(centre,0.f,depth*.5f);points[3+depth]=centre;
        points[depth]=last(centre,-.5f,depth*.5f);points[6+depth]=last(centre,.5f,depth*.5f);
    }
    // From there on the sheet stays level with the road, as wide and as long as ever: ending it at the edge cut the
    // light off in a hard line. A rail or a bank in front of it hides it.
    const auto onward=[&](const Point&from,const Point&to,float x,float z,const std::array<float,3>&at){ // The slope between two points, carried on.
        const float run=std::hypot((to.x-from.x)*7.f,(to.z-from.z)*20.f),rest=std::hypot((x-to.x)*7.f,(z-to.z)*20.f);
        if(rest<.01f)return to.height;
        const float own=(at[1]-to.at[1])/rest;                             // The car's own lean,
        const float road=run>1.5f?(to.height-from.height)/run:own;         // or the road's where enough of it was seen.
        return to.height+std::clamp(road,-.2f,.2f)*rest;
    };
    std::array<float,9> heights;std::array<std::array<float,3>,9> places;
    const Point start=[&]{Point p=points[3];look(0.f,-.075f,queries_[3],p);return p;}();
    for(unsigned i=0;i<9;++i)places[i]=position(local,float(int(i/3)-1)*3.5f,0.f,float(i%3)*10.f);
    for(unsigned depth=0;depth<3;++depth){
        const auto&middle=points[3+depth];const float z=depth*.5f;
        heights[3+depth]=onward(depth?points[2+depth]:start,middle,0.f,z,places[3+depth]);
        for(unsigned side:{0u,6u}){ // The sides start where the middle line got to; their lean is carried from the middle's own height.
            const auto&edge=points[side+depth];const float x=side?.5f:-.5f,seen=std::abs(edge.x-middle.x)*7.f;
            const float own=(places[side+depth][1]-places[3+depth][1])/3.5f,lean=seen>1.5f?(edge.height-middle.height)/seen:own;
            const bool whole=std::abs(edge.x-x)<.001f&&std::abs(edge.z-z)<.001f;
            heights[side+depth]=whole?edge.height:heights[3+depth]+std::clamp(lean,-.2f,.2f)*3.5f;
        }
    }
    for(unsigned i=0;i<9;++i){auto&r=records_[i];const auto&p=points[i];queries_[i]=p.road;
        r[1]=word(places[i][0]);r[2]=word(heights[i]);r[3]=word(places[i][2]);r[4]=authored_[i][4];r[5]=authored_[i][5];
        if(!evenLight&&(p.road.u(28)&0x8000))r[6]=r[7]=0x007f7f7f;else{r[6]=authored_[i][6];r[7]=authored_[i][7];}
    }
    return true;
}
} // namespace idas3::original
