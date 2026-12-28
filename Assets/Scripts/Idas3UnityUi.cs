using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using UnityEngine;
using UnityEngine.Rendering;

// Original sprite triangles and per-glyph host labels, drawn by Unity. No native
// framebuffer or render texture is imported by this component.
public sealed class Idas3UnityUi : MonoBehaviour
{
    [StructLayout(LayoutKind.Sequential, Pack = 8)] struct Frame {
        public uint size, width, height, drawCount, vertexCount, textureCount, unresolvedSurfaces, reserved;
        public ulong revision;
    }
    [StructLayout(LayoutKind.Sequential, Pack = 8)] struct Draw {
        public uint first, count, texture, tsp, pcw, flags;
        public float opacity; public uint reserved;
        public Vector4 clip;
    }
    [StructLayout(LayoutKind.Sequential, Pack = 8)] struct Vertex {
        public float x, y, u, v; public uint argb, offsetArgb;
    }
    [StructLayout(LayoutKind.Sequential)] struct MeshVertex {
        public Vector3 position; public Color32 color; public Vector2 uv; public Vector4 offset;
    }
    static readonly VertexAttributeDescriptor[] MeshLayout = {
        new VertexAttributeDescriptor(VertexAttribute.Position, VertexAttributeFormat.Float32, 3),
        new VertexAttributeDescriptor(VertexAttribute.Color, VertexAttributeFormat.UNorm8, 4),
        new VertexAttributeDescriptor(VertexAttribute.TexCoord0, VertexAttributeFormat.Float32, 2),
        new VertexAttributeDescriptor(VertexAttribute.TexCoord1, VertexAttributeFormat.Float32, 4)
    };
    const MeshUpdateFlags UploadFlags = MeshUpdateFlags.DontRecalculateBounds | MeshUpdateFlags.DontValidateIndices;
    [StructLayout(LayoutKind.Sequential, Pack = 8)] struct TextureInfo { public uint size, width, height, bytes; }
    [DllImport("Idas3Unity", CallingConvention = CallingConvention.Cdecl)] static extern int Idas3UiGetFrame(ref Frame frame);
    [DllImport("Idas3Unity", CallingConvention = CallingConvention.Cdecl)] static extern int Idas3UiCopyDraws([Out] Draw[] draws, int capacity);
    [DllImport("Idas3Unity", CallingConvention = CallingConvention.Cdecl)] static extern int Idas3UiCopyVertices([Out] Vertex[] vertices, int capacity);
    [DllImport("Idas3Unity", CallingConvention = CallingConvention.Cdecl)] static extern int Idas3UiGetTextureInfo(uint id, ref TextureInfo info);
    [DllImport("Idas3Unity", CallingConvention = CallingConvention.Cdecl)] static extern int Idas3UiCopyTextureRGBA(uint id, [Out] byte[] rgba, int capacity);

    [DllImport("Idas3Unity", EntryPoint="Idas3UiCopyDraws", CallingConvention=CallingConvention.Cdecl)]
    static extern unsafe int CopyDrawsDirect(Draw* data,int capacity);
    [DllImport("Idas3Unity", EntryPoint="Idas3UiCopyVertices", CallingConvention=CallingConvention.Cdecl)]
    static extern unsafe int CopyVerticesDirect(Vertex* data,int capacity);
    internal bool UiTransferBaseline { get; set; }
    unsafe bool CopyFrameData(Frame frame)
    {
        if(UiTransferBaseline)
            return Idas3UiCopyDraws(draws,draws.Length)==(int)frame.drawCount &&
                Idas3UiCopyVertices(vertices,vertices.Length)==(int)frame.vertexCount;
        // Native writes are synchronous and retain no address after return.
        // Pin the actual managed capacity, with the same native bounds checks.
        fixed(Draw* drawData=draws)
        fixed(Vertex* vertexData=vertices)
            return CopyDrawsDirect(drawData,draws.Length)==(int)frame.drawCount &&
                CopyVerticesDirect(vertexData,vertices.Length)==(int)frame.vertexCount;
    }
    [DllImport("Idas3Draw", CallingConvention=CallingConvention.Cdecl)]
    static extern unsafe void UiConvert(Vertex* from,Vertex* keep,MeshVertex* to,int count,int move,float scale,float x,float y,float* bounds);
    // Idas3Draw.dll draws the sprites from the same corners with the same shader; Unity's mesh rests meanwhile.
    [StructLayout(LayoutKind.Sequential)] struct QuickPiece { public IntPtr texture; public uint first,count,tsp,pcw,flags; public float opacity; public Vector4 clip,tint; }
    [DllImport("Idas3Draw", CallingConvention=CallingConvention.Cdecl)]
    static extern unsafe int UiSubmit(MeshVertex* corners,int from,int to,int total,QuickPiece* pieces,int count,float width,float height);
    [DllImport("Idas3Draw", CallingConvention=CallingConvention.Cdecl)] static extern unsafe int UiGather(Draw* draws,int count,uint corners,uint textures,int withoutMeter);
    [DllImport("Idas3Draw", CallingConvention=CallingConvention.Cdecl)] static extern unsafe int UiPieces(QuickPiece* pieces,int capacity);
    [DllImport("Idas3Draw", CallingConvention=CallingConvention.Cdecl)] static extern void UiClose();
    CommandBuffer restingMirror;
    QuickPiece[] quickPieces=new QuickPiece[128]; // Never empty: a null address means "as before".
    readonly List<IntPtr> texturePointers=new List<IntPtr>();
    bool quickUi,quickRefused,mirrorWasResting;int quickWay=-1,restingWay=-1;
    // The part of the vertex buffer that differs from the last picture.
    int changedFrom,changedTo;
    struct UiChunk {
        public int first,count,key;
        public float scale,x,y;
        public Rect bounds;
        public bool valid;
    }
    readonly List<UiChunk> geometryChunks=new List<UiChunk>();
    Vertex[] priorGeometry=Array.Empty<Vertex>();
    internal bool UiGeometryBaseline { get; set; }
    internal int ReusedUiVertices { get; private set; }
    internal int ConvertedUiVertices { get; private set; }
    internal int UiGeometryChunks { get; private set; }
    static int GeometryGroup(in Draw d)=>(d.flags&8)!=0?16+(int)((d.flags>>8)&15):-1;
    Vector2 nativeMeterOffset;
    internal Vector2 DisplayedMeterOffset=>ArcadeMeterVisible?arcadeHud.DisplayedOffset:nativeMeterOffset;
    Vector2 NativeMeterOffset(Frame frame,Idas3GameOptions.Values layout)
    {
        if(layout==null)return Vector2.zero;
        var saved=layout.HudOffset(2);
        if(saved==Vector2.zero)return saved;
        // Native instruments consist of many separate draws. Measure the
        // complete group before transforming it so the needle, face, digits
        // and clip rectangles receive exactly the same translation.
        float left=float.PositiveInfinity,top=float.PositiveInfinity;
        float right=float.NegativeInfinity,bottom=float.NegativeInfinity;
        for(int i=0;i<frame.drawCount;i++){
            var d=draws[i];
            if(GeometryGroup(d)!=18)continue;
            if((ulong)d.first+d.count>frame.vertexCount)throw new InvalidOperationException("Invalid instrument vertex range");
            for(int k=(int)d.first;k<d.first+d.count;++k){
                float x=vertices[k].x,y=vertices[k].y;
                if(x<left)left=x;if(x>right)right=x;
                if(y<top)top=y;if(y>bottom)bottom=y;
            }
        }
        if(right<=left||bottom<=top)return saved;
        float scale=layout.HudGroupScale(2);
        var pivot=HudPivot(2,frame.width,frame.height);
        var anchor=new Rect(pivot.x+(left-pivot.x)*scale,pivot.y+(top-pivot.y)*scale,
            (right-left)*scale,(bottom-top)*scale);
        return Idas3ArcadeHud.FitMeterOffset(anchor,frame.width,frame.height,saved,false);
    }
    Vector2 DrawOffset(Idas3GameOptions.Values layout,int group)=>
        group==2?nativeMeterOffset:layout?.HudOffset(group)??Vector2.zero;
    unsafe bool PrepareCachedUiGeometry(Frame frame,Idas3GameOptions.Values layout,bool reset)
    {
        ReusedUiVertices=ConvertedUiVertices=UiGeometryChunks=0;
        // The native capture appends independent contiguous draw ranges. Keep
        // the general path if a future source publishes overlap or a gap.
        ulong extent=0;
        fixed(Draw* list=draws)for(int i=0;i<frame.drawCount;i++){
            ref Draw d=ref list[i];
            if(d.first!=extent||(ulong)d.first+d.count>frame.vertexCount){geometryChunks.Clear();return false;}
            extent+=d.count;
        }
        if(extent!=frame.vertexCount){geometryChunks.Clear();return false;}
        if(reset||priorGeometry.Length<vertices.Length){
            priorGeometry=new Vertex[vertices.Length];geometryChunks.Clear();
        }
        HudVertexCount=0;Array.Clear(hudVisible,0,hudVisible.Length);changedFrom=int.MaxValue;changedTo=0;bool quick=Idas3ImportedDraw.Available;
        fixed(Vertex* current=vertices)
        fixed(Vertex* previous=priorGeometry)
        fixed(MeshVertex* output=meshVertices)
        for(int at=0;at<frame.drawCount;){
            int key=GeometryGroup(in draws[at]),start=(int)draws[at].first,end=at;
            int count=0;
            while(end<frame.drawCount&&GeometryGroup(in draws[end])==key){count+=(int)draws[end].count;end++;}
            bool hud=key>=16;int group=hud?key-16:0;
            float scale=hud?(layout?.HudGroupScale(group)??1f):1f;
            var pivot=hud?HudPivot(group,frame.width,frame.height):Vector2.zero;
            var offset=hud?DrawOffset(layout,group):Vector2.zero;
            float x=pivot.x*(1-scale)+offset.x*frame.width,y=pivot.y*(1-scale)+offset.y*frame.height;
            UiChunk chunk=UiGeometryChunks<geometryChunks.Count?geometryChunks[UiGeometryChunks]:default;
            bool reuse=chunk.valid&&chunk.first==start&&chunk.count==count&&chunk.key==key&&
                chunk.scale==scale&&chunk.x==x&&chunk.y==y&&
                Unity.Collections.LowLevel.Unsafe.UnsafeUtility.MemCmp(current+start,previous+start,(long)count*sizeof(Vertex))==0;
            if(reuse)ReusedUiVertices+=count;
            else{
                float minX=float.PositiveInfinity,minY=float.PositiveInfinity,maxX=float.NegativeInfinity,maxY=float.NegativeInfinity;
                // Write directly into the upload buffer. Scrolling minimaps on
                // imported tracks can change thousands of vertices every frame.
                if(quick){
                    var bounds=stackalloc float[4];
                    UiConvert(current+start,previous+start,output+start,count,hud?1:0,scale,x,y,bounds);
                    minX=bounds[0];minY=bounds[1];maxX=bounds[2];maxY=bounds[3];
                }else for(int k=start;k<start+count;k++){
                    var v=current+k;
                    var dst=output+k;
                    float px=v->x,py=v->y;
                    if(hud){
                        px=px*scale+x;py=py*scale+y;
                        if(px<minX)minX=px;if(py<minY)minY=py;
                        if(px>maxX)maxX=px;if(py>maxY)maxY=py;
                    }
                    dst->position.x=px;dst->position.y=py;dst->position.z=0;
                    dst->uv.x=v->u;dst->uv.y=v->v;
                    dst->color=Color(v->argb);
                    dst->offset=v->offsetArgb==0?default:Offset(v->offsetArgb);
                }
                if(count>0){changedFrom=Math.Min(changedFrom,start);changedTo=Math.Max(changedTo,start+count);}
                if(!quick)Unity.Collections.LowLevel.Unsafe.UnsafeUtility.MemCpy(previous+start,current+start,(long)count*sizeof(Vertex));
                chunk=new UiChunk{first=start,count=count,key=key,scale=scale,x=x,y=y,
                    bounds=hud&&count>0?Rect.MinMaxRect(minX,minY,maxX,maxY):default,valid=true};
                ConvertedUiVertices+=count;
            }
            if(UiGeometryChunks<geometryChunks.Count)geometryChunks[UiGeometryChunks]=chunk;else geometryChunks.Add(chunk);
            UiGeometryChunks++;
            if(hud){
                HudVertexCount+=count;
                if(group<hudBounds.Length&&count>0){
                    var bounds=chunk.bounds;
                    if(hudVisible[group]){var old=hudBounds[group];bounds=Rect.MinMaxRect(Mathf.Min(old.xMin,bounds.xMin),Mathf.Min(old.yMin,bounds.yMin),Mathf.Max(old.xMax,bounds.xMax),Mathf.Max(old.yMax,bounds.yMax));}
                    hudBounds[group]=bounds;hudVisible[group]=true;
                }
                // Clip bounds still follow every current draw, including fades
                // and changed masks. They are not inferred from vertex equality.
                for(int i=at;i<end;i++){
                    ref Draw d=ref draws[i];d.clip.x=d.clip.x*scale+x;d.clip.y=d.clip.y*scale+y;d.clip.z=d.clip.z*scale+x;d.clip.w=d.clip.w*scale+y;
                }
            }
            at=end;
        }
        if(geometryChunks.Count>UiGeometryChunks)geometryChunks.RemoveRange(UiGeometryChunks,geometryChunks.Count-UiGeometryChunks);
        return true;
    }

    Camera source, backgroundCamera, foregroundCamera;
    internal bool CameraStackBaseline { get; set; }
    bool backgroundRequired = true, foregroundRequired = true;
    internal bool RequiresCamera(Camera camera) => camera == backgroundCamera ? backgroundRequired :
        camera != foregroundCamera || foregroundRequired;
    CommandBuffer background, foreground, extras;
    Shader shader;
    Mesh mesh, fadeMesh;
    Material fadeMaterial;
    UnityEngine.Color[] raceColors;
    Draw[] draws = Array.Empty<Draw>(); Vertex[] vertices = Array.Empty<Vertex>();
    MeshVertex[] meshVertices = Array.Empty<MeshVertex>();
    int[] sequentialIndices = Array.Empty<int>();
    SubMeshDescriptor[] submeshes = Array.Empty<SubMeshDescriptor>();
    bool packedMesh;
    readonly List<Vector3> positions = new List<Vector3>();
    readonly List<Vector2> uv = new List<Vector2>();
    readonly List<Color32> colors = new List<Color32>();
    readonly List<Vector4> offsets = new List<Vector4>();
    readonly List<Texture2D> textures = new List<Texture2D>();
    readonly Dictionary<ulong, Material> materials = new Dictionary<ulong, Material>();
    readonly List<int[]> indexBuffers = new List<int[]>();
    readonly List<Draw> reusableBatches = new List<Draw>();
    readonly List<Draw> submittedBatches = new List<Draw>();
    readonly List<MaterialPropertyBlock> drawProperties = new List<MaterialPropertyBlock>();
    uint submittedWidth, submittedHeight;
    internal bool SubmissionCacheBaseline { get; set; }
    public int IndexUploadCount { get; private set; }
    public int CommandRebuildCount { get; private set; }
    MaterialPropertyBlock fadeProperties;
    Idas3SceneRenderer sceneRenderer;
    Idas3ArcadeHud arcadeHud;
    readonly Idas3MeterPresentationClock meterClock=new Idas3MeterPresentationClock();
    bool meterWasPreview;
    Idas3OrnamentRenderer ornament;
    public bool OrnamentVisible {get;private set;}
    internal Idas3OrnamentRenderer OrnamentRenderer=>ornament;
    internal bool ArcadePreview {get;set;}
    internal bool ArcadePreviewThirdPerson {get;set;}
    internal bool ArcadeMeterVisible {get;private set;}
    internal float ArcadeDriftLampOpacity=>ArcadeMeterVisible?arcadeHud.DriftLampOpacity:0;
    bool performanceBaseline;
    uint lastUnresolved;
    public int DrawCount { get; private set; }
    internal int HudVertexCount { get; private set; }
    public Idas3GameOptions.Values HudOptionsOverride { get; set; }
    readonly Rect[] hudBounds=new Rect[Idas3GameOptions.Values.HudLayoutGroupCount];readonly bool[] hudVisible=new bool[Idas3GameOptions.Values.HudLayoutGroupCount];
    internal bool HudBounds(int group,out Rect bounds){bounds=hudBounds[group];return hudVisible[group];}
    public uint UnresolvedSurfaces { get; private set; }
    public int SourceTextureCount => textures.Count;
    static Color32 Color(uint argb) => new Color32((byte)(argb >> 16), (byte)(argb >> 8), (byte)argb, (byte)(argb >> 24));
    static Vector4 Offset(uint a) => new Vector4(((a >> 16) & 255) / 255f, ((a >> 8) & 255) / 255f, (a & 255) / 255f, (a >> 24) / 255f);

    public void Initialize(Camera camera)
    {
        if (source != null) return;
        source = camera ? camera : throw new ArgumentNullException(nameof(camera));
        // Unity native objects cannot be constructed in MonoBehaviour field
        // initializers during editor deserialization/component creation.
        raceColors = Idas3RaceHudColors.Load(System.IO.Path.Combine(Application.dataPath, "..", "Mods", "HUD", "Race Colors.json"));
        fadeProperties = new MaterialPropertyBlock();
        performanceBaseline = Array.IndexOf(Environment.GetCommandLineArgs(), "-idas3-scene-perf-baseline") >= 0;
        SubmissionCacheBaseline = Array.IndexOf(Environment.GetCommandLineArgs(), "-idas3-ui-submission-baseline") >= 0;
        CameraStackBaseline = Array.IndexOf(Environment.GetCommandLineArgs(), "-idas3-camera-stack-baseline") >= 0;
        UiTransferBaseline=Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ui-transfer-baseline")>=0;
        UiGeometryBaseline=Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ui-geometry-baseline")>=0;
        sceneRenderer = GetComponent<Idas3SceneRenderer>();
        if (Marshal.SizeOf<Frame>() != 40 || Marshal.SizeOf<Draw>() != 48 || Marshal.SizeOf<Vertex>() != 24)
            throw new InvalidOperationException("Native UI ABI size mismatch");
        shader = Shader.Find("Idas3/Original UI");
        if (!shader) throw new InvalidOperationException("Original UI shader was not included in this build");
        backgroundCamera = CreateCamera("Original UI background", -1);
        foregroundCamera = CreateCamera("Original UI foreground", 2);
        background = new CommandBuffer { name = "Original animated UI background" };
        foreground = new CommandBuffer { name = "Original animated UI foreground" };
        extras = new CommandBuffer { name = "Custom instruments and original fade" };
        restingMirror = new CommandBuffer { name = "Last rear-view mirror" };
        backgroundCamera.AddCommandBuffer(CameraEvent.BeforeForwardOpaque, background);
        foregroundCamera.AddCommandBuffer(CameraEvent.BeforeForwardOpaque, restingMirror);
        foregroundCamera.AddCommandBuffer(CameraEvent.BeforeForwardOpaque, foreground);
        foregroundCamera.AddCommandBuffer(CameraEvent.BeforeForwardOpaque, extras);
        mesh = new Mesh { name = "Original menu and HUD elements", indexFormat = IndexFormat.UInt32 };
        mesh.MarkDynamic();
        fadeMesh = new Mesh { name = "Original owner full-screen fade" };
        fadeMesh.vertices = new[] { new Vector3(0,0,0), new Vector3(1,0,0), new Vector3(0,1,0), new Vector3(1,1,0) };
        fadeMesh.triangles = new[] { 0,1,2,2,1,3 };
        fadeMesh.colors32 = new[] { new Color32(255,255,255,255), new Color32(255,255,255,255), new Color32(255,255,255,255), new Color32(255,255,255,255) };
        fadeMaterial = new Material(shader) { name = "Original owner fade", hideFlags = HideFlags.DontSave };
        fadeMaterial.SetInt("_SrcBlend", (int)BlendMode.SrcAlpha); fadeMaterial.SetInt("_DstBlend", (int)BlendMode.OneMinusSrcAlpha);
        fadeMaterial.SetInteger("_Tsp", 1 << 20); fadeMaterial.SetInteger("_Pcw", 0); fadeMaterial.SetInteger("_Original", 1);
    }
    Camera CreateCamera(string label, float depth)
    {
        var go = new GameObject(label) { hideFlags = HideFlags.DontSave };
        go.transform.SetParent(transform, false);
        var camera = go.AddComponent<Camera>();
        camera.clearFlags = CameraClearFlags.Nothing; camera.cullingMask = 0; camera.depth = source.depth+depth;
        camera.orthographic = true; camera.allowHDR = false; camera.allowMSAA = false;
        return camera;
    }
    static BlendMode Blend(uint factor, bool sourceFactor)
    {
        switch (factor) {
            case 0: return BlendMode.Zero; case 1: return BlendMode.One;
            case 2: return sourceFactor ? BlendMode.DstColor : BlendMode.SrcColor;
            case 3: return sourceFactor ? BlendMode.OneMinusDstColor : BlendMode.OneMinusSrcColor;
            case 4: return BlendMode.SrcAlpha; case 5: return BlendMode.OneMinusSrcAlpha;
            case 6: return BlendMode.DstAlpha; default: return BlendMode.OneMinusDstAlpha;
        }
    }
    Material GetMaterial(Draw draw)
    {
        ulong key = draw.tsp | ((ulong)(draw.pcw & 12) << 32) | ((ulong)(draw.flags & 53) << 40);
        if (materials.TryGetValue(key, out var material)) return material;
        material = new Material(shader) { name = "Original UI material " + key.ToString("X"), hideFlags = HideFlags.DontSave };
        bool original = (draw.flags & 1) != 0;
        uint src = original ? draw.tsp >> 29 : 4, dst = original ? (draw.tsp >> 26) & 7 : 5;
        if ((draw.flags & 4) != 0) dst = 1;
        material.SetInteger("_Tsp", unchecked((int)draw.tsp)); material.SetInteger("_Pcw", (int)draw.pcw);
        material.SetInteger("_Original", original ? 1 : 0); material.SetInteger("_SourceIsOne", src == 1 ? 1 : 0);
        material.SetInteger("_SourceTextureFiltering", (draw.flags & 16) != 0 ? 1 : 0);
        material.SetInteger("_NavigationDistanceField", (draw.flags & 32) != 0 ? 1 : 0);
        material.SetInt("_SrcBlend", (int)Blend(src, true)); material.SetInt("_DstBlend", (int)Blend(dst, false));
        materials.Add(key, material); return material;
    }
    void LoadTextures(uint count)
    {
        while ((uint)textures.Count < count) {
            var info = new TextureInfo { size = 16 };
            uint id = (uint)textures.Count;
            if (Idas3UiGetTextureInfo(id, ref info) == 0 || info.width == 0 || info.height == 0 || info.width > 2048 || info.height > 2048 || info.bytes != info.width * info.height * 4)
                throw new InvalidOperationException("Invalid original UI source texture " + id);
            var rgba = new byte[info.bytes];
            if (Idas3UiCopyTextureRGBA(id, rgba, rgba.Length) != rgba.Length) throw new InvalidOperationException("UI texture transfer failed");
            var texture = new Texture2D((int)info.width, (int)info.height, TextureFormat.RGBA32, false, true) {
                name = "Original UI sprite " + id, filterMode = FilterMode.Point, wrapMode = TextureWrapMode.Clamp, hideFlags = HideFlags.DontSave
            };
            texture.LoadRawTextureData(rgba); texture.Apply(false, true); textures.Add(texture);
        }
    }
    static bool SameBatch(Draw a, Draw b) => a.first + a.count == b.first && a.texture == b.texture && a.tsp == b.tsp && a.pcw == b.pcw && a.flags == b.flags && a.opacity == b.opacity && a.clip == b.clip;
    static bool SameSubmission(Draw a, Draw b) => a.first == b.first && a.count == b.count && a.texture == b.texture &&
        a.tsp == b.tsp && a.pcw == b.pcw && a.flags == b.flags && a.opacity == b.opacity && a.clip.Equals(b.clip);
    public void ApplyFrame(bool liveOverlay=false)
    {
        if (source == null) return;
        bool visible=liveOverlay||sceneRenderer==null||sceneRenderer.ShowGameHud;
        if(!visible){
            backgroundRequired=foregroundRequired=false;
            if(backgroundCamera.enabled)backgroundCamera.enabled=false;
            if(foregroundCamera.enabled)foregroundCamera.enabled=false;
            return;
        }
        IndexUploadCount = CommandRebuildCount = 0;
        var frame = new Frame { size = 40 };
        if (Idas3UiGetFrame(ref frame) == 0) throw new InvalidOperationException("Native UI frame unavailable");
        if (frame.drawCount > 100000 || frame.vertexCount > 1000000 || frame.width == 0 || frame.height == 0) throw new InvalidOperationException("Invalid native UI frame bounds");
        if (draws.Length < frame.drawCount) draws = new Draw[Mathf.NextPowerOfTwo((int)frame.drawCount)];
        if (vertices.Length < frame.vertexCount) vertices = new Vertex[Mathf.NextPowerOfTwo((int)frame.vertexCount)];
        if (!CopyFrameData(frame)) throw new InvalidOperationException("UI frame transfer failed");
        LoadTextures(frame.textureCount);
        bool baselineSubmission = performanceBaseline || SubmissionCacheBaseline;
        IntPtr drawEvent=sceneRenderer?sceneRenderer.DrawEvent:IntPtr.Zero;int way=source.targetTexture!=null?32:0;
        bool quickWanted=!quickRefused&&!baselineSubmission&&!UiGeometryBaseline&&drawEvent!=IntPtr.Zero&&SystemInfo.renderingThreadingMode==RenderingThreadingMode.Direct;
        // Whoever takes over starts from everything, not from what changed.
        bool changedHands=quickWanted!=quickUi;quickUi=quickWanted;
        if(changedHands){packedMesh=false;submittedBatches.Clear();submittedWidth=submittedHeight=0;}
        bool growMesh = meshVertices.Length == 0 || meshVertices.Length < frame.vertexCount;
        if (growMesh) {
            int capacity = Mathf.NextPowerOfTwo(Mathf.Max(256, (int)frame.vertexCount));
            meshVertices = new MeshVertex[capacity]; sequentialIndices = new int[capacity];
            for (int i = 0; i < capacity; ++i) sequentialIndices[i] = i;
        }
        var layout=HudOptionsOverride??(sceneRenderer?sceneRenderer.HudOptions:null);
        nativeMeterOffset=NativeMeterOffset(frame,layout);
        bool cachedGeometry=!baselineSubmission&&!UiGeometryBaseline&&PrepareCachedUiGeometry(frame,layout,growMesh);
        if(!cachedGeometry){
            geometryChunks.Clear();ReusedUiVertices=UiGeometryChunks=0;ConvertedUiVertices=(int)frame.vertexCount;
        for (int i = 0; i < frame.vertexCount; ++i) {
            var v = vertices[i]; meshVertices[i] = new MeshVertex {
                position = new Vector3(v.x, v.y, 0), color = Color(v.argb), uv = new Vector2(v.u, v.v), offset = Offset(v.offsetArgb)
            };
        }
        // Semantic groups keep all authored pieces on a shared pivot, including
        // animated backings, digits, portraits and names from different banks.
        HudVertexCount=0;Array.Clear(hudVisible,0,hudVisible.Length);
        for(int i=0;i<frame.drawCount;++i){
            var d=draws[i];
            if(d.first+d.count>frame.vertexCount)throw new InvalidOperationException("UI draw outside source frame");
            if((d.flags&8)==0)continue;
            int group=(int)((d.flags>>8)&15);
            float hudScale=layout?.HudGroupScale(group)??1f;
            var pivot=HudPivot(group,frame.width,frame.height);
            var offset=DrawOffset(layout,group);
            float hudX=pivot.x*(1-hudScale)+offset.x*frame.width,hudY=pivot.y*(1-hudScale)+offset.y*frame.height;
            float minX=float.PositiveInfinity,minY=float.PositiveInfinity,maxX=float.NegativeInfinity,maxY=float.NegativeInfinity;
            for(int k=(int)d.first;k<d.first+d.count;++k){
                var v=vertices[k];var point=new Vector3(v.x*hudScale+hudX,v.y*hudScale+hudY,0);meshVertices[k].position=point;
                minX=Mathf.Min(minX,point.x);minY=Mathf.Min(minY,point.y);maxX=Mathf.Max(maxX,point.x);maxY=Mathf.Max(maxY,point.y);
            }
            if(group<hudBounds.Length&&d.count>0){
                // Merge each source draw once instead of reconstructing a Rect
                // for every triangle vertex. Editor hit bounds stay identical.
                if(hudVisible[group]){var bounds=hudBounds[group];minX=Mathf.Min(bounds.xMin,minX);minY=Mathf.Min(bounds.yMin,minY);maxX=Mathf.Max(bounds.xMax,maxX);maxY=Mathf.Max(bounds.yMax,maxY);}
                hudBounds[group]=Rect.MinMaxRect(minX,minY,maxX,maxY);hudVisible[group]=true;
            }
            HudVertexCount+=(int)d.count;
            d.clip=new Vector4(d.clip.x*hudScale+hudX,d.clip.y*hudScale+hudY,d.clip.z*hudScale+hudX,d.clip.w*hudScale+hudY);
            draws[i]=d;
        }
        }
        // All source triangles use consecutive vertices. Keep one sequential
        // index buffer and update only each draw's range. Capacity survives
        // changing digit/glyph counts; unused vertices are never submitted.
        bool resetIndices = baselineSubmission || !quickUi && !packedMesh || growMesh;
        bool allCorners=resetIndices||changedHands||!cachedGeometry;
        if (baselineSubmission) {
            positions.Clear(); uv.Clear(); colors.Clear(); offsets.Clear();
            for (int i = 0; i < frame.vertexCount; ++i) {
                var v = meshVertices[i]; positions.Add(v.position); uv.Add(v.uv); colors.Add(v.color); offsets.Add(v.offset);
            }
            mesh.Clear(); mesh.SetVertices(positions); mesh.SetUVs(0, uv); mesh.SetColors(colors); mesh.SetUVs(1, offsets);
            packedMesh = false;
        } else if (!quickUi) {
            if (resetIndices) {
                mesh.Clear(); mesh.SetVertexBufferParams(meshVertices.Length, MeshLayout);
                mesh.SetIndexBufferParams(sequentialIndices.Length, IndexFormat.UInt32);
                if (sequentialIndices.Length > 0) {
                    mesh.SetIndexBufferData(sequentialIndices, 0, 0, sequentialIndices.Length, UploadFlags); ++IndexUploadCount;
                }
                packedMesh = true;
            }
            if (frame.vertexCount > 0 && (allCorners || ConvertedUiVertices>0)) {
                int from=allCorners?0:changedFrom,to=allCorners?(int)frame.vertexCount:changedTo;
                mesh.SetVertexBufferData(meshVertices, from, from, to-from, 0, UploadFlags);
            }
        }
        ArcadeMeterVisible=false;
        ReleaseOriginalMeter(layout);
        if(layout!=null&&layout.hudMeterStyle>0&&hudVisible[2]&&Idas3ArcadeMeterCatalog.IsAvailable(layout.hudMeterStyle)){
            Idas3ArcadeHud.Telemetry telemetry;
            bool live=ArcadePreview;
            if(ArcadePreview)telemetry=Idas3ArcadeHud.Demo(Time.unscaledTime);
            else live=Idas3ArcadeHud.Read(out telemetry);
            if(live){
                float seconds;
                bool reset=meterWasPreview!=ArcadePreview;
                meterWasPreview=ArcadePreview;
                if(ArcadePreview){meterClock.Reset();seconds=Time.unscaledTime;}
                else if(Idas3ReplayViewer.Instance!=null&&Idas3ReplayViewer.Instance.TryGetHudTiming(out double replaySeconds,out uint replayRevision)){
                    seconds=meterClock.UpdateReplay(replaySeconds,replayRevision,out bool rebased);
                    reset|=rebased;
                }
                else{
                    bool sampled=Idas3OrnamentRenderer.ReadTiming(out var timing);
                    seconds=meterClock.Update(timing.simulationTicks,timing.alpha,sampled?timing.flags:0,out bool rebased);
                    reset|=rebased;
                }
                if(reset){arcadeHud?.Dispose();arcadeHud=null;}
                if(arcadeHud==null)arcadeHud=new Idas3ArcadeHud();
                bool thirdPerson=ArcadePreview?ArcadePreviewThirdPerson:Idas3Native.ReadOptions().cameraView!=0;
                arcadeHud.Build(layout,telemetry,frame.width,frame.height,seconds,ArcadePreview,out hudBounds[2],thirdPerson,raceColors[2]);
                ArcadeMeterVisible=true;
            }
        }
        if(!ArcadeMeterVisible){meterClock.Reset();meterWasPreview=false;}
        OrnamentVisible=false;
        if(layout==null||layout.hudOrnamentId==0){ornament?.Dispose();ornament=null;}
        else if(hudVisible[2]&&(ArcadePreview||Idas3ReplayViewer.Instance==null||Idas3ReplayViewer.Instance.OrnamentCameraVisible)){
            if(ornament==null)ornament=new Idas3OrnamentRenderer();
            OrnamentVisible=ArcadePreview?ornament.RenderPreview(layout.hudOrnamentId,Time.unscaledTime)!=null:
                Idas3ReplayViewer.Instance!=null?ornament.UpdateReplay(layout.hudOrnamentId,Idas3ReplayViewer.Instance):ornament.UpdateLive(layout.hudOrnamentId,out _);
            if(OrnamentVisible){hudBounds[10]=Idas3OrnamentRenderer.ScreenBounds(frame.width,frame.height,layout);hudVisible[10]=true;}
        }else ornament?.Suspend();
        var batches = performanceBaseline ? new List<Draw>() : reusableBatches;
        batches.Clear();
        int gathered=quickUi?Gather(frame,ArcadeMeterVisible):0;
        if (!quickUi) for (int i = 0; i < frame.drawCount; ++i) {
            var d = draws[i];
            if (d.first + d.count > frame.vertexCount || d.texture >= frame.textureCount) throw new InvalidOperationException("UI draw outside source frame");
            if(ArcadeMeterVisible&&(d.flags&8)!=0&&((d.flags>>8)&15)==2)continue;
            if (batches.Count != 0 && SameBatch(batches[batches.Count - 1], d)) { var merged = batches[batches.Count - 1]; merged.count += d.count; batches[batches.Count - 1] = merged; }
            else batches.Add(d);
        }
        int previousSubmeshes = mesh.subMeshCount;
        if (baselineSubmission) {
            if (previousSubmeshes != batches.Count) mesh.subMeshCount = batches.Count;
        } else if (!quickUi) {
            bool topologyChanged = resetIndices || previousSubmeshes != batches.Count;
            if (submeshes.Length < batches.Count) submeshes = new SubMeshDescriptor[batches.Count];
            for (int i = 0; i < batches.Count; ++i) {
                var d = batches[i];
                topologyChanged |= i >= submittedBatches.Count || submittedBatches[i].first != d.first || submittedBatches[i].count != d.count;
                submeshes[i] = new SubMeshDescriptor((int)d.first, (int)d.count, MeshTopology.Triangles) {
                    firstVertex = (int)d.first, vertexCount = (int)d.count,
                    bounds = new Bounds(Vector3.zero, Vector3.one * 100000)
                };
            }
            // Publish together: setting shifted ranges individually temporarily
            // overlaps the previous frame's ranges and triggers Unity warnings.
            if (topologyChanged) mesh.SetSubMeshes(submeshes, 0, batches.Count, UploadFlags);
        }
        bool rebuildCommands = performanceBaseline || SubmissionCacheBaseline || submittedWidth != frame.width ||
            submittedHeight != frame.height || submittedBatches.Count != batches.Count;
        if (quickUi) rebuildCommands = (gathered&1)!=0||changedHands||submittedWidth!=frame.width||submittedHeight!=frame.height;
        else if (!rebuildCommands) for (int i = 0; i < batches.Count; ++i)
            if (!SameSubmission(submittedBatches[i], batches[i])) { rebuildCommands = true; break; }
        if (rebuildCommands||quickUi&&quickWay!=way) { background.Clear(); foreground.Clear(); ++CommandRebuildCount; }
        if (quickUi && !QuickSubmit(frame,gathered>>3,allCorners,rebuildCommands,drawEvent,way)) { quickRefused=true; ApplyFrame(liveOverlay); return; }
        var size = new Vector4(frame.width, frame.height, 0, 0);
        bool hasBackground=(gathered&2)!=0,hasForeground=(gathered&4)!=0;
        for (int i = 0; i < batches.Count; ++i) {
            var d = batches[i];
            if ((d.flags & 2) != 0) hasBackground=true; else hasForeground=true;
            if (baselineSubmission) {
                while (indexBuffers.Count <= i) indexBuffers.Add(Array.Empty<int>());
                var indices = indexBuffers[i];
                if (indices.Length != d.count) indexBuffers[i] = indices = new int[d.count];
                for (int k = 0; k < indices.Length; ++k) indices[k] = (int)d.first + k;
                mesh.SetIndices(indices, MeshTopology.Triangles, i, false); ++IndexUploadCount;
            }
            if (!rebuildCommands) continue;
            MaterialPropertyBlock properties;
            if (performanceBaseline) properties = new MaterialPropertyBlock();
            else {
                while (drawProperties.Count <= i) drawProperties.Add(new MaterialPropertyBlock());
                properties = drawProperties[i];
            }
            properties.SetTexture("_MainTex", textures[(int)d.texture]); properties.SetVector("_Canvas", size); properties.SetVector("_Clip", d.clip);
            properties.SetFloat("_Opacity", d.opacity); properties.SetColor("_Tint", (d.flags & 8) != 0 ? raceColors[(d.flags >> 8) & 15] : UnityEngine.Color.white);
            var command = (d.flags & 2) != 0 ? background : foreground;
            command.DrawMesh(mesh, Matrix4x4.identity, GetMaterial(d), i, 0, properties);
        }
        if (rebuildCommands) {
            submittedBatches.Clear(); submittedBatches.AddRange(batches);
            submittedWidth = frame.width; submittedHeight = frame.height;
        }
        if (!quickUi) mesh.bounds = new Bounds(Vector3.zero, Vector3.one * 100000);
        bool mirrorResting=sceneRenderer&&sceneRenderer.MirrorResting;
        if(mirrorResting!=mirrorWasResting||mirrorResting&&restingWay!=way){
            mirrorWasResting=mirrorResting;restingWay=way;restingMirror.Clear();if(mirrorResting)restingMirror.IssuePluginEvent(drawEvent,128|way);
        }
        // These animate independently of the native HUD. Keeping their commands
        // separate lets the original sprite lists reuse their live mesh safely.
        extras.Clear();
        if(ArcadeMeterVisible)arcadeHud.Render(extras,frame.width,frame.height);
        if(OrnamentVisible)ornament.Render(extras,frame.width,frame.height,layout);
        var renderer = performanceBaseline ? GetComponent<Idas3SceneRenderer>() : sceneRenderer;
        uint fade = renderer ? renderer.CurrentFrame.screenFadeArgb : 0;
        if ((fade >> 24) != 0) {
            var properties = performanceBaseline ? new MaterialPropertyBlock() : fadeProperties; properties.SetVector("_Canvas", new Vector4(1,1,0,0)); properties.SetVector("_Clip", new Vector4(0,0,1,1));
            properties.SetFloat("_Opacity", 1); properties.SetColor("_Tint", Color(fade));
            extras.DrawMesh(fadeMesh, Matrix4x4.identity, fadeMaterial, 0, 0, properties);
        }
        backgroundRequired=CameraStackBaseline||hasBackground;
        foregroundRequired=CameraStackBaseline||hasForeground||mirrorResting||ArcadeMeterVisible||OrnamentVisible||(fade>>24)!=0;
        if(backgroundCamera.enabled!=backgroundRequired)backgroundCamera.enabled=backgroundRequired;
        if(foregroundCamera.enabled!=foregroundRequired)foregroundCamera.enabled=foregroundRequired;
        backgroundCamera.targetTexture = foregroundCamera.targetTexture = source.targetTexture;
        backgroundCamera.rect = foregroundCamera.rect = renderer ? renderer.ViewportRect : new Rect(0,0,1,1);
        DrawCount = (quickUi?gathered>>3:batches.Count)+(ArcadeMeterVisible?arcadeHud.SpriteCount:0); UnresolvedSurfaces = frame.unresolvedSurfaces;
        if (UnresolvedSurfaces != 0 && lastUnresolved != UnresolvedSurfaces) Debug.LogError("Original UI capture missed " + UnresolvedSurfaces + " surfaces; no framebuffer fallback is used.");
        lastUnresolved = UnresolvedSurfaces;
    }
    unsafe int Gather(Frame frame,bool withoutMeter)
    {
        int result;fixed(Draw* list=draws)result=UiGather(list,(int)frame.drawCount,frame.vertexCount,frame.textureCount,withoutMeter?1:0);
        if(result<0)throw new InvalidOperationException("UI draw outside source frame");
        return result;
    }
    unsafe bool QuickSubmit(Frame frame,int pieceCount,bool allCorners,bool piecesChanged,IntPtr drawEvent,int way)
    {
        int from=allCorners?0:changedFrom,to=allCorners?(int)frame.vertexCount:changedTo,count=0;
        if(piecesChanged){
            if(quickPieces.Length<pieceCount)quickPieces=new QuickPiece[Mathf.NextPowerOfTwo(pieceCount)];
            while(texturePointers.Count<textures.Count)texturePointers.Add(textures[texturePointers.Count].GetNativeTexturePtr());
            fixed(QuickPiece* all=quickPieces){
                count=UiPieces(all,pieceCount);
                for(int i=0;i<count;++i){ref QuickPiece p=ref all[i];p.texture=texturePointers[(int)p.texture];p.tint=(p.flags&8)!=0?raceColors[(p.flags>>8)&15]:UnityEngine.Color.white;}
            }
        }
        if(quickWay!=way||piecesChanged){
            quickWay=way;background.Clear();foreground.Clear();
            background.IssuePluginEvent(drawEvent,257|way);foreground.IssuePluginEvent(drawEvent,256|way);
        }
        fixed(MeshVertex* corners=meshVertices)fixed(QuickPiece* pieces=quickPieces)
            return (to<=from&&!piecesChanged)||UiSubmit(corners,from,Math.Max(from,to),(int)frame.vertexCount,piecesChanged?pieces:null,count,frame.width,frame.height)==1;
    }
    internal static Vector2 HudPivot(int group,float width,float height)=>
        group==1?Vector2.zero:group==2?new Vector2(width,height):
        group==3||group==6||group==7?new Vector2(width,0):
        group==4?new Vector2(width*.5f,0):group==5?new Vector2(0,height):new Vector2(width*.5f,height*.5f);
    internal void VerifyHudLayout(Action<bool,string> check,int requiredPanel)
    {
        var frame=new Frame{size=40};check(Idas3UiGetFrame(ref frame)==1,"HUD source frame unavailable");
        var actual=quickUi?Array.ConvertAll(meshVertices,v=>v.position):mesh.vertices;var nativeDraws=new Draw[frame.drawCount];
        check(Idas3UiCopyDraws(nativeDraws,nativeDraws.Length)==nativeDraws.Length,"HUD draw metadata unavailable");
        var present=new bool[8];bool aligned=true;
        foreach(var d in nativeDraws){
            int group=(int)((d.flags>>8)&15);bool hud=(d.flags&8)!=0;
            float scale=hud?sceneRenderer.HudOptions.HudGroupScale(group):1;
            var anchor=HudPivot(group,frame.width,frame.height);
            if(hud&&group<8)present[group]=true;
            for(int k=(int)d.first;k<d.first+d.count;++k){
                var v=vertices[k];var offset=hud?DrawOffset(sceneRenderer.HudOptions,group):Vector2.zero;var expected=new Vector3(anchor.x+(v.x-anchor.x)*scale+offset.x*frame.width,anchor.y+(v.y-anchor.y)*scale+offset.y*frame.height,0);
                aligned&=(actual[k]-expected).sqrMagnitude<.001f;
            }
        }
        check(present[1]&&present[2]&&present[5]&&present[requiredPanel],"Missing independent timer/instruments/map/opponent or record groups");
        check(aligned,"HUD pieces separated or unrelated layers changed");
    }
    // Explicit captures render the same overlay cameras as the normal player.
    internal Vector3[] ReplayCheckPositions()
    {
        var frame=new Frame{size=(uint)Marshal.SizeOf<Frame>()};
        if(Idas3UiGetFrame(ref frame)!=1)throw new InvalidOperationException("No replay UI frame");
        var positions=new Vector3[frame.vertexCount];
        for(int i=0;i<positions.Length;++i)positions[i]=meshVertices[i].position;
        return positions;
    }
    public void RenderOverlayForCapture()
    {
        if(source==null||sceneRenderer!=null&&!sceneRenderer.ShowGameHud)return;
        backgroundCamera.targetTexture=foregroundCamera.targetTexture=source.targetTexture;
        try {if(backgroundRequired)backgroundCamera.Render();if(foregroundRequired)foregroundCamera.Render();}
        finally {backgroundCamera.targetTexture=foregroundCamera.targetTexture=null;}
    }
    public void Shutdown()
    {
        if (backgroundCamera && background != null) backgroundCamera.RemoveCommandBuffer(CameraEvent.BeforeForwardOpaque, background);
        if (foregroundCamera && foreground != null) foregroundCamera.RemoveCommandBuffer(CameraEvent.BeforeForwardOpaque, foreground);
        if (foregroundCamera && extras != null) foregroundCamera.RemoveCommandBuffer(CameraEvent.BeforeForwardOpaque, extras);
        if (foregroundCamera && restingMirror != null) foregroundCamera.RemoveCommandBuffer(CameraEvent.BeforeForwardOpaque, restingMirror);
        restingMirror?.Release(); restingMirror = null; mirrorWasResting = false; quickWay = restingWay = -1; texturePointers.Clear();
        if (quickUi) { quickUi = false; UiClose(); }
        background?.Release(); foreground?.Release(); extras?.Release(); background = foreground = extras = null;
        submittedBatches.Clear(); submittedWidth = submittedHeight = 0; packedMesh = false;
        if (backgroundCamera) Destroy(backgroundCamera.gameObject); if (foregroundCamera) Destroy(foregroundCamera.gameObject);
        if (mesh) Destroy(mesh); if (fadeMesh) Destroy(fadeMesh); if (fadeMaterial) Destroy(fadeMaterial);
        arcadeHud?.Dispose();arcadeHud=null;meterClock.Reset();meterWasPreview=false;
        ornament?.Dispose();ornament=null;OrnamentVisible=false;
        foreach (var material in materials.Values) Destroy(material); materials.Clear();
        foreach (var texture in textures) Destroy(texture); textures.Clear(); source = null;
    }
    void OnDestroy() => Shutdown();
    internal void ReleaseOriginalMeter(Idas3GameOptions.Values layout){
        if(layout!=null&&layout.hudMeterStyle==0){arcadeHud?.Dispose();arcadeHud=null;ArcadeMeterVisible=false;}
    }
}
