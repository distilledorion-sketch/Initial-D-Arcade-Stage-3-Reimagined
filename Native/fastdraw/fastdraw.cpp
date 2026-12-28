// Draws the game's scene straight to Unity's current camera target. The same
// triangles, order, textures, shader and fixed-function rules as
// Idas3SceneRenderer.cs, without a Unity object and material for every piece.
#define NOMINMAX
#include <windows.h>
#include <d3d11_1.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>
#include <xmmintrin.h>
using BYTE_=BYTE;
#include "shaders.h"
using Microsoft::WRL::ComPtr;
#define API extern "C" __declspec(dllexport)

namespace {
struct Vertex{float p[3],n[3],c[4],uv[2],o[4];};
struct Range{uint32_t first,count,texture,tsp,pcw,isp,gmp,flags,gloss,lightScope,viewMask,sourceIndex;float light[4];};
static_assert(sizeof(Vertex)==64&&sizeof(Range)==64);
struct Words{uint32_t a[4],b[4],c[4];float light[4];};
struct Submit{ // Mirrors Idas3SceneRenderer.FastFrame.
    const Vertex* vertices;const Range* ranges;const uint64_t* ids;
    const float* frameWords;const uint32_t* lightWords;const uint32_t* fogWords; // 318, 312 and 34 vectors
    uint64_t textureGeneration;uint32_t rangeCount,vertexCount,textureCount,viewCount,sourceLighting,reserved;
    float trackLighting,pad;float depth[2][4];
};
struct Bounds{float c[3],e[3];};
// One upright see-through panel (a tree, a hedge): where it is and which corners of its piece it uses.
struct Card{float at[3];uint32_t first,count;};
struct Piece{uint32_t first=0,count=0;std::vector<uint32_t> index;Bounds box{};std::vector<Card> cards;uint32_t once=0;}; // once: sampler bits for the directions its picture is used only once in. // A fixed piece in the big buffer.
struct Item{
    uint32_t range,pipeline,texture,state,first,count;int moving;uint32_t mask;bool depth;
    bool same(const Item& o)const{return pipeline==o.pipeline&&texture==o.texture&&state==o.state;}
};
inline uint64_t nextNumber(){static uint64_t n=0;return ++n;}
// The big lists are handed on from old layouts to new ones: fresh memory of that size is slow to touch.
inline std::vector<std::vector<uint32_t>>& spareLists(){static auto& s=*new std::vector<std::vector<uint32_t>>;return s;}
struct Layout{
    ~Layout(){if(index.capacity()&&spareLists().size()<6)spareLists().push_back(std::move(index));}
    const uint64_t number=nextNumber();
    std::vector<Range> ranges;std::vector<uint64_t> ids;uint64_t generation=0;uint32_t views=0,lighting=0;
    std::vector<Item> items,depth;std::vector<Bounds> boxes,depthBoxes;std::vector<uint32_t> moving; // moving: range numbers
    std::vector<Card> cards;std::vector<uint32_t> cardItem;std::vector<uint8_t> leafy;int lastLeafy=-1; // Card::first counts in index; leafy: 1 for an item made of cards only.
    std::vector<uint32_t> index;std::vector<Words> states;ComPtr<ID3D11Buffer> corners;
    std::vector<ID3D11ShaderResourceView*> views_;std::vector<uint32_t> samplers;
};
struct Moving{uint32_t first,count;Bounds box;};
// The imported tracks: Unity keeps their meshes and textures, this draws them.
struct ImportedMaterial{ // Mirrors Idas3ImportedDraw.Look.
    float v[11][4];ID3D11Resource *texture,*shadow;ID3D11Buffer *cells,*lights;uint32_t sampler,shadowSampler,queue,blend,zwrite,coverage,geometry,faces,plain,reserved;
};
struct Placed{float m[12];uint32_t material;int32_t part;uint32_t visible,facing;float scale,x,z,pad;}; // Mirrors Idas3ImportedDraw.Item.
struct PlacedRow{float m[12];uint32_t material,a,b,c;};
struct Part{ComPtr<ID3D11Buffer> vertices[4],index;UINT strides[4]{},streams=0;DXGI_FORMAT format=DXGI_FORMAT_R16_UINT;uint32_t first=0,count=0,base=0;Bounds box{};std::vector<D3D11_INPUT_ELEMENT_DESC> elements;ComPtr<ID3D11InputLayout> layout[2];bool leaves=false;mutable ComPtr<ID3D11Buffer> sorted;};
struct Look{ComPtr<ID3D11ShaderResourceView> texture,shadow,cells,lights;ComPtr<ID3D11SamplerState> sampler,shadowSampler;ComPtr<ID3D11BlendState> blend;ComPtr<ID3D11DepthStencilState> depth;uint32_t queue=0;int kind=0;bool geometry=false,faces=false,plain=false,solid=false,sky=false,covered=false;};
struct Looks{const uint64_t number=nextNumber();std::shared_ptr<const std::vector<Look>> list;std::vector<std::array<float,64>> words;};
struct Turned{float c[3],x[3],y[3],z[3];}; // A box that follows its object: middle and three half sides.
struct Objects{std::vector<Turned> turned;std::vector<uint32_t> changed;bool whole=true;std::vector<PlacedRow> rows;std::vector<Bounds> boxes;std::vector<int32_t> part;uint64_t serial=0;};
struct Scenery{std::shared_ptr<const Looks> looks;std::shared_ptr<const std::vector<Part>> parts;std::shared_ptr<const Objects> objects;float eye[3]{};explicit operator bool()const{return looks&&objects;}};
struct Slot{
    Scenery scenery;
    std::shared_ptr<Layout> layout;std::vector<Vertex> vertices;std::vector<Moving> moving;uint64_t serial=0;
    std::array<float,318*4> frame{};std::array<uint32_t,312*4> light{};std::array<uint32_t,34*4> fog{};
    float track=0;float depth[2][4]{};std::array<std::array<float,64>,2> pools{};bool pooled=false;uint32_t poolTexture=0;int poolItem=-1;
};
struct Upload{uint64_t serial;uint32_t first;std::vector<Vertex> data;ComPtr<ID3D11Buffer> buffer;};

ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> context;ComPtr<ID3D11DeviceContext1> context1;
std::mutex guard;std::array<Slot,8> slots;uint64_t serial=0,drawnSerial=0;std::vector<Upload> uploads;
ComPtr<ID3D11Buffer> poolWords,pool,spare,ids,movingBuffer,frameBuffer,lightBuffer,fogBuffer,constants;uint32_t poolSize=0,poolUsed=0,movingSize=0,movingAt=0,movingBase=0;
// Everything a race needs is created before it starts: a new buffer in the middle of one can hold the card up for a tenth of a second.
ComPtr<ID3D11Buffer> indexBuffer,statesBuffer,looksBuffer;ComPtr<ID3D11ShaderResourceView> statesView;uint32_t indexSize=0,looksSize=0;uint64_t loadedLayout=0,loadedLooks=0;
ComPtr<ID3D11ShaderResourceView> frameView,lightView,fogView;ComPtr<ID3D11InputLayout> input;
ComPtr<ID3D11VertexShader> vs[3];ComPtr<ID3D11GeometryShader> gs[3];ComPtr<ID3D11PixelShader> ps[3][4],depthPS,fillPS; // ps, importedPS: last number 0 everything, 1 by day, 2 at night but not Midnight, 3 that without a lit roadside lamp
int lightKind=0;bool weakCard=false; // Graphics built into the processor: little memory of its own.
ComPtr<ID3D11RasterizerState> raster;ComPtr<ID3D11SamplerState> samplers[32];ComPtr<ID3D11BlendState> noColour,fillBlend;
std::unordered_map<uint64_t,Piece> pieces;uint64_t poolGeneration=~0ull;
std::unordered_map<uint64_t,ComPtr<ID3D11ShaderResourceView>> textures;ComPtr<ID3D11ShaderResourceView> white;uint64_t textureGeneration=~0ull;
std::shared_ptr<std::vector<Part>> parts=std::make_shared<std::vector<Part>>();std::shared_ptr<const Looks> looks;std::shared_ptr<const Objects> objects;uint64_t objectSerial=0,drawnObjects=0;
ComPtr<ID3D11VertexShader> importedVS[2];ComPtr<ID3D11GeometryShader> importedGS;ComPtr<ID3D11PixelShader> importedPS[2][3][5];ComPtr<ID3D11BlendState> noColourCovered;ComPtr<ID3D11DepthStencilState> sameDepth;
ComPtr<ID3D11Buffer> placedBuffer,visibleBuffer;ComPtr<ID3D11ShaderResourceView> placedView;uint32_t placedSize=0,visibleSize=0;
// Hidden trees. The card draws the ones it saw a moment ago, holds the box of every other tree against that
// picture, and adds those that show. Nothing visible is ever left out, and what is hidden costs almost nothing.
struct Asked{uint32_t id,group;};struct Args{uint32_t count,instances,first,base,start;};
ComPtr<ID3D11RasterizerState> cullStates[2]; // Without the front, without the back.
ComPtr<ID3D11ComputeShader> siftCS;ComPtr<ID3D11Buffer> askedBuffer,askedVertices,argsBuffer,siftedBuffer,drawnBuffer,siftConstants;ComPtr<ID3D11ShaderResourceView> askedView,drawnView;
ComPtr<ID3D11UnorderedAccessView> argsWrite,siftedWrite,drawnWrite;uint32_t askedSize=0,argsSize=0;uint32_t viewStamps[2]{1000,1000};
ComPtr<ID3D11VertexShader> boxVS;ComPtr<ID3D11PixelShader> boxPS;ComPtr<ID3D11InputLayout> boxInput;ComPtr<ID3D11DepthStencilState> boxDepth;
ComPtr<ID3D11Buffer> boxBuffer,seenBuffer;ComPtr<ID3D11ShaderResourceView> boxView,seenView;ComPtr<ID3D11UnorderedAccessView> seenMark;std::vector<uint32_t> visibleList;
std::map<uint32_t,ComPtr<ID3D11SamplerState>> importedSamplers;
std::vector<uint64_t> wanted;std::shared_ptr<Layout> current;
struct Pipeline{int shader;bool geometry,headlight;uint32_t cull,blend,zwrite,ztest;ComPtr<ID3D11BlendState> blendState;ComPtr<ID3D11DepthStencilState> depthState;};
std::vector<Pipeline> pipelines;std::map<std::array<uint32_t,5>,uint32_t> pipelineIds;ComPtr<ID3D11DepthStencilState> fillDepth[9];
std::atomic<uint32_t> statDraws{0},statLayouts{0},statError{0};
constexpr uint32_t maxStates=65536;

// Set IDAS3_FAST_LOG to a file name to see what each rebuild cost.
FILE* logFile(){static FILE* f=[]{const char* n=std::getenv("IDAS3_FAST_LOG");return n?std::fopen(n,"w"):nullptr;}();return f;}
double now(){static const double scale=[]{LARGE_INTEGER f;QueryPerformanceFrequency(&f);return 1000./f.QuadPart;}();LARGE_INTEGER t;QueryPerformanceCounter(&t);return t.QuadPart*scale;}
double pieceMs=0;uint32_t newPieces=0,newCorners=0;
bool ok(HRESULT r){if(FAILED(r)){statError=uint32_t(r);return false;}return true;}
ComPtr<ID3D11Buffer> makeBuffer(uint32_t bytes,D3D11_USAGE usage,uint32_t bind,const void* data=nullptr,uint32_t stride=0){
    D3D11_BUFFER_DESC d{bytes,usage,bind,UINT(usage==D3D11_USAGE_DYNAMIC?D3D11_CPU_ACCESS_WRITE:0),UINT(stride?D3D11_RESOURCE_MISC_BUFFER_STRUCTURED:0),stride};
    D3D11_SUBRESOURCE_DATA s{data,0,0};ComPtr<ID3D11Buffer> b;ok(device->CreateBuffer(&d,data?&s:nullptr,&b));return b;
}
ComPtr<ID3D11ShaderResourceView> viewOf(ID3D11Buffer* b){ComPtr<ID3D11ShaderResourceView> v;if(b)ok(device->CreateShaderResourceView(b,nullptr,&v));return v;}
D3D11_BLEND factor(uint32_t code,bool source,bool alpha){
    switch(code){
    case 0:return D3D11_BLEND_ZERO;case 1:return D3D11_BLEND_ONE;
    case 2:return alpha?(source?D3D11_BLEND_DEST_ALPHA:D3D11_BLEND_SRC_ALPHA):(source?D3D11_BLEND_DEST_COLOR:D3D11_BLEND_SRC_COLOR);
    case 3:return alpha?(source?D3D11_BLEND_INV_DEST_ALPHA:D3D11_BLEND_INV_SRC_ALPHA):(source?D3D11_BLEND_INV_DEST_COLOR:D3D11_BLEND_INV_SRC_COLOR);
    case 4:return D3D11_BLEND_SRC_ALPHA;case 5:return D3D11_BLEND_INV_SRC_ALPHA;case 6:return D3D11_BLEND_DEST_ALPHA;default:return D3D11_BLEND_INV_DEST_ALPHA;}
}
// Unity turns every comparison round for its reversed depth.
D3D11_COMPARISON_FUNC compare(uint32_t source){
    static const D3D11_COMPARISON_FUNC table[]={D3D11_COMPARISON_NEVER,D3D11_COMPARISON_LESS,D3D11_COMPARISON_EQUAL,D3D11_COMPARISON_LESS_EQUAL,
        D3D11_COMPARISON_GREATER,D3D11_COMPARISON_NOT_EQUAL,D3D11_COMPARISON_GREATER_EQUAL,D3D11_COMPARISON_ALWAYS};return table[source&7];
}
ComPtr<ID3D11DepthStencilState> depthState(uint32_t test,bool write){
    D3D11_DEPTH_STENCIL_DESC d{};d.DepthEnable=TRUE;d.DepthWriteMask=write?D3D11_DEPTH_WRITE_MASK_ALL:D3D11_DEPTH_WRITE_MASK_ZERO;d.DepthFunc=compare(test);
    ComPtr<ID3D11DepthStencilState> s;ok(device->CreateDepthStencilState(&d,&s));return s;
}
ComPtr<ID3D11BlendState> blendState(D3D11_BLEND s,D3D11_BLEND d,D3D11_BLEND sa,D3D11_BLEND da,UINT8 mask){
    D3D11_BLEND_DESC b{};auto& t=b.RenderTarget[0];t.BlendEnable=!(s==D3D11_BLEND_ONE&&d==D3D11_BLEND_ZERO&&sa==D3D11_BLEND_ONE&&da==D3D11_BLEND_ZERO);
    t.SrcBlend=s;t.DestBlend=d;t.SrcBlendAlpha=sa;t.DestBlendAlpha=da;t.BlendOp=t.BlendOpAlpha=D3D11_BLEND_OP_ADD;t.RenderTargetWriteMask=mask;
    ComPtr<ID3D11BlendState> r;ok(device->CreateBlendState(&b,&r));return r;
}
uint32_t pipelineFor(int shader,bool geometry,bool headlight,uint32_t cull,uint32_t blend,uint32_t ztest,uint32_t zwrite){
    const std::array<uint32_t,5> key{uint32_t(shader)|uint32_t(geometry)<<4|uint32_t(headlight)<<5,blend,ztest,zwrite,cull};
    if(auto f=pipelineIds.find(key);f!=pipelineIds.end())return f->second;
    const auto s=blend>>3&7,d=blend&7;
    pipelines.push_back({shader,geometry,headlight,cull,blend,zwrite,ztest,blendState(factor(s,true,false),factor(d,false,false),factor(s,true,true),factor(d,false,true),15),depthState(ztest,zwrite)});
    if(!fillDepth[ztest])fillDepth[ztest]=depthState(ztest,false);
    return pipelineIds[key]=uint32_t(pipelines.size()-1);
}
uint32_t listOf(const Range& r){return r.flags&1?r.pcw>>24&7:0;}
Bounds boundsOf(const Vertex* v,uint32_t n,const Range& r){
    const bool card=(r.flags&4)!=0;float lo[3]{1e30f,1e30f,1e30f},hi[3]{-1e30f,-1e30f,-1e30f};
    for(uint32_t i=0;i<n;++i){
        const float* p=card?v[i].n:v[i].p;float radius=0;
        if(card){const float z=(r.gmp&512)?v[i].p[2]:0;radius=std::sqrt(v[i].p[0]*v[i].p[0]+v[i].p[1]*v[i].p[1]+z*z);}
        for(int k=0;k<3;++k){lo[k]=std::min(lo[k],p[k]-radius);hi[k]=std::max(hi[k],p[k]+radius);}
    }
    Bounds b;for(int k=0;k<3;++k){b.c[k]=(lo[k]+hi[k])*.5f;b.e[k]=(hi[k]-lo[k])*.5f+.05f;}return b;
}
// A piece's panels, two triangles at a time. None when part of it lies flat: paint and shadows on the road keep their order.
// Round bushes have flat parts too: at least a third of a bush stands up, and its picture is not laid out again and again.
std::vector<Card> cardsOf(const Vertex* v,uint32_t n,const Range& r){
    std::vector<Card> out;uint32_t flat=0;const bool card=(r.flags&4)!=0;const auto same=[&](uint32_t a,uint32_t b){return !std::memcmp(card?v[a].n:v[a].p,card?v[b].n:v[b].p,12)&&(!card||!std::memcmp(v[a].p,v[b].p,8));};
    for(uint32_t i=0;i+2<n;){
        uint32_t many=3;bool lies=false;
        if(!card){
            float a[3],b[3];for(int k=0;k<3;++k){a[k]=v[i+1].p[k]-v[i].p[k];b[k]=v[i+2].p[k]-v[i].p[k];}
            const float x=a[1]*b[2]-a[2]*b[1],y=a[2]*b[0]-a[0]*b[2],z=a[0]*b[1]-a[1]*b[0];
            lies=y*y>.25f*(x*x+y*y+z*z);
        }
        if(i+5<n){int shared=0;for(uint32_t a=0;a<3;++a)for(uint32_t b=3;b<6;++b)if(same(i+a,i+b)){++shared;break;}if(shared>=2)many=6;}
        if(lies)flat+=many;
        Card one{{},i,many};for(int k=0;k<3;++k){float lo=1e30f,hi=-1e30f;for(uint32_t a=0;a<many;++a){const float q=(card?v[i+a].n:v[i+a].p)[k];lo=std::min(lo,q);hi=std::max(hi,q);}one.at[k]=(lo+hi)*.5f;}
        out.push_back(one);i+=many;
    }
    if(flat){
        if(flat*3>n*2)return {};
        for(int k=0;k<2;++k){float lo=1e30f,hi=-1e30f;for(uint32_t i=0;i<n;++i){lo=std::min(lo,v[i].uv[k]);hi=std::max(hi,v[i].uv[k]);}if(hi-lo>2.01f)return {};}
    }
    return out;
}
uint64_t hashVertex(const Vertex& v){uint64_t w[8];std::memcpy(w,&v,64);uint64_t h=0x9e3779b97f4a7c15ull;for(auto x:w)h=(std::rotl(h,23)^x)*0x9fb21c651e98df25ull;return h^h>>32;}
const Piece& pieceFor(const Submit& f,const Range& r,uint64_t id){
    auto [at,fresh]=pieces.try_emplace(id);auto& p=at->second;if(!fresh)return p;
    const double began=now();float step[2]{};bool single[2]{};++newPieces;newCorners+=r.count;
    const Vertex* v=f.vertices+r.first;p.box=boundsOf(v,r.count,r);if(listOf(r)==2){
        p.cards=cardsOf(v,r.count,r);
        if((r.flags&1)&&(r.lightScope==1||(r.flags&16)))for(int k=0;k<2;++k){
            float low=1e30f,high=-1e30f;for(uint32_t n=0;n<r.count;++n){low=std::min(low,v[n].uv[k]);high=std::max(high,v[n].uv[k]);}
            const float whole=std::floor(low+.002f);single[k]=high-whole<1.002f;step[k]=whole; // Many of these pictures run from -1 to 0.
        }
        // Up and down always; sideways only for a strip that repeats the other way (the far ridges lie on their side).
        single[0]=single[0]&&!single[1]&&!(r.tsp&(1u<<16|1u<<18));single[1]=single[1]&&!(r.tsp&(1u<<15|1u<<17));
        p.once=(single[0]?1u:0u)|(single[1]?2u:0u);
    }p.index.resize(r.count);
    // Give identical corners one number so their lighting is worked out once.
    std::vector<Vertex> kept;kept.reserve(r.count);uint32_t size=16;while(size<r.count*2)size*=2;std::vector<uint32_t> table(size,~0u);
    for(uint32_t i=0;i<r.count;++i){
        auto h=uint32_t(hashVertex(v[i]))&(size-1);
        while(table[h]!=~0u&&std::memcmp(&kept[table[h]],v+i,64))h=(h+1)&(size-1);
        if(table[h]==~0u){table[h]=uint32_t(kept.size());kept.push_back(v[i]);}
        p.index[i]=table[h];
    }
    for(int k=0;k<2;++k)if(single[k]&&step[k]!=0)for(auto& corner:kept)corner.uv[k]-=step[k];
    p.first=poolUsed;p.count=uint32_t(kept.size());poolUsed+=p.count;uploads.push_back({serial+1,p.first,std::move(kept),pool});pieceMs+=now()-began;return p;
}
bool isHeadlight(const Range& r){return (r.flags&7)==3&&r.pcw==0x8a00071eu&&(r.gmp&512)&&r.tsp>>29==2&&(r.tsp>>26&7)==1&&(r.tsp>>22&3)==2;}
bool visible(const Range& r){return r.count&&r.viewMask;}
// Everything that decides how a piece looks. Where its corners sit is separate.
bool sameLook(Range a,Range b){a.first=b.first=0;a.sourceIndex=b.sourceIndex=0;return !std::memcmp(&a,&b,64);}
bool stillFits(const Submit& f,const Layout& l){
    if(l.generation!=f.textureGeneration||l.views!=f.viewCount||l.lighting!=f.sourceLighting||l.ranges.size()!=f.rangeCount)return false;
    if(std::memcmp(l.ids.data(),f.ids,f.rangeCount*8ull))return false;
    if(!std::memcmp(l.ranges.data(),f.ranges,f.rangeCount*64ull))return true;
    for(uint32_t i=0;i<f.rangeCount;++i){
        auto a=l.ranges[i];const auto& b=f.ranges[i];
        if(!f.ids[i]&&visible(a)&&visible(b))a.count=b.count; // Moving pieces may grow and shrink.
        if(!sameLook(a,b))return false;
    }
    return true;
}
std::shared_ptr<Layout> build(const Submit& f){
    if(poolGeneration!=f.textureGeneration){poolGeneration=f.textureGeneration;pieces.clear();poolUsed=0;}
    uint32_t most=0;for(uint32_t i=0;i<f.rangeCount;++i)if(visible(f.ranges[i])&&f.ids[i])most+=f.ranges[i].count;
    if(!pool||poolUsed+most>poolSize){
        // Start again rather than track gaps: only what is on show is put back.
        pieces.clear();poolUsed=0;
        if(!pool||most*2>poolSize){poolSize=std::max(poolSize,std::max(1u<<20,most*2));pool=makeBuffer(poolSize*64,D3D11_USAGE_DEFAULT,D3D11_BIND_VERTEX_BUFFER);if(!pool)return {};}
    }
    auto out=std::make_shared<Layout>();auto& l=*out;
    l.ranges.assign(f.ranges,f.ranges+f.rangeCount);l.ids.assign(f.ids,f.ids+f.rangeCount);l.generation=f.textureGeneration;l.views=f.viewCount;l.lighting=f.sourceLighting;
    std::vector<uint32_t> index;if(!spareLists().empty()){index=std::move(spareLists().back());spareLists().pop_back();index.clear();}index.reserve(std::max(1u<<18,most*2));
    std::vector<Words> states;states.reserve(f.rangeCount);l.items.reserve(f.rangeCount);l.boxes.reserve(f.rangeCount);std::unordered_map<uint64_t,uint32_t> textureIds;
    static std::vector<uint32_t> stateSlots(8192);std::fill(stateSlots.begin(),stateSlots.end(),~0u); // Open-addressed: at most 4,000 pieces.
    std::vector<const Piece*> piece(f.rangeCount);std::vector<uint8_t> turned(f.rangeCount);
    for(uint32_t list:{0u,4u,2u})for(uint32_t i=0;i<f.rangeCount;++i){
        const auto& r=f.ranges[i];if(!visible(r)||listOf(r)!=list)continue;
        const bool source=(r.flags&1)!=0,course=r.lightScope==1||(r.flags&16);
        const uint32_t cull=source&&(course||(r.flags&32))&&!(r.flags&4)?r.isp>>27&3:0;
        const bool head=isHeadlight(r),smooth=!source||(r.pcw&2),direct=head||smooth;
        // The graphics card itself drops the side that faces away; see cullStates. Changing which side is dear on some cards,
        // so fixed pieces that drop the other one get their triangles turned round instead: one setting for all.
        const bool turn=smooth&&!head&&cull==3&&f.ids[i]&&r.count%3==0;const uint32_t byCard=smooth&&!head&&cull>1?(turn?2:cull):0;
        const bool lit=f.sourceLighting&&source&&r.lightScope==1&&!(r.flags&8)&&!head,noClip=lit&&r.viewMask==3&&list!=4;
        // b[1]: 1 a card that turns to the camera, 2 upright leaves.
        Words w{};w.a[0]=r.pcw;w.a[1]=r.tsp;w.a[2]=r.gmp;w.a[3]=r.flags&1;w.b[0]=r.flags>>1&1;w.b[1]=(r.flags>>2&1)|(source&&course&&list==2&&r.tsp>>29==4&&(r.tsp>>26&7)==5&&f.ids[i]&&!pieceFor(f,r,f.ids[i]).cards.empty()?2u:0u);w.b[2]=r.lightScope!=0;w.b[3]=r.lightScope;
        w.c[0]=r.viewMask;w.c[1]=direct?0:cull;w.c[2]=std::bit_cast<uint32_t>(r.flags&64?-1.f:course&&list!=2&&!(r.flags&2)&&!(r.gmp&512)?1.f:0.f);
        const auto g=r.gloss&255;w.c[3]=std::bit_cast<uint32_t>((1+(g&31)/32.f)*std::pow(2.f,float(int(g>>5)-1)));
        w.light[0]=r.light[0];w.light[1]=r.light[1];w.light[2]=r.light[2];w.light[3]=r.flags&8?1.f:0.f;
        uint64_t hash=0,part[8];std::memcpy(part,&w,64);for(auto v:part)hash=(hash^v)*0x9E3779B97F4A7C15ull,hash^=hash>>29;
        if(states.size()>=4096){statError=2;return {};}uint32_t place=uint32_t(hash>>40)&8191;while(stateSlots[place]!=~0u&&std::memcmp(&states[stateSlots[place]],&w,64))place=(place+1)&8191;
        if(stateSlots[place]==~0u){stateSlots[place]=uint32_t(states.size());states.push_back(w);}const uint32_t state=stateSlots[place];
        const uint32_t s=source?r.tsp>>29:1,d=source?r.tsp>>26&7:0,test=!source||list==2?6:r.isp>>29,write=source&&list==2?0:(!source||list==4||!(r.isp>>26&1))?1:0;
        const uint32_t sampler=source?((r.tsp>>16&1)|(r.tsp>>15&1)<<1|(r.tsp>>18&1)<<2|(r.tsp>>17&1)<<3|((r.tsp>>13&3)?16u:0u)):16u;
        const uint64_t textureKey=uint64_t(r.texture<f.textureCount?r.texture:~0u)<<32|sampler;
        // A strip of trees that shows its picture once must not blend one edge with the opposite one: that drew a thin line over the ridge.
        const uint32_t edge=list==2&&f.ids[i]?pieceFor(f,r,f.ids[i]).once:0u;
        const auto texture=textureIds.try_emplace(textureKey|edge<<6,uint32_t(l.views_.size()));
        if(texture.second){
            ID3D11ShaderResourceView* v=white.Get();
            if(r.texture<f.textureCount){if(auto t=textures.find(textureKey);t!=textures.end())v=t->second.Get();else wanted.push_back(textureKey);}
            l.views_.push_back(v);l.samplers.push_back(r.texture<f.textureCount?sampler|edge:32u);
        }
        Item item{i,pipelineFor(noClip?2:lit?1:0,!direct,head,byCard,s<<3|d,test,write),texture.first->second,state,uint32_t(index.size()),r.count,-1,r.viewMask,
            source&&course&&list==2&&s==4&&d==5};
        if(f.ids[i]){const auto& p=pieceFor(f,r,f.ids[i]);if(p.index.size()!=r.count){statError=1;return {};}piece[i]=&p;const size_t at=index.size(),many=p.index.size();index.resize(at+many);for(size_t n=0;n<many;++n)index[at+n]=p.first+p.index[n];if(turn){for(size_t n=0;n<many;n+=3)std::swap(index[at+n+1],index[at+n+2]);turned[i]=1;}l.boxes.push_back(p.box);}
        else{item.moving=int(l.moving.size());l.moving.push_back(i);l.boxes.push_back({});}
        const bool leaves=item.depth&&piece[i]&&!piece[i]->cards.empty();l.leafy.push_back(leaves);
        if(leaves){l.lastLeafy=int(l.items.size());for(auto one:piece[i]->cards){one.first+=item.first;l.cards.push_back(one);l.cardItem.push_back(uint32_t(l.items.size()));}}
        l.items.push_back(item);
    }
    if(!wanted.empty())return {};
    // The depth-only pass gives the same result in any order, so group it by look.
    std::vector<uint32_t> order;for(uint32_t i=0;i<l.items.size();++i)if(l.items[i].depth)order.push_back(i);
    std::stable_sort(order.begin(),order.end(),[&](uint32_t a,uint32_t b){const auto &x=l.items[a],&y=l.items[b];return x.texture!=y.texture?x.texture<y.texture:x.state<y.state;});
    for(auto at:order){auto item=l.items[at];item.pipeline=pipelines[item.pipeline].geometry?4:pipelines[item.pipeline].cull; // Of a pipeline only this matters here.
        if(item.moving<0){item.first=uint32_t(index.size());const auto& p=*piece[item.range];const size_t to=index.size(),many=p.index.size();index.resize(to+many);for(size_t n=0;n<many;++n)index[to+n]=p.first+p.index[n];if(turned[item.range])for(size_t n=0;n<many;n+=3)std::swap(index[to+n+1],index[to+n+2]);}l.depth.push_back(item);l.depthBoxes.push_back(l.boxes[at]);}
    l.corners=pool;if(states.size()>maxStates){statError=2;return {};}
    l.index=std::move(index);l.states=std::move(states);
    ++statLayouts;return out;
}
void write(ID3D11Buffer* b,const void* data,size_t bytes){
    D3D11_MAPPED_SUBRESOURCE m;if(ok(context->Map(b,0,D3D11_MAP_WRITE_DISCARD,0,&m))){std::memcpy(m.pData,data,bytes);context->Unmap(b,0);}
}
struct Planes{
    __m128 x,y,z,w,ax,ay,az;
    explicit Planes(const float* m){ // Row-vector matrix words: left, right, bottom, top.
        alignas(16) float p[4][4];
        for(int k=0;k<4;++k){const float X=m[k*4],Y=m[k*4+1],W=m[k*4+3];p[k][0]=W+X;p[k][1]=W-X;p[k][2]=W+Y;p[k][3]=W-Y;}
        x=_mm_load_ps(p[0]);y=_mm_load_ps(p[1]);z=_mm_load_ps(p[2]);w=_mm_load_ps(p[3]);
        const auto mask=_mm_castsi128_ps(_mm_set1_epi32(0x7fffffff));ax=_mm_and_ps(x,mask);ay=_mm_and_ps(y,mask);az=_mm_and_ps(z,mask);
    }
    bool outside(const Bounds& b)const{
        auto s=_mm_add_ps(w,_mm_mul_ps(x,_mm_set1_ps(b.c[0])));s=_mm_add_ps(s,_mm_mul_ps(y,_mm_set1_ps(b.c[1])));s=_mm_add_ps(s,_mm_mul_ps(z,_mm_set1_ps(b.c[2])));
        s=_mm_add_ps(s,_mm_mul_ps(ax,_mm_set1_ps(b.e[0])));s=_mm_add_ps(s,_mm_mul_ps(ay,_mm_set1_ps(b.e[1])));s=_mm_add_ps(s,_mm_mul_ps(az,_mm_set1_ps(b.e[2])));
        return _mm_movemask_ps(s)!=0;
    }
};
// With IDAS3_FAST_LOG set, the graphics card's own clock times each view:
// from its first event to its last, so Unity's scenery in between counts too.
struct Timer{ComPtr<ID3D11Query> mark[2][8];int marks[2]{};ComPtr<ID3D11Query> frame,at[2][2];bool open=false,used[2]{};};
std::array<Timer,8> timers;uint64_t timerFrame=0;std::vector<float> gpuTimes[2];
double markSum[2][8]{};uint32_t markCount[2]{};
void timeView(int view,bool begin){
    if(!logFile())return;
    if(!timers[0].frame)for(auto& t:timers){D3D11_QUERY_DESC d{D3D11_QUERY_TIMESTAMP_DISJOINT,0};device->CreateQuery(&d,&t.frame);d.Query=D3D11_QUERY_TIMESTAMP;for(auto& v:t.at)for(auto& q:v)device->CreateQuery(&d,&q);for(auto& v:t.mark)for(auto& q:v)device->CreateQuery(&d,&q);}
    if(begin&&view==0){
        auto& last=timers[timerFrame&7];if(last.open){context->End(last.frame.Get());last.open=false;}
        auto& t=timers[++timerFrame&7];
        if(t.used[0]){
            D3D11_QUERY_DATA_TIMESTAMP_DISJOINT j{};UINT64 v[2]{};
            if(context->GetData(t.frame.Get(),&j,sizeof j,D3D11_ASYNC_GETDATA_DONOTFLUSH)==S_OK&&!j.Disjoint)for(int k=0;k<2;++k)
                if(t.used[k]&&context->GetData(t.at[k][0].Get(),v,8,1)==S_OK&&context->GetData(t.at[k][1].Get(),v+1,8,1)==S_OK){gpuTimes[k].push_back(float((v[1]-v[0])*1000./j.Frequency));UINT64 last=v[0],w=0;for(int q=0;q<t.marks[k];++q)if(context->GetData(t.mark[k][q].Get(),&w,8,1)==S_OK){markSum[k][q]+=(w-last)*1000./j.Frequency;last=w;}++markCount[k];}
            if(gpuTimes[0].size()>=400){for(int k=0;k<2;++k){auto& g=gpuTimes[k];std::sort(g.begin(),g.end());if(!g.empty())std::fprintf(logFile(),"gpu view %d median %.3f p99 %.3f ms\n",k,g[g.size()/2],g[g.size()*99/100]);g.clear();std::fprintf(logFile()," parts %d:",k);for(auto& q:markSum[k]){std::fprintf(logFile()," %.3f",q/std::max(1u,markCount[k]));q=0;}markCount[k]=0;std::fprintf(logFile(),"\n");}std::fflush(logFile());}
        }
        t.used[0]=t.used[1]=false;t.marks[0]=t.marks[1]=0;context->Begin(t.frame.Get());t.open=true;
    }
    auto& t=timers[timerFrame&7];if(!t.open)return;context->End(t.at[view][begin?0:1].Get());if(!begin)t.used[view]=true;
}
ComPtr<ID3D11Query> statQ;int statAt=0;
void statBegin(int which){if(!logFile())return;static uint64_t n=0;if(!statQ&&(n++%97)==0){D3D11_QUERY_DESC d{D3D11_QUERY_PIPELINE_STATISTICS,0};device->CreateQuery(&d,&statQ);context->Begin(statQ.Get());statAt=which;}}
void statEnd(int which){if(!statQ||statAt!=which)return;context->End(statQ.Get());D3D11_QUERY_DATA_PIPELINE_STATISTICS s{};while(context->GetData(statQ.Get(),&s,sizeof s,0)==S_FALSE);static int told=0;if(told++<60)std::fprintf(logFile(),"stat event %d: corners %llu triangles %llu vs %llu gs %llu>%llu clip %llu>%llu ps %llu\n",which,s.IAVertices,s.IAPrimitives,s.VSInvocations,s.GSInvocations,s.GSPrimitives,s.CInvocations,s.CPrimitives,s.PSInvocations);statQ.Reset();}
void timeMark(int view){if(!logFile())return;auto& t=timers[timerFrame&7];if(t.open&&t.marks[view]<8)context->End(t.mark[view][t.marks[view]++].Get());}
ComPtr<ID3D11Buffer> rawBuffer(uint32_t bytes,uint32_t bind,uint32_t misc,ComPtr<ID3D11UnorderedAccessView>& write_){
    D3D11_BUFFER_DESC d{bytes,D3D11_USAGE_DEFAULT,bind|D3D11_BIND_UNORDERED_ACCESS,0,misc|D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS,0};ComPtr<ID3D11Buffer> to;write_.Reset();if(!ok(device->CreateBuffer(&d,nullptr,&to)))return {};
    D3D11_UNORDERED_ACCESS_VIEW_DESC u{};u.Format=DXGI_FORMAT_R32_TYPELESS;u.ViewDimension=D3D11_UAV_DIMENSION_BUFFER;u.Buffer.NumElements=bytes/4;u.Buffer.Flags=D3D11_BUFFER_UAV_FLAG_RAW;ok(device->CreateUnorderedAccessView(to.Get(),&u,&write_));return to;
}
// The card fetches a texture or model the first time it is drawn, which can take a few hundredths of a second.
// Do that for everything at once, off the edge of the picture, before the race moves.
const void* warmedParts=nullptr;
void growAsked(uint32_t n){askedSize=n;askedBuffer=makeBuffer(n*8,D3D11_USAGE_DYNAMIC,D3D11_BIND_SHADER_RESOURCE,nullptr,8);askedView=viewOf(askedBuffer.Get());askedVertices=makeBuffer(n*8,D3D11_USAGE_DYNAMIC,D3D11_BIND_VERTEX_BUFFER);siftedBuffer=rawBuffer(n*8,D3D11_BIND_VERTEX_BUFFER,0,siftedWrite);}
void growArgs(uint32_t n){argsSize=n;argsBuffer=rawBuffer(n*40,0,D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS,argsWrite);}
// A tree is mostly leaves behind leaves. Its triangles are kept once more for each of eight sides it can be seen from,
// the near ones first, so the card can skip what they cover. The same triangles make the same picture in any order.
constexpr uint32_t sides=8;
void sortLeaves(const std::vector<Part>& parts_){
    auto* c=context.Get();const double began=now();struct Copy{const Part* p;ComPtr<ID3D11Buffer> corners,index;UINT stream,offset;};std::vector<Copy> copies;
    for(auto& p:parts_){
        if(!p.leaves||p.sorted)continue;Copy k{&p};bool found=false;for(auto& e:p.elements)if(!std::strcmp(e.SemanticName,"POSITION")&&e.Format==DXGI_FORMAT_R32G32B32_FLOAT){k.stream=e.InputSlot;k.offset=e.AlignedByteOffset;found=true;}
        if(!found)continue;auto copy=[&](ID3D11Buffer* from,ComPtr<ID3D11Buffer>& to){D3D11_BUFFER_DESC d;from->GetDesc(&d);d.Usage=D3D11_USAGE_STAGING;d.BindFlags=d.MiscFlags=0;d.StructureByteStride=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;if(!ok(device->CreateBuffer(&d,nullptr,&to)))return false;c->CopyResource(to.Get(),from);return true;};
        if(copy(p.vertices[k.stream].Get(),k.corners)&&copy(p.index.Get(),k.index))copies.push_back(std::move(k));
    }
    std::vector<uint32_t> in,out;std::vector<uint16_t> narrow;std::vector<std::array<float,3>> middle;std::vector<std::pair<float,uint32_t>> order;size_t triangles=0;
    for(auto& k:copies){
        const Part& p=*k.p;D3D11_MAPPED_SUBRESOURCE v,x;if(!ok(c->Map(k.corners.Get(),0,D3D11_MAP_READ,0,&v)))continue;if(!ok(c->Map(k.index.Get(),0,D3D11_MAP_READ,0,&x))){c->Unmap(k.corners.Get(),0);continue;}
        D3D11_BUFFER_DESC vd,xd;k.corners->GetDesc(&vd);k.index->GetDesc(&xd);const bool wide=p.format==DXGI_FORMAT_R32_UINT;const uint32_t n=p.count/3;bool good=p.count%3==0&&(uint64_t(p.first)+p.count)*(wide?4:2)<=xd.ByteWidth;
        in.resize(p.count);middle.resize(n);
        for(uint32_t i=0;good&&i<p.count;++i)in[i]=wide?static_cast<const uint32_t*>(x.pData)[p.first+i]:static_cast<const uint16_t*>(x.pData)[p.first+i];
        for(uint32_t t=0;good&&t<n;++t){auto& m=middle[t];m={};for(int j=0;j<3;++j){const uint64_t at=(uint64_t(in[t*3+j])+p.base)*p.strides[k.stream]+k.offset;if(at+12>vd.ByteWidth){good=false;break;}float q[3];std::memcpy(q,static_cast<const uint8_t*>(v.pData)+at,12);for(int a=0;a<3;++a)m[a]+=q[a];}}
        c->Unmap(k.corners.Get(),0);c->Unmap(k.index.Get(),0);if(!good)continue;
        out.resize(size_t(p.count)*sides);order.resize(n);triangles+=n;
        for(uint32_t s=0;s<sides;++s){const float a=float(s)*6.2831853f/sides,dx=std::cos(a),dz=std::sin(a);
            for(uint32_t t=0;t<n;++t)order[t]={middle[t][0]*dx+middle[t][2]*dz,t};std::sort(order.begin(),order.end());
            for(uint32_t t=0;t<n;++t)std::memcpy(&out[size_t(s)*p.count+t*3],&in[order[t].second*3],12);}
        if(!wide)narrow.assign(out.begin(),out.end());
        p.sorted=makeBuffer(uint32_t(out.size()*(wide?4:2)),D3D11_USAGE_IMMUTABLE,D3D11_BIND_INDEX_BUFFER,wide?static_cast<const void*>(out.data()):narrow.data());
    }
    if(auto* log=logFile())std::fprintf(log,"sorted leaves of %u parts, %u triangles, in %.2f ms\n",unsigned(copies.size()),unsigned(triangles),now()-began);
}
// Which of the sorted lists suits an object: the way from the eye to it, turned into the object's own directions.
uint32_t leafStart(const Part& p,const PlacedRow& row,const Turned& box,const float* eye){
    if(!p.sorted)return p.first;const float x=box.c[0]-eye[0],y=box.c[1]-eye[1],z=box.c[2]-eye[2];const float* m=row.m;
    const float dx=m[0]*x+m[4]*y+m[8]*z,dz=m[2]*x+m[6]*y+m[10]*z;return (uint32_t(int(std::lround(std::atan2(dz,dx)*(sides/6.2831853f)))+int(sides))%sides)*p.count;
}
void warmScenery(const Scenery& scenery){
    sortLeaves(*scenery.parts);
    auto* c=context.Get();const double began=now();D3D11_VIEWPORT keep{};UINT one=1;c->RSGetViewports(&one,&keep);auto away=keep;away.TopLeftX=30000;away.Width=away.Height=1;c->RSSetViewports(1,&away);
    const uint32_t zero=0;static ComPtr<ID3D11Buffer> first=makeBuffer(4,D3D11_USAGE_IMMUTABLE,D3D11_BIND_VERTEX_BUFFER,&zero);
    ID3D11ShaderResourceView* placed=placedView.Get();c->VSSetShaderResources(14,1,&placed);
    const auto& parts_=*scenery.parts;const auto& looks=*scenery.looks->list;
    auto bind=[&](const Part& p,bool faces){if(!p.layout[faces])return false;c->IASetInputLayout(p.layout[faces].Get());ID3D11Buffer* b[5];UINT strides[5],offsets[5]{};for(UINT k=0;k<p.streams;++k){b[k]=p.vertices[k].Get();strides[k]=p.strides[k];}b[p.streams]=first.Get();strides[p.streams]=4;
        c->IASetVertexBuffers(0,p.streams+1,b,strides,offsets);c->IASetIndexBuffer((p.sorted?p.sorted:p.index).Get(),p.format,0);return true;};
    for(size_t i=0;i<looks.size();++i){
        const auto& l=looks[i];const Part* some=nullptr;for(auto& p:parts_)if(p.layout[l.faces]){some=&p;break;}if(!some||!bind(*some,l.faces))continue;
        c->VSSetShader(importedVS[l.faces].Get(),nullptr,0);c->GSSetShader(l.geometry?importedGS.Get():nullptr,nullptr,0);
        auto* words=looksBuffer.Get();const UINT start=UINT(i)*16,size=16;context1->PSSetConstantBuffers1(1,1,&words,&start,&size);
        ID3D11ShaderResourceView* two[2]{l.texture?l.texture.Get():white.Get(),l.shadow?l.shadow.Get():white.Get()};c->PSSetShaderResources(0,2,two);ID3D11SamplerState* both[2]{l.sampler.Get(),l.shadowSampler.Get()};c->PSSetSamplers(0,2,both);
        ID3D11ShaderResourceView* lamps[2]{l.cells.Get(),l.lights.Get()};c->PSSetShaderResources(12,2,lamps);c->OMSetBlendState(l.blend.Get(),nullptr,~0u);c->OMSetDepthStencilState(l.depth.Get(),0);
        for(auto& colours:importedPS[l.faces][l.kind]){c->PSSetShader(colours.Get(),nullptr,0);c->DrawIndexedInstanced(some->count,1,some->first,INT(some->base),0);}
    }
    c->GSSetShader(nullptr,nullptr,0);
    for(auto& p:parts_){const bool faces=p.layout[1]!=nullptr;c->VSSetShader(importedVS[faces].Get(),nullptr,0);c->PSSetShader(importedPS[faces][0][0].Get(),nullptr,0);if(bind(p,faces))c->DrawIndexedInstanced(p.count,1,p.first,INT(p.base),0);}
    c->RSSetViewports(1,&keep);c->Flush();if(auto* log=logFile())std::fprintf(log,"warmed %u looks %u parts in %.2f\n",unsigned(looks.size()),unsigned(parts_.size()),now()-began);
}
// What picking needs to know about every object, side by side so four fit in one step.
struct Picks{
    static constexpr uint64_t solidBit=1ull<<49; // Set aside while picking: material numbers stop at bit 49.
    uint64_t objects=0;const void* looks=nullptr;std::vector<float> c[3],e[3],askFrom;std::vector<uint64_t> key;
    void one(uint32_t at,const Objects& s,const std::vector<Look>& all,const std::vector<Part>& parts){
        const bool shown=s.part[at]>=0;const auto& row=s.rows[at];const auto& b=s.boxes[at];const bool sky=shown&&row.a==2;
        for(int k=0;k<3;++k){c[k][at]=shown&&!sky?b.c[k]:0;e[k][at]=!shown?-1e20f:sky?1e20f:b.e[k];}
        if(!shown){key[at]=0;return;}
        const auto& l=all[row.material];const auto corners=parts[s.part[at]].count;
        key[at]=uint64_t(std::min(255u,std::max(800u,l.queue)-800u))<<56|uint64_t(row.material&1023)<<39|uint64_t(uint32_t(s.part[at]))<<23|uint64_t(l.solid?(l.plain?0:1):0)<<54|(l.solid&&!sky?solidBit:0);
        // Worth asking first whether it is hidden: detailed trees, and large solid things some way off.
        askFrom[at]=!l.plain&&corners>=1500?4.f:l.plain&&corners>=4000?30.f:1e30f;
    }
    void update(const Objects& s,const std::vector<Look>& all,const std::vector<Part>& parts,const void* id){
        const auto n=uint32_t(s.rows.size());const size_t room=(n+3)&~3u;const bool next=objects+1==s.serial&&!s.whole&&looks==id&&askFrom.size()==room;objects=s.serial;looks=id;
        if(next){for(auto at:s.changed)one(at,s,all,parts);return;}
        for(auto& v:c)v.assign(room,0);for(auto& v:e)v.assign(room,-1e20f);askFrom.assign(room,1e30f);key.assign(room,0);for(uint32_t at=0;at<n;++at)one(at,s,all,parts);
    }
} picks;
void sortNumbers(std::vector<uint64_t>& v){ // By bytes, lowest first; bytes that never differ are skipped.
    static std::vector<uint64_t> other;other.resize(v.size());static uint32_t many[8][256];std::memset(many,0,sizeof many);
    for(auto x:v)for(int k=0;k<8;++k)++many[k][x>>k*8&255];
    for(int k=0;k<8&&!v.empty();++k){
        auto& m=many[k];if(m[v[0]>>k*8&255]==v.size())continue;uint32_t at=0;for(auto& n:m){const auto t=n;n=at;at+=t;}
        for(auto x:v)other[m[x>>k*8&255]++]=x;v.swap(other);
    }
}
void drawScenery(const Scenery& scenery,const Planes& planes,const float* m,int view){
    auto* c=context.Get();const auto &s=*scenery.objects;const auto& looks=*scenery.looks->list;const auto count=uint32_t(s.rows.size());if(!count)return;
    if(drawnObjects!=s.serial){
        bool next=!s.whole&&drawnObjects+1==s.serial;drawnObjects=s.serial;
        if(count>placedSize){next=false;placedSize=count+count/2;placedBuffer=makeBuffer(placedSize*64,D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE,nullptr,64);placedView=viewOf(placedBuffer.Get());
            boxBuffer=makeBuffer(placedSize*sizeof(Turned),D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE,nullptr,sizeof(Turned));boxView=viewOf(boxBuffer.Get());
            const std::vector<uint32_t> zero(placedSize*2);auto both=[&](ComPtr<ID3D11Buffer>& to,ComPtr<ID3D11ShaderResourceView>& read,ComPtr<ID3D11UnorderedAccessView>& write_){
                to=makeBuffer(placedSize*8,D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS,zero.data(),4);read=viewOf(to.Get());write_.Reset();if(to)ok(device->CreateUnorderedAccessView(to.Get(),nullptr,&write_));};
            both(seenBuffer,seenView,seenMark);both(drawnBuffer,drawnView,drawnWrite);} // One half for each view.

        auto send=[&](uint32_t from,uint32_t n){D3D11_BOX box{from*64,0,0,(from+n)*64,1,1};c->UpdateSubresource(placedBuffer.Get(),0,&box,s.rows.data()+from,0,0);
            box.left=from*UINT(sizeof(Turned));box.right=(from+n)*UINT(sizeof(Turned));c->UpdateSubresource(boxBuffer.Get(),0,&box,s.turned.data()+from,0,0);};
        if(!next)send(0,count);else for(size_t i=0;i<s.changed.size();){size_t j=i+1;while(j<s.changed.size()&&s.changed[j]-s.changed[j-1]<=4)++j;send(s.changed[i],s.changed[j-1]-s.changed[i]+1);i=j;}
            }
    if(loadedLooks!=scenery.looks->number){
        loadedLooks=scenery.looks->number;const auto& w=scenery.looks->words;if(w.size()>looksSize){looksSize=uint32_t(w.size());looksBuffer=makeBuffer(looksSize*256,D3D11_USAGE_DYNAMIC,D3D11_BIND_CONSTANT_BUFFER);}
        write(looksBuffer.Get(),w.data(),w.size()*256);
    }
    if(warmedParts!=scenery.parts.get()){warmedParts=scenery.parts.get();warmScenery(scenery);}
        // Gather what is on screen and put it in drawing order: queue, then solid ground before cut-out leaves,
    // then roughly nearest first, so the card skips what is hidden. Repeated models are drawn together.
    // Blended layers keep one fixed order.
    struct Draw{uint32_t first,count,at;int group;};static std::vector<Draw> draws;static std::vector<uint64_t> seen;draws.clear();seen.clear();visibleList.clear();
    const float zx=m[2],zy=m[6],zz=m[10],zw=m[14],wx=m[3],wy=m[7],wz=m[11],ww=m[15];
    auto& g=picks;if(g.objects!=s.serial||g.looks!=scenery.looks->list.get())g.update(s,looks,*scenery.parts,scenery.looks->list.get());
    alignas(16) const float side[4]{wx,wy,wz,ww};const __m128 minus=_mm_set1_ps(-0.f);
    const __m128 fx=_mm_set1_ps(wx-zx),fy=_mm_set1_ps(wy-zy),fz=_mm_set1_ps(wz-zz),fw=_mm_set1_ps(ww-zw),dx=_mm_set1_ps(side[0]),dy=_mm_set1_ps(side[1]),dz=_mm_set1_ps(side[2]),dw=_mm_set1_ps(side[3]);
    alignas(16) float p[4][4];_mm_store_ps(p[0],planes.x);_mm_store_ps(p[1],planes.y);_mm_store_ps(p[2],planes.z);_mm_store_ps(p[3],planes.w);
    __m128 e[4][4];for(int k=0;k<4;++k)for(int a=0;a<4;++a)e[k][a]=_mm_set1_ps(p[a][k]);
    auto reach=[&](__m128 a,__m128 b,__m128 c_,__m128 x,__m128 y,__m128 z){return _mm_add_ps(_mm_add_ps(_mm_mul_ps(_mm_andnot_ps(minus,a),x),_mm_mul_ps(_mm_andnot_ps(minus,b),y)),_mm_mul_ps(_mm_andnot_ps(minus,c_),z));};
    auto along=[&](__m128 a,__m128 b,__m128 c_,__m128 d,__m128 x,__m128 y,__m128 z){return _mm_add_ps(_mm_add_ps(_mm_mul_ps(a,x),_mm_mul_ps(b,y)),_mm_add_ps(_mm_mul_ps(c_,z),d));};
    seen.resize(count);size_t found=0;
    for(uint32_t from=0;from<count;from+=4){ // Four at a time: the four sides, beyond the far plane, then the distance.
        const __m128 x=_mm_loadu_ps(&g.c[0][from]),y=_mm_loadu_ps(&g.c[1][from]),z=_mm_loadu_ps(&g.c[2][from]),ex=_mm_loadu_ps(&g.e[0][from]),ey=_mm_loadu_ps(&g.e[1][from]),ez=_mm_loadu_ps(&g.e[2][from]);
        __m128 out=_mm_add_ps(along(fx,fy,fz,fw,x,y,z),reach(fx,fy,fz,ex,ey,ez));for(auto& q:e)out=_mm_min_ps(out,_mm_add_ps(along(q[0],q[1],q[2],q[3],x,y,z),reach(q[0],q[1],q[2],ex,ey,ez)));
        int in=~_mm_movemask_ps(out)&15;if(!in)continue;
        alignas(16) float far_[4];_mm_store_ps(far_,_mm_max_ps(_mm_set1_ps(1),_mm_sub_ps(along(dx,dy,dz,dw,x,y,z),reach(dx,dy,dz,ex,ey,ez))));
        for(;in;in&=in-1){
            const uint32_t k=std::countr_zero(unsigned(in)),at=from+k;uint64_t key=g.key[at];
            if(key&g.solidBit){ // Bits of the number itself stand in for its logarithm.
                const uint32_t step=std::bit_cast<uint32_t>(std::min(far_[k],60000.f))-(127u<<23),third=(step+(step>>1))>>16; // 128 per part of two thirds of a doubling.
                key&=~g.solidBit;const bool ask=siftCS&&far_[k]>g.askFrom[at];if(ask)key=(key&~(3ull<<54))|2ull<<54;
                key|=uint64_t(std::min(15u,third>>7))<<50|uint64_t(third&127)<<16;
            }
            seen[found++]=key|at;
        }
    }
    seen.resize(found);
    sortNumbers(seen);
    static std::vector<Asked> asked;static std::vector<Args> args;asked.clear();args.clear();uint32_t firstAsked=~0u,endAsked=0;
    // Trees can only be asked about up to the first blended layer after them: that one must lie over all of them.
    bool closed=false;
    for(size_t i=0;i<seen.size();++i){
        if(firstAsked!=~0u&&!looks[s.rows[seen[i]&65535].material].solid)closed=true;
        const bool ask=!closed&&(seen[i]>>54&3)==2,fresh=!i||seen[i]>>23!=seen[i-1]>>23;
        if(fresh){draws.push_back({uint32_t(visibleList.size()),0,uint32_t(seen[i]&65535),ask?int(args.size()):-1});if(ask){if(firstAsked==~0u)firstAsked=uint32_t(draws.size()-1);endAsked=uint32_t(draws.size());const auto& p=(*scenery.parts)[s.part[uint32_t(seen[i]&65535)]];const uint32_t o=uint32_t(seen[i]&65535);args.push_back({p.count,0,leafStart(p,s.rows[o],s.turned[o],scenery.eye),p.base,uint32_t(asked.size())});}}
        ++draws.back().count;if(ask)asked.push_back({uint32_t(seen[i]&65535),uint32_t(args.size()-1)});else visibleList.push_back(uint32_t(seen[i]&65535));
    }
    if(seen.empty())return;
    if(visibleList.size()>visibleSize){visibleSize=uint32_t(visibleList.size()*2);visibleBuffer=makeBuffer(visibleSize*4,D3D11_USAGE_DYNAMIC,D3D11_BIND_VERTEX_BUFFER);}
    if(!visibleList.empty())write(visibleBuffer.Get(),visibleList.data(),visibleList.size()*4);
    const auto askedCount=uint32_t(asked.size()),groups=uint32_t(args.size());
    auto sift=[&](uint32_t phase){ // 0: seen a moment ago; 1: just found.
        struct{uint32_t count,phase,stamp,offset,groups,pad[3];} k{askedCount,phase,viewStamps[view],uint32_t(view)*placedSize,groups,{}};write(siftConstants.Get(),&k,sizeof k);
        ID3D11UnorderedAccessView* none[4]{};ID3D11ShaderResourceView* off[2]{};ID3D11ShaderResourceView* in[2]{askedView.Get(),seenView.Get()};ID3D11UnorderedAccessView* out[3]{argsWrite.Get(),siftedWrite.Get(),drawnWrite.Get()};
        auto* cb=siftConstants.Get();c->CSSetShader(siftCS.Get(),nullptr,0);c->CSSetConstantBuffers(0,1,&cb);c->CSSetUnorderedAccessViews(0,3,out,nullptr);c->CSSetShaderResources(0,2,in);
        c->Dispatch((askedCount+63)/64,1,1);c->CSSetUnorderedAccessViews(0,3,none,nullptr);c->CSSetShaderResources(0,2,off);
    };
    if(askedCount){
        ++viewStamps[view];
        if(askedCount>askedSize){
growAsked(askedCount*2);
        }
        if(groups>argsSize)growArgs(groups*2);
        for(uint32_t g=0;g<groups;++g){auto a=args[g];a.start+=askedCount;args.push_back(a);} // The second phase has its own half.
        D3D11_BOX box{0,0,0,UINT(args.size()*sizeof(Args)),1,1};c->UpdateSubresource(argsBuffer.Get(),0,&box,args.data(),0,0);
        write(askedBuffer.Get(),asked.data(),askedCount*8);write(askedVertices.Get(),asked.data(),askedCount*8);sift(0);    }
    ID3D11ShaderResourceView* placed=placedView.Get();c->VSSetShaderResources(14,1,&placed);c->GSSetShaderResources(14,1,&placed);c->PSSetShaderResources(14,1,&placed);
    int32_t part=-1;uint32_t material=~0u;int layout=-1;const ID3D11PixelShader* pixels=nullptr;
    auto findHidden=[&]{
            ComPtr<ID3D11RenderTargetView> colour;ComPtr<ID3D11DepthStencilView> depth;c->OMGetRenderTargets(1,&colour,&depth);
            ID3D11ShaderResourceView* boxes=boxView.Get();ID3D11ShaderResourceView* off=nullptr;auto* before=drawnView.Get();c->VSSetShaderResources(15,1,&before);c->VSSetShaderResources(13,1,&boxes);
            c->VSSetShader(boxVS.Get(),nullptr,0);c->GSSetShader(nullptr,nullptr,0);c->PSSetShader(boxPS.Get(),nullptr,0);c->OMSetBlendState(noColour.Get(),nullptr,~0u);c->OMSetDepthStencilState(boxDepth.Get(),0);
            auto* target=colour.Get();auto* mark=seenMark.Get();c->OMSetRenderTargetsAndUnorderedAccessViews(1,&target,depth.Get(),1,1,&mark,nullptr);
            auto* v=askedVertices.Get();const UINT stride=8,offset=0;c->IASetInputLayout(boxInput.Get());c->IASetVertexBuffers(0,1,&v,&stride,&offset);
            c->DrawInstanced(36,askedCount,0,0);
            c->OMSetRenderTargets(1,&target,depth.Get());c->VSSetShaderResources(13,1,&off);c->VSSetShaderResources(15,1,&off);part=-1;material=~0u;layout=-1;pixels=nullptr;
    };
    // At night the light on a pixel is dear for a weak card (a strong one is held up more by the extra pieces). The solid things go down twice: first only their shapes, then their colours where they are what is seen.
    if(!sameDepth){D3D11_DEPTH_STENCIL_DESC e{};e.DepthEnable=TRUE;e.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;e.DepthFunc=D3D11_COMPARISON_EQUAL;ok(device->CreateDepthStencilState(&e,&sameDepth));
        D3D11_BLEND_DESC b{};b.AlphaToCoverageEnable=TRUE;b.RenderTarget[0]={FALSE,D3D11_BLEND_ONE,D3D11_BLEND_ZERO,D3D11_BLEND_OP_ADD,D3D11_BLEND_ONE,D3D11_BLEND_ZERO,D3D11_BLEND_OP_ADD,0};ok(device->CreateBlendState(&b,&noColourCovered));}
    const bool twice=weakCard&&lightKind!=1&&sameDepth&&noColourCovered;
    auto drawSome=[&](uint32_t begin,uint32_t end,int phase)->void{const bool two=twice&&!(askedCount&&begin==firstAsked); // Not the trees: so many leaves cost more to put down than to light.
        for(int pass=two?1:0;pass<(two?3:1);++pass){if(pass)material=~0u,pixels=nullptr;for(uint32_t n=begin;n<end;++n){const auto& d=draws[n];const bool ask=d.group>=0;if(phase&&!ask)continue;
        const auto look=s.rows[d.at].material;const auto& l=looks[look];if(pass==1&&!l.solid)continue;
        if(look!=material){
            const Look* old=material==~0u?nullptr:&looks[material];material=look;
            if(!old||old->faces!=l.faces)c->VSSetShader(importedVS[l.faces].Get(),nullptr,0);
            if(!old||old->geometry!=l.geometry)c->GSSetShader(l.geometry?importedGS.Get():nullptr,nullptr,0);
            auto* colours=pass==1?(l.kind&&!l.covered?nullptr:importedPS[l.faces][l.kind][4].Get()):importedPS[l.faces][l.kind][lightKind==1&&scenery.looks->words[look][4]!=0?0:lightKind].Get();if(!old||colours!=pixels){pixels=colours;c->PSSetShader(colours,nullptr,0);}
            auto* words=looksBuffer.Get();const UINT start=look*16,size=16;context1->PSSetConstantBuffers1(1,1,&words,&start,&size);
            ID3D11ShaderResourceView* two[2]{l.texture?l.texture.Get():white.Get(),l.shadow?l.shadow.Get():white.Get()};c->PSSetShaderResources(0,2,two);
            ID3D11SamplerState* both[2]{l.sampler.Get(),l.shadowSampler.Get()};c->PSSetSamplers(0,2,both);
            ID3D11ShaderResourceView* lamps[2]{l.cells.Get(),l.lights.Get()};c->PSSetShaderResources(12,2,lamps);
            if(pass==1)c->OMSetBlendState((l.covered?noColourCovered:noColour).Get(),nullptr,~0u);else if(!old||old->blend!=l.blend)c->OMSetBlendState(l.blend.Get(),nullptr,~0u);
            if(pass==2&&l.solid)c->OMSetDepthStencilState(sameDepth.Get(),0);else if(!old||old->depth!=l.depth||pass==2)c->OMSetDepthStencilState(l.depth.Get(),0);
        }
        const auto& p=(*scenery.parts)[s.part[d.at]];
        if(part!=s.part[d.at]||layout!=int(l.faces)+(ask?2:0)){
            part=s.part[d.at];layout=int(l.faces)+(ask?2:0);c->IASetInputLayout(p.layout[l.faces].Get());
            ID3D11Buffer* b[5];UINT strides[5],offsets[5]{};for(UINT k=0;k<p.streams;++k){b[k]=p.vertices[k].Get();strides[k]=p.strides[k];}b[p.streams]=ask?siftedBuffer.Get():visibleBuffer.Get();strides[p.streams]=4;
            c->IASetVertexBuffers(0,p.streams+1,b,strides,offsets);c->IASetIndexBuffer((p.sorted?p.sorted:p.index).Get(),p.format,0);
        }
        if(ask)c->DrawIndexedInstancedIndirect(argsBuffer.Get(),(uint32_t(d.group)+(phase?groups:0))*20);
        else c->DrawIndexedInstanced(p.count,d.count,leafStart(p,s.rows[d.at],s.turned[d.at],scenery.eye),INT(p.base),d.first);
    }}if(two)material=~0u,pixels=nullptr;}; // The next group sets its own rules again.
    // The sky is always behind: it goes on after the solid things, only where the picture is still empty.
    uint32_t skyEnd=0;while(skyEnd<draws.size()&&looks[s.rows[draws[skyEnd].at].material].sky)++skyEnd;
    uint32_t firstOver=skyEnd;while(firstOver<draws.size()&&looks[s.rows[draws[firstOver].at].material].solid)++firstOver;
    auto drawSky=[&]{if(!skyEnd)return;D3D11_VIEWPORT keep{};UINT one=1;c->RSGetViewports(&one,&keep);auto far_=keep;far_.MinDepth=far_.MaxDepth=0;c->RSSetViewports(1,&far_);drawSome(0,skyEnd,0);c->RSSetViewports(1,&keep);};
    if(!askedCount){drawSome(skyEnd,firstOver,0);drawSky();drawSome(firstOver,uint32_t(draws.size()),0);}
    else{ // Ground and seen trees, then the found ones, then signs and blended layers above them.
        timeMark(view);drawSome(skyEnd,firstAsked,0);timeMark(view);drawSome(firstAsked,endAsked,0);timeMark(view);findHidden();timeMark(view);sift(1);timeMark(view);drawSome(firstAsked,endAsked,1);timeMark(view);drawSome(endAsked,firstOver,0);drawSky();drawSome(firstOver,uint32_t(draws.size()),0);timeMark(view);    }
    static uint32_t drawnViews=0;
    if(auto* log=logFile();log&&++drawnViews%1999==0){
        std::fprintf(log,"scenery draws %u objects %u of %u\n",unsigned(draws.size()),unsigned(seen.size()),count);
        std::map<uint32_t,std::array<uint64_t,3>> by;uint64_t total=0;for(const auto& d:draws){auto& e=by[s.rows[d.at].material];const uint64_t t=uint64_t((*scenery.parts)[s.part[d.at]].count/3)*d.count;e[0]+=t;e[1]+=d.count;++e[2];total+=t;}
        std::vector<std::pair<uint64_t,uint32_t>> top;for(auto& e:by)top.push_back({e.second[0],e.first});std::sort(top.rbegin(),top.rend());std::fprintf(log," triangles %llu:",total);
        for(size_t i=0;i<top.size()&&i<14;++i){const auto& l=looks[top[i].second];std::fprintf(log," [look %u %llu tris %llu objects %llu draws q%u %s%s%s]",top[i].second,top[i].first,by[top[i].second][1],by[top[i].second][2],l.queue,l.plain?"plain ":"",l.faces?"faces ":"",l.geometry?"gs":"");}
        std::fprintf(log,"\n");
    }
    c->GSSetShader(nullptr,nullptr,0);ID3D11ShaderResourceView* none[3]{};c->PSSetShaderResources(12,3,none);c->VSSetShaderResources(13,3,none);c->GSSetShaderResources(14,1,none);
}
// Unity draws upside down into every texture, and the right way up only into the screen's own buffer. With smoothing on,
// a view on the screen goes through one of Unity's in-between textures first, so the target itself has to say what it is.
bool throughTexture(){
    ComPtr<ID3D11RenderTargetView> target;context->OMGetRenderTargets(1,&target,nullptr);if(!target)return true;ComPtr<ID3D11Resource> r;target->GetResource(&r);
    ComPtr<ID3D11Texture2D> t;if(SUCCEEDED(r.As(&t))){D3D11_TEXTURE2D_DESC d;t->GetDesc(&d);if(d.SampleDesc.Count>1)return true;}
    char name[64]{};UINT size=63;return SUCCEEDED(r->GetPrivateData(WKPDID_D3DDebugObjectName,&size,name))&&!std::strncmp(name,"TempBuffer",10);
}
// The last finished rear-view mirror, so it can be shown again when the next picture follows within a few thousandths of a second.
ComPtr<ID3D11Texture2D> keptPicture;ComPtr<ID3D11ShaderResourceView> keptView;ComPtr<ID3D11VertexShader> wholeVS;ComPtr<ID3D11PixelShader> keptPS;ComPtr<ID3D11DepthStencilState> noDepth;ComPtr<ID3D11BlendState> plainBlend;ComPtr<ID3D11Buffer> keptAt;bool keptReady=false;
D3D11_VIEWPORT keptView_{};bool keptFlip=false;float mirrorAt[5]{};
bool readyToKeep(ID3D11Texture2D** from){
    ComPtr<ID3D11RenderTargetView> target;context->OMGetRenderTargets(1,&target,nullptr);if(!target)return false;ComPtr<ID3D11Resource> r;target->GetResource(&r);ComPtr<ID3D11Texture2D> t;if(FAILED(r.As(&t)))return false;
    D3D11_TEXTURE2D_DESC d,have{};t->GetDesc(&d);D3D11_RENDER_TARGET_VIEW_DESC v;target->GetDesc(&v);if(keptPicture)keptPicture->GetDesc(&have);
    if(!keptPicture||have.Width!=d.Width||have.Height!=d.Height||have.Format!=v.Format){
        keptReady=false;keptView.Reset();keptPicture.Reset();if(d.ArraySize!=1||d.MipLevels!=1)return false;
        d.Format=v.Format;d.SampleDesc={1,0};d.Usage=D3D11_USAGE_DEFAULT;d.BindFlags=D3D11_BIND_SHADER_RESOURCE;d.CPUAccessFlags=0;d.MiscFlags=0;if(!ok(device->CreateTexture2D(&d,nullptr,&keptPicture))||!ok(device->CreateShaderResourceView(keptPicture.Get(),nullptr,&keptView))){keptPicture.Reset();return false;}
    }
    if(from)*from=t.Detach();return true;
}
void keepMirror(bool texture){
    ComPtr<ID3D11Texture2D> from;keptReady=false;if(!readyToKeep(&from))return;D3D11_TEXTURE2D_DESC d;from->GetDesc(&d);D3D11_TEXTURE2D_DESC k;keptPicture->GetDesc(&k);
    if(d.SampleDesc.Count>1)context->ResolveSubresource(keptPicture.Get(),0,from.Get(),0,k.Format);
    else{D3D11_VIEWPORT v{};UINT one=1;context->RSGetViewports(&one,&v);D3D11_BOX box{UINT(v.TopLeftX),UINT(v.TopLeftY),0,UINT(std::min(v.TopLeftX+v.Width+1,float(d.Width))),UINT(std::min(v.TopLeftY+v.Height+1,float(d.Height))),1};context->CopySubresourceRegion(keptPicture.Get(),0,box.left,box.top,0,from.Get(),0,&box);}
    UINT count=1;context->RSGetViewports(&count,&keptView_);keptFlip=texture||throughTexture();keptReady=true;
}
void showKept(bool texture){
    if(!keptReady)return;auto* c=context.Get();
    const bool flip=texture||throughTexture();const D3D11_VIEWPORT v{mirrorAt[0],flip?mirrorAt[1]:mirrorAt[4]-mirrorAt[1]-mirrorAt[3],mirrorAt[2],mirrorAt[3],0,1};D3D11_VIEWPORT old[16];UINT many=16;c->RSGetViewports(&many,old);c->RSSetViewports(1,&v);
    const float at[4]{keptView_.TopLeftX-v.TopLeftX,flip==keptFlip?keptView_.TopLeftY-v.TopLeftY:keptView_.TopLeftY+v.TopLeftY+v.Height,flip==keptFlip?1.f:-1.f,0};write(keptAt.Get(),at,16);auto* cb=keptAt.Get();c->PSSetConstantBuffers(2,1,&cb);
    if(!noDepth){D3D11_DEPTH_STENCIL_DESC d{};device->CreateDepthStencilState(&d,&noDepth);D3D11_BLEND_DESC b{};b.RenderTarget[0].RenderTargetWriteMask=15;device->CreateBlendState(&b,&plainBlend);}
    c->IASetInputLayout(nullptr);c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);c->VSSetShader(wholeVS.Get(),nullptr,0);c->HSSetShader(nullptr,nullptr,0);c->DSSetShader(nullptr,nullptr,0);c->GSSetShader(nullptr,nullptr,0);c->PSSetShader(keptPS.Get(),nullptr,0);
    c->RSSetState(raster.Get());c->OMSetDepthStencilState(noDepth.Get(),0);c->OMSetBlendState(plainBlend.Get(),nullptr,~0u);auto* view=keptView.Get();c->PSSetShaderResources(2,1,&view);c->Draw(3,0);view=nullptr;c->PSSetShaderResources(2,1,&view);c->RSSetViewports(many,old);
}
// The HUD and the menus: Unity's own mesh and shader for them, without one Unity draw command per sprite.
struct UiFrom{float x,y,u,v;uint32_t argb,offset;};struct UiTo{float x,y,z;uint32_t color;float u,v,offset[4];};static_assert(sizeof(UiFrom)==24&&sizeof(UiTo)==40);
struct UiPiece{ID3D11Resource* texture;uint32_t first,count,tsp,pcw,flags;float opacity,clip[4],tint[4];}; // Mirrors Idas3UnityUi.QuickPiece.
struct UiDraw{uint32_t first,count,back;ID3D11ShaderResourceView* view;ID3D11BlendState* blend;};
struct UiTexture{ComPtr<ID3D11Resource> texture;ComPtr<ID3D11ShaderResourceView> view;float size[4];};
ComPtr<ID3D11SamplerState> uiSampler;ComPtr<ID3D11VertexShader> uiVS;ComPtr<ID3D11PixelShader> uiPS;ComPtr<ID3D11InputLayout> uiInput;ComPtr<ID3D11Buffer> uiCorners,uiPieces,uiWay;uint32_t uiCornersSize=0,uiPiecesSize=0;
std::unordered_map<ID3D11Resource*,UiTexture> uiTextures;ComPtr<ID3D11BlendState> uiBlends[64];std::vector<UiDraw> uiDraws;std::vector<std::array<float,64>> uiWords;
ID3D11BlendState* uiBlend(uint32_t from,uint32_t to){
    auto& s=uiBlends[from*8+to];if(!s){
        const auto word=[](uint32_t f,bool source,bool alpha){switch(f){case 0:return D3D11_BLEND_ZERO;case 1:return D3D11_BLEND_ONE;
            case 2:return source?alpha?D3D11_BLEND_DEST_ALPHA:D3D11_BLEND_DEST_COLOR:alpha?D3D11_BLEND_SRC_ALPHA:D3D11_BLEND_SRC_COLOR;
            case 3:return source?alpha?D3D11_BLEND_INV_DEST_ALPHA:D3D11_BLEND_INV_DEST_COLOR:alpha?D3D11_BLEND_INV_SRC_ALPHA:D3D11_BLEND_INV_SRC_COLOR;
            case 4:return D3D11_BLEND_SRC_ALPHA;case 5:return D3D11_BLEND_INV_SRC_ALPHA;case 6:return D3D11_BLEND_DEST_ALPHA;default:return D3D11_BLEND_INV_DEST_ALPHA;}};
        D3D11_BLEND_DESC b{};auto& t=b.RenderTarget[0];t.BlendEnable=!(from==1&&to==0);t.SrcBlend=word(from,true,false);t.DestBlend=word(to,false,false);t.SrcBlendAlpha=word(from,true,true);t.DestBlendAlpha=word(to,false,true);t.BlendOp=t.BlendOpAlpha=D3D11_BLEND_OP_ADD;t.RenderTargetWriteMask=15;
        ok(device->CreateBlendState(&b,&s));}
    return s.Get();
}
void showUi(bool back,bool texture){
    auto* c=context.Get();if(uiDraws.empty())return;const float way[4]{texture||throughTexture()?-1.f:1.f,0,0,0};write(uiWay.Get(),way,16);
    if(!noDepth){D3D11_DEPTH_STENCIL_DESC d{};device->CreateDepthStencilState(&d,&noDepth);}
    const UINT stride=40,offset=0;auto* corners=uiCorners.Get();c->IASetVertexBuffers(0,1,&corners,&stride,&offset);c->IASetInputLayout(uiInput.Get());c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    c->VSSetShader(uiVS.Get(),nullptr,0);c->HSSetShader(nullptr,nullptr,0);c->DSSetShader(nullptr,nullptr,0);c->GSSetShader(nullptr,nullptr,0);c->PSSetShader(uiPS.Get(),nullptr,0);
    c->RSSetState(raster.Get());c->OMSetDepthStencilState(noDepth.Get(),0);auto* w=uiWay.Get();c->VSSetConstantBuffers(1,1,&w);auto* s=uiSampler.Get();c->PSSetSamplers(0,1,&s);
    ID3D11ShaderResourceView* view=nullptr;ID3D11BlendState* blend=nullptr;auto* pieces=uiPieces.Get();
    for(size_t i=0;i<uiDraws.size();++i){const auto& d=uiDraws[i];if((d.back!=0)!=back||!d.count)continue;
        if(d.view!=view){view=d.view;c->PSSetShaderResources(0,1,&view);}if(d.blend!=blend){blend=d.blend;c->OMSetBlendState(blend,nullptr,~0u);}
        const UINT at=UINT(i)*16,size=16;context1->VSSetConstantBuffers1(0,1,&pieces,&at,&size);context1->PSSetConstantBuffers1(0,1,&pieces,&at,&size);c->Draw(d.count,d.first);}
}
// The size of the kept mirror, or 0.
API int FastKept(){std::lock_guard lock(guard);return keptReady?int(keptView_.Width)<<16|int(keptView_.Height):0;}
API void MirrorPlace(float x,float y,float w,float h,float screen){std::lock_guard lock(guard);mirrorAt[0]=x;mirrorAt[1]=y;mirrorAt[2]=w;mirrorAt[3]=h;mirrorAt[4]=screen;}
// Only when Unity draws on this same thread (the caller makes sure). pieces is null while nothing but corners changed.
API int UiSubmit(const UiTo* corners,int from,int to,int total,const UiPiece* pieces,int count,float width,float height){
    std::lock_guard lock(guard);if(!context||!context1||!uiInput||!uiSampler||!uiWay)return 0;
    if(uint32_t(total)>uiCornersSize){const uint32_t size=std::max(1u<<15,std::bit_ceil(uint32_t(total)));uiCorners=makeBuffer(size*40,D3D11_USAGE_DEFAULT,D3D11_BIND_VERTEX_BUFFER);uiCornersSize=uiCorners?size:0;from=0;to=total;}
    if(!uiCorners)return 0;if(to>from){D3D11_BOX box{UINT(from)*40,0,0,UINT(to)*40,1,1};context->UpdateSubresource(uiCorners.Get(),0,&box,corners+from,0,0);}
    if(!pieces)return 1;
    uiDraws.clear();uiWords.clear();
    for(int i=0;i<count;++i){const auto& p=pieces[i];auto& t=uiTextures[p.texture];
        if(!t.view){ComPtr<ID3D11Texture2D> flat;D3D11_TEXTURE2D_DESC d;if(!p.texture||FAILED(p.texture->QueryInterface(IID_PPV_ARGS(&flat))))return 0;flat->GetDesc(&d);t.texture=p.texture;
            D3D11_SHADER_RESOURCE_VIEW_DESC v{};v.Format=d.Format==DXGI_FORMAT_R8G8B8A8_TYPELESS?DXGI_FORMAT_R8G8B8A8_UNORM:d.Format;v.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;v.Texture2D.MipLevels=1;if(!ok(device->CreateShaderResourceView(p.texture,&v,&t.view)))return 0;
            t.size[0]=1.f/float(d.Width);t.size[1]=1.f/float(d.Height);t.size[2]=float(d.Width);t.size[3]=float(d.Height);}
        const bool original=p.flags&1;const uint32_t source=original?p.tsp>>29:4,dest=p.flags&4?1:original?p.tsp>>26&7:5;
        uiDraws.push_back({p.first,p.count,p.flags&2,t.view.Get(),uiBlend(source,dest)});
        struct{float texel[4],canvas[4],clip[4],tint[4];float opacity;uint32_t tsp,pcw,original,one,filter,field,spare;} w{};static_assert(sizeof w==96);
        std::memcpy(w.texel,t.size,16);w.canvas[0]=width;w.canvas[1]=height;std::memcpy(w.clip,p.clip,16);std::memcpy(w.tint,p.tint,16);w.opacity=p.opacity;w.tsp=p.tsp;w.pcw=p.pcw;w.original=original;w.one=source==1;w.filter=p.flags>>4&1;w.field=p.flags>>5&1;
        std::array<float,64> row{};std::memcpy(row.data(),&w,sizeof w);uiWords.push_back(row);}
    if(uint32_t(count)>uiPiecesSize){const uint32_t size=std::max(1024u,std::bit_ceil(uint32_t(count)));uiPieces=makeBuffer(size*256,D3D11_USAGE_DYNAMIC,D3D11_BIND_CONSTANT_BUFFER);uiPiecesSize=uiPieces?size:0;if(!uiPieces)return 0;}
    if(count)write(uiPieces.Get(),uiWords.data(),uiWords.size()*256);
    return 1;
}
// The sprite list as the game gives it: neighbours that look alike become one piece, and the result says
// whether anything differs from the last list. 1 changed, 2 sprites behind the scene, 4 in front; pieces << 3; -1 for a bad list.
struct UiSprite{uint32_t first,count,texture,tsp,pcw,flags;float opacity;uint32_t reserved;float clip[4];};static_assert(sizeof(UiSprite)==48); // Mirrors Idas3UnityUi.Draw.
std::vector<UiSprite> uiSprites,uiSpritesNext;
API int UiGather(const UiSprite* in,int count,uint32_t corners,uint32_t many,int withoutMeter){
    std::lock_guard lock(guard);auto& out=uiSpritesNext;out.clear();int sides=0;
    for(int i=0;i<count;++i){const auto& d=in[i];
        if(uint64_t(d.first)+d.count>corners||d.texture>=many)return -1;
        if(withoutMeter&&(d.flags&8)&&(d.flags>>8&15)==2)continue;
        if(!out.empty()){auto& a=out.back();if(a.first+a.count==d.first&&a.texture==d.texture&&a.tsp==d.tsp&&a.pcw==d.pcw&&a.flags==d.flags&&a.opacity==d.opacity&&!std::memcmp(a.clip,d.clip,16)){a.count+=d.count;continue;}}
        out.push_back(d);out.back().reserved=0;sides|=d.flags&2?2:4;}
    const bool same=out.size()==uiSprites.size()&&(out.empty()||!std::memcmp(out.data(),uiSprites.data(),out.size()*sizeof(UiSprite)));
    if(!same)uiSprites.swap(out);return (same?0:1)|sides|int(uiSprites.size())<<3;
}
API int UiPieces(UiPiece* out,int capacity){ // Texture numbers and colours are the caller's to fill in.
    std::lock_guard lock(guard);const int n=std::min(capacity,int(uiSprites.size()));for(int i=0;i<n;++i){const auto& d=uiSprites[i];auto& p=out[i];p.texture=reinterpret_cast<ID3D11Resource*>(uintptr_t(d.texture));p.first=d.first;p.count=d.count;p.tsp=d.tsp;p.pcw=d.pcw;p.flags=d.flags;p.opacity=d.opacity;std::memcpy(p.clip,d.clip,16);}return n;
}
API void UiClose(){std::lock_guard lock(guard);uiSprites.clear();uiDraws.clear();uiTextures.clear();}
// Leaves are see-through at their edges, so a far tree must be painted before a near one. The arcade's chip
// sorted every pixel; this sorts the panels of the trees around the car, again whenever it has moved half a metre.
struct LeafRun{uint32_t item,first,count;};
std::vector<uint8_t> nearLeaves;std::vector<LeafRun> leafRuns;ComPtr<ID3D11Buffer> leafIndex;uint32_t leafSize=0;uint64_t leafLayout=0;float leafEye[3]{};
bool sortLeaves(const Layout& l,const float* frame,bool mirror){ // The mirror uses the main view's order: its eye is almost the same.
    if(l.lastLeafy<0)return false;
    const float* eye=frame+16;float moved=0;for(int k=0;k<3;++k)moved+=(eye[k]-leafEye[k])*(eye[k]-leafEye[k]);
    if(leafLayout==l.number&&(mirror||moved<.25f))return leafIndex!=nullptr;
    leafLayout=l.number;std::memcpy(leafEye,eye,12);constexpr float reach=70; // Metres; farther off the blocks were too small to see.
    nearLeaves.assign(l.items.size(),0);
    for(size_t i=0;i<l.items.size();++i)if(l.leafy[i]){float d=0;for(int k=0;k<3;++k){const float q=std::max(std::abs(eye[k]-l.boxes[i].c[k])-l.boxes[i].e[k],0.f);d+=q*q;}nearLeaves[i]=d<reach*reach;}
    nearLeaves[l.lastLeafy]=1; // The others are drawn in its place.
    static std::vector<std::pair<float,uint32_t>> order;static std::vector<uint32_t> index;order.clear();index.clear();leafRuns.clear();uint32_t many=0;
    for(uint32_t i=0;i<l.cards.size();++i)if(nearLeaves[l.cardItem[i]]){const auto& a=l.cards[i].at;const float x=a[0]-eye[0],y=a[1]-eye[1],z=a[2]-eye[2];order.push_back({-(x*x+y*y+z*z),i});many+=l.cards[i].count;}
    std::sort(order.begin(),order.end());
    for(const auto& o:order){
        const auto& one=l.cards[o.second];const uint32_t item=l.cardItem[o.second],at=uint32_t(index.size());
        for(uint32_t n=0;n<one.count;++n)index.push_back(l.index[one.first+n]);
        if(!leafRuns.empty()&&leafRuns.back().item==item)leafRuns.back().count+=one.count;else leafRuns.push_back({item,at,one.count});
    }
    if(many>leafSize||!leafIndex){leafSize=std::max(many*2,4096u);leafIndex=makeBuffer(leafSize*4,D3D11_USAGE_DYNAMIC,D3D11_BIND_INDEX_BUFFER);}
    if(leafIndex)write(leafIndex.Get(),index.data(),index.size()*4);
    if(auto* log=logFile()){static int told=0;if(told++%50==0)std::fprintf(log,"leaves: %zu panels, %zu runs, %zu in all\n",order.size(),leafRuns.size(),l.cards.size());}
    return leafIndex!=nullptr;
}
// The course's lights unpacked once for the pixels near the camera; see nearColors in the shader, courseColors for the words.
struct NearLight{float at[4],colour[4],way[4],cone;uint32_t kind,pad[2];};
struct NearLights{float view[16],base[3];uint32_t count;float shine[3];uint32_t flags;NearLight light[16];};static_assert(sizeof(NearLight)==64&&sizeof(NearLights)==96+16*64);
ComPtr<ID3D11Buffer> nearWords;
bool nearLights(const uint32_t* w,const float* eye,NearLights& to){ // w: one scope, 39 rows of four words.
    std::memcpy(to.view,w,64);const auto real=[](uint32_t v){return std::bit_cast<float>(v);};
    const auto rgb=[](uint32_t v,float* c){c[0]=(v>>16&255)/255.f;c[1]=(v>>8&255)/255.f;c[2]=(v&255)/255.f;};
    const uint32_t many=w[153],masks=w[18];to.flags=w[17];rgb(w[19],to.base);rgb(w[20],to.shine);to.count=0;if(many>16)return false;
    float at[3];for(int c=0;c<3;++c)at[c]=eye[0]*to.view[c]+eye[1]*to.view[4+c]+eye[2]*to.view[8+c]+to.view[12+c];
    for(uint32_t i=0;i<many;++i){
        const uint32_t *a=w+24+i*8,*b=a+4;const uint32_t id=a[1]&15,route=a[2]>>24&15;const bool diffuse=masks>>id&1,shine=masks>>(id+16)&1;if(!diffuse&&!shine)continue;
        const bool actual=a[0]>>20&1,parallel=actual||(real(a[3])==0&&real(b[0])==0&&real(b[1])==0&&!b[2]&&!b[3]);
        NearLight l{};rgb(a[1]>>8,l.colour);l.at[0]=real(a[3]);l.at[1]=real(b[0]);l.at[2]=real(b[1]);
        const uint32_t low[3]{a[0]>>16&15,a[0]>>4&15,a[0]&15};for(int c=0;c<3;++c)l.way[c]=-float((int(int8_t(a[2]>>(16-8*c)))*16)|int(low[c]))/2047.f;
        l.kind=uint32_t(diffuse)|uint32_t(shine)<<1|route<<4|(actual?a[2]>>28&3:a[1]>>5&7)<<8|(actual?0:a[2]>>28&3)<<12|uint32_t(parallel)<<16;
        if(parallel){const float s=1/std::sqrt(l.way[0]*l.way[0]+l.way[1]*l.way[1]+l.way[2]*l.way[2]);for(int c=0;c<3;++c)l.way[c]*=s;}
        else{
            const float da=real(b[2]<<16),db=real(b[2]&0xffff0000),aa=real(b[3]<<16),ab=real(b[3]&0xffff0000);l.at[3]=da;l.colour[3]=db;l.way[3]=aa;l.cone=ab;
            if(da!=1||db!=0)l.kind|=1u<<17|(a[2]>>31)<<18;if(aa!=1||ab!=0)l.kind|=1u<<19;
            if((l.kind>>17&3)==1&&da<0&&db>=0){float d=0;for(int c=0;c<3;++c)d+=(l.at[c]-at[c])*(l.at[c]-at[c]);if(std::sqrt(d)>db/-da+61)continue;} // Too far off to reach what is near.
        }
        to.light[to.count++]=l;
    }
    return true;
}
void WINAPI onEvent(int id){
    std::lock_guard lock(guard);if(!context)return;
    if(id&64){keepMirror((id&32)!=0);return;}if(id&128){showKept((id&32)!=0);return;}if(id&256){showUi((id&1)!=0,(id&32)!=0);return;}
    struct Slow{double from;int id;~Slow(){if(from)if(const double t=now()-from;t>3)std::fprintf(logFile(),"slow event %.2f id %d\n",t,id);}} slowly{logFile()?now():0,id};
    struct Timed{int id;~Timed(){if(!(id&16))timeView(id>>3&1,false);}} timed{id};if(id&16)timeView(id>>3&1,true);
    timeMark(id>>3&1);statBegin(id>>3&3);struct Stat{int id;~Stat(){statEnd(id>>3&3);}} stat_{id};
    auto& slot=slots[id&7];const int view=id>>3&1;const bool depthPass=(id>>4&1)!=0,flip=(id&32)||throughTexture();
    if(!slot.layout||view>=int(slot.layout->views))return;
    auto* c=context.Get();const auto& l=*slot.layout;
    size_t later=0;for(auto& u:uploads){if(u.serial>slot.serial){if(&uploads[later]!=&u)uploads[later]=std::move(u);++later;continue;}D3D11_BOX box{u.first*64,0,0,UINT(u.first+u.data.size())*64,1,1};c->UpdateSubresource(u.buffer.Get(),0,&box,u.data.data(),0,0);}
    uploads.resize(later);
    if(loadedLayout!=l.number){
        loadedLayout=l.number;const auto many=uint32_t(l.index.size());
        if(many>indexSize){indexSize=many*2;indexBuffer=makeBuffer(indexSize*4,D3D11_USAGE_DEFAULT,D3D11_BIND_INDEX_BUFFER);}
        if(many){D3D11_BOX box{0,0,0,many*4,1,1};c->UpdateSubresource(indexBuffer.Get(),0,&box,l.index.data(),0,0);}
        if(!l.states.empty()){D3D11_BOX box{0,0,0,UINT(l.states.size()*64),1,1};c->UpdateSubresource(statesBuffer.Get(),0,&box,l.states.data(),0,0);}
    }
    if(drawnSerial!=slot.serial){
        drawnSerial=slot.serial;write(frameBuffer.Get(),slot.frame.data(),sizeof slot.frame);write(lightBuffer.Get(),slot.light.data(),sizeof slot.light);write(fogBuffer.Get(),slot.fog.data(),sizeof slot.fog);
        if(!slot.vertices.empty()){
            // Written round and round without ever asking the driver for fresh memory: a picture's share is
            // long finished with before the writing comes back to it.
            const auto many=uint32_t(slot.vertices.size());            if(many>movingSize){movingSize=many*8;movingAt=0;movingBuffer=makeBuffer(movingSize*64,D3D11_USAGE_DYNAMIC,D3D11_BIND_VERTEX_BUFFER);}
            const bool fresh=many>movingSize/6;if(fresh||movingAt+many>movingSize)movingAt=0;movingBase=movingAt;D3D11_MAPPED_SUBRESOURCE to;
            if(movingBuffer&&ok(c->Map(movingBuffer.Get(),0,fresh?D3D11_MAP_WRITE_DISCARD:D3D11_MAP_WRITE_NO_OVERWRITE,0,&to))){std::memcpy(static_cast<uint8_t*>(to.pData)+movingBase*64ull,slot.vertices.data(),many*64ull);c->Unmap(movingBuffer.Get(),0);movingAt+=many;}
        }
    }
    struct{uint32_t view;float track,flip,pad;float depth[4];float eye[4];} k{uint32_t(view),slot.track,flip?-1.f:1.f,0,{},{slot.scenery.eye[0],slot.scenery.eye[1],slot.scenery.eye[2],0}};const uint32_t boxStamp=viewStamps[view]+1;std::memcpy(&k.eye[3],&boxStamp,4);std::memcpy(&k.pad,&placedSize,4);std::memcpy(k.depth,slot.depth[view],16);write(constants.Get(),&k,sizeof k);
    ID3D11ShaderResourceView* tables[4]{statesView.Get(),frameView.Get(),lightView.Get(),fogView.Get()};
    c->VSSetShaderResources(8,4,tables);c->GSSetShaderResources(8,4,tables);c->PSSetShaderResources(8,4,tables);
    auto* cb=constants.Get();c->VSSetConstantBuffers(0,1,&cb);c->GSSetConstantBuffers(0,1,&cb);c->PSSetConstantBuffers(0,1,&cb);
    if(!poolWords)poolWords=makeBuffer(256,D3D11_USAGE_DYNAMIC,D3D11_BIND_CONSTANT_BUFFER);
    write(poolWords.Get(),slot.pools[view].data(),256);{auto* p=poolWords.Get();c->PSSetConstantBuffers(3,1,&p);}
    if(slot.pooled){auto* v=l.views_[slot.poolTexture];c->PSSetShaderResources(7,1,&v);const auto s=l.samplers[slot.poolTexture];auto* p=samplers[s==32?16:s].Get();c->PSSetSamplers(7,1,&p);}
    c->IASetInputLayout(input.Get());c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);c->IASetIndexBuffer(indexBuffer.Get(),DXGI_FORMAT_R32_UINT,0);
    c->HSSetShader(nullptr,nullptr,0);c->DSSetShader(nullptr,nullptr,0);c->RSSetState(raster.Get());
    const UINT strides[2]{64,4},offsets[2]{0,0};auto bindVertices=[&](ID3D11Buffer* b){ID3D11Buffer* both[2]{b,ids.Get()};c->IASetVertexBuffers(0,2,both,strides,offsets);};
    const Planes planes(slot.frame.data()+view*92);const uint32_t bit=1u<<view;
    {const float night=slot.frame[view*92+23],midnight=slot.frame[view*92+35];static const bool everything=std::getenv("IDAS3_FULL_LIGHT")!=nullptr;lightKind=everything?0:night==0&&!slot.pooled&&midnight!=1?1:midnight<=0?3:0;if(lightKind==3)for(int n=14;n<22;++n)if(slot.frame[view*92+n*4+3]>0)lightKind=2;}
    if(lightKind>1){NearLights near_;if(!nearWords)nearWords=makeBuffer(sizeof near_,D3D11_USAGE_DYNAMIC,D3D11_BIND_CONSTANT_BUFFER);if(!nearLights(slot.light.data()+(view*4+1)*39*4,slot.frame.data()+view*92+16,near_))lightKind=0;else{write(nearWords.Get(),&near_,sizeof near_);auto* p=nearWords.Get();c->PSSetConstantBuffers(4,1,&p);}} // What the picture cannot need is left out of its shaders.
    const auto& items=depthPass?l.depth:l.items;const auto& boxes=depthPass?l.depthBoxes:l.boxes;
    // Which way round a triangle lies on screen says which side of it the camera sees; mirrored and flipped views turn that round.
    double turned=0;{const float* m=slot.frame.data()+view*92;auto a=[&](int r,int c){return double(m[r*4+(c==2?3:c)]);};
        turned=a(0,0)*(a(1,1)*a(2,2)-a(1,2)*a(2,1))-a(0,1)*(a(1,0)*a(2,2)-a(1,2)*a(2,0))+a(0,2)*(a(1,0)*a(2,1)-a(1,1)*a(2,0));if(flip)turned=-turned;}
    int boundCull=0;auto cullBy=[&](uint32_t cull){const int want=cull<2||cull>3?0:(cull==2)==(turned>0)?1:2;if(want!=boundCull){boundCull=want;c->RSSetState(want?cullStates[want-1].Get():raster.Get());}};
    int boundMoving=-1,boundPipeline=-1;uint32_t boundTexture=~0u,boundSampler=~0u,draws=0;
    if(depthPass){c->VSSetShader(vs[0].Get(),nullptr,0);c->GSSetShader(nullptr,nullptr,0);c->PSSetShader(depthPS.Get(),nullptr,0);
        c->OMSetBlendState(noColour.Get(),nullptr,~0u);if(!fillDepth[8])fillDepth[8]=depthState(6,true);c->OMSetDepthStencilState(fillDepth[8].Get(),0);}
    const Item* run=nullptr;uint32_t runEnd=0;const bool sorting=!depthPass&&sortLeaves(l,slot.frame.data()+view*92,view!=0);
    auto flush=[&]{
        if(!run)return;const Item& a=*run;run=nullptr;
        const int moving=a.moving>=0;if(moving!=boundMoving){boundMoving=moving;bindVertices(moving?movingBuffer.Get():l.corners.Get());}
        if(a.texture!=boundTexture){
            boundTexture=a.texture;auto* v=l.views_[a.texture];c->PSSetShaderResources(0,1,&v);
            const auto s=l.samplers[a.texture];if(s!=boundSampler){boundSampler=s;auto* p=samplers[s==32?16:s].Get();c->PSSetSamplers(0,1,&p);}
        }
        const Pipeline* p=nullptr;
        if(depthPass){if(int(a.pipeline)!=boundPipeline){boundPipeline=int(a.pipeline);cullBy(a.pipeline);c->GSSetShader(a.pipeline==4?gs[0].Get():nullptr,nullptr,0);}}
        else{p=&pipelines[a.pipeline];if(int(a.pipeline)!=boundPipeline){
            boundPipeline=int(a.pipeline);cullBy(p->cull);c->VSSetShader(vs[p->shader].Get(),nullptr,0);c->GSSetShader(p->geometry?gs[p->shader].Get():nullptr,nullptr,0);c->PSSetShader(ps[p->shader][lightKind].Get(),nullptr,0);
            c->OMSetBlendState(p->blendState.Get(),nullptr,~0u);c->OMSetDepthStencilState(p->depthState.Get(),0);}}
        auto draw=[&]{++draws;if(moving){const auto& m=slot.moving[a.moving];c->DrawInstanced(m.count,1,movingBase+m.first,a.state);}else c->DrawIndexedInstanced(runEnd-a.first,1,a.first,0,a.state);};
        draw();
        if(p&&p->headlight){ // The projector's second pass, straight after its first.
            c->PSSetShader(fillPS.Get(),nullptr,0);c->OMSetBlendState(fillBlend.Get(),nullptr,~0u);c->OMSetDepthStencilState(fillDepth[p->ztest].Get(),0);draw();boundPipeline=-1;
        }
    };
    for(size_t i=0;i<items.size();++i){
        const auto& a=items[i];
        if(sorting&&nearLeaves[i]){
            flush();
            if(int(i)==l.lastLeafy){ // All the near trees together, the farthest first.
                c->IASetIndexBuffer(leafIndex.Get(),DXGI_FORMAT_R32_UINT,0);
                Item part;for(const auto& one:leafRuns){part=items[one.item];if(!(part.mask&bit)||planes.outside(boxes[one.item]))continue;part.first=one.first;run=&part;runEnd=one.first+one.count;flush();}
                c->IASetIndexBuffer(indexBuffer.Get(),DXGI_FORMAT_R32_UINT,0);
            }
            continue;
        }
        if(!(a.mask&bit))continue;
        if(slot.pooled&&!depthPass&&pipelines[a.pipeline].headlight)continue; // Every surface takes its light itself.
        if(a.moving>=0){const auto& m=slot.moving[a.moving];if(!m.count||planes.outside(m.box))continue;flush();run=&a;flush();continue;}
        if(planes.outside(boxes[i]))continue;
        const bool head=!depthPass&&pipelines[a.pipeline].headlight;
        // Pieces between two neighbours of one look are off screen: drawing them costs less than a new draw.
        if(run&&!head&&run->same(a)&&a.first>=runEnd&&a.first-runEnd<=4096){
            bool gap=true;for(const Item* n=run+1;n<&a;++n)if(!n->same(*run)||n->moving>=0){gap=false;break;}
            if(gap){runEnd=a.first+a.count;continue;}
        }
        flush();run=&a;runEnd=a.first+a.count;if(head)flush();
    }
    flush();cullBy(0);c->GSSetShader(nullptr,nullptr,0);
    timeMark(view);
    if(depthPass&&slot.scenery)drawScenery(slot.scenery,planes,slot.frame.data()+view*92,view); // Before the race cars and lights, as its queues say.
    ID3D11ShaderResourceView* none[4]{};c->VSSetShaderResources(8,4,none);c->GSSetShaderResources(8,4,none);c->PSSetShaderResources(8,4,none);
    statDraws=(id>>3&3)==0?draws:statDraws+draws;
    if(auto* log=logFile();log&&slot.serial%500==0)std::fprintf(log,"draws view %d depth %d: %u of %u items\n",view,int(depthPass),draws,unsigned(items.size()));
}
}
API int FastInit(ID3D11Resource* any){
    std::lock_guard lock(guard);if(device)return 1;if(!any)return 0;
    any->GetDevice(&device);if(!device)return 0;device->GetImmediateContext(&context);
    if(D3D11_FEATURE_DATA_D3D11_OPTIONS o{};SUCCEEDED(device->CheckFeatureSupport(D3D11_FEATURE_D3D11_OPTIONS,&o,sizeof o))&&o.ConstantBufferOffsetting)context.As(&context1);
    if(device->GetFeatureLevel()<D3D_FEATURE_LEVEL_11_0){context.Reset();device.Reset();return 0;}
    {ComPtr<IDXGIDevice> d;ComPtr<IDXGIAdapter> a;DXGI_ADAPTER_DESC about{};if(SUCCEEDED(device.As(&d))&&SUCCEEDED(d->GetAdapter(&a))&&SUCCEEDED(a->GetDesc(&about)))weakCard=about.DedicatedVideoMemory<(3ull<<30);
        if(auto* log=logFile())std::fprintf(log,"card memory %llu MB, weak %d\n",(unsigned long long)(about.DedicatedVideoMemory>>20),int(weakCard));}
    bool good=true;
#define SHADER(kind,name,to) good&=ok(device->Create##kind##Shader(bin_##name,sizeof bin_##name,nullptr,&to))
    SHADER(Vertex,vs0,vs[0]);SHADER(Vertex,vs1,vs[1]);SHADER(Vertex,vs2,vs[2]);SHADER(Geometry,gs0,gs[0]);SHADER(Geometry,gs1,gs[1]);SHADER(Geometry,gs2,gs[2]);
    
#define THREE(name,to) SHADER(Pixel,name,to[0]);SHADER(Pixel,name##D,to[1]);SHADER(Pixel,name##E,to[2]);SHADER(Pixel,name##N,to[3])
    THREE(ps0,ps[0]);THREE(ps1,ps[1]);THREE(ps2,ps[2]);SHADER(Pixel,depthPS,depthPS);SHADER(Pixel,fillPS,fillPS);
    SHADER(Vertex,iwholeVS,wholeVS);SHADER(Pixel,ikeptPS,keptPS);SHADER(Vertex,boxVS,boxVS);SHADER(Compute,siftCS,siftCS);SHADER(Pixel,boxPS,boxPS);SHADER(Vertex,ivs0,importedVS[0]);SHADER(Vertex,ivs1,importedVS[1]);SHADER(Geometry,igs,importedGS);THREE(ips00,importedPS[0][0]);SHADER(Pixel,ips00S,importedPS[0][0][4]);SHADER(Pixel,ips01S,importedPS[0][1][4]);SHADER(Pixel,ips02S,importedPS[0][2][4]);SHADER(Pixel,ips10S,importedPS[1][0][4]);SHADER(Pixel,ips11S,importedPS[1][1][4]);SHADER(Pixel,ips12S,importedPS[1][2][4]);THREE(ips01,importedPS[0][1]);THREE(ips02,importedPS[0][2]);THREE(ips12,importedPS[1][2]);THREE(ips10,importedPS[1][0]);THREE(ips11,importedPS[1][1]);
    const D3D11_INPUT_ELEMENT_DESC in[]={{"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},{"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"COLOR",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0},{"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,40,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"TEXCOORD",1,DXGI_FORMAT_R32G32B32A32_FLOAT,0,48,D3D11_INPUT_PER_VERTEX_DATA,0},{"STATEID",0,DXGI_FORMAT_R32_UINT,1,0,D3D11_INPUT_PER_INSTANCE_DATA,1}};
    good&=ok(device->CreateInputLayout(in,6,bin_vs0,sizeof bin_vs0,&input));
    std::vector<uint32_t> n(maxStates);for(uint32_t i=0;i<maxStates;++i)n[i]=i;ids=makeBuffer(maxStates*4,D3D11_USAGE_IMMUTABLE,D3D11_BIND_VERTEX_BUFFER,n.data());
    frameBuffer=makeBuffer(318*16,D3D11_USAGE_DYNAMIC,D3D11_BIND_SHADER_RESOURCE,nullptr,16);lightBuffer=makeBuffer(312*16,D3D11_USAGE_DYNAMIC,D3D11_BIND_SHADER_RESOURCE,nullptr,16);
    fogBuffer=makeBuffer(34*16,D3D11_USAGE_DYNAMIC,D3D11_BIND_SHADER_RESOURCE,nullptr,16);siftConstants=makeBuffer(32,D3D11_USAGE_DYNAMIC,D3D11_BIND_CONSTANT_BUFFER);constants=makeBuffer(48,D3D11_USAGE_DYNAMIC,D3D11_BIND_CONSTANT_BUFFER);
    frameView=viewOf(frameBuffer.Get());lightView=viewOf(lightBuffer.Get());fogView=viewOf(fogBuffer.Get());
    D3D11_RASTERIZER_DESC r{};r.FillMode=D3D11_FILL_SOLID;r.CullMode=D3D11_CULL_NONE;r.DepthClipEnable=TRUE;r.MultisampleEnable=TRUE;good&=ok(device->CreateRasterizerState(&r,&raster));
    r.CullMode=D3D11_CULL_FRONT;good&=ok(device->CreateRasterizerState(&r,&cullStates[0]));r.CullMode=D3D11_CULL_BACK;good&=ok(device->CreateRasterizerState(&r,&cullStates[1]));
    for(uint32_t s=0;s<32;++s){
        auto mode=[](bool clamp,bool mirror){return clamp?D3D11_TEXTURE_ADDRESS_CLAMP:mirror?D3D11_TEXTURE_ADDRESS_MIRROR:D3D11_TEXTURE_ADDRESS_WRAP;};
        D3D11_SAMPLER_DESC d{};d.Filter=D3D11_FILTER_ANISOTROPIC;d.MaxAnisotropy=16;d.AddressU=mode(s&1,s&4);d.AddressV=mode(s&2,s&8);d.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;
        d.ComparisonFunc=D3D11_COMPARISON_NEVER;d.MaxLOD=D3D11_FLOAT32_MAX;good&=ok(device->CreateSamplerState(&d,&samplers[s]));
    }
    // The HUD's part is an extra: without it Unity goes on drawing the HUD.
    if(SUCCEEDED(device->CreateVertexShader(bin_uiVS,sizeof bin_uiVS,nullptr,&uiVS))&&SUCCEEDED(device->CreatePixelShader(bin_uiPS,sizeof bin_uiPS,nullptr,&uiPS))){
        const D3D11_INPUT_ELEMENT_DESC u[]={{"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},{"COLOR",0,DXGI_FORMAT_R8G8B8A8_UNORM,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},{"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,16,D3D11_INPUT_PER_VERTEX_DATA,0},{"TEXCOORD",1,DXGI_FORMAT_R32G32B32A32_FLOAT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0}};
        D3D11_SAMPLER_DESC d{};d.Filter=D3D11_FILTER_MIN_MAG_MIP_POINT;d.AddressU=d.AddressV=d.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;d.ComparisonFunc=D3D11_COMPARISON_NEVER;d.MaxLOD=D3D11_FLOAT32_MAX;
        device->CreateInputLayout(u,4,bin_uiVS,sizeof bin_uiVS,&uiInput);device->CreateSamplerState(&d,&uiSampler);uiWay=makeBuffer(16,D3D11_USAGE_DYNAMIC,D3D11_BIND_CONSTANT_BUFFER);
        uiCornersSize=1u<<15;uiCorners=makeBuffer(uiCornersSize*40,D3D11_USAGE_DEFAULT,D3D11_BIND_VERTEX_BUFFER);uiPiecesSize=1024;uiPieces=makeBuffer(uiPiecesSize*256,D3D11_USAGE_DYNAMIC,D3D11_BIND_CONSTANT_BUFFER);
    }
    keptAt=makeBuffer(16,D3D11_USAGE_DYNAMIC,D3D11_BIND_CONSTANT_BUFFER);
    noColour=blendState(D3D11_BLEND_ONE,D3D11_BLEND_ZERO,D3D11_BLEND_ONE,D3D11_BLEND_ZERO,0);fillBlend=blendState(D3D11_BLEND_INV_DEST_COLOR,D3D11_BLEND_ONE,D3D11_BLEND_ZERO,D3D11_BLEND_ONE,7);
    const uint32_t p=~0u;D3D11_TEXTURE2D_DESC t{1,1,1,1,DXGI_FORMAT_B8G8R8A8_UNORM,{1,0},D3D11_USAGE_IMMUTABLE,D3D11_BIND_SHADER_RESOURCE,0,0};D3D11_SUBRESOURCE_DATA td{&p,4,0};
    ComPtr<ID3D11Texture2D> w;good&=ok(device->CreateTexture2D(&t,&td,&w));if(w)good&=ok(device->CreateShaderResourceView(w.Get(),nullptr,&white));
    const D3D11_INPUT_ELEMENT_DESC boxIn{"STATEID",0,DXGI_FORMAT_R32_UINT,0,0,D3D11_INPUT_PER_INSTANCE_DATA,1};good&=ok(device->CreateInputLayout(&boxIn,1,bin_boxVS,sizeof bin_boxVS,&boxInput));boxDepth=depthState(6,false);
    statesBuffer=makeBuffer(maxStates*64,D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE,nullptr,64);statesView=viewOf(statesBuffer.Get());indexSize=1u<<20;indexBuffer=makeBuffer(indexSize*4,D3D11_USAGE_DEFAULT,D3D11_BIND_INDEX_BUFFER);
    poolSize=1u<<20;pool=makeBuffer(poolSize*64,D3D11_USAGE_DEFAULT,D3D11_BIND_VERTEX_BUFFER);movingSize=1u<<17;movingBuffer=makeBuffer(movingSize*64,D3D11_USAGE_DYNAMIC,D3D11_BIND_VERTEX_BUFFER);
    visibleSize=1u<<14;visibleBuffer=makeBuffer(visibleSize*4,D3D11_USAGE_DYNAMIC,D3D11_BIND_VERTEX_BUFFER);growAsked(1u<<13);growArgs(1u<<10);
    if(D3D11_MAPPED_SUBRESOURCE to;movingBuffer&&ok(context->Map(movingBuffer.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&to))){std::memset(to.pData,0,movingSize*64);context->Unmap(movingBuffer.Get(),0);}
    good&=statesView&&indexBuffer&&pool&&movingBuffer&&visibleBuffer;
    good&=ids&&frameView&&lightView&&fogView&&constants;if(!good){context.Reset();device.Reset();}return good;
}
API int FastTexture(uint64_t key,ID3D11Resource* texture){
    std::lock_guard lock(guard);ComPtr<ID3D11Texture2D> t;if(!device||!texture||FAILED(texture->QueryInterface(IID_PPV_ARGS(&t))))return 0;
    D3D11_TEXTURE2D_DESC d;t->GetDesc(&d);D3D11_SHADER_RESOURCE_VIEW_DESC v{};v.Format=d.Format==DXGI_FORMAT_B8G8R8A8_TYPELESS?DXGI_FORMAT_B8G8R8A8_UNORM:d.Format;
    v.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;v.Texture2D.MipLevels=~0u;ComPtr<ID3D11ShaderResourceView> s;
    if(!ok(device->CreateShaderResourceView(t.Get(),&v,&s)))return 0;textures[key]=s;return 1;
}
// 0-7: the slot to draw. -1: textures are wanted (see FastWanted), then call again. -2: failed.
// The sheet of headlight on the road as numbers (see pool.cginc). False when it is not the arcade's own 3 by 3 points.
bool gatherPool(const Submit& f,Slot& slot){
    slot.pools={};slot.poolItem=-1;int many=0;
    for(size_t at=0;at<current->items.size();++at){
        const auto& item=current->items[at];const auto& r=f.ranges[item.range];if(item.moving<0||!pipelines[item.pipeline].headlight||!r.count)continue;
        if(r.count%24||(slot.poolItem>=0&&item.texture!=slot.poolTexture))return false;
        for(uint32_t first=0;first<r.count;first+=24){
            if(many==2)return false;const Vertex* point[9]{};
            for(int i=0;i<24;++i){const auto& v=f.vertices[r.first+first+i];const int a=int(std::lround(v.uv[0]*2)),b=int(std::lround(v.uv[1]*2));
                if(a<0||a>2||b<0||b>2||std::abs(v.uv[0]-a*.5f)>.001f||std::abs(v.uv[1]-b*.5f)>.001f)return false;point[b*3+a]=&v;}
            for(auto* v:point)if(!v)return false;
            const auto &o=*point[0],&x=*point[2],&z=*point[6];const float ux=x.p[0]-o.p[0],uz=x.p[2]-o.p[2],vx=z.p[0]-o.p[0],vz=z.p[2]-o.p[2],d=ux*vz-uz*vx;if(!(std::abs(d)>.01f))return false;
            for(int i=0;i<9;++i){const float a=float(i%3)*.5f,b=float(i/3)*.5f,ex=point[i]->p[0]-o.p[0]-ux*a-vx*b,ez=point[i]->p[2]-o.p[2]-uz*a-vz*b;if(!(ex*ex+ez*ez<.04f))return false;}
            for(int view=0;view<2;++view){
                float* w=slot.pools[view].data()+many*32;w[0]=vz/d;w[1]=-vx/d;w[2]=o.p[0];w[3]=o.p[2];w[4]=-uz/d;w[5]=ux/d;w[6]=(r.viewMask>>view&1)?1.f:0.f;
                for(int i=0;i<9;++i){w[8+i/3*4+i%3]=point[i]->p[1];w[20+i/3*4+i%3]=point[i]->c[0];}
            }
            ++many;
        }
        slot.poolItem=int(at);slot.poolTexture=item.texture;
    }
    return many>0;
}
API int FastSubmit(const Submit* f){
    std::lock_guard lock(guard);if(!device)return -2;
    if(textureGeneration!=f->textureGeneration){textureGeneration=f->textureGeneration;current.reset();for(auto& s:slots)s.layout.reset();textures.clear();}
    wanted.clear();if(!current||!stillFits(*f,*current)){
        const double began=now();pieceMs=0;newPieces=newCorners=0;current=build(*f);
        if(auto* log=logFile()){std::fprintf(log,"build %.3f pieces %.3f new %u corners %u wanted %u items %u indices %u\n",now()-began,pieceMs,newPieces,newCorners,unsigned(wanted.size()),current?unsigned(current->items.size()):0,current?unsigned(current->ranges.size()):0);std::fflush(log);}
        if(!current)return wanted.empty()?-2:-1;}
    auto& slot=slots[++serial&7];slot.serial=serial;slot.layout=current;slot.vertices.clear();slot.moving.clear();
    for(auto i:current->moving){const auto& r=f->ranges[i];const auto* v=f->vertices+r.first;slot.moving.push_back({uint32_t(slot.vertices.size()),r.count,boundsOf(v,r.count,r)});slot.vertices.insert(slot.vertices.end(),v,v+r.count);}
    std::memcpy(slot.frame.data(),f->frameWords,sizeof slot.frame);std::memcpy(slot.light.data(),f->lightWords,sizeof slot.light);std::memcpy(slot.fog.data(),f->fogWords,sizeof slot.fog);
    slot.pooled=gatherPool(*f,slot);if(!slot.pooled)slot.pools={};
    slot.track=f->trackLighting;std::memcpy(slot.depth,f->depth,sizeof slot.depth);return int(serial&7);
}
API int FastWanted(uint64_t* out,int capacity){std::lock_guard lock(guard);const int n=std::min(capacity,int(wanted.size()));std::copy_n(wanted.data(),n,out);return n;}
API void FastStats(uint32_t* out){out[0]=statDraws;out[1]=statLayouts;out[2]=statError;out[3]=poolUsed;}
API void* FastEvent(){return reinterpret_cast<void*>(&onEvent);}
API void FastClose(){
    std::lock_guard lock(guard);objects.reset();looks.reset();parts=std::make_shared<std::vector<Part>>();current.reset();for(auto& s:slots)s={};uploads.clear();textures.clear();pieces.clear();poolUsed=0;loadedLayout=loadedLooks=0;poolGeneration=textureGeneration=~0ull;
}

struct Attribute{int32_t semantic,format,components,stream,offset;}; // Unity's own attribute and format numbers.
API void SceneryBegin(){std::lock_guard lock(guard);warmedParts=nullptr;parts=std::make_shared<std::vector<Part>>();looks.reset();objects.reset();for(auto& s:slots)s.scenery={};}
API int SceneryPart(ID3D11Buffer** streams,const int32_t* strides,int streamCount,const Attribute* attributes,int attributeCount,ID3D11Buffer* index,int wide,uint32_t first,uint32_t count,uint32_t base,const float* bounds){
    std::lock_guard lock(guard);if(!device||streamCount<1||streamCount>4||!index)return -1;
    Part p;p.streams=UINT(streamCount);for(int i=0;i<streamCount;++i){if(!streams[i])return -1;p.vertices[i]=streams[i];p.strides[i]=UINT(strides[i]);}
    p.index=index;p.format=wide?DXGI_FORMAT_R32_UINT:DXGI_FORMAT_R16_UINT;p.first=first;p.count=count;p.base=base;std::memcpy(p.box.c,bounds,12);std::memcpy(p.box.e,bounds+3,12);
    uint32_t have=0;
    for(int i=0;i<attributeCount;++i){
        const auto& a=attributes[i];const char* name;UINT number=0;
        if(a.semantic==0)name="POSITION";else if(a.semantic==1)name="NORMAL";else if(a.semantic==3)name="COLOR";else if(a.semantic>=4&&a.semantic<8){name="TEXCOORD";number=UINT(a.semantic-4);}else continue;
        DXGI_FORMAT f;
        if(a.format==0)f=a.components==1?DXGI_FORMAT_R32_FLOAT:a.components==2?DXGI_FORMAT_R32G32_FLOAT:a.components==3?DXGI_FORMAT_R32G32B32_FLOAT:DXGI_FORMAT_R32G32B32A32_FLOAT;
        else if(a.format==2&&a.components==4)f=DXGI_FORMAT_R8G8B8A8_UNORM;else return -1;
        have|=1u<<a.semantic;p.elements.push_back({name,number,f,UINT(a.stream),UINT(a.offset),D3D11_INPUT_PER_VERTEX_DATA,0});
    }
    p.leaves=(have&0x80)!=0&&count>=192;
    if((have&0x7b)!=0x7b)return -1; // Position, normal, colour and three texture sets.
    p.elements.push_back({"STATEID",0,DXGI_FORMAT_R32_UINT,p.streams,0,D3D11_INPUT_PER_INSTANCE_DATA,1});
    for(auto& old:*parts)if(old.elements.size()==p.elements.size()&&std::equal(old.elements.begin(),old.elements.end(),p.elements.begin(),[](auto& x,auto& y){return !std::strcmp(x.SemanticName,y.SemanticName)&&x.SemanticIndex==y.SemanticIndex&&x.Format==y.Format&&x.InputSlot==y.InputSlot&&x.AlignedByteOffset==y.AlignedByteOffset;})){p.layout[0]=old.layout[0];p.layout[1]=old.layout[1];break;}
    if(!p.layout[0]){
        if(!ok(device->CreateInputLayout(p.elements.data(),UINT(p.elements.size()),bin_ivs0,sizeof bin_ivs0,&p.layout[0])))return -1;
        // Pieces without paired faces can wear the same material: their marks are all zero, so the plane is never read. Any data will do.
        auto all=p.elements;if(!(have&0x80))for(const auto& e:p.elements)if(!std::strcmp(e.SemanticName,"TEXCOORD")&&e.SemanticIndex==2){auto plane=e;plane.SemanticIndex=3;all.push_back(plane);break;}
        if(!ok(device->CreateInputLayout(all.data(),UINT(all.size()),bin_ivs1,sizeof bin_ivs1,&p.layout[1])))return -1;
    }
    parts->push_back(std::move(p));return int(parts->size()-1);
}
void lookWords(Looks& out,const ImportedMaterial* in,int count){
    for(int i=0;i<count;++i){std::array<float,64> w{};std::memcpy(w.data(),in[i].v,176);out.words.push_back(w);}
}
// Only the numbers changed: fog and light along the road.
API int SceneryTint(const ImportedMaterial* in,int count){
    std::lock_guard lock(guard);if(!device||!looks||looks->list->size()!=size_t(count))return 0;
    auto out=std::make_shared<Looks>();out->list=looks->list;lookWords(*out,in,count);looks=out;return 1;
}
API int SceneryLooks(const ImportedMaterial* in,int count){
    std::lock_guard lock(guard);if(!device||count<1||count>1023||!context1||parts->size()>65535)return 0;auto out=std::make_shared<Looks>();std::vector<Look> made_;
    auto viewTexture=[&](ID3D11Resource* r)->ComPtr<ID3D11ShaderResourceView>{
        ComPtr<ID3D11Texture2D> t;if(!r||FAILED(r->QueryInterface(IID_PPV_ARGS(&t))))return {};D3D11_TEXTURE2D_DESC d;t->GetDesc(&d);D3D11_SHADER_RESOURCE_VIEW_DESC v{};
        switch(d.Format){case DXGI_FORMAT_R8G8B8A8_TYPELESS:v.Format=DXGI_FORMAT_R8G8B8A8_UNORM;break;case DXGI_FORMAT_B8G8R8A8_TYPELESS:v.Format=DXGI_FORMAT_B8G8R8A8_UNORM;break;
        case DXGI_FORMAT_BC1_TYPELESS:v.Format=DXGI_FORMAT_BC1_UNORM;break;case DXGI_FORMAT_BC3_TYPELESS:v.Format=DXGI_FORMAT_BC3_UNORM;break;default:v.Format=d.Format;}
        v.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;v.Texture2D.MipLevels=~0u;ComPtr<ID3D11ShaderResourceView> s;ok(device->CreateShaderResourceView(t.Get(),&v,&s));return s;};
    auto sampler=[&](uint32_t key){auto& s=importedSamplers[key];if(!s){ // Anisotropy, then the two edge rules: 0 repeat, 1 clamp, 2 mirror.
        auto mode=[](uint32_t w){return w==1?D3D11_TEXTURE_ADDRESS_CLAMP:w==2?D3D11_TEXTURE_ADDRESS_MIRROR:D3D11_TEXTURE_ADDRESS_WRAP;};D3D11_SAMPLER_DESC d{};d.MaxAnisotropy=key&255;d.Filter=d.MaxAnisotropy>1?D3D11_FILTER_ANISOTROPIC:D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        d.AddressU=mode(key>>8&15);d.AddressV=mode(key>>12&15);d.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;d.ComparisonFunc=D3D11_COMPARISON_NEVER;d.MaxLOD=D3D11_FLOAT32_MAX;ok(device->CreateSamplerState(&d,&s));}return s;};
    std::unordered_map<ID3D11Resource*,ComPtr<ID3D11ShaderResourceView>> made;std::map<uint32_t,ComPtr<ID3D11BlendState>> blends;std::map<uint32_t,ComPtr<ID3D11DepthStencilState>> depths;
    auto find=[&](ID3D11Resource* r,bool buffer){if(!r)return ComPtr<ID3D11ShaderResourceView>{};auto& v=made[r];if(!v)v=buffer?viewOf(static_cast<ID3D11Buffer*>(r)):viewTexture(r);return v;};
    for(int i=0;i<count;++i){
        const auto& m=in[i];Look l;l.texture=find(m.texture,false);l.shadow=find(m.shadow,false);if((m.texture&&!l.texture)||(m.shadow&&!l.shadow))return 0;
        l.cells=find(m.cells,true);l.lights=find(m.lights,true);l.sampler=sampler(m.sampler);l.shadowSampler=sampler(m.shadowSampler);
        l.queue=m.queue;l.geometry=m.geometry!=0;l.faces=m.faces!=0;l.plain=m.plain!=0;l.covered=m.coverage!=0;l.solid=m.blend==0&&m.zwrite!=0;l.sky=m.queue<=800&&m.blend==0&&!m.zwrite&&!m.coverage;l.kind=m.plain?1:!m.coverage&&m.v[0][0]==0&&m.v[0][1]<=0&&m.v[1][1]==0?2:0;
        auto& b=blends[m.blend|m.coverage<<8];if(!b){ // 0: solid, 1: over by alpha, 2: multiply. Alpha itself is always replaced.
            D3D11_BLEND_DESC d{};d.AlphaToCoverageEnable=m.coverage!=0;auto& t=d.RenderTarget[0];t.BlendEnable=m.blend!=0;t.BlendOp=t.BlendOpAlpha=D3D11_BLEND_OP_ADD;t.SrcBlendAlpha=D3D11_BLEND_ONE;t.DestBlendAlpha=D3D11_BLEND_ZERO;
            t.SrcBlend=m.blend==1?D3D11_BLEND_SRC_ALPHA:m.blend==2?D3D11_BLEND_DEST_COLOR:D3D11_BLEND_ONE;t.DestBlend=m.blend==1?D3D11_BLEND_INV_SRC_ALPHA:D3D11_BLEND_ZERO;t.RenderTargetWriteMask=15;if(!ok(device->CreateBlendState(&d,&b)))return 0;}
        l.blend=b;auto& z=depths[m.zwrite];if(!z)z=depthState(6,m.zwrite!=0);l.depth=z;made_.push_back(std::move(l));
    }
    out->list=std::make_shared<const std::vector<Look>>(std::move(made_));lookWords(*out,in,count);looks=out;return 1;
}
// The whole list once (at null), then only the objects that changed their model or were shown or hidden.
API int SceneryPlace(const int32_t* at,const Placed* in,int changed,int total){
    std::lock_guard lock(guard);if(!looks||changed<0||total<1||total>65535||(!at&&changed!=total)||(at&&(!objects||objects->rows.size()!=size_t(total))))return 0;
    auto out=objects?std::make_shared<Objects>(*objects):std::make_shared<Objects>();auto& s=*out;s.serial=++objectSerial;s.whole=!at;s.changed.clear();if(at){s.changed.assign(at,at+changed);std::sort(s.changed.begin(),s.changed.end());}s.rows.resize(total);s.boxes.resize(total);s.turned.resize(total);s.part.resize(total);
    for(int n=0;n<changed;++n){
        const auto& p=in[n];const int i=at?at[n]:n;if(i<0||i>=total||p.part>=int(parts->size())||p.material>=looks->list->size())return 0;
        auto& row=s.rows[i];std::memcpy(row.m,p.m,48);row.material=p.material;row.a=p.facing;std::memcpy(&row.b,&p.scale,4);row.c=0;s.part[i]=p.visible?p.part:-1;if(s.part[i]<0)continue;
        const auto& b=(*parts)[p.part].box;auto& o=s.boxes[i];
        if(p.facing==1){ // An upright card turned to the camera: room for every direction.
            const float x=std::abs(b.c[0])+b.e[0],z=std::abs(b.c[2])+b.e[2],r=p.scale*std::sqrt(x*x+z*z)+.01f;
            o={{p.m[3],p.m[7]+p.scale*b.c[1],p.m[11]},{r,p.scale*b.e[1]+.01f,r}};s.turned[i]={{o.c[0],o.c[1],o.c[2]},{o.e[0],0,0},{0,o.e[1],0},{0,0,o.e[2]}};continue;
        }
        for(int k=0;k<3;++k){const float* m=row.m+k*4;o.c[k]=m[0]*b.c[0]+m[1]*b.c[1]+m[2]*b.c[2]+m[3];o.e[k]=std::abs(m[0])*b.e[0]+std::abs(m[1])*b.e[1]+std::abs(m[2])*b.e[2]+.01f;}
        auto& t=s.turned[i];float* side[3]{t.x,t.y,t.z};for(int k=0;k<3;++k){t.c[k]=o.c[k];for(int a=0;a<3;++a)side[a][k]=row.m[k*4+a]*b.e[a];}
    }
    objects=out;return 1;
}
API void SceneryAttach(int slot,const float* eye){std::lock_guard lock(guard);if(slot<0||slot>7)return;auto& s=slots[slot].scenery;s={};if(eye&&objects&&looks){s.looks=looks;s.parts=parts;s.objects=objects;std::memcpy(s.eye,eye,12);}}
// The HUD's corners as Unity's mesh wants them: the same sums as Idas3UnityUi.cs, for the pieces that changed.
API void UiConvert(const UiFrom* from,UiFrom* keep,UiTo* to,int count,int move,float scale,float x,float y,float* bounds){
    float minX=INFINITY,minY=INFINITY,maxX=-INFINITY,maxY=-INFINITY;
    for(int i=0;i<count;++i){
        const UiFrom v=from[i];UiTo& d=to[i];float px=v.x,py=v.y;
        if(move){px=px*scale+x;py=py*scale+y;if(px<minX)minX=px;if(py<minY)minY=py;if(px>maxX)maxX=px;if(py>maxY)maxY=py;}
        d.x=px;d.y=py;d.z=0;d.color=(v.argb&0xff00ff00u)|(v.argb>>16&255)|(v.argb&255)<<16;d.u=v.u;d.v=v.v;
        if(!v.offset)d.offset[0]=d.offset[1]=d.offset[2]=d.offset[3]=0;
        else{d.offset[0]=float(v.offset>>16&255)/255.f;d.offset[1]=float(v.offset>>8&255)/255.f;d.offset[2]=float(v.offset&255)/255.f;d.offset[3]=float(v.offset>>24)/255.f;}
    }
    std::memcpy(keep,from,size_t(count)*sizeof(UiFrom));bounds[0]=minX;bounds[1]=minY;bounds[2]=maxX;bounds[3]=maxY;
}
