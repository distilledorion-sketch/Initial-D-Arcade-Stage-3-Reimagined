#pragma once
#include "math_types.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace idas3 {
// The upward-facing ground an added track really draws beside its road, and its
// own sun. Used only to lay the car's shadow: the collision surface is up to
// some centimetres away from it, enough to swallow the shadow.
class ImportedRoadSurface {
public:
    using Triangle=std::array<Vec3,3>;
    static constexpr float cell=16,keep=16;
    bool empty()const{return triangles_.empty();}
    std::size_t size()const{return triangles_.size();}
    // Everything within `reach` of the point; a triangle may come twice.
    template<class Use> void around(Vec3 at,float reach,Use&& use)const{
        for(int x=index(at.x-reach);x<=index(at.x+reach);++x)for(int z=index(at.z-reach);z<=index(at.z+reach);++z)
            if(const auto found=cells_.find(key(x,z));found!=cells_.end())for(auto i:found->second)use(triangles_[i]);
    }
    // Leaves the surface empty when the files are not as expected; the shadow
    // then follows the collision surface as before.
    void load(const std::filesystem::path& root,const std::string& slug,bool specialStage,const std::vector<std::array<float,3>>& path){
        triangles_.clear();cells_.clear();suns_.clear();events_={};
        std::unordered_map<std::uint64_t,bool> wanted;
        for(const auto& p:path)for(int x=index(p[0]-keep);x<=index(p[0]+keep);++x)for(int z=index(p[2]-keep);z<=index(p[2]+keep);++z)wanted[key(x,z)]=true;
        const auto bytes=read(root/(specialStage?slug+".bin":"scene.bin"));
        if(!(specialStage?models(bytes,wanted):shapes(bytes,wanted))){triangles_.clear();cells_.clear();}
        if(!specialStage)sun(root/"scene.json");
    }
    // The way the light goes on a dry day at a point of the source path.
    bool light(int point,bool reverse,bool bothFollowFirst,Vec3& way)const{
        const auto& list=events_[reverse&&!bothFollowFirst?1:0];std::size_t chosen=0;
        for(const auto& e:list)if(float(point)>=e.first)chosen=std::size_t(e.second);
        if(chosen>=suns_.size())return false;
        way=suns_[chosen];return true;
    }
private:
    static int index(float v){return int(std::floor(v/cell));}
    static std::uint64_t key(int x,int z){return (std::uint64_t(std::uint32_t(x))<<32)|std::uint32_t(z);}
    static std::vector<char> read(const std::filesystem::path& path){
        std::ifstream in(path,std::ios::binary|std::ios::ate);if(!in)return {};
        const auto size=in.tellg();if(size<8||size>512ll*1024*1024)return {};
        std::vector<char> bytes(static_cast<std::size_t>(size));in.seekg(0);if(!in.read(bytes.data(),size))return {};
        return bytes;
    }
    struct Reader {
        const std::vector<char>& bytes;std::size_t at=0;bool good=true;
        const char* take(std::uint64_t size){if(!good||size>bytes.size()-at){good=false;return nullptr;}const char* p=bytes.data()+at;at+=std::size_t(size);return p;}
        int number(){int v=0;if(const char* p=take(4))std::memcpy(&v,p,4);return v;}
    };
    void add(Vec3 a,Vec3 b,Vec3 c,const std::unordered_map<std::uint64_t,bool>& wanted){
        const Vec3 n=cross(b-a,c-a);const float size=length(n);if(!(size>1e-6f)||std::abs(n.y)<size*.5f)return;
        const int x0=index(std::min({a.x,b.x,c.x})),x1=index(std::max({a.x,b.x,c.x})),z0=index(std::min({a.z,b.z,c.z})),z1=index(std::max({a.z,b.z,c.z}));
        if(x1-x0>32||z1-z0>32)return;
        bool kept=false;
        for(int x=x0;x<=x1;++x)for(int z=z0;z<=z1;++z)if(wanted.contains(key(x,z))){
            if(!kept){triangles_.push_back({a,b,c});kept=true;}
            cells_[key(x,z)].push_back(std::uint32_t(triangles_.size()-1));}
    }
    template<class Position> bool faces(Reader& r,int vertices,int indices,Position&& position,const std::unordered_map<std::uint64_t,bool>& wanted){
        const char* list=r.take(std::uint64_t(indices)*4);if(!list)return false;
        for(int i=0;i+2<indices;i+=3){std::array<int,3> k{};std::memcpy(k.data(),list+i*4,12);
            for(int v:k)if(v<0||v>=vertices)return false;
            add(position(k[0]),position(k[1]),position(k[2]),wanted);}
        return true;
    }
    static Vec3 vertex(const char* p){std::array<float,3> v{};std::memcpy(v.data(),p,12);return {v[0],v[1],v[2]};}
    bool shapes(const std::vector<char>& bytes,const std::unordered_map<std::uint64_t,bool>& wanted){
        Reader r{bytes};const char* magic=r.take(4);if(!magic||std::memcmp(magic,"HKN2",4)!=0)return false;
        const int count=r.number();
        for(int shape=0;shape<count&&r.good;++shape){
            r.number();const int nv=r.number(),ni=r.number();const char* m=r.take(48);
            if(!r.good||nv<0||ni<0||ni%3)return false;
            std::array<float,12> t{};std::memcpy(t.data(),m,48);const char* v=r.take(std::uint64_t(nv)*44);if(!v)return false;
            if(!faces(r,nv,ni,[&](int i){const Vec3 p=vertex(v+std::size_t(i)*44);
                return Vec3{t[0]*p.x+t[1]*p.y+t[2]*p.z+t[3],t[4]*p.x+t[5]*p.y+t[6]*p.z+t[7],t[8]*p.x+t[9]*p.y+t[10]*p.z+t[11]};},wanted))return false;
        }
        return r.good&&r.at==bytes.size();
    }
    bool models(const std::vector<char>& bytes,const std::unordered_map<std::uint64_t,bool>& wanted){
        Reader r{bytes};const char* magic=r.take(4);if(!magic)return false;
        const bool flags=std::memcmp(magic,"ENN2",4)==0;if(!flags&&std::memcmp(magic,"ENN1",4)!=0)return false;
        const int count=r.number();const std::unordered_map<std::uint64_t,bool> none;
        for(int model=0;model<count&&r.good;++model){
            const int size=r.number();if(size<=0||size>64)return false;
            const char* text=r.take(std::uint64_t(size));if(!text)return false;
            const std::string name(text,std::size_t(size));const bool course=name.starts_with("crs")&&!name.starts_with("crslod");
            const int parts=r.number();if(parts<0||parts>=512)return false;
            for(int part=0;part<parts&&r.good;++part){
                r.number();const int nv=r.number(),ni=r.number();if(flags)r.number();
                if(!r.good||nv<0||ni<0||ni%3)return false;
                const char* v=r.take(std::uint64_t(nv)*24);if(!v||!faces(r,nv,ni,[&](int i){return vertex(v+std::size_t(i)*24);},course?wanted:none))return false;
            }
        }
        return r.good&&r.at==bytes.size();
    }
    // Only two short lists at the end of a large file are wanted from it.
    void sun(const std::filesystem::path& path){
        const auto bytes=read(path);const std::string_view text(bytes.data(),bytes.size());
        const auto first=text.rfind("\"lighting\""),second=text.rfind("\"lightingEvents\"");
        if(first==text.npos||second==text.npos||second<first)return;
        const auto numbers=[&](std::size_t at,std::size_t end,unsigned count,float* out){
            for(unsigned i=0;i<count;++i){
                while(at<end&&!(text[at]=='-'||(text[at]>='0'&&text[at]<='9')))++at;
                std::string word;while(at<end&&(std::isalnum(static_cast<unsigned char>(text[at]))||text[at]=='-'||text[at]=='+'||text[at]=='.'))word+=text[at++];
                try{out[i]=std::stof(word);}catch(const std::exception&){return false;}
            }
            return true;};
        std::vector<Vec3> suns;constexpr std::string_view direction="\"sunDirection\"",points="\"points\"",point="\"point\"",profile="\"profile\"";
        for(auto at=text.find(direction,first);at<second;at=text.find(direction,at+1)){float v[3];if(!numbers(at+direction.size(),second,3,v))return;suns.push_back({v[0],v[1],v[2]});}
        std::array<std::vector<std::pair<float,int>>,2> events;unsigned list=0;
        // The two lists are all that follows; stop at whatever comes after them.
        const auto close=[&]{int depth=0;for(auto at=text.find('[',second);at<text.size();++at){if(text[at]=='[')++depth;else if(text[at]==']'&&--depth==0)return at;}return text.size();}();
        for(auto at=text.find(points,second);at<close&&list<2;++list){
            const auto next=std::min(text.find(points,at+1),close);
            for(auto p=text.find(point,at);p<next;p=text.find(point,p+1)){float when=0,which=0;const auto q=text.find(profile,p);
                if(q>=next||!numbers(p+point.size(),next,1,&when)||!numbers(q+profile.size(),next,1,&which))return;
                events[list].push_back({when,int(which)});}
            at=next;
        }
        suns_=std::move(suns);events_=std::move(events);
    }
    std::vector<Triangle> triangles_;
    std::unordered_map<std::uint64_t,std::vector<std::uint32_t>> cells_;
    std::vector<Vec3> suns_;
    std::array<std::vector<std::pair<float,int>>,2> events_;
};
} // namespace idas3
