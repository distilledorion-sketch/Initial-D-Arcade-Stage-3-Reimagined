#pragma once
#include "native_assets.h"
#include "original_car_appearance_config.h"
#include "shared_rim_catalog.h"
#include "shared_spoiler_catalog.h"
#include <optional>
#include <vector>

namespace idas3::original {
// Any car may wear any other car's wheels. The arcade gives each car its own five to seven, all in the same
// units, so another car's only has to be brought to this car's tyre size and given its own pictures.
//
// In a save the design is split over the wheel byte and five free bits of the sticker byte. A game without
// this feature then still sees one of the car's own first five wheels there, and never an unknown part.
inline constexpr unsigned sharedRimSetter=8; // The wheel setter's values from here on are designs.
inline unsigned sharedRim(const OriginalBattleProfile& p){ // 0 is one of the car's own.
    const unsigned high=(p.byte(167)>>2)&31;if(!high||p.byte(163)>4)return 0;
    const unsigned design=(high-1)*5+p.byte(163);return design<sharedRimSources.size()?design+1:0;
}
inline void setOwnRim(OriginalBattleProfile& p,unsigned value){p.setByte(163,std::uint8_t(value));p.setByte(167,std::uint8_t(p.byte(167)&0x83));}
inline void setSharedRim(OriginalBattleProfile& p,unsigned rim){
    p.setByte(163,std::uint8_t((rim-1)%5));p.setByte(167,std::uint8_t((p.byte(167)&0x83)|(((rim-1)/5+1)<<2)));
}
// Spoilers that stand on their own feet go on any car whose boot takes them. The save keeps the arcade's byte at
// standard and names the design in byte 168, which nothing else uses; without this feature the car has no spoiler.
inline constexpr unsigned sharedSpoilerSetter=8;
inline bool sharedSpoilerFits(unsigned car,unsigned spoiler){return spoiler&&spoiler<=sharedSpoilerSources.size()&&car<35&&sharedSpoilerPlaces[spoiler-1][car][0]>0;}
inline unsigned sharedSpoiler(const OriginalBattleProfile& p){const unsigned one=p.byte(168);return !p.byte(161)&&sharedSpoilerFits(p.u(16),one)?one:0;}
inline void setOwnSpoiler(OriginalBattleProfile& p,unsigned value){p.setByte(161,std::uint8_t(value));p.setByte(168,0);}
inline void setSharedSpoiler(OriginalBattleProfile& p,unsigned spoiler){p.setByte(161,0);p.setByte(168,std::uint8_t(spoiler));}
// Recordings hold only some profile words. The shop's waiting count (byte 155, at most 2) carries the spoiler there.
inline std::uint32_t recordedProfileWord(const OriginalBattleProfile& p,unsigned offset){
    const auto word=p.u(offset),one=std::uint32_t(sharedSpoiler(p));return offset==152&&one?(word&0xffffffu)|((0x80u|one)<<24):word;
}
inline void restoreRecordedProfile(OriginalBattleProfile& p){
    const unsigned held=p.byte(155);p.setByte(168,std::uint8_t(held&0x80?held&0x7f:0));if(held&0x80)p.setByte(155,0);
}
// What the arcade's part setters are to be told about a slot.
inline unsigned wornPart(const OriginalBattleProfile& p,unsigned slot){
    if(const auto rim=slot==7?sharedRim(p):0u)return sharedRimSetter+rim-1;
    if(const auto spoiler=slot==5?sharedSpoiler(p):0u)return sharedSpoilerSetter+spoiler-1;
    return p.byte(156+slot);
}
struct SharedParts {
    unsigned rim=0,spoiler=0;bool operator==(const SharedParts&)const=default;explicit operator bool()const{return rim||spoiler;}
};
inline SharedParts sharedParts(const OriginalBattleProfile& p){return {sharedRim(p),sharedSpoiler(p)};}
inline SharedParts sharedParts(const OriginalCarAppearanceConfig& a){return {a.sharedRim,a.sharedSpoiler};}
// Designs this car can put on that are not among its own part values sold here.
std::vector<unsigned> sharedRimsFor(unsigned car,const std::vector<unsigned>& soldValues);

struct SharedPartModel {NativeModelChunk chunk;std::vector<std::uint32_t> textures;}; // Batches name positions in textures.
SharedPartModel loadSharedRim(const std::filesystem::path& root,unsigned rim,std::uint32_t condition);
// Brings the wheel to the tyre the car itself has, and points it at pictures from firstTexture on.
NativeModelChunk fitSharedRim(const SharedPartModel&,const NativeModel& car,const std::array<int,212>& semanticChunks,unsigned firstTexture);
// The spoiler in this car's paint, and set down on this car's boot. Cars that keep a wiper in their standard
// spoiler's place keep it.
SharedPartModel loadSharedSpoiler(const std::filesystem::path& root,const OriginalCarAppearanceConfig&,std::uint32_t condition);
NativeModelChunk fitSharedSpoiler(const SharedPartModel&,unsigned spoiler,unsigned car,const NativeModel& model,const std::array<int,212>& semanticChunks,unsigned firstTexture);
// Adds the borrowed parts behind the car's own chunks and points the arcade's slots at them. The model already has
// its materials; firstTexture is the size of the car's own bank.
struct SharedPartModels {
    std::optional<SharedPartModel> rim,spoiler;unsigned spoilerDesign=0;
    static SharedPartModels load(const std::filesystem::path& root,const OriginalCarAppearanceConfig&,std::uint32_t condition);
    void place(std::array<int,212>& semanticChunks,std::size_t& chunkCount)const;
    void append(NativeModel&,unsigned car,const std::array<int,212>& ownSemanticChunks,unsigned firstTexture)const;
};
// The car's bank with the pictures of these parts behind its own; none takes them away again.
void fitSharedTextures(NativeTextureBank&,const std::filesystem::path& root,SharedParts);
}
