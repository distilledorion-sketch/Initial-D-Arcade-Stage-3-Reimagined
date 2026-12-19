#include "original_collision.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace idas3::original;
namespace {
using Point=std::array<float,3>;
using Cell=std::array<std::uint32_t,14>;

// Original plane-first search. A negative hint selects the nearest qualifying
// plane, while a hint takes the first hit in alternating wraparound order.
int reference(const OriginalCollisionData& data,int hint,const Point& p){
    const int n=int(data.coarseCells.size());
    if(hint<0){
        float closest=std::numeric_limits<float>::max();
        int selected=-1;
        for(int i=0;i<n;++i){
            const float d=originalCoarseCellDistance(data.coarseCells[i],p);
            if(!(0.f>d)&&closest>d){closest=d;selected=i;}
        }
        return selected;
    }
    for(int step=0;step<n;++step){
        const int offset=(step&1)?-(step+1)/2:step/2;
        const int candidate=(hint+n+offset)%n;
        if(!(0.f>originalCoarseCellDistance(data.coarseCells[candidate],p)))return candidate;
    }
    return -1;
}
unsigned comparisons=0;
void compare(const OriginalCollisionData& data,int hint,const Point& point){
    const int expected=reference(data,hint,point);
    const int actual=findOriginalCoarseCell(data,hint,point);
    if(actual!=expected)throw std::runtime_error("Coarse-cell search changed the selected index");
    ++comparisons;
}
void synthetic(){
    OriginalCollisionData data;
    compare(data,-1,{});
    for(int i=0;i<8;++i){
        // Overlapping triangles with equal planes, negative distances, and
        // alternating misses exercise both wrapped ties and nearest ties.
        const float x=(i%3==0)?32.f:0.f;
        const float height=(i%3==1)?4.f:0.f;
        const std::array<float,14> cell={0,1,0,-height,x,0,0,x,0,8,x+8,0,0,0};
        data.coarseCells.push_back(std::bit_cast<Cell>(cell));
        for(int hint=-1;hint<=i;++hint)
            for(float px:{-1.f,-0.f,0.f,4.f,std::nextafter(4.f,5.f),8.f,32.f,36.f})
                for(float py:{-1.f,-0.f,0.f,std::nextafter(4.f,3.f),4.f,5.f})
                    for(float pz:{0.f,4.f,8.f})compare(data,hint,{px,py,pz});
    }
    try{findOriginalCoarseCell(data,int(data.coarseCells.size()),{});}
    catch(const std::out_of_range&){return;}
    throw std::runtime_error("Invalid hint was accepted");
}
void course(const char* file){
    const auto data=OriginalCollisionData::load(file);
    const int n=int(data.coarseCells.size());
    if(!n)throw std::runtime_error("Empty collision fixture");
    int previous=-1;
    for(int i=0;i<n;i+=std::max(1,n/48)){
        const auto& c=data.coarseCells[i];
        Point corner{},center{};
        for(unsigned j=0;j<3;++j){
            corner[j]=std::bit_cast<float>(c[4+j]);
            center[j]=(corner[j]+std::bit_cast<float>(c[7+j])+std::bit_cast<float>(c[10+j]))/3.f;
        }
        center[1]+=5.f;
        for(const auto& p:{corner,center}){
            for(int hint:{-1,i,previous,(i+n/2)%n})compare(data,hint,p);
            previous=findOriginalCoarseCell(data,previous,p);
        }
    }
}
}
int main(int argc,char** argv)try{
    synthetic();
    for(int i=1;i<argc;++i)course(argv[i]);
    std::cout<<"PASS "<<comparisons<<" plane-first comparisons across synthetic cases and "<<argc-1<<" collision files\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
