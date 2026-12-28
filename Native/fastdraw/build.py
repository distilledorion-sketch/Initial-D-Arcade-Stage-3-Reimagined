import subprocess,sys,os,glob
H=os.path.dirname(os.path.abspath(__file__));os.chdir(H)
out=sys.argv[1] if len(sys.argv)>1 else 'build';os.makedirs(out,exist_ok=True)
t=open('original_scene.cginc',encoding='utf-8').read().replace('\r\n','\n')
def cut(a,b):
    global t
    assert t.count(a)==1,(a,t.count(a));t=t.replace(a,b)
cut('   float _IdasTrackLighting,_TrackSurface;\n','')
cut('   uint _IdasView;\n','');cut('   float4 _IdasDepthProjection;\n','')
cut('   uint pcw,tsp,gmp,emissive,billboard,viewMask,_LightScope,courseCullMode;\n','')
cut('   uint original,courseLightRange;\n','');cut('   float glossCoefficient;\n','');cut('   float4 _LightOverride;\n','')
cut('float sponsorAxis:TEXCOORD4;\n','float sponsorAxis:TEXCOORD4;nointerpolation uint stateId:STATEID;\n')
cut('Texture2D _MainTex;SamplerState sampler_MainTex;','Texture2D _MainTex:register(t0);SamplerState sampler_MainTex:register(s0);')
cut('StructuredBuffer<float4> _IdasFrameWords;','StructuredBuffer<float4> _IdasFrameWords:register(t9);')
cut('StructuredBuffer<uint4> _IdasLightWords;','StructuredBuffer<uint4> _IdasLightWords:register(t10);')
cut('StructuredBuffer<uint4> _IdasFogWords;','StructuredBuffer<uint4> _IdasFogWords:register(t11);')
common=t
cut('float2 treeFace:TEXCOORD2;\n#if','uint stateId:STATEID;\n#if');cut('P o;o.treeFace=v.treeFace.x;o.sponsorAxis=v.treeFace.y;','P o=(P)0;')
open('scene.gen.cginc','w',encoding='utf-8').write(t)
t=common
cut('float2 treeFace:TEXCOORD2;\n#if','float2 treeFace:TEXCOORD2;uint stateId:STATEID;\n#if');cut('P o;o.treeFace=v.treeFace.x;o.sponsorAxis=v.treeFace.y;','P o=(P)0;o.treeFace=v.treeFace.x;o.sponsorAxis=v.treeFace.y;')
cut('   Texture2D _ImportedShadowTex; SamplerState sampler_ImportedShadowTex;\n','   Texture2D _ImportedShadowTex:register(t1); SamplerState sampler_ImportedShadowTex:register(s1);\n')
for line in ('   float _ImportedSponsorSigns;\n','   float _ImportedCoverage,_ImportedCutoff,_ImportedHasShadow,_ImportedSky,_ImportedNight;\n','   float _ImportedShadowOnly,_ImportedShadowUv,_ImportedAuthoredNormals;\n',
    '   float4 _ImportedAreaFog,_ImportedAreaFogColor;\n','   float _ImportedPs2Lighting;\n','   float4 _ImportedLampGrid;\n','   float4 _ImportedNightAmbient;\n','   float4 _ImportedUntexturedShadow;\n','   float4 _ImportedSunDirection,_ImportedFogColor,_ImportedFogRange;\n'):cut(line,'')
cut('StructuredBuffer<uint2> _ImportedLampCells;','StructuredBuffer<uint2> _ImportedLampCells:register(t12);');cut('StructuredBuffer<float4> _ImportedLampLights;','StructuredBuffer<float4> _ImportedLampLights:register(t13);')
# Leaves with a front and a back: the hidden side is dropped before it costs anything
# (its three corners share one plane, so they always agree), and only values the pixel stage reads travel on.
i=t.index('struct P{');j=t.index('};',i)+2
t=t[:i]+"""#if defined(IDAS_IMPORTED_VERTEX_FACES)
struct P{float4 p:SV_POSITION;float3 world:TEXCOORD0;float3 n:NORMAL;float3 c:COLOR0;float2 uv:TEXCOORD1;float2 offsetColor:COLOR1;float sponsorAxis:TEXCOORD4;nointerpolation uint stateId:STATEID;};
#else
"""+t[i:j]+'\n#endif'+t[j:]
i=t.index('P mainVS(V v)');j=t.index('#if',i)
t=t[:i]+"""#if defined(IDAS_IMPORTED_VERTEX_FACES)
P mainVS(V v){P o=(P)0;
 [branch]if(v.treeFace.x>.5&&dot(v.facePlane,float4(mul(unity_WorldToObject,float4(eye.xyz,1)).xyz,1))<=0){o.p=float4(0,0,0,-1);return o;}
 o.world=mul(unity_ObjectToWorld,float4(v.p,1)).xyz;
 o.p=mul(float4(o.world,1),viewProjection);o.p.y*=_ProjectionParams.x;
 o.p.z=_IdasDepthProjection.w!=0?_IdasDepthProjection.x-_IdasDepthProjection.y*o.p.w:o.p.w-o.p.z;
 o.n=mul((float3x3)unity_ObjectToWorld,v.n);o.c=v.c.rgb;o.uv=v.uv;o.offsetColor=v.offsetColor.xy;o.sponsorAxis=v.treeFace.y;
 return o;
}
#else
"""+t[i:]
i=t.index('void showroomGeometry(');t=t[:i]+t[i:];k=t.index('float4 mainPS(P v)');t=t[:k]+'#endif\n'+t[k:]
# Ground whose cut-off is zero never has holes: without the test the card can skip what is hidden sooner.
cut(' // Stage 8 type-6 atlases encode','#if !defined(IDAS_IMPORTED_NO_HOLES)\n // Stage 8 type-6 atlases encode');cut(' }else clip(color.a-_ImportedCutoff);\n',' }else clip(color.a-_ImportedCutoff);\n#endif\n')
open('imported.gen.cginc','w',encoding='utf-8').write(t)
fxc=sorted(glob.glob('C:/Program Files (x86)/Windows Kits/10/bin/*/x64/fxc.exe'))[-1]
jobs=[]
# Leaner copies of the pixel stages: S only where something is (added tracks), D by day, E at night (not Midnight), N at night without a lit roadside lamp.
KINDS={'S':['/D','IDAS_DAY','/D','IDAS_SHAPE_ONLY'],'D':['/D','IDAS_DAY'],'E':['/D','IDAS_EVENING','/D','IDAS_SKIP_UNLIT'],'N':['/D','IDAS_EVENING','/D','IDAS_NO_LAMPS']}
for i,d in enumerate([[],['/D','IDAS_NATIVE_SOURCE_COURSE'],['/D','IDAS_NATIVE_SOURCE_NOCLIP']]):
    for e,p in (('vs','vs_5_0'),('gs','gs_5_0'),('ps','ps_5_0')):jobs.append((e+str(i),e,p,d))
    for k in 'DEN':jobs.append(('ps%d%s'%(i,k),'ps','ps_5_0',d+KINDS[k]))
for i,d in enumerate([[],['/D','IDAS_IMPORTED_VERTEX_FACES']]):
    jobs.append(('ivs%d'%i,'vs','vs_5_0',d));
    for k,q in enumerate([[],['/D','IDAS_IMPORTED_OPAQUE_PLAIN'],['/D','IDAS_IMPORTED_NO_HOLES']]):jobs+=[('ips%d%d'%(i,k)+w,'ps','ps_5_0',d+q+KINDS.get(w,[])) for w in ('','D','E','N','S')]
jobs+=[('igs','gs','gs_5_0',[]),('boxVS','boxVS','vs_5_0',[]),('boxPS','boxPS','ps_5_0',[]),('iwholeVS','wholeVS','vs_5_0',[]),('ikeptPS','keptPS','ps_5_0',[]),('siftCS','siftCS','cs_5_0',[]),('uiVS','vert','vs_5_0',[]),('uiPS','frag','ps_5_0',[])]
jobs+=[('depthPS','depthPS','ps_5_0',[]),('fillPS','fillPS','ps_5_0',[])]
ps=[(j,subprocess.Popen([fxc,'/nologo','/O3','/T',j[2],'/E',j[1],*j[3],'/Vn','bin_'+j[0],'/Fh',out+'/'+j[0]+'.h','sift.hlsl' if j[0]=='siftCS' else 'ui.hlsl' if j[0][:2]=='ui' else 'imported.hlsl' if j[0][0]=='i' or j[0][:3]=='box' else 'scene.hlsl'],stdout=subprocess.PIPE,stderr=subprocess.STDOUT)) for j in jobs]
bad=0
for j,p in ps:
    o=p.communicate()[0].decode(errors='replace')
    if p.returncode:bad=1;print(j[0],o[:1500])
open(out+'/shaders.h','w').write(''.join('#include "%s.h"\n'%j[0] for j in jobs))
sys.exit(bad)
