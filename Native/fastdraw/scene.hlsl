// Entry points around the game's own scene shader (made into scene.gen.cginc by
// build.py). Material words come from a table instead of one material each.
struct Words { uint4 a,b,c; float4 light; };
StructuredBuffer<Words> _States : register(t8);
cbuffer Frame : register(b0) { uint _IdasView; float _IdasTrackLighting; float _FlipY; float _pad; float4 _IdasDepthProjection; };
static const float4 _ProjectionParams=float4(_FlipY,0,0,0);
static uint pcw,tsp,gmp,emissive,billboard,viewMask,_LightScope,courseCullMode;
static float glossCoefficient,_TrackSurface;
static float4 _LightOverride;static bool leaves;
#if !defined(IDAS_NATIVE_SOURCE_COURSE) && !defined(IDAS_NATIVE_SOURCE_NOCLIP)
static uint original,courseLightRange;
#endif
#define IDAS_PIXEL_HEADLIGHTS
#include "scene.gen.cginc"
#include "pool.cginc"
void loadState(uint id){
 Words w=_States[id];
 pcw=w.a.x;tsp=w.a.y;gmp=w.a.z;emissive=w.b.x;billboard=w.b.y&1;leaves=(w.b.y&2)!=0;_LightScope=w.b.w;
 viewMask=w.c.x;courseCullMode=w.c.y;_TrackSurface=asfloat(w.c.z);glossCoefficient=asfloat(w.c.w);_LightOverride=w.light;
#if !defined(IDAS_NATIVE_SOURCE_COURSE) && !defined(IDAS_NATIVE_SOURCE_NOCLIP)
 original=w.a.w;courseLightRange=w.b.z;
#endif
}
P vs(V v){loadState(v.stateId);P o=mainVS(v);o.stateId=v.stateId;return o;}
[maxvertexcount(3)] void gs(triangle P input[3],inout TriangleStream<P> stream){loadState(input[0].stateId);showroomGeometry(input,stream);}
float poolFill(){
 float imported=saturate(lampDirection.w),night=idasRaceNightLighting(atmosphere.w);
 if((night>0||cameraRight.w==-2)&&(idasBeamVisible(_IdasFrameWords[47])||idasBeamVisible(_IdasFrameWords[55])))return 0;
 return saturate(.35*(imported+night*lerp(.52,.18,imported))); // _ImportedHeadlightFill's own default
}
// A leaf hides what is behind it where its picture is solid. Asking for wholly solid dots gave square steps where two
// branches cross, so from three quarters on it counts as solid, and the edge up to there is drawn that much stronger.
float leafAlpha(float a){return leaves?saturate(a/.75):a;}
float4 ps(P v):SV_TARGET{
#if defined(IDAS_DAY)
 loadState(v.stateId);float4 d=mainPS(v);d.rgb=saturate(d.rgb);d.a=leafAlpha(d.a);return d;
#endif
 loadState(v.stateId);float3 light=_LightScope==1&&emissive==0?poolLight(v.world):0;
 float4 c=mainPS(v);c.rgb=poolLit(c.rgb,light,poolFill());c.a=leafAlpha(c.a);return c;
}
float4 depthPS(P v):SV_TARGET{loadState(v.stateId);clip(leafAlpha(mainPS(v).a)-.999999);return 0;}
float4 fillPS(P v):SV_TARGET{
 loadState(v.stateId);
 float fill=poolFill();
 clip(fill-.001);
 return float4(mainPS(v).rgb*saturate(fill),0);
}
