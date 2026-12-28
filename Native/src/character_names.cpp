#include "character_names.h"
#include <algorithm>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

namespace idas3 {
namespace {
using Rules=std::vector<std::pair<std::string,std::string>>;
std::mutex rulesMutex;
std::shared_ptr<const Rules> activeRules=std::make_shared<Rules>();

std::shared_ptr<const Rules> rules(){std::lock_guard lock(rulesMutex);return activeRules;}
bool wordCharacter(char c){return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9');}
std::string_view trim(std::string_view s){
    while(!s.empty()&&(s.front()==' '||s.front()=='\t'||s.front()=='\r'))s.remove_prefix(1);
    while(!s.empty()&&(s.back()==' '||s.back()=='\t'||s.back()=='\r'))s.remove_suffix(1);
    return s;
}
// The original alphabet holds printable ASCII capitals. Anything else has no
// glyph and would leave a hole in a line.
bool upperName(std::string_view source,std::string& out){
    if(source.empty()||source.size()>64)return false;
    out.clear();
    for(char c:source){
        if(c<' '||c>'~')return false;
        out.push_back(c>='a'&&c<='z'?char(c-32):c);
    }
    return true;
}
}
void setCharacterNameRules(std::string_view text){
    auto parsed=std::make_shared<Rules>();
    if(text.starts_with("\xef\xbb\xbf"))text.remove_prefix(3);
    while(!text.empty()&&parsed->size()<256){
        const auto end=text.find('\n');
        auto line=text.substr(0,end);
        text.remove_prefix(end==std::string_view::npos?text.size():end+1);
        line=trim(line.substr(0,line.find('#')));
        const auto equals=line.find('=');
        if(equals==std::string_view::npos)continue;
        std::pair<std::string,std::string> rule;
        if(upperName(trim(line.substr(0,equals)),rule.first)&&upperName(trim(line.substr(equals+1)),rule.second))
            parsed->push_back(std::move(rule));
    }
    std::stable_sort(parsed->begin(),parsed->end(),[](const auto& a,const auto& b){return a.first.size()>b.first.size();});
    std::lock_guard lock(rulesMutex);
    activeRules=std::move(parsed);
}
void loadCharacterNames(const std::filesystem::path& root){
    std::string text;
    std::error_code error;
    // <game>/InitialDUnity_Data/StreamingAssets/IDAS3
    const auto cache=std::filesystem::absolute(root,error).lexically_normal();
    const auto folder=cache.has_filename()?cache:cache.parent_path();
    const auto player=folder.parent_path().parent_path();
    if(!error&&folder.filename()=="IDAS3"&&player.filename()=="InitialDUnity_Data"){
        const auto path=player.parent_path()/"Mods/Character Names.txt";
        if(std::filesystem::is_regular_file(path,error)&&std::filesystem::file_size(path,error)<=64u*1024u&&!error){
            std::ifstream input(path,std::ios::binary);
            text.assign(std::istreambuf_iterator<char>(input),{});
        }
    }
    setCharacterNameRules(text);
}
bool characterNamesActive(){return !rules()->empty();}
std::string withCharacterNames(std::string_view text){
    const auto current=rules();
    if(current->empty())return std::string(text);
    std::string out;
    for(std::size_t i=0;i<text.size();){
        const auto rule=i&&wordCharacter(text[i-1])?current->end():
            std::find_if(current->begin(),current->end(),[&](const auto& r){
                const auto end=i+r.first.size();
                return text.substr(i).starts_with(r.first)&&
                    (end>=text.size()||!wordCharacter(text[end])||!wordCharacter(r.first.back()));
            });
        if(rule==current->end()){out.push_back(text[i++]);continue;}
        out+=rule->second;i+=rule->first.size();
    }
    return out;
}
}
