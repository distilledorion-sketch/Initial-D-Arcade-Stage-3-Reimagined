// The imported tracks' side of the same scene shader: one table row per
// material, one per placed object.
#define IDAS_IMPORTED_COURSE 1
struct Box { float3 c,x,y,z; }; // Turned with its object.
StructuredBuffer<Box> _Boxes : register(t13); // Vertex stage; the pixel stage has its lamps there.
StructuredBuffer<uint> _DrawnAlready : register(t15);
RWStructuredBuffer<uint> _Mark : register(u1);
struct Placed { float4 x,y,z; uint material,mode; float scale; uint c; }; // Mode 1 turns to the main camera, 2 moves with it.
cbuffer Material : register(b1) { float4 _Look[11]; };
StructuredBuffer<Placed> _Placed : register(t14);
cbuffer Frame : register(b0) { uint _IdasView; float _IdasTrackLighting; float _FlipY; uint _HalfSize; float4 _IdasDepthProjection; float3 _MainEye; uint _Stamp; };
static const float4 _ProjectionParams=float4(_FlipY,0,0,0);
static uint pcw,tsp,gmp,emissive,billboard,viewMask,_LightScope,courseCullMode,original,courseLightRange;
static float glossCoefficient,_TrackSurface;
static float4 _LightOverride;
static float _ImportedSponsorSigns,_ImportedCoverage,_ImportedCutoff,_ImportedHasShadow,_ImportedSky;
#if defined(IDAS_DAY)
#define _ImportedNight 0.0
#else
static float _ImportedNight;
#endif
static float _ImportedShadowOnly,_ImportedShadowUv,_ImportedAuthoredNormals,_ImportedPs2Lighting;
static float4 _ImportedAreaFog,_ImportedAreaFogColor,_ImportedLampGrid,_ImportedNightAmbient,_ImportedUntexturedShadow,_ImportedSunDirection,_ImportedFogColor,_ImportedFogRange;
static float4x4 unity_ObjectToWorld,unity_WorldToObject;
#define _WorldSpaceCameraPos (eye.xyz)
#include "imported.gen.cginc"
#include "pool.cginc"
void loadLook(){
 _ImportedCoverage=_Look[0].x;_ImportedCutoff=_Look[0].y;_ImportedHasShadow=_Look[0].z;_ImportedSky=_Look[0].w;

#if !defined(IDAS_DAY)
 _ImportedNight=_Look[1].x;
#endif
 _ImportedShadowOnly=_Look[1].y;_ImportedShadowUv=_Look[1].z;_ImportedAuthoredNormals=_Look[1].w;
 _ImportedAreaFog=_Look[2];_ImportedAreaFogColor=_Look[3];_ImportedPs2Lighting=_Look[4].x;_ImportedSponsorSigns=_Look[4].y;_TrackSurface=_Look[4].z;
 _ImportedLampGrid=_Look[5];_ImportedNightAmbient=_Look[6];_ImportedUntexturedShadow=_Look[7];_ImportedSunDirection=_Look[8];_ImportedFogColor=_Look[9];_ImportedFogRange=_Look[10];
}
Texture2D _Kept : register(t2);
float4 wholeVS(uint n:SV_VertexID):SV_POSITION{return float4(n==1?3:-1,n==2?3:-1,0,1);}
cbuffer Kept:register(b2){float4 _KeptAt;}; // Where a pixel of the kept mirror is: x+at.x, y*at.z+at.y.
float4 keptPS(float4 p:SV_POSITION):SV_TARGET{return _Kept.Load(int3(p.x+_KeptAt.x,p.y*_KeptAt.z+_KeptAt.y,0));}
struct BoxOut{float4 p:SV_POSITION;nointerpolation uint id:ID;};
BoxOut boxVS(uint corner:SV_VertexID,uint id:STATEID){
 static const uint at[36]={0,1,3,0,3,2, 4,5,7,4,7,6, 0,1,5,0,5,4, 2,3,7,2,7,6, 0,2,6,0,6,4, 1,3,7,1,7,5};
 BoxOut o;Box b=_Boxes[id];uint k=at[corner];o.id=id+_IdasView*_HalfSize;
 // Drawn already: look again only now and then, to notice when it disappears.
 [branch]if(_DrawnAlready[o.id]==_Stamp&&((id+_Stamp)&15)!=0){o.p=float4(0,0,0,-1);return o;}
 // A little larger than the object; a flat one still gets a side to look at.
 float3 l=float3(length(b.x),length(b.y),length(b.z));float3 u=l.x>1e-4?b.x/l.x:normalize(cross(b.y,b.z)),v=l.y>1e-4?b.y/l.y:normalize(cross(b.z,b.x)),w=l.z>1e-4?b.z/l.z:normalize(cross(b.x,b.y));
 l=l*1.01+.05;float3 world=b.c+(k&1?l.x:-l.x)*u+(k&2?l.y:-l.y)*v+(k&4?l.z:-l.z)*w;
 o.p=mul(float4(world,1),viewProjection);o.p.y*=_ProjectionParams.x;
 o.p.z=_IdasDepthProjection.w!=0?_IdasDepthProjection.x-_IdasDepthProjection.y*o.p.w:o.p.w-o.p.z;return o;
}
[earlydepthstencil] void boxPS(BoxOut i){_Mark[i.id]=_Stamp;}
P vs(V v){
 Placed at=_Placed[v.stateId];
 if(at.mode==1){float2 f=_MainEye.xz-float2(at.x.w,at.z.w);float d=dot(f,f);if(d>.01){f*=at.scale*rsqrt(d);at.x.xyz=float3(f.y,0,f.x);at.y.xyz=float3(0,at.scale,0);at.z.xyz=float3(-f.x,0,f.y);}}
 else if(at.mode==2){at.x.w=_MainEye.x;at.y.w=_MainEye.y;at.z.w=_MainEye.z;}
 unity_ObjectToWorld=float4x4(at.x,at.y,at.z,float4(0,0,0,1));
 // Rotation with one scale per axis: the inverse is the transpose over each scale squared.
 float3x3 m=(float3x3)unity_ObjectToWorld;float3 s=float3(dot(m._11_21_31,m._11_21_31),dot(m._12_22_32,m._12_22_32),dot(m._13_23_33,m._13_23_33));
 float3 t=float3(at.x.w,at.y.w,at.z.w);float3 a=m._11_21_31/s.x,b=m._12_22_32/s.y,c=m._13_23_33/s.z;
 unity_WorldToObject=float4x4(float4(a,-dot(a,t)),float4(b,-dot(b,t)),float4(c,-dot(c,t)),float4(0,0,0,1));
 P o=mainVS(v);o.stateId=v.stateId;return o;
}
#if !defined(IDAS_IMPORTED_VERTEX_FACES)
[maxvertexcount(3)] void gs(triangle P input[3],inout TriangleStream<P> stream){showroomGeometry(input,stream);}
#endif
float4 ps(P v):SV_TARGET{
#if defined(IDAS_SHAPE_ONLY)
 loadLook();return mainPS(v);
#endif
#if defined(IDAS_DAY)
 loadLook();float4 d=mainPS(v);d.rgb=saturate(d.rgb);return d;
#endif
 loadLook();float3 light=_ImportedSky==0&&_ImportedShadowOnly==0?poolLight(v.world):0;
 float imported=saturate(lampDirection.w),night=idasRaceNightLighting(atmosphere.w);
 float fill=(night>0||cameraRight.w==-2)&&(idasBeamVisible(_IdasFrameWords[47])||idasBeamVisible(_IdasFrameWords[55]))?0:saturate(.35*(imported+night*lerp(.52,.18,imported)));
 float4 c=mainPS(v);c.rgb=poolLit(c.rgb,light,fill*(_ImportedUntexturedShadow.a>.5?0:1));return c;
}
