using System;
using System.IO;
using System.IO.Compression;
using System.Runtime.InteropServices;
using System.Text;
using UnityEngine;
using UnityEngine.Rendering;
using Object = UnityEngine.Object;

// The authenticated player directory supplies both names for this race.
// Neither the save nor the other player's network packets grant effects.
internal sealed class Idas3ShowcaseEffects : IDisposable
{
    [DllImport("Idas3Unity", CallingConvention=CallingConvention.Cdecl)]
    static extern int Idas3SceneSetShowcaseOverride(int mask,int sound);
    [DllImport("Idas3Unity",CallingConvention=CallingConvention.Cdecl)]
    static extern int Idas3SceneGetPreRaceStatus(ref Idas3PreRaceSmoke.PreRaceStatus state);
    [DllImport("Idas3Unity", CallingConvention=CallingConvention.Cdecl)]
    static extern int Idas3SceneGetShowcasePose(int side,out Idas3Stage8Aura.BodyPose pose, int count);

    readonly Idas3Stage8Aura[] effects=new Idas3Stage8Aura[2];
    int mask;
    bool showing;
    void Register()
    {
        mask=(effects[0]!=null?1:0)|(effects[1]!=null?2:0);
        int sound=effects[0]?.Voice!=null || effects[1]?.Voice!=null ? 1 : 0;
        if(Idas3SceneSetShowcaseOverride(mask,sound)!=1) Dispose();
    }

    internal void Assign(string local,string opponent)
    {
        Dispose();
        for(int side=0;side<2;side++) {
            int id=Array.IndexOf(Idas3Stage8Aura.Names,side==0 ? local : opponent);
            if(id<0)continue;
            var effect=new Idas3Stage8Aura();
            try {
                effect.Load(id);
                effects[side]=effect;
            } catch(Exception e) {
                effect.Dispose();
                Debug.LogWarning("Optional showcase unavailable: "+e.Message);
            }
        }
        // Native clears both overrides before invoking this callback.
        if(effects[0]!=null || effects[1]!=null)Register();
    }

    internal void Update(Idas3SceneRenderer scene,uint flags)
    {
        if(mask==0)return;
        if((flags&(128|1|2048))!=128) {
            Dispose();
            return;
        }
        if((flags&(256|1024))!=0)return;
        if(ending) {
            bool active=false;
            foreach(var effect in effects) if(effect?.Voice!=null)active|=effect.Voice.Tail();
            if(!active)Dispose();
            return;
        }
        var intro=new Idas3PreRaceSmoke.PreRaceStatus { size=104 };
        if(Idas3SceneGetPreRaceStatus(ref intro)!=1 || intro.version!=1)return;
        if(intro.phase>=1 && intro.phase<=3) {
            int tick=Mathf.Min((int)intro.presentationFrame+(intro.phase==2 ? 120:0),239);
            for(int side=0;side<2;side++) {
                var effect=effects[side];
                if(effect==null)continue;
                if(Idas3SceneGetShowcasePose(side,out var pose,6)!=1 ||
                   !effect.Show(tick,pose,scene.MainCamera)) {
                    effect.Dispose();
                    effects[side]=null;
                    Register();
                    continue;
                }
                // The remote cue is staggered by 20 steps in linked battles.
                effect.Voice?.Advance(tick-side*20);
                if(!showing && Idas3SceneGame.SilentTestOutput)
                    Debug.Log("Showcase side="+side+" effect="+effect.Name+" position="+new Vector3(pose.x,pose.y,pose.z));
            }
            showing=true;
        } else if(showing && intro.phase>=4) {
            foreach(var effect in effects)effect?.Hide();
            showing=false;
            ending=true;
        }
    }

    bool ending;
    public void Dispose()
    {
        for(int side=0;side<2;side++) {
            effects[side]?.Dispose();
            effects[side]=null;
        }
        if(mask!=0)Idas3SceneSetShowcaseOverride(0,0);
        mask=0;
        showing=ending=false;
    }
}

internal sealed class Idas3Stage8Aura : IDisposable
{
    internal static readonly string[] Names = {
        "Normal","Lightning","Explosion","Tornado","Evil","King",
        "Wing-A","Wing-B","Wing-C","Wing-D","Wing-E","Wing-T"
    };
    const int FrameCount = 240, MaxFile = 10*1024*1024, MaxRaw = 24*1024*1024;
    readonly string folder=Path.Combine(Application.streamingAssetsPath,"Effects");
    int loaded;
    internal string Name => Names[loaded];
    Idas3Stage8AuraSound voice;
    internal Idas3Stage8AuraSound Voice => voice;
    // S8A2 keeps each particle pivot and its four local corners. The 3D
    // lightning, feathers and wind ribbons remain in the car's frame.
    struct Particle {
        internal int first;
        internal Vector3 center, previousOffset;
        internal float sampledAngle;
    }
    sealed class Sample {
        internal Particle[] particles;
        internal Vector3[] points;
        internal Vector2[] uv;
        internal Color32[] colors;
        internal int[][] triangles;
    }
    Sample[] samples;
    Vector3[] world;
    Texture2D[] textures;
    Material[] materials;
    Mesh mesh;
    MeshRenderer surface;
    GameObject owner;

    [StructLayout(LayoutKind.Sequential)]
    internal struct BodyPose {
        public float x,y,z,yaw,pitch,roll;
    }
    static void Require(bool valid)
    {
        if (!valid) throw new InvalidDataException("Invalid Stage 8 aura data.");
    }

    static BinaryReader Open(string path)
    {
        using var file = File.OpenRead(path);
        Require(file.Length>0 && file.Length<=MaxFile);
        using var zip = new GZipStream(file,CompressionMode.Decompress);
        var buffer = new byte[65536];
        var payload = new MemoryStream();
        int count;
        while ((count=zip.Read(buffer,0,buffer.Length))>0) {
            Require(payload.Length+count<=MaxRaw);
            payload.Write(buffer,0,count);
        }
        payload.Position=0;
        return new BinaryReader(payload);
    }

    Texture2D LoadTexture(string name, bool playerEffect)
    {
        Require(name.Length>0 && name.Length<=80);
        foreach (var c in name) Require(c=='_' || (c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9'));
        var info = new FileInfo(Path.Combine(folder,"Textures",name+".png"));
        Require(info.Length>=33 && info.Length<=2*1024*1024);
        var png=File.ReadAllBytes(info.FullName);
        Require(png[0]==137 && png[1]==80 && png[2]==78 && png[3]==71);
        for (int i=16;i<=20;i+=4) Require(png[i]==0 && png[i+1]==0 && png[i+2]*256+png[i+3]<=2048);
        // Stage 8's cloud textures have clamped edges. Repeating the
        // transparent sprite sheets pulls neighboring pixels into the border.
        bool tile=playerEffect && (name=="effect_thunder_base_n_D7" || name=="effect_wind_n_D7" ||
            name=="effect_wind_09_n_D7" || name=="effect_feather_2_n_D7" || name=="effect_aura_3_n_D6" ||
            name=="effect_thunder_3_n_D6" || name=="effect_spher_n_D6");
        bool mip=tile || (playerEffect && (name=="eff_smoke_FuzzyCloud_m" ||
            name.StartsWith("SplashCloud_",StringComparison.Ordinal)));
        var tex=new Texture2D(2,2,TextureFormat.RGBA32,mip);
        try {
            Require(tex.LoadImage(png,true));
            tex.filterMode=mip ? FilterMode.Trilinear : FilterMode.Bilinear;
            tex.wrapMode=!playerEffect || tile ? TextureWrapMode.Repeat : TextureWrapMode.Clamp;
            return tex;
        } catch { Object.Destroy(tex); throw; }
    }

    void ReadMaterials(BinaryReader r, int count, bool playerEffect)
    {
        var shader = Resources.Load<Shader>("Idas3SceneDirect");
        Require(shader!=null && shader.isSupported);
        materials=new Material[count];textures=new Texture2D[count];
        for (int i=0;i<count;i++) {
            int blend=r.ReadByte(),sprite=r.ReadByte(),length=r.ReadByte();
            Require((blend==1 || blend==10) && sprite<=1 && length>0 && length<=80);
            string name=Encoding.ASCII.GetString(r.ReadBytes(length));
            var m=materials[i]=new Material(shader){name="Stage8Aura "+name,renderQueue=4800+i};
            // Evil draws feathers both before and after its streak layer.
            // Retain both queue slots, sharing the texture.
            int prior=0;
            while(prior<i && materials[prior].name!=m.name)prior++;
            m.mainTexture=prior<i?materials[prior].mainTexture:
                name=="white"?Texture2D.whiteTexture:(textures[i]=LoadTexture(name,playerEffect));
            m.SetInteger("pcw",(2<<24)|8|2);
            m.SetInteger("tsp",(1<<20)|(2<<22)|(3<<6));
            m.SetInteger("gmp",512);
            m.SetInteger("original",1);
            m.SetInteger("emissive",1);
            m.SetInteger("viewMask",1);
            m.SetInt("_SrcBlend",(int)BlendMode.SrcAlpha);
            m.SetInt("_DstBlend",blend);
            m.SetInt("_SrcBlendAlpha",0);
            m.SetInt("_DstBlendAlpha",1);
            m.SetInt("_ZWrite",0);
            m.SetInt("_ZTest",(int)CompareFunction.LessEqual);
        }
    }

    static float Coordinate(BinaryReader r)
    {
        float x=r.ReadSingle();
        Require(x>=-32 && x<=32);
        return x;
    }

    static Sample ReadFrame(BinaryReader r,int count,bool liveParticles)
    {
        int n=r.ReadUInt16(),indices=r.ReadUInt16(),groups=r.ReadUInt16();
        Require(n<=4096 && indices<=32768 && groups<=128 && (n==0)==(indices==0));
        int quads=liveParticles?r.ReadUInt16():0;
        Require(quads<=n/4);
        var sizes=new int[count];
        var mat=new int[groups];var num=new int[groups];int total=0;
        for (int g=0;g<groups;g++) {
            mat[g]=r.ReadUInt16();num[g]=r.ReadUInt16();
            Require(mat[g]<count && num[g]>0 && num[g]%3==0);
            sizes[mat[g]]+=num[g];total+=num[g];
        }
        Require(total==indices);
        var f=new Sample{points=new Vector3[n],uv=new Vector2[n],colors=new Color32[n],triangles=new int[count][]};
        for (int v=0;v<n;v++) {
            f.points[v]=new Vector3(-Coordinate(r),Coordinate(r),Coordinate(r));
            f.uv[v]=new Vector2(Coordinate(r),Coordinate(r));
            f.colors[v]=new Color32(r.ReadByte(),r.ReadByte(),r.ReadByte(),r.ReadByte());
        }
        for (int i=0;i<count;i++) { f.triangles[i]=new int[sizes[i]];sizes[i]=0; }
        for (int g=0;g<groups;g++) {
            int m=mat[g];
            for (int j=0;j<num[g];j++) {
                int v=r.ReadUInt16();Require(v<n);f.triangles[m][sizes[m]++]=v;
            }
        }
        f.particles=new Particle[quads];
        int end=0;
        for(int q=0;q<quads;q++) {
            int start=r.ReadUInt16();
            Require(start>=end && start+4<=n);
            end=start+4;
            f.particles[q]=new Particle {
                first=start,
                center=new Vector3(-Coordinate(r),Coordinate(r),Coordinate(r)),
                previousOffset=new Vector3(-Coordinate(r),Coordinate(r),Coordinate(r)),
                sampledAngle=Coordinate(r)
            };
        }
        return f;
    }

    internal void Load(int id)
    {
        Dispose();
        using var r=Open(Path.Combine(folder,Names[id]+".s8a"));
        uint format=r.ReadUInt32();
        bool liveParticles=format==0x32413853;
        Require(format==0x31413853 || (liveParticles && id<6));
        int count=r.ReadUInt16();
        Require(count>=1 && count<=8 && r.ReadUInt16()==FrameCount);
        ReadMaterials(r,count,id<6);
        samples=new Sample[FrameCount];
        int max=0;
        for (int i=0;i<FrameCount;i++) {
            samples[i]=ReadFrame(r,count,liveParticles);
            max=Math.Max(max,samples[i].points.Length);
        }
        Require(max>0 && r.BaseStream.Position==r.BaseStream.Length);
        world=new Vector3[max];
        owner=new GameObject("Stage8Aura "+Names[id]){layer=26,hideFlags=HideFlags.DontSave};
        mesh=new Mesh{name="Stage8Aura local"};mesh.MarkDynamic();
        owner.AddComponent<MeshFilter>().sharedMesh=mesh;
        surface=owner.AddComponent<MeshRenderer>();
        surface.shadowCastingMode=ShadowCastingMode.Off;surface.receiveShadows=false;
        surface.lightProbeUsage=LightProbeUsage.Off;surface.reflectionProbeUsage=ReflectionProbeUsage.Off;
        surface.sharedMaterials=materials;
        surface.enabled=false;
        loaded=id;
        try { voice=new Idas3Stage8AuraSound(owner,folder,id); }
        catch(Exception e) { Debug.LogWarning("Showcase sound unavailable: "+e.Message); }
    }

    void Place(Sample f, Vector3 anchor, Quaternion rotation, Transform camera)
    {
        Vector3 eye=camera.position, up=camera.up, screenRight=camera.right, view=camera.forward;
        int next=0;
        foreach(var particle in f.particles) {
            for(;next<particle.first;next++) world[next]=anchor+rotation*f.points[next];
            Vector3 center=anchor+rotation*particle.center;
            Vector3 ray=eye-center;
            Vector3 toward=ray.sqrMagnitude>1e-8f?ray.normalized:-view;
            // Car-local X was reflected when loading the pack.
            Vector3 right=Vector3.Cross(toward,up);
            right=right.sqrMagnitude>1e-8f ? right.normalized : screenRight;
            Vector3 vertical=up;
            if (particle.previousOffset.sqrMagnitude>0) {
                // Mode 4 aligns fire and streaks with their motion in the
                // current camera. Project the displacement without subtracting
                // two almost identical screen coordinates at large world positions.
                Vector3 delta=rotation*particle.previousOffset;
                Vector3 motion=delta*Vector3.Dot(ray,view)-ray*Vector3.Dot(delta,view);
                float dx=Vector3.Dot(motion,screenRight),dy=Vector3.Dot(motion,up);
                if (dx*dx+dy*dy>1e-12f) {
                    float angle=Mathf.Atan2(-dx,dy)-particle.sampledAngle;
                    float c=Mathf.Cos(angle),s=Mathf.Sin(angle);
                    vertical=up*c-right*s;
                    right=right*c+up*s;
                }
            }
            for(int end=particle.first+4;next<end;next++) {
                Vector3 v=f.points[next];
                world[next]=center+right*v.x+vertical*v.y+toward*v.z;
            }
        }
        for(;next<f.points.Length;next++) world[next]=anchor+rotation*f.points[next];
    }

    internal bool Show(int tick,BodyPose car,Camera camera)
    {
        try {
            int id=loaded;
            var f=samples[tick];
            // The wing emitter is briefly drawn while it warms its particle pool.
            // Ignore that one isolated pre-roll image before the real opening.
            int n=id>=6 && tick<2 ? 0 : f.points.Length;
            surface.enabled=n!=0;
            if(n==0) return true;
            // All vertices already include Stage 8's car attachment and animated scale.
            var anchor=new Vector3(car.x,car.y,car.z);
            // The native car draws roll, pitch, then yaw. Unity Euler uses the same Z-X-Y order.
            var rotation=Quaternion.Euler(new Vector3(car.pitch,car.yaw,car.roll)*Mathf.Rad2Deg);
            Place(f,anchor,rotation,camera.transform);
            mesh.Clear(false);
            mesh.SetVertices(world,0,n);
            mesh.SetUVs(0,f.uv);
            mesh.SetColors(f.colors);
            mesh.subMeshCount=materials.Length;
            for(int i=0;i<materials.Length;i++) mesh.SetTriangles(f.triangles[i],i,false);
            mesh.bounds=new Bounds(anchor,Vector3.one*40);
            return true;
        } catch(Exception e) {
            Debug.LogWarning("Stage8Aura unavailable: "+e.Message);
            Dispose();
            return false;
        }
    }
    internal void Hide() { if(surface)surface.enabled=false; }
    public void Dispose()
    {
        voice?.Dispose();voice=null;
        Hide();
        if(owner)Object.Destroy(owner);
        if(mesh)Object.Destroy(mesh);
        if(materials!=null)foreach(var m in materials)if(m)Object.Destroy(m);
        if(textures!=null)foreach(var t in textures)if(t)Object.Destroy(t);
        owner=null;surface=null;mesh=null;materials=null;textures=null;samples=null;world=null;loaded=-1;
    }
}
