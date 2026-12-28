using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using Unity.Collections;
using Unity.Collections.LowLevel.Unsafe;
using UnityEngine;
using UnityEngine.Rendering;

// Unity owns every graphics object. The plugin publishes CPU scene records;
// this component never imports a native GPU texture or issues a plugin event.
public sealed class Idas3SceneRenderer : MonoBehaviour
{
    [StructLayout(LayoutKind.Sequential, Pack = 8)]
    public struct SceneCamera {
        public Vector3 eye, target, up;
        public float verticalFov, aspect, nearClip, farClip;
        public Vector4 viewport;
        public uint leftHanded;
    }
    [StructLayout(LayoutKind.Sequential, Pack = 8)]
    public struct SceneFrame {
        public uint size, version;
        public ulong frameGeneration, textureGeneration;
        public uint width, height, vertexCount, rangeCount, textureCount, overlayCount, viewCount, screenFadeArgb;
        public IntPtr vertices, ranges, textures, overlays, frameConstants, lightConstants, fogConstants;
        public SceneCamera mainCamera, mirrorCamera;
    }
    [StructLayout(LayoutKind.Sequential, Pack = 8)]
    public struct SceneOverlay { public IntPtr surface; public uint width, height, flags, reserved; }
    [StructLayout(LayoutKind.Sequential, Pack = 8)]
    private struct SceneRange {
        public uint first, count, texture, tsp, pcw, isp, gmp, flags, gloss, lightScope, viewMask, sourceIndex;
        public Vector4 lightDirection;
    }
    [StructLayout(LayoutKind.Sequential, Pack = 8)]
    private struct SceneVertex { public Vector3 position, normal; public Vector4 color; public Vector2 uv; public Vector4 offset; }
    [StructLayout(LayoutKind.Sequential, Pack = 8)]
    private struct SceneTexture { public uint width, height; public ulong pixelCount; public IntPtr argb; }
    [DllImport("Idas3Unity", CallingConvention = CallingConvention.Cdecl)]
    private static extern int Idas3SceneGetFrame(ref SceneFrame frame);
    [DllImport("Idas3Unity", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr Idas3SceneGetGeometryIds(ulong generation, uint rangeCount);
    [DllImport("Idas3Unity", CallingConvention = CallingConvention.Cdecl)]
    private static extern int Idas3SceneGetMovingTexture(out uint index, out ulong revision, out IntPtr argb);

    // The surroundings on the cars' paint are repainted while a race runs. It
    // is the only source texture whose pixels change after it is uploaded.
    private uint movingTexture = uint.MaxValue;
    private ulong movingRevision;
    private IntPtr movingPixels;
    private bool movingTextureUnavailable;

    // The quick path: Idas3Draw.dll draws the same ranges, in the same order and
    // with the same shader, straight into the current camera. Any trouble there
    // puts the ordinary renderers below back to work for the rest of the session.
    [StructLayout(LayoutKind.Sequential, Pack = 8)]
    private unsafe struct FastFrame {
        public IntPtr vertices, ranges, ids; public Vector4* frameWords; public UInt4* lightWords, fogWords;
        public ulong textureGeneration; public uint rangeCount, vertexCount, textureCount, viewCount, sourceLighting, reserved;
        public float trackLighting, pad; public Vector4 mainDepth, mirrorDepth;
    }
    [DllImport("Idas3Draw", CallingConvention = CallingConvention.Cdecl)] private static extern int FastInit(IntPtr texture);
    [DllImport("Idas3Draw", CallingConvention = CallingConvention.Cdecl)] private static extern int FastTexture(ulong key, IntPtr texture);
    [DllImport("Idas3Draw", CallingConvention = CallingConvention.Cdecl)] private static extern int FastSubmit(ref FastFrame frame);
    [DllImport("Idas3Draw", CallingConvention = CallingConvention.Cdecl)] private static extern int FastWanted(ulong[] keys, int capacity);
    [DllImport("Idas3Draw", CallingConvention = CallingConvention.Cdecl)] private static extern IntPtr FastEvent();
    [DllImport("Idas3Draw", CallingConvention = CallingConvention.Cdecl)] private static extern void FastClose();
    [DllImport("Idas3Draw", CallingConvention = CallingConvention.Cdecl)] private static extern void FastStats(uint[] values);
    private bool fastWanted, fastReady, worldHidden;
    private int fastSlot = -1;
    private IntPtr fastEvent;
    private CommandBuffer fastMain, fastMirror;
    private readonly ulong[] fastKeys = new ulong[4096];
    private readonly Vector4[] fastWords = new Vector4[BeamLutStart + BeamResolution * BeamResolution / 4];
    private readonly uint[] beamMasks = new uint[BeamSlots];
    internal bool FastDrawing => fastReady && fastSlot >= 0;
    internal static uint[] FastDrawStats() { var values = new uint[4]; FastStats(values); return values; }

    private void StartFast(string[] arguments)
    {
        // Every diagnostic switch of this class describes the ordinary renderers.
        fastWanted = SystemInfo.graphicsDeviceType == GraphicsDeviceType.Direct3D11 && Array.IndexOf(arguments, "-idas3-classic-draw") < 0 &&
            !diagnosticFlipDepth && !diagnosticNoCull && !diagnosticCullBaseline && !diagnosticAlphaDepthOff && !diagnosticDepthCancellationBaseline &&
            !diagnosticIntroFoliageBaseline && !diagnosticCarCull && !diagnosticActorCullBaseline && !diagnosticPerfBaseline && !diagnosticViewCullingBaseline &&
            !sourceLightingBaseline && !rangeCacheOff && !geometryIdsOff && !validateGeometryIds && !geometryStageBaseline;
        if (!fastWanted) return;
        try {
            if (FastInit(Texture2D.whiteTexture.GetNativeTexturePtr()) != 1) { StopFast("not supported here"); return; }
            fastEvent = FastEvent();
            fastMain = new CommandBuffer { name = "Original scene" }; fastMirror = new CommandBuffer { name = "Original mirror scene" };
            // Imported scenery (queues 800-950) comes before these ranges, and the ghost and aura (3100 up) after.
            main.AddCommandBuffer(CameraEvent.AfterForwardOpaque, fastMain); mirror.AddCommandBuffer(CameraEvent.AfterForwardOpaque, fastMirror);
            keepMirror = new CommandBuffer { name = "Keep mirror" }; mirror.AddCommandBuffer(CameraEvent.AfterForwardAlpha, keepMirror);
        }
        catch (Exception error) when (error is DllNotFoundException || error is EntryPointNotFoundException || error is BadImageFormatException) { StopFast(error.Message); }
    }
    private void StopFast(string reason)
    {
        Debug.Log("IDAS3 quick drawing is off: " + reason);
        MirrorResting = false; keepMirror?.Clear(); ChooseWorkers(false);
        fastWanted = fastReady = false; fastSlot = -1; cachedSceneLayoutReady = false; Idas3ImportedDraw.SetAvailable(false);
        fastMain?.Clear(); fastMirror?.Clear(); ClearSharedDepthMaterials();
        foreach (var item in objects) item.materialConfigured = false;
    }
    private unsafe bool ApplyFast(SceneFrame frame, bool sourceLighting)
    {
        if (!fastWanted) return false;
        var ranges = (SceneRange*)frame.ranges.ToPointer();
        for (int i = 0; i < frame.rangeCount; ++i) {
            if (ranges[i].count == 0 || ranges[i].viewMask == 0) continue;
            if ((ulong)ranges[i].first + ranges[i].count > frame.vertexCount || ranges[i].lightScope > 3)
                throw new InvalidOperationException("Scene range is outside its vertex/light bounds.");
            if (beamLayoutValid && ((ranges[i].pcw >> 24) & 7) == 2 && IsProjectedHeadlight(ranges[i]))
                GatherBeam(ranges[i], (SceneVertex*)frame.vertices.ToPointer() + ranges[i].first, null);
        }
        UploadBeamFrame();
        Array.Copy(frameVectors, 0, fastWords, 0, BeamDataStart);
        Array.Copy(beamVectors, 0, fastWords, BeamDataStart, beamVectors.Length);
        Array.Copy(beamLut, 0, fastWords, BeamLutStart, beamLut.Length);
        fixed (Vector4* words = fastWords) fixed (UInt4* lights = lightVectors, fog = fogVectors) {
            var fast = new FastFrame { vertices = frame.vertices, ranges = frame.ranges, ids = geometryIds, frameWords = words, lightWords = lights, fogWords = fog,
                textureGeneration = frame.textureGeneration, rangeCount = frame.rangeCount, vertexCount = frame.vertexCount, textureCount = (uint)textureRecords.Length,
                viewCount = frame.viewCount, sourceLighting = sourceLighting ? 1u : 0, trackLighting = MidnightMode && !AttractPresentation ? 1 : HudOptions.trackLighting,
                mainDepth = DepthProjection(frame.mainCamera), mirrorDepth = DepthProjection(frame.mirrorCamera) };
            fastSlot = FastSubmit(ref fast);
            if (fastSlot == -1) {
                int count = FastWanted(fastKeys, fastKeys.Length);
                for (int i = 0; i < count; ++i) {
                    var texture = Texture((uint)(fastKeys[i] >> 32), (uint)fastKeys[i]);
                    if (FastTexture(fastKeys[i], texture.GetNativeTexturePtr()) != 1) { StopFast("a texture was refused"); return false; }
                }
                fastSlot = FastSubmit(ref fast);
            }
        }
        if (fastSlot < 0) { StopFast("the scene was refused, code " + FastDrawStats()[2]); return false; }
        if (!fastReady) {
            fastReady = true; ClearSharedDepthMaterials(); depthCandidates.Clear();
            foreach (var item in objects) if (item.active) { item.gameObject.SetActive(false); item.active = false; }
        }
        ActiveMeshCount = (int)frame.rangeCount; Idas3ImportedDraw.SetAvailable(true);
        return true;
    }
    // The rear-view mirror is a second drive through the whole course. When
    // pictures follow each other faster than any screen shows them, it is
    // redrawn 240 times a second and its last picture shown in between, just
    // before the HUD. At 240 fps or less every picture has a fresh one.
    private const double MirrorSeconds = 1.0 / 240;
    // Picture checks compare single frames and want a fresh mirror in each.
    internal static bool MirrorMayRest = Array.IndexOf(Environment.GetCommandLineArgs(), "-idas3-scene-smoke") < 0;
    private static Idas3SceneRenderer mirrorKeeper;
    private CommandBuffer keepMirror; private double mirrorDrawnAt = -1; private Vector3 mirrorEye; private Rect mirrorPlace;
    private RenderTexture mirrorTarget; private int mirrorFrame;
    // True while the HUD camera has to put the last mirror on the picture.
    internal bool MirrorResting { get; private set; }
    internal IntPtr DrawEvent => fastReady ? fastEvent : IntPtr.Zero;
    [DllImport("Idas3Draw", CallingConvention = CallingConvention.Cdecl)] private static extern int FastKept();
    [DllImport("Idas3Draw", CallingConvention = CallingConvention.Cdecl)] private static extern void MirrorPlace(float x, float y, float width, float height, float screen);
    // After the mirror camera has been placed for this frame.
    private void ChooseMirror()
    {
        MirrorResting = false; if (keepMirror == null) return;
        keepMirror.Clear();
        if (!mirror.enabled || !MirrorMayRest || worldHidden || fastSlot < 0 || SystemInfo.renderingThreadingMode != RenderingThreadingMode.Direct) { mirrorKeeper = mirrorKeeper == this ? null : mirrorKeeper; return; }
        double now = Time.realtimeSinceStartupAsDouble; var eye = mirror.transform.position; int frame = Time.frameCount; var place = mirror.pixelRect;
        int left = Mathf.RoundToInt(place.xMin), bottom = Mathf.RoundToInt(place.yMin), width = Mathf.RoundToInt(place.xMax) - left, height = Mathf.RoundToInt(place.yMax) - bottom;
        MirrorResting = mirrorKeeper == this && now - mirrorDrawnAt < MirrorSeconds && now >= mirrorDrawnAt && frame - mirrorFrame <= 1 && mirrorPlace == place &&
            mirrorTarget == mirror.targetTexture && (eye - mirrorEye).sqrMagnitude < 4 && FastKept() == (width << 16 | height);
        mirrorFrame = frame;
        if (MirrorResting) { MirrorPlace(left, bottom, width, height, mirror.targetTexture != null ? mirror.targetTexture.height : Screen.height); mirror.enabled = false; return; }
        mirrorKeeper = this; mirrorDrawnAt = now; mirrorEye = eye; mirrorPlace = place; mirrorTarget = mirror.targetTexture;
        keepMirror.IssuePluginEvent(fastEvent, 64 | (mirror.targetTexture != null ? 32 : 0));
    }
    // Unity wakes its helper threads for every camera's list of things to draw. With the scene drawn
    // by Idas3Draw.dll those lists are all but empty, and the waking costs more than the work.
    private int workersBefore = -1, steadyFrames;
    private void ChooseWorkers(bool quiet)
    {
        steadyFrames = quiet ? steadyFrames + 1 : 0;
        if (quiet && workersBefore < 0 && steadyFrames > 60) { workersBefore = Unity.Jobs.LowLevel.Unsafe.JobsUtility.JobWorkerCount; Unity.Jobs.LowLevel.Unsafe.JobsUtility.JobWorkerCount = 0; }
        else if (!quiet && workersBefore >= 0) { Unity.Jobs.LowLevel.Unsafe.JobsUtility.JobWorkerCount = workersBefore; workersBefore = -1; }
    }
    private void RecordFast(Camera camera)
    {
        bool reflected = camera == mirror;
        var before = reflected ? mirrorAlphaDepth : opaqueAlphaDepth; var after = reflected ? fastMirror : fastMain;
        before.Clear(); after.Clear();
        if (worldHidden || fastSlot < 0) return;
        int id = fastSlot | (reflected ? 8 : 0) | (camera.targetTexture != null ? 32 : 0);
        if (!reflected) Idas3ImportedDraw.Attach(fastSlot);
        before.IssuePluginEvent(fastEvent, id | 16); after.IssuePluginEvent(fastEvent, id);
    }
    private static Vector4 DepthProjection(SceneCamera source)
    {
        double near = source.nearClip, far = source.farClip;
        return new Vector4((float)(near * far / (far - near)), (float)(near / (far - near)), 0, 1);
    }

    public SceneFrame CurrentFrame { get; private set; }
    public Camera MainCamera => main;
    public Camera MirrorCamera => mirror;
    public Idas3GameOptions.Values HudOptions { get; set; } = new Idas3GameOptions.Values();
    internal bool AttractPresentation { get; set; }
    internal bool MidnightMode { get; set; }
    public bool ShowGameHud { get; set; } = true;
    public Rect ViewportRect { get; private set; } = new Rect(0, 0, 1, 1);
    public int ActiveMeshCount { get; private set; }
    public int UploadedVertexCount { get; private set; }
    public int GeometryUploadCount { get; private set; }
    public int MaterialUpdateCount { get; private set; }
    internal int MeshResizeCount { get; private set; }
    internal int MaterialConfigurationCount { get; private set; }
    internal int QueueUpdateCount { get; private set; }
    internal int DynamicRangeReuseCount { get; private set; }
    internal int CompatibleRangeReuseCount { get; private set; }
    public int DepthCandidateCount => depthCandidates.Count;
    public int DepthDrawCount { get; private set; }
    public int DepthBufferRebuildCount { get; private set; }
    public int DepthMaterialCount => diagnosticDepthMaterialBaseline ? dedicatedDepthMaterials : depthMaterials.Count;
    public int DepthMaterialGroups { get; private set; }
    public int DepthSourceDrawCount { get; private set; }
    public int DepthBatchUploadVertices { get; private set; }
    public int DepthBatchRebuildCount { get; private set; }
    public int DepthBatchCapacityVertices { get; private set; }
    // Exclusions are before frustum culling, not measured GPU draw savings.
    public int MainViewExcludedRanges { get; private set; }
    public int MainViewExcludedVertices { get; private set; }
    public int MirrorViewExcludedRanges { get; private set; }
    public int MirrorViewExcludedVertices { get; private set; }
    public int UploadedTextureCount => textureCache.Count;
    private Camera main, mirror, backdrop, canvasClear;
    internal bool CameraStackBaseline { get; set; }
    private bool backdropRequired = true, canvasClearRequired = true;
    // Desired work is separate from Camera.enabled: capture tools temporarily
    // disable automatic rendering while manually rendering this same stack.
    internal bool RequiresCamera(Camera camera) => camera == mirror && MirrorResting ? false : camera == backdrop ? backdropRequired :
        camera == canvasClear ? canvasClearRequired : camera != mirror || ShowGameHud && CurrentFrame.viewCount == 2;
    private static bool CoversOutput(Rect rect) => rect.xMin <= 0 && rect.yMin <= 0 && rect.xMax >= 1 && rect.yMax >= 1;
    private Shader sceneShader, directSceneShader, headlightShader, opaqueAlphaDepthShader;
    private bool geometryStageBaseline;
    private bool rangeReuseBaseline;
    private static unsafe void ScanPositionBounds(SceneVertex* data, int count, out Vector3 low, out Vector3 high) {
        float lx=data[0].position.x,ly=data[0].position.y,lz=data[0].position.z;
        float hx=lx,hy=ly,hz=lz;
        for(int i=0;i<count;++i){
            // Keep the exact float comparisons and +/- zero arithmetic of the
            // Vector3 path, including equal/NaN ordering. No SIMD reassociation.
            float x=data[i].position.x,y=data[i].position.y,z=data[i].position.z;
            float ax=x-0f,ay=y-0f,az=z-0f,bx=x+0f,by=y+0f,bz=z+0f;
            lx=lx<ax?lx:ax;ly=ly<ay?ly:ay;lz=lz<az?lz:az;
            hx=hx>bx?hx:bx;hy=hy>by?hy:by;hz=hz>bz?hz:bz;
        }
        low=new Vector3(lx,ly,lz);high=new Vector3(hx,hy,hz);
    }

    private bool sourceLightingBaseline, sourceCourseLightingReady;
    private CommandBuffer opaqueAlphaDepth, mirrorAlphaDepth;
    private readonly List<RangeObject> depthCandidates = new List<RangeObject>();
    private readonly List<DepthDraw> mainDepthDraws = new List<DepthDraw>(), mirrorDepthDraws = new List<DepthDraw>();
    private readonly List<RangeObject> depthScratch = new List<RangeObject>();
    private readonly Dictionary<DepthMaterialKey, DepthMaterialEntry> depthMaterials = new Dictionary<DepthMaterialKey, DepthMaterialEntry>();
    private bool diagnosticDepthMaterialBaseline;
    private bool diagnosticDepthBatchBaseline;
    private int dedicatedDepthMaterials;
    private readonly List<List<RangeObject>> depthByMaterial = new List<List<RangeObject>>();
    private readonly Dictionary<Material, DepthBatch> mainDepthBatches = new Dictionary<Material, DepthBatch>();
    private readonly Dictionary<Material, DepthBatch> mirrorDepthBatches = new Dictionary<Material, DepthBatch>();
    private readonly List<DepthBatch> mainBatchDraws = new List<DepthBatch>(), mirrorBatchDraws = new List<DepthBatch>();
    private readonly List<DepthBatch> depthBatchScratch = new List<DepthBatch>();
    private NativeArray<SceneVertex> depthVertexScratch;
    private readonly struct DepthPlane {
        readonly float x,y,z,w,ax,ay,az;
        public DepthPlane(Vector4 p) {
            x=p.x; y=p.y; z=p.z; w=p.w;
            ax=Mathf.Abs(x); ay=Mathf.Abs(y); az=Mathf.Abs(z);
        }
        public bool Outside(RangeObject item) {
            ref var c=ref item.depthCenter;
            ref var e=ref item.depthExtents;
            return x*c.x+y*c.y+z*c.z+w + ax*e.x+ay*e.y+az*e.z < 0;
        }
    }
    private bool diagnosticDepthSubmissionBaseline;
    private bool diagnosticViewCullingBaseline;
    private ComputeBuffer framesBuffer, lightsBuffer, fogBuffer;
    private readonly float[] frameWords = new float[184];
    private readonly int[] lightWords = new int[1248], fogWords = new int[136];
    [StructLayout(LayoutKind.Sequential)] private struct UInt4 { public uint x, y, z, w; }
    private readonly Vector4[] frameVectors = new Vector4[46];
    // The first 46 vectors are the unmodified two-view frame ABI. The tail
    // describes the actual submitted road projectors and their shared texture.
    private const int BeamDataStart = 46, BeamStride = 8, BeamSlots = 2, BeamResolution = 32;
    private const int BeamLutStart = BeamDataStart + BeamStride * BeamSlots;
    private readonly Vector4[] beamVectors = new Vector4[BeamStride * BeamSlots];
    private readonly Vector4[] beamLut = new Vector4[BeamResolution * BeamResolution / 4];
    private readonly Vector3[] beamPoints = new Vector3[9];
    private readonly float[] beamIntensity = new float[9];
    private readonly RangeObject[] beamOwners = new RangeObject[BeamSlots];
    // A single sector change can configure hundreds of materials. Resolve
    // shader property names once, outside the draw-range upload loop.
    private static readonly int SrcBlendId = Shader.PropertyToID("_SrcBlend");
    private static readonly int DstBlendId = Shader.PropertyToID("_DstBlend");
    private static readonly int SrcBlendAlphaId = Shader.PropertyToID("_SrcBlendAlpha");
    private static readonly int DstBlendAlphaId = Shader.PropertyToID("_DstBlendAlpha");
    private static readonly int TrackSurfaceId = Shader.PropertyToID("_TrackSurface");
    private static readonly int ZTestId = Shader.PropertyToID("_ZTest");
    private static readonly int ZWriteId = Shader.PropertyToID("_ZWrite");
    private static readonly int PcwId = Shader.PropertyToID("pcw");
    private static readonly int TspId = Shader.PropertyToID("tsp");
    private static readonly int GmpId = Shader.PropertyToID("gmp");
    private static readonly int OriginalId = Shader.PropertyToID("original");
    private static readonly int EmissiveId = Shader.PropertyToID("emissive");
    private static readonly int BillboardId = Shader.PropertyToID("billboard");
    private static readonly int CourseLightRangeId = Shader.PropertyToID("courseLightRange");
    private static readonly int LightScopeId = Shader.PropertyToID("_LightScope");
    private static readonly int ViewMaskId = Shader.PropertyToID("viewMask");
    private static readonly int GlossCoefficientId = Shader.PropertyToID("glossCoefficient");
    private static readonly int LightOverrideId = Shader.PropertyToID("_LightOverride");
    private static readonly int CourseCullModeId = Shader.PropertyToID("courseCullMode");
    private static readonly int BeamFill = Shader.PropertyToID("_ImportedHeadlightFill");
    private int beamCount;
    private bool beamLayoutValid, hadBeamData;
    private ulong beamTextureGeneration = ulong.MaxValue;
    private uint beamTextureIndex = uint.MaxValue;
    private readonly UInt4[] lightVectors = new UInt4[312], fogVectors = new UInt4[34];
    private readonly List<RangeObject> objects = new List<RangeObject>();
    private readonly Dictionary<ulong, Texture2D> textureCache = new Dictionary<ulong, Texture2D>();
    private readonly Transform[] owners = new Transform[4];
    private Transform worldRoot;
    internal void SetWorldVisible(bool visible){worldHidden=!visible;if(worldRoot!=null)worldRoot.gameObject.SetActive(visible);}
    private readonly Light[] lampObjects = new Light[8];
    private SceneTexture[] textureRecords = Array.Empty<SceneTexture>();
    private ulong textureGeneration = ulong.MaxValue;
    private bool initialized;
    private bool diagnosticFlipDepth, diagnosticNoCull, diagnosticCullBaseline, diagnosticAlphaDepthOff, diagnosticDepthCancellationBaseline;
    private bool diagnosticIntroFoliageBaseline;
    private bool diagnosticCarCull, diagnosticActorCullBaseline;
    private bool diagnosticPerfBaseline;
    private bool diagnosticCameraPose;
    private Vector3 diagnosticEye, diagnosticTarget;
    // Opaque, then punch-through, then translucent. Hoisted so the frame
    // loop allocates nothing.
    private static readonly uint[] SourceListOrder = { 0, 4, 2 };
    // Reused by SetCamera; it allocated one of these per camera per frame.
    private readonly float[] viewWordsScratch = new float[16];
    // Source depth-compare codes. Hoisted: this ran once per range per frame.
    private static readonly CompareFunction[] DepthComparisons = {
        CompareFunction.Never, CompareFunction.Greater, CompareFunction.Equal, CompareFunction.GreaterEqual,
        CompareFunction.Less, CompareFunction.NotEqual, CompareFunction.LessEqual, CompareFunction.Always };
    private const int SceneLayer = 30;
    private const int HiddenSceneLayer = 25, MainSceneLayer = 26, MirrorSceneLayer = 27;
    private const MeshUpdateFlags UploadFlags = MeshUpdateFlags.DontRecalculateBounds | MeshUpdateFlags.DontValidateIndices;
    private static readonly VertexAttributeDescriptor[] layout = {
        new VertexAttributeDescriptor(VertexAttribute.Position, VertexAttributeFormat.Float32, 3),
        new VertexAttributeDescriptor(VertexAttribute.Normal, VertexAttributeFormat.Float32, 3),
        new VertexAttributeDescriptor(VertexAttribute.Color, VertexAttributeFormat.Float32, 4),
        new VertexAttributeDescriptor(VertexAttribute.TexCoord0, VertexAttributeFormat.Float32, 2),
        new VertexAttributeDescriptor(VertexAttribute.TexCoord1, VertexAttributeFormat.Float32, 4)
    };
    private readonly Dictionary<ulong, RangeObject> geometryLookup = new Dictionary<ulong, RangeObject>();
    private readonly List<RangeObject> selectedRanges = new List<RangeObject>();
    private NativeArray<uint> sceneIndexScratch;
    private readonly List<RangeObject> movingRangeCandidates = new List<RangeObject>();
    private readonly Dictionary<RangeMaterialKey, RangeObject> compatibleRanges = new Dictionary<RangeMaterialKey, RangeObject>();
    private readonly Dictionary<int, RangeObject> sameSizeRanges = new Dictionary<int, RangeObject>();
    private bool rangeAllocationReuse;
    private int selectionStamp, freeRangeCursor;
    private bool rangeCacheOff;
    private bool geometryIdsOff, validateGeometryIds;
    private IntPtr geometryIds;
    internal bool SceneLayoutReused { get; private set; }
    internal int SceneLayoutRejectReason { get; private set; }
    private bool sceneLayoutBaseline, cachedSceneLayoutReady, cachedSceneLighting;
    private uint cachedSceneRangeCount, cachedSceneVertexCount, cachedSceneViewCount;
    private ulong cachedSceneTextureGeneration;
    private byte[] cachedSceneRanges = Array.Empty<byte>(), cachedSceneIdentities = Array.Empty<byte>();
    private readonly List<int> dynamicSceneRanges = new List<int>();

    private bool CanCacheSceneLayout => !sceneLayoutBaseline && !diagnosticPerfBaseline && !rangeCacheOff &&
        !rangeReuseBaseline && !geometryIdsOff && !validateGeometryIds && !diagnosticNoCull && DepthCensus == null;

    private unsafe bool ReuseSceneLayout(SceneFrame frame) {
        SceneLayoutRejectReason = 1;
        if (!CanCacheSceneLayout || !cachedSceneLayoutReady || frame.rangeCount != cachedSceneRangeCount ||
            frame.viewCount != cachedSceneViewCount ||
            frame.textureGeneration != cachedSceneTextureGeneration || sourceCourseLightingReady != cachedSceneLighting) return false;
        // Every source state word, order, visibility bit and immutable geometry
        // identity must match. Moving effects can resize without changing any
        // of the track meshes, and are always processed again below.
        fixed (byte* ranges = cachedSceneRanges, identities = cachedSceneIdentities) {
            SceneLayoutRejectReason = 3;
            if (UnsafeUtility.MemCmp(identities, geometryIds.ToPointer(), (long)frame.rangeCount * 8) != 0) return false;
            SceneLayoutRejectReason = 2;
            var current = (SceneRange*)frame.ranges.ToPointer();
            var prior = (SceneRange*)ranges;
            if (frame.vertexCount != cachedSceneVertexCount ||
                UnsafeUtility.MemCmp(prior, current, (long)frame.rangeCount * sizeof(SceneRange)) != 0) {
                int start = 0;
                foreach (int i in dynamicSceneRanges) {
                    if (!SameStaticBlock(prior, current, start, i, frame.vertexCount)) return false;
                    var r = current[i];
                    if (r.count == 0 || (ulong)r.first + r.count > frame.vertexCount) return false;
                    // A changed size in a single-view range also affects the
                    // per-camera exclusion counts. Recompute those as usual.
                    if (r.count != prior[i].count &&
                        ((r.viewMask & 1) == 0 || (frame.viewCount == 2 && (r.viewMask & 2) == 0))) return false;
                    r.count = prior[i].count;
                    if (!SameRange(r, prior[i])) return false;
                    start = i + 1;
                }
                if (!SameStaticBlock(prior, current, start, (int)frame.rangeCount, frame.vertexCount)) return false;
            }
        }
        SceneLayoutRejectReason = 0;
        return true;
    }

    private static unsafe bool SameStaticBlock(SceneRange* prior, SceneRange* current, int start, int end, uint vertices) {
        if (start == end) return true;
        // Entire spans of track geometry normally stay at identical offsets.
        // Validate all bounds even if only the size of the source buffer changed.
        if (UnsafeUtility.MemCmp(prior + start, current + start, (long)(end - start) * sizeof(SceneRange)) == 0) {
            for (int i = start; i < end; ++i)
                if ((ulong)current[i].first + current[i].count > vertices) return false;
            return true;
        }
        for (int i = start; i < end; ++i)
            if ((ulong)current[i].first + current[i].count > vertices || !SameRange(prior[i], current[i])) return false;
        return true;
    }

    private unsafe void RememberSceneLayout(SceneFrame frame) {
        cachedSceneLayoutReady = false;
        if (!CanCacheSceneLayout || frame.rangeCount == 0) return;
        int rangeBytes = checked((int)frame.rangeCount * 64), identityBytes = checked((int)frame.rangeCount * 8);
        if (cachedSceneRanges.Length < rangeBytes) Array.Resize(ref cachedSceneRanges, rangeBytes);
        if (cachedSceneIdentities.Length < identityBytes) Array.Resize(ref cachedSceneIdentities, identityBytes);
        fixed (byte* ranges = cachedSceneRanges, identities = cachedSceneIdentities) {
            UnsafeUtility.MemCpy(ranges, frame.ranges.ToPointer(), rangeBytes);
            UnsafeUtility.MemCpy(identities, geometryIds.ToPointer(), identityBytes);
        }
        dynamicSceneRanges.Clear();
        for (int i = 0; i < frame.rangeCount; ++i) {
            var range = ((SceneRange*)frame.ranges.ToPointer())[i];
            uint list = (range.flags & 1) != 0 ? (range.pcw >> 24) & 7 : 0;
            if (range.count != 0 && range.viewMask != 0 && (list == 0 || list == 4 || list == 2) &&
                ((ulong*)geometryIds.ToPointer())[i] == 0) dynamicSceneRanges.Add(i);
        }
        cachedSceneRangeCount = frame.rangeCount; cachedSceneVertexCount = frame.vertexCount;
        cachedSceneViewCount = frame.viewCount; cachedSceneTextureGeneration = frame.textureGeneration;
        cachedSceneLighting = sourceCourseLightingReady; cachedSceneLayoutReady = true;
    }
    private sealed class RangeObject {
        public GameObject gameObject;
        public Mesh mesh;
        public MeshRenderer renderer;
        public Material material;
        public Material depthMaterial;
        public int depthMaterialOrder;
        public ulong geometryRevision;
        public int count, selectedStamp;
        public ulong geometryKey;
        public ulong geometryId;
        public ulong indexedGeometry;
        public RangeObject nextGeometry;
        public RangeObject nextCompatible;
        public NativeArray<SceneVertex> vertexCache;
        public bool cachedBillboard;
        public SceneRange materialRange;
        public ulong materialTextureGeneration;
        public int materialQueue;
        public bool materialConfigured, depthMaterialDirty, depthCandidate;
        public uint parentScope = uint.MaxValue;
        public int layer = SceneLayer;
        public bool active = true;
        public Bounds bounds;
        public Vector3 depthCenter,depthExtents;
    }

    private readonly struct RangeMaterialKey : IEquatable<RangeMaterialKey> {
        private readonly SceneRange range;
        public RangeMaterialKey(SceneRange value) { range=value; }
        public bool Equals(RangeMaterialKey other) => SameRange(range,other.range);
        public override bool Equals(object other) => other is RangeMaterialKey key && Equals(key);
        public override int GetHashCode() => unchecked(new DepthMaterialKey(range).GetHashCode()*31+(int)range.count);
    }

    // The depth pass writes only nearest covered depth, with no colour,
    // blending or stencil side effects. Its submission order is immaterial.
    // Share only exactly equal source state; texture-generation changes clear
    // the cache. Geometry offsets/counts and colour render queues are not state.
    private readonly struct DepthMaterialKey : IEquatable<DepthMaterialKey> {
        private readonly SceneRange range;
        public DepthMaterialKey(SceneRange value) { value.first = value.count = value.sourceIndex = 0; range = value; }
        public bool Equals(DepthMaterialKey other) => SameRange(range, other.range);
        public override bool Equals(object other) => other is DepthMaterialKey key && Equals(key);
        public override int GetHashCode() {
            unchecked {
                uint h = range.texture;
                h = h * 31 + range.tsp; h = h * 31 + range.pcw; h = h * 31 + range.isp;
                h = h * 31 + range.gmp; h = h * 31 + range.flags; h = h * 31 + range.gloss;
                h = h * 31 + range.lightScope; h = h * 31 + range.viewMask;
                return (int)h ^ range.lightDirection.GetHashCode();
            }
        }
    }
    private sealed class DepthMaterialEntry {
        public Material material;
        public int order;
    }
    private readonly struct DepthDraw {
        public readonly RangeObject item;
        public readonly Material material;
        public DepthDraw(RangeObject range) { item = range; material = range.depthMaterial; }
    }
    private readonly struct DepthPart {
        public readonly RangeObject item;
        public readonly ulong revision;
        public DepthPart(RangeObject value) { item = value; revision = value.geometryRevision; }
    }
    private sealed class DepthBatch {
        public Mesh mesh, drawMesh;
        public Material material;
        public int capacity;
        public readonly List<DepthPart> parts = new List<DepthPart>();
    }

    private void ConfigureDepthMaterial(RangeObject item, SceneRange range) {
        if (diagnosticDepthMaterialBaseline) {
            if (item.depthMaterial == null) { item.depthMaterial = new Material(opaqueAlphaDepthShader); ++dedicatedDepthMaterials; }
            item.depthMaterial.CopyPropertiesFromMaterial(item.material);
            ConfigureDepthSourceWords(item.depthMaterial, range);
        } else {
            var key = new DepthMaterialKey(range);
            if (!depthMaterials.TryGetValue(key, out var entry)) {
                entry = new DepthMaterialEntry { material = new Material(opaqueAlphaDepthShader), order = depthMaterials.Count };
                entry.material.CopyPropertiesFromMaterial(item.material);
                ConfigureDepthSourceWords(entry.material, range);
                depthMaterials.Add(key, entry);
                depthByMaterial.Add(new List<RangeObject>());
            }
            item.depthMaterial = entry.material; item.depthMaterialOrder = entry.order;
        }
        item.depthMaterialDirty = false;
    }
    private void ClearSharedDepthMaterials() {
        opaqueAlphaDepth?.Clear(); mirrorAlphaDepth?.Clear();
        foreach (var batch in mainDepthBatches.Values) if (batch.mesh != null) Destroy(batch.mesh);
        foreach (var batch in mirrorDepthBatches.Values) if (batch.mesh != null) Destroy(batch.mesh);
        mainDepthBatches.Clear(); mirrorDepthBatches.Clear();
        mainBatchDraws.Clear(); mirrorBatchDraws.Clear(); depthBatchScratch.Clear();
        if (depthVertexScratch.IsCreated) depthVertexScratch.Dispose();
        DepthBatchCapacityVertices = 0;
        foreach (var entry in depthMaterials.Values) Destroy(entry.material);
        depthMaterials.Clear(); depthByMaterial.Clear(); mainDepthDraws.Clear(); mirrorDepthDraws.Clear();
    }

    public void Initialize(Camera camera)
    {
        rangeCacheOff = Array.IndexOf(Environment.GetCommandLineArgs(), "-idas3-range-cache-off") >= 0;
        if (initialized) throw new InvalidOperationException("Scene renderer is already initialized.");
        if (Marshal.SizeOf<SceneFrame>() != 256 || Marshal.SizeOf<SceneCamera>() != 72 || Marshal.SizeOf<SceneRange>() != 64 || Marshal.SizeOf<SceneVertex>() != 64)
            throw new InvalidOperationException("Unity scene ABI mismatch.");
        main = camera != null ? camera : throw new ArgumentNullException(nameof(camera));
        string[] arguments = Environment.GetCommandLineArgs();
        rangeAllocationReuse = Array.IndexOf(arguments, "-idas3-range-allocation-baseline") < 0;
        sceneLayoutBaseline = Array.IndexOf(arguments, "-idas3-scene-layout-baseline") >= 0;
        geometryIdsOff = Array.IndexOf(arguments, "-idas3-geometry-ids-off") >= 0;
        validateGeometryIds = Array.IndexOf(arguments, "-idas3-validate-geometry-ids") >= 0;
        diagnosticFlipDepth = Array.IndexOf(arguments, "-idas3-scene-depth-test-flip") >= 0;
        diagnosticNoCull = Array.IndexOf(arguments, "-idas3-scene-no-cull") >= 0;
        diagnosticCullBaseline = Array.IndexOf(arguments, "-idas3-scene-cull-baseline") >= 0;
        diagnosticAlphaDepthOff = Array.IndexOf(arguments, "-idas3-scene-alpha-depth-off") >= 0;
        diagnosticDepthCancellationBaseline = Array.IndexOf(arguments, "-idas3-scene-depth-cancellation-baseline") >= 0;
        diagnosticIntroFoliageBaseline = Array.IndexOf(arguments, "-idas3-scene-intro-foliage-baseline") >= 0;
        diagnosticCarCull = Array.IndexOf(arguments, "-idas3-scene-car-cull-check") >= 0 &&
            Array.IndexOf(arguments, "-idas3-scene-car-door-check") >= 0;
        diagnosticActorCullBaseline = Array.IndexOf(arguments, "-idas3-scene-actor-cull-baseline") >= 0;
        diagnosticPerfBaseline = Array.IndexOf(arguments, "-idas3-scene-perf-baseline") >= 0;
        diagnosticDepthSubmissionBaseline = Array.IndexOf(arguments, "-idas3-depth-submission-baseline") >= 0;
        diagnosticDepthMaterialBaseline = Array.IndexOf(arguments, "-idas3-depth-material-baseline") >= 0;
        diagnosticDepthBatchBaseline = Array.IndexOf(arguments, "-idas3-depth-batch-baseline") >= 0;
        diagnosticViewCullingBaseline = Array.IndexOf(arguments, "-idas3-scene-view-culling-baseline") >= 0;
        if (diagnosticFlipDepth || diagnosticNoCull)
            Debug.Log("IDAS3 scene diagnostics: depthTestFlip=" + diagnosticFlipDepth + ", noCull=" + diagnosticNoCull);
        sceneShader = Shader.Find("IDAS3/Original Scene Material");
        if (sceneShader == null || !sceneShader.isSupported) throw new InvalidOperationException("Original Unity scene shader is unavailable.");
        directSceneShader = Resources.Load<Shader>("Idas3SceneDirect");
        if (directSceneShader == null || !directSceneShader.isSupported) throw new InvalidOperationException("Direct Unity scene shader is unavailable.");
        headlightShader = Resources.Load<Shader>("Idas3Headlight");
        if (headlightShader == null || !headlightShader.isSupported) throw new InvalidOperationException("Projected headlight shader is unavailable.");
        geometryStageBaseline = Array.IndexOf(arguments, "-idas3-geometry-stage-baseline") >= 0;
        rangeReuseBaseline = Array.IndexOf(arguments, "-idas3-range-reuse-baseline") >= 0;
        sourceLightingBaseline = Array.IndexOf(arguments, "-idas3-source-lighting-baseline") >= 0;
        opaqueAlphaDepthShader = Shader.Find("Hidden/IDAS3/Opaque Alpha Depth");
        if (opaqueAlphaDepthShader == null || !opaqueAlphaDepthShader.isSupported) throw new InvalidOperationException("Original opaque-alpha depth shader is unavailable.");
        // This component shares the host camera GameObject. Captured vertices
        // already contain their complete world transform, so their identity
        // mesh hierarchy must not inherit that moving camera transform. Unity
        // uses Renderer.localToWorld for CPU bounds even when our shader uses
        // the authored world positions directly.
        worldRoot = new GameObject("Original world-space scene").transform;
        string[] names = { "World and effects", "Course", "Player car", "Opponent car" };
        for (int i = 0; i < owners.Length; ++i) { owners[i] = new GameObject(names[i]).transform; owners[i].SetParent(worldRoot, false); }
        backdrop = NewCamera("Scene clear", -1000); backdrop.cullingMask = 0; backdrop.clearFlags = CameraClearFlags.SolidColor;
        canvasClear = NewCamera("Original canvas clear", -2); canvasClear.cullingMask = 0; canvasClear.clearFlags = CameraClearFlags.SolidColor;
        // These cameras only clear solid colors. HDR would allocate a floating-point
        // intermediate even though the scene cameras render into an LDR target.
        // Keep the previous defaults available only for matched diagnostic captures.
        CameraStackBaseline = Array.IndexOf(arguments, "-idas3-camera-stack-baseline") >= 0;
        bool clearCameraBaseline = Array.IndexOf(arguments, "-idas3-clear-camera-hdr-baseline") >= 0;
        backdrop.allowHDR = canvasClear.allowHDR = clearCameraBaseline;
        backdrop.allowMSAA = canvasClear.allowMSAA = clearCameraBaseline;
        mirror = NewCamera("Original rear-view camera", 1);
        main.depth = 0; ConfigureCommonCamera(main, 1); ConfigureCommonCamera(mirror, 2);
        // The source translucent sorter lets a fully opaque texel hide every
        // farther fragment, even when its polygon is in the translucent list.
        // Establish only those fully opaque depths before scene color passes.
        // Each camera executes this buffer against its own cleared depth view.
        opaqueAlphaDepth = new CommandBuffer { name = "Original opaque-alpha occlusion" };
        mirrorAlphaDepth = new CommandBuffer { name = "Original mirror opaque-alpha occlusion" };
        main.AddCommandBuffer(CameraEvent.BeforeForwardOpaque, opaqueAlphaDepth);
        mirror.AddCommandBuffer(CameraEvent.BeforeForwardOpaque, mirrorAlphaDepth);
        framesBuffer = new ComputeBuffer(BeamLutStart + beamLut.Length, 16, ComputeBufferType.Structured);
        framesBuffer.SetData(beamVectors, 0, BeamDataStart, beamVectors.Length);
        lightsBuffer = new ComputeBuffer(312, 16, ComputeBufferType.Structured);
        fogBuffer = new ComputeBuffer(34, 16, ComputeBufferType.Structured);
        Camera.onPreRender += BeforeCamera;
        StartFast(arguments);
        initialized = true;
    }
    private Camera NewCamera(string name, float depth)
    {
        var obj = new GameObject(name); obj.transform.SetParent(transform, false);
        var camera = obj.AddComponent<Camera>(); camera.depth = depth; return camera;
    }
    private static int LayerForViewMask(uint viewMask)
    {
        switch (viewMask & 3) {
            case 1: return MainSceneLayer;
            case 2: return MirrorSceneLayer;
            case 3: return SceneLayer;
            default: return HiddenSceneLayer;
        }
    }
    internal static bool IsSceneGeometryLayer(int layer) => layer == SceneLayer ||
        layer == MainSceneLayer || layer == MirrorSceneLayer || layer == HiddenSceneLayer;
    private static void ConfigureCommonCamera(Camera camera, uint viewBit)
    {
        // Imported scenery uses 28; challenger UI exclusively owns 29.
        // Both world cameras must see the course, including the rear-view.
        // View-only ranges used to be rejected in the fragment shader, after
        // submission, vertex lighting and geometry processing in both views.
        camera.cullingMask = (1 << SceneLayer) | (1 << 28) | (1 << LayerForViewMask(viewBit));
        camera.clearFlags = CameraClearFlags.SolidColor;
        camera.allowHDR = false; camera.allowMSAA = true; camera.useOcclusionCulling = false;
    }
    private void BeforeCamera(Camera camera)
    {
        if (camera != main && camera != mirror) return;
        // Renderers and their visibility masks can change between renders of
        // the same source frame (including manual renders and the mirror).
        for (int slot = 0; beamLayoutValid && slot < beamCount; ++slot)
            if (RefreshBeamState(slot))
                framesBuffer.SetData(beamVectors, slot * BeamStride + 1, BeamDataStart + slot * BeamStride + 1, 1);
        // Midnight is a shared race condition, including for drivers who
        // normally prefer the Original scenery setting.
        Shader.SetGlobalFloat("_IdasTrackLighting", MidnightMode && !AttractPresentation ? 1 : HudOptions.trackLighting);
        Shader.SetGlobalInteger("_IdasView", camera == mirror ? 1 : 0);
        Shader.SetGlobalBuffer("_IdasFrameWords", framesBuffer);
        Shader.SetGlobalBuffer("_IdasLightWords", lightsBuffer);
        Shader.SetGlobalBuffer("_IdasFogWords", fogBuffer);
        // Form reversed depth directly from clip W. Subtracting forward clip Z
        // from W loses the tiny near-plane term in distant-world intro shots.
        // Double precision here also keeps the coefficients accurate for the
        // opening camera's .01 .. 10000 range. Each mirror has its own planes.
        var source = camera == mirror ? CurrentFrame.mirrorCamera : CurrentFrame.mainCamera;
        double near = source.nearClip, far = source.farClip;
        Shader.SetGlobalVector("_IdasDepthProjection", new Vector4(
            (float)(near * far / (far - near)), (float)(near / (far - near)), 0,
            diagnosticDepthCancellationBaseline ? 0 : 1));
        if (fastReady) RecordFast(camera);
    }
    public unsafe void ApplyFrame()
    {
        if (!initialized) throw new InvalidOperationException("Initialize the Unity scene renderer first.");
        Idas3.Multiplayer.Idas3OnlineTransportPump.KeepAliveDuringNativeLoad();
        UploadedVertexCount = GeometryUploadCount = MaterialUpdateCount = 0;
        MeshResizeCount = MaterialConfigurationCount = QueueUpdateCount = DynamicRangeReuseCount = CompatibleRangeReuseCount = 0;
        var frame = new SceneFrame { size = 256 };
        if (Idas3SceneGetFrame(ref frame) != 1 || frame.version != 1) throw new InvalidOperationException("Native scene frame is unavailable.");
        if (frame.frameGeneration == 0) return;
        if (frame.vertexCount > 2000000 || frame.rangeCount > 4000 || frame.viewCount < 1 || frame.viewCount > 2)
            throw new InvalidOperationException("Invalid Unity scene bounds.");
        CurrentFrame = frame;
        geometryIds = Idas3SceneGetGeometryIds(frame.frameGeneration, frame.rangeCount);
        if (geometryIds == IntPtr.Zero && frame.rangeCount != 0)
            throw new InvalidOperationException("Native geometry identities do not match the scene frame.");
        Marshal.Copy(frame.frameConstants, frameWords, 0, frameWords.Length);
        Marshal.Copy(frame.lightConstants, lightWords, 0, lightWords.Length);
        Marshal.Copy(frame.fogConstants, fogWords, 0, fogWords.Length);
        bool raceNight = !AttractPresentation && frameWords[23] > 0 && frameWords[43] == 0;
        if (AttractPresentation) {
            // Both cameras keep the authored lighting throughout the title loop.
            for (int view = 0; view < frame.viewCount; ++view) frameWords[view * 92 + 35] = -1;
        } else if (MidnightMode && raceNight) {
            ApplyNightEnvironment((int)frame.viewCount, frameWords, lightWords, fogWords);
        } else if (raceNight && frameWords[31] > 0) {
            // Normal imported night has a textured beam, with the original ambient light.
            for (int view = 0; view < frame.viewCount; ++view) frameWords[view * 92 + 35] = -2;
        }
        // Source records stay available in CurrentFrame. Only Unity's display
        // projection expands a fixed authored main aperture to the full output.
        // Use these same adjusted words for shader upload and CPU culling.
        SceneCamera outputMainCamera = ExpandMainViewport(frame.mainCamera, frame.width, frame.height, frameWords);
        if (diagnosticCameraPose) ApplyDiagnosticCamera(ref outputMainCamera);
        for (int i = 0; i < frameVectors.Length; ++i) frameVectors[i] = new Vector4(frameWords[i * 4], frameWords[i * 4 + 1], frameWords[i * 4 + 2], frameWords[i * 4 + 3]);
        PackWords(lightWords, lightVectors); PackWords(fogWords, fogVectors);
        framesBuffer.SetData(frameVectors, 0, 0, frameVectors.Length); lightsBuffer.SetData(lightVectors); fogBuffer.SetData(fogVectors);
        // Scope one is the original course. The shared material must remain
        // valid for every active camera, including a reflected rear view.
        bool sourceLighting = !sourceLightingBaseline && frameWords[43] == 0 && lightWords[156 + 152] != 0 &&
            (frame.viewCount < 2 || (frameWords[92 + 43] == 0 && lightWords[5 * 156 + 152] != 0));
        if (sourceLighting != sourceCourseLightingReady) {
            sourceCourseLightingReady = sourceLighting;
            foreach (var item in objects) item.materialConfigured = false;
        }
        if (textureGeneration != frame.textureGeneration)
        {
            ClearSharedDepthMaterials();
            foreach (var texture in textureCache.Values) Destroy(texture); textureCache.Clear();
            textureRecords = new SceneTexture[frame.textureCount];
            for (int i = 0; i < textureRecords.Length; ++i) textureRecords[i] = Marshal.PtrToStructure<SceneTexture>(IntPtr.Add(frame.textures, i * 24));
            textureGeneration = frame.textureGeneration;
        }
        UpdateMovingTexture();
        // Normal imported nights also use an extra projected beam. The
        // normal stock projector already reflects the receiving road texture.
        bool captureBeams = raceNight && (MidnightMode || frameWords[31] > 0);
        beamCount = 0;
        beamLayoutValid = captureBeams;
        bool fast = ApplyFast(frame, sourceLighting);
        if (!fast) {
        SceneLayoutReused = ReuseSceneLayout(frame);
        if (!SceneLayoutReused) MainViewExcludedRanges = MainViewExcludedVertices = MirrorViewExcludedRanges = MirrorViewExcludedVertices = 0;
        var source = NativeArrayUnsafeUtility.ConvertExistingDataToNativeArray<SceneVertex>(frame.vertices.ToPointer(), (int)frame.vertexCount, Allocator.None);
#if ENABLE_UNITY_COLLECTIONS_CHECKS
        var safety = AtomicSafetyHandle.Create(); NativeArrayUnsafeUtility.SetAtomicSafetyHandle(ref source, safety);
#endif
        try
        {
            if (!SceneLayoutReused) {
                ActiveMeshCount = 0; depthCandidates.Clear(); SelectCachedRanges(frame);
            }
            // Exact source list ordering, then exact submission ordering.
            // Distinct queues prevent Unity's distance sorting from changing
            // authored alpha and projected-light destination-color blending.
            int rank = 0;
            foreach (uint list in SourceListOrder)
            for (int cursor = 0, count = SceneLayoutReused ? dynamicSceneRanges.Count : (int)frame.rangeCount; cursor < count; ++cursor)
            {
                int i = SceneLayoutReused ? dynamicSceneRanges[cursor] : cursor;
                // First-time mesh/material uploads can span several seconds.
                // Pump only the encrypted route; never dispatch game callbacks
                // while native frame pointers are being consumed.
                if ((i & 63) == 0) Idas3.Multiplayer.Idas3OnlineTransportPump.KeepAliveDuringNativeLoad();
                var range = *(SceneRange*)IntPtr.Add(frame.ranges, i * 64);
                uint nativeList = (range.flags & 1) != 0 ? (range.pcw >> 24) & 7 : 0;
                if (nativeList != list || range.count == 0 || range.viewMask == 0) continue;
                if ((ulong)range.first + range.count > frame.vertexCount || range.lightScope > 3)
                    throw new InvalidOperationException("Scene range is outside its vertex/light bounds.");
                var item = diagnosticPerfBaseline || rangeCacheOff ? GetRangeObject(ActiveMeshCount) : selectedRanges[i] ?? ClaimRangeObject();
                if (beamLayoutValid && IsProjectedHeadlight(range))
                    GatherBeam(range, (SceneVertex*)frame.vertices.ToPointer() + (int)range.first, item);
                if(!diagnosticPerfBaseline&&!rangeCacheOff)selectedRanges[i]=item;
                if (!SceneLayoutReused) ++ActiveMeshCount;
                int layer = diagnosticViewCullingBaseline ? SceneLayer : LayerForViewMask(range.viewMask);
                if (item.layer != layer) { item.gameObject.layer = layer; item.layer = layer; }
                if (!SceneLayoutReused && !diagnosticViewCullingBaseline) {
                    if ((range.viewMask & 1) == 0) { ++MainViewExcludedRanges; MainViewExcludedVertices += (int)range.count; }
                    if (frame.viewCount == 2 && (range.viewMask & 2) == 0) { ++MirrorViewExcludedRanges; MirrorViewExcludedVertices += (int)range.count; }
                }
                int queue = SceneLayoutReused ? item.materialQueue : 1000 + rank++;
                CountDepthMode(range);
                ulong geometryId = geometryIdsOff ? 0 : ((ulong*)geometryIds.ToPointer())[i];
                // Native identities guarantee immutable vertex bytes. A cached
                // active renderer with identical material/ownership needs only
                // its source-order queue maintained. Camera/light globals still
                // update and Unity still culls/renders both views normally.
                if (!rangeReuseBaseline && !diagnosticPerfBaseline && !diagnosticNoCull && !validateGeometryIds &&
                    geometryId != 0 && item.geometryId == geometryId && item.active && item.vertexCache.IsCreated &&
                    item.parentScope == range.lightScope && item.materialConfigured &&
                    item.materialTextureGeneration == textureGeneration && SameRange(item.materialRange, range)) {
                    if (item.materialQueue != queue) {
                        item.material.renderQueue = queue; item.materialQueue = queue; ++MaterialUpdateCount; ++QueueUpdateCount;
                    }
                    if (!SceneLayoutReused && diagnosticDepthMaterialBaseline && item.depthCandidate) depthCandidates.Add(item);
                    continue;
                }
                if (diagnosticPerfBaseline || !item.active) { item.gameObject.SetActive(true); item.active = true; }
                if (diagnosticPerfBaseline || item.parentScope != range.lightScope) {
                    item.gameObject.transform.SetParent(owners[range.lightScope], false);
                    item.parentScope = range.lightScope;
                }
                bool resize = item.count != range.count;
                if (resize)
                {
                    ++MeshResizeCount;
                    if (item.vertexCache.IsCreated) item.vertexCache.Dispose();
                    if (item.count != 0) item.mesh.Clear();
                    item.mesh.SetVertexBufferParams((int)range.count, layout);
                    item.mesh.SetIndexBufferParams((int)range.count, IndexFormat.UInt32);
                    item.count = (int)range.count;
                }
                bool billboard = (range.flags & 4) != 0;
                var rangeVertices = (SceneVertex*)frame.vertices.ToPointer() + (int)range.first;
                if (resize || item.indexedGeometry != geometryId) {
                    SetTriangleIndices(item, rangeVertices, geometryId);
                    if (resize) {
                        item.mesh.subMeshCount = 1;
                        item.mesh.SetSubMesh(0, new SubMeshDescriptor(0, item.count, MeshTopology.Triangles), UploadFlags);
                    }
                }
                long vertexBytes = (long)range.count * 64;
                // The scene ABI publishes complete world vertices each frame,
                // including static course geometry. Immutable cached ranges
                // have native identities; dynamic/untagged ranges still get
                // an exact byte comparison. Lighting/camera buffers update.
                bool immutableMatch = geometryId != 0 && geometryId == item.geometryId && item.vertexCache.IsCreated && item.cachedBillboard == billboard;
                if (validateGeometryIds && immutableMatch &&
                    UnsafeUtility.MemCmp(rangeVertices, NativeArrayUnsafeUtility.GetUnsafeReadOnlyPtr(item.vertexCache), vertexBytes) != 0)
                    throw new InvalidOperationException("An immutable native geometry identity changed its vertices.");
                bool geometryChanged = diagnosticPerfBaseline || !item.vertexCache.IsCreated || item.cachedBillboard != billboard || (!immutableMatch &&
                    UnsafeUtility.MemCmp(rangeVertices, NativeArrayUnsafeUtility.GetUnsafeReadOnlyPtr(item.vertexCache), vertexBytes) != 0);
                if (geometryChanged) {
                    ++item.geometryRevision;
                    item.mesh.SetVertexBufferData(source, (int)range.first, 0, (int)range.count, 0, UploadFlags);
                    UploadedVertexCount += (int)range.count; ++GeometryUploadCount;
                    var first = source[(int)range.first];
                    Vector3 low = billboard ? first.normal : first.position, high = low;
                    // Ordinary world geometry needs positions only. Avoid copying
                    // every 64-byte vertex and creating Vector3 temporaries for
                    // a zero billboard radius on each frame. Billboard bounds
                    // retain their conservative camera-independent expansion.
                    if (!billboard) ScanPositionBounds(rangeVertices, (int)range.count, out low, out high);
                    else {
                        for (int j = 0; j < range.count; ++j)
                        {
                            var vertex = source[(int)range.first + j]; Vector3 position = billboard ? vertex.normal : vertex.position;
                            // Lit spectator cards pack their source normal in the unused
                            // planar Z slot; this must not enlarge geometric bounds.
                            Vector3 local = vertex.position;
                            if (billboard && (range.gmp & 512) == 0) local.z = 0;
                            Vector3 radius = billboard ? Vector3.one * local.magnitude : Vector3.zero;
                            low = Vector3.Min(low, position - radius); high = Vector3.Max(high, position + radius);
                        }
                    }
                    item.bounds = diagnosticNoCull
                        ? new Bounds(frame.mainCamera.eye, Vector3.one * 20000000f)
                        : new Bounds((low + high) * .5f, Vector3.Max(high - low, Vector3.one * .001f));
                    item.mesh.bounds = item.bounds;
                    item.depthCenter = item.bounds.center;
                    item.depthExtents = item.bounds.extents + Vector3.one * .05f;
                    if (!diagnosticPerfBaseline) {
                        if (!item.vertexCache.IsCreated) item.vertexCache = new NativeArray<SceneVertex>((int)range.count, Allocator.Persistent, NativeArrayOptions.UninitializedMemory);
                        UnsafeUtility.MemCpy(NativeArrayUnsafeUtility.GetUnsafePtr(item.vertexCache), rangeVertices, vertexBytes);
                        item.cachedBillboard = billboard;
                        item.geometryKey = GeometryKey(rangeVertices, (int)range.count, billboard);
                    }
                }
                else if (diagnosticNoCull) { item.bounds = new Bounds(frame.mainCamera.eye, Vector3.one * 20000000f); item.mesh.bounds = item.bounds; }
                item.geometryId = geometryId;
                // Include all source words, override direction, view mask,
                // submission order and texture ownership in the exact key.
                // Lighting and diagnostic camera changes are shader globals.
                if (diagnosticPerfBaseline || !item.materialConfigured ||
                    item.materialTextureGeneration != textureGeneration || !SameRange(item.materialRange, range)) {
                    ConfigureMaterial(item.material, range, queue); ++MaterialUpdateCount; ++MaterialConfigurationCount;
                    item.materialRange = range; item.materialQueue = queue; item.materialTextureGeneration = textureGeneration;
                    item.materialConfigured = true; item.depthMaterialDirty = true;
                }
                else if (item.materialQueue != queue) {
                    item.material.renderQueue = queue; item.materialQueue = queue;
                    ++MaterialUpdateCount; ++QueueUpdateCount;
                }
                item.depthCandidate = !diagnosticAlphaDepthOff && (range.flags & 1) != 0 && IsCourseGeometry(range) && nativeList == 2 &&
                    ((range.tsp >> 29) & 7) == 4 && ((range.tsp >> 26) & 7) == 5;
                if (item.depthCandidate)
                {
                    if (diagnosticPerfBaseline || item.depthMaterialDirty || item.depthMaterial == null)
                        ConfigureDepthMaterial(item, range);
                    if (!SceneLayoutReused && diagnosticDepthMaterialBaseline) depthCandidates.Add(item);
                }
            }
            if (!SceneLayoutReused) for (int i = 0; i < objects.Count; ++i) {
                var item = objects[i];
                if (diagnosticPerfBaseline || rangeCacheOff ? i < ActiveMeshCount : item.selectedStamp == selectionStamp) {
                    // Object index is the geometry tie-breaker within a material.
                    // Filtering this ordered list preserves that order in both cameras.
                    if (!diagnosticDepthMaterialBaseline && item.depthCandidate)
                        depthByMaterial[item.depthMaterialOrder].Add(item);
                    continue;
                }
                if (diagnosticPerfBaseline || item.active) { item.gameObject.SetActive(false); item.active = false; }
            }
            if (!SceneLayoutReused) foreach (var group in depthByMaterial) {
                if (group.Count == 0) continue;
                depthCandidates.AddRange(group);
                group.Clear();
            }
        }
        finally
        {
#if ENABLE_UNITY_COLLECTIONS_CHECKS
            AtomicSafetyHandle.Release(safety);
#endif
        }
        UploadBeamFrame();
        if (!SceneLayoutReused) RememberSceneLayout(frame);
        }
        Color clear = new Color(frameWords[20], frameWords[21], frameWords[22], 1);
        // The host captures at the current output dimensions. Native race/demo
        // projection uses that aspect, so the complete canvas fills the window.
        // Fixed main apertures expand their frustum without changing the
        // authored center composition; only the 5:1 mirror stays a sub-viewport.
        ViewportRect = new Rect(0, 0, 1, 1);
        backdrop.targetTexture = canvasClear.targetTexture = mirror.targetTexture = main.targetTexture;
        backdrop.backgroundColor = Color.black; backdrop.rect = new Rect(0, 0, 1, 1);
        // Clear the complete output before the source background UI camera (-1).
        canvasClear.backgroundColor = clear; canvasClear.rect = ViewportRect;
        bool behind = false;
        for (int i = 0; i < frame.overlayCount; ++i) behind |= ((*(SceneOverlay*)IntPtr.Add(frame.overlays, i * 24)).flags & 1) != 0;
        main.clearFlags = behind ? CameraClearFlags.Depth : CameraClearFlags.SolidColor;
        SetCamera(main, outputMainCamera, 0, clear, frame.width, frame.height);
        // A full main color clear overwrites the earlier canvas clear. Retain
        // it for menu apertures and backgrounds drawn before the 3D scene.
        bool mainClearsOutput = main.clearFlags == CameraClearFlags.SolidColor && CoversOutput(main.rect);
        canvasClearRequired = CameraStackBaseline || !mainClearsOutput;
        // The canvas itself covers the complete target, so an earlier black
        // backdrop only has work if neither following clear covers the output.
        backdropRequired = CameraStackBaseline || !mainClearsOutput && !CoversOutput(canvasClear.rect);
        canvasClear.enabled = canvasClearRequired; backdrop.enabled = backdropRequired;
        mirror.enabled = ShowGameHud && frame.viewCount == 2;
        if (mirror.enabled) SetCamera(mirror, frame.mirrorCamera, 1, clear, frame.width, frame.height);
        ChooseMirror(); ChooseWorkers(fast && ShowGameHud && !AttractPresentation && ActiveMeshCount >= 256);
        DepthDrawCount = DepthSourceDrawCount = DepthBufferRebuildCount = DepthMaterialGroups = 0;
        DepthBatchUploadVertices = DepthBatchRebuildCount = 0;
        if (!fast) {
        UpdateDepthCommands(main, 1, opaqueAlphaDepth, mainDepthDraws, true);
        UpdateDepthCommands(mirror, 2, mirrorAlphaDepth, mirrorDepthDraws, mirror.enabled);
        }
        UpdateLampObjects();
        // At a course boundary hundreds of ranges can enter together. Build
        // empty, inactive renderers a few at a time on quiet driving frames.
        // No vertex data is allocated or uploaded until the range is needed.
        if (!fast && rangeAllocationReuse && !diagnosticPerfBaseline && !rangeCacheOff && !AttractPresentation && frame.viewCount == 2 &&
            ActiveMeshCount >= 256 && MeshResizeCount < 4 && MaterialConfigurationCount < 8 && GeometryUploadCount <= 96) {
            int target = Math.Min(4000, ActiveMeshCount + 160);
            for (int i = 0; i < 2 && objects.Count < target; ++i)
                GetRangeObject(objects.Count, true);
        }
    }
    private void UpdateDepthCommands(Camera camera, uint viewBit, CommandBuffer commands, List<DepthDraw> previous, bool enabled)
    {
        depthScratch.Clear();
        // Homogeneous side planes are conservative for custom reversed depth.
        // Use the color renderer's world/billboard bounds without reducing LOD
        // or distance. Keep all near/far candidates for the GPU to clip.
        Matrix4x4 vp = camera.cullingMatrix;
        Vector4 w = vp.GetRow(3), x = vp.GetRow(0), y = vp.GetRow(1);
        // Plane magnitudes are constant for a camera. Padded bounds change
        // only on geometry uploads, even as the camera moves between frames.
        var left=new DepthPlane(w+x); var right=new DepthPlane(w-x);
        var bottom=new DepthPlane(w+y); var top=new DepthPlane(w-y);
        if (enabled) foreach (var item in depthCandidates) {
            if (!diagnosticDepthSubmissionBaseline && !diagnosticNoCull &&
                ((item.materialRange.viewMask & viewBit) == 0 || left.Outside(item) || right.Outside(item) ||
                 bottom.Outside(item) || top.Outside(item))) continue;
            depthScratch.Add(item);
        }
        DepthSourceDrawCount += depthScratch.Count;
        if (!diagnosticDepthMaterialBaseline && !diagnosticDepthBatchBaseline && !diagnosticPerfBaseline) {
            UpdateDepthBatches(commands, viewBit == 1 ? mainDepthBatches : mirrorDepthBatches,
                viewBit == 1 ? mainBatchDraws : mirrorBatchDraws);
            return;
        }
        Material lastMaterial = null;
        foreach (var item in depthScratch) {
            if (item.depthMaterial != lastMaterial) { ++DepthMaterialGroups; lastMaterial = item.depthMaterial; }
        }
        DepthDrawCount += depthScratch.Count;
        bool changed = diagnosticDepthSubmissionBaseline || previous.Count != depthScratch.Count;
        if (!changed) for (int i = 0; i < previous.Count; ++i)
            if (previous[i].item != depthScratch[i] || previous[i].material != depthScratch[i].depthMaterial) { changed = true; break; }
        if (!changed) return;
        // Persistent mesh/material references stay valid when their contents
        // update. Re-record only when the ordered visible draw list changes.
        commands.Clear(); previous.Clear();
        foreach (var item in depthScratch) {
            commands.DrawMesh(item.mesh, Matrix4x4.identity, item.depthMaterial, 0, 0);
            previous.Add(new DepthDraw(item));
        }
        ++DepthBufferRebuildCount;
    }
    // Exact state groups in this depth-only pass are order independent. Retain
    // one mesh per group/view, updating only groups whose visible membership or
    // vertex bytes changed. The source colour meshes/queues are untouched.
    private void UpdateDepthBatches(CommandBuffer commands, Dictionary<Material, DepthBatch> cache, List<DepthBatch> previous)
    {
        depthBatchScratch.Clear();
        bool changed = false;
        for (int first = 0; first < depthScratch.Count;) {
            var material = depthScratch[first].depthMaterial;
            int end = first + 1;
            int order = depthScratch[first].depthMaterialOrder;
            while (end < depthScratch.Count && depthScratch[end].depthMaterialOrder == order) ++end;
            if (!cache.TryGetValue(material, out var batch)) {
                batch = new DepthBatch { material = material }; cache.Add(material, batch);
            }
            // The command references the mesh. Updated vertices and indices on
            // that same mesh do not require re-recording every other draw.
            var boundMesh = batch.drawMesh;
            UploadDepthBatch(batch, first, end);
            changed |= !ReferenceEquals(boundMesh, batch.drawMesh);
            depthBatchScratch.Add(batch); first = end;
        }
        DepthMaterialGroups += depthBatchScratch.Count;
        DepthDrawCount += depthBatchScratch.Count;
        changed |= previous.Count != depthBatchScratch.Count;
        if (!changed) for (int i = 0; i < previous.Count; ++i)
            if (previous[i] != depthBatchScratch[i]) { changed = true; break; }
        if (!changed) return;
        commands.Clear(); previous.Clear();
        foreach (var batch in depthBatchScratch) {
            commands.DrawMesh(batch.drawMesh, Matrix4x4.identity, batch.material, 0, 0);
            previous.Add(batch);
        }
        ++DepthBufferRebuildCount;
    }
    private unsafe void UploadDepthBatch(DepthBatch batch, int first, int end)
    {
        bool changed = batch.parts.Count != end - first;
        if (!changed) for (int i = first; i < end; ++i) {
            var part = batch.parts[i - first]; var item = depthScratch[i];
            if (part.item != item || part.revision != item.geometryRevision) { changed = true; break; }
        }
        if (!changed) return;
        // A single range already is one draw. Reuse its existing vertex/index
        // buffers instead of allocating a duplicate that cannot save a draw.
        if (end - first == 1) {
            var item = depthScratch[first]; batch.drawMesh = item.mesh;
            batch.parts.Clear(); batch.parts.Add(new DepthPart(item));
            return;
        }
        if (batch.mesh == null) {
            batch.mesh = new Mesh { name = "Original scenery depth group" }; batch.mesh.MarkDynamic();
        }
        batch.drawMesh = batch.mesh;
        int vertices = 0;
        for (int i = first; i < end; ++i) vertices = checked(vertices + depthScratch[i].count);
        if (!depthVertexScratch.IsCreated || depthVertexScratch.Length < vertices) {
            if (depthVertexScratch.IsCreated) depthVertexScratch.Dispose();
            depthVertexScratch = new NativeArray<SceneVertex>(Mathf.NextPowerOfTwo(vertices), Allocator.Persistent, NativeArrayOptions.UninitializedMemory);
        }
        if (batch.capacity < vertices) {
            int capacity = Mathf.NextPowerOfTwo(vertices);
            batch.mesh.SetVertexBufferParams(capacity, layout);
            batch.mesh.SetIndexBufferParams(capacity, IndexFormat.UInt32);
            var indices = new NativeArray<uint>(capacity, Allocator.Temp, NativeArrayOptions.UninitializedMemory);
            try {
                for (int i = 0; i < capacity; ++i) indices[i] = (uint)i;
                batch.mesh.SetIndexBufferData(indices, 0, 0, capacity, UploadFlags);
            } finally { indices.Dispose(); }
            batch.mesh.subMeshCount = 1;
            DepthBatchCapacityVertices += capacity - batch.capacity; batch.capacity = capacity;
        }
        int offset = 0; Bounds bounds = depthScratch[first].bounds;
        var destination = (SceneVertex*)NativeArrayUnsafeUtility.GetUnsafePtr(depthVertexScratch);
        batch.parts.Clear();
        for (int i = first; i < end; ++i) {
            var item = depthScratch[i];
            if (!item.vertexCache.IsCreated || item.vertexCache.Length != item.count)
                throw new InvalidOperationException("Scenery depth group has no exact source vertices.");
            UnsafeUtility.MemCpy(destination + offset, NativeArrayUnsafeUtility.GetUnsafeReadOnlyPtr(item.vertexCache), (long)item.count * 64);
            offset += item.count; bounds.Encapsulate(item.bounds); batch.parts.Add(new DepthPart(item));
        }
        batch.mesh.SetVertexBufferData(depthVertexScratch, 0, 0, vertices, 0, UploadFlags);
        batch.mesh.SetSubMesh(0, new SubMeshDescriptor(0, vertices, MeshTopology.Triangles), UploadFlags);
        batch.mesh.bounds = bounds;
        DepthBatchUploadVertices += vertices; ++DepthBatchRebuildCount;
    }
    // Called only by isolated smoke/performance checks, outside timed frames.
    internal void VerifyViewCulling(Action<bool, string> check)
    {
        if (FastDrawing) { check(FastDrawStats()[2] == 0, "Quick drawing reported an error."); return; }
        if (!diagnosticDepthMaterialBaseline && !diagnosticDepthBatchBaseline && !diagnosticPerfBaseline) {
            VerifyDepthBatches(mainBatchDraws, check); VerifyDepthBatches(mirrorBatchDraws, check);
            check(DepthDrawCount == mainBatchDraws.Count + mirrorBatchDraws.Count, "Depth command count differs from its visible groups.");
        }
        for (uint mask = 0; mask < 4; ++mask) {
            int bit = 1 << LayerForViewMask(mask);
            check(((main.cullingMask & bit) != 0) == ((mask & 1) != 0), "Main camera view-mask layer mismatch.");
            check(((mirror.cullingMask & bit) != 0) == ((mask & 2) != 0), "Mirror camera view-mask layer mismatch.");
            check(LayerForViewMask(mask | 0xfffffffcu) == LayerForViewMask(mask), "Unused view bits changed layer visibility.");
        }
        check((main.cullingMask & (1 << 28)) != 0 && (mirror.cullingMask & (1 << 28)) != 0,
            "View culling excluded imported scenery.");
        check(((main.cullingMask | mirror.cullingMask) & (1 << 29)) == 0, "World cameras include the challenger UI layer.");
        int active = 0, mainRanges = 0, mainVertices = 0, mirrorRanges = 0, mirrorVertices = 0;
        foreach (var item in objects) {
            if (!item.active) continue;
            ++active;
            uint mask = item.materialRange.viewMask;
            bool mainIncluded = (main.cullingMask & (1 << item.gameObject.layer)) != 0;
            bool mirrorIncluded = (mirror.cullingMask & (1 << item.gameObject.layer)) != 0;
            check(mainIncluded == (diagnosticViewCullingBaseline || (mask & 1) != 0), "Active range has incorrect main-view ownership.");
            check(mirrorIncluded == (diagnosticViewCullingBaseline || (mask & 2) != 0), "Active range has incorrect mirror ownership.");
            check(unchecked((uint)item.material.GetInteger("viewMask")) == mask, "Source shader view-mask guard changed.");
            if (!mainIncluded) { ++mainRanges; mainVertices += item.count; }
            if (mirror.enabled && !mirrorIncluded) { ++mirrorRanges; mirrorVertices += item.count; }
        }
        check(active == ActiveMeshCount, "View-culling check missed active scene ranges.");
        check(mainRanges == MainViewExcludedRanges && mainVertices == MainViewExcludedVertices &&
            mirrorRanges == MirrorViewExcludedRanges && mirrorVertices == MirrorViewExcludedVertices,
            "View-culling exclusion counters differ from active renderer ownership.");
    }
    // Sector changes can require over 100,000 comparisons at once. Check the
    // complete 64-byte vertex in place, usually rejecting on the first word,
    // without a managed-to-native MemCmp call for each candidate.
    private static unsafe bool SameVertex(SceneVertex* a, SceneVertex* b)
    {
        var x = (ulong*)a;
        var y = (ulong*)b;
        return x[0] == y[0] && x[1] == y[1] && x[2] == y[2] && x[3] == y[3] &&
               x[4] == y[4] && x[5] == y[5] && x[6] == y[6] && x[7] == y[7];
    }
    // The arcade mesh stream expands triangle strips into individual corners.
    // Adjacent triangles frequently share two complete vertices. Let the GPU
    // reuse them in both cameras without changing any source triangle or seam.
    private unsafe void SetTriangleIndices(RangeObject item, SceneVertex* vertices, ulong identity)
    {
        if (!sceneIndexScratch.IsCreated || sceneIndexScratch.Length < item.count) {
            if (sceneIndexScratch.IsCreated) sceneIndexScratch.Dispose();
            sceneIndexScratch = new NativeArray<uint>(Mathf.NextPowerOfTwo(item.count), Allocator.Persistent, NativeArrayOptions.UninitializedMemory);
        }
        var indices = (uint*)NativeArrayUnsafeUtility.GetUnsafePtr(sceneIndexScratch);
        for (int i = 0; i < item.count; ++i) {
            indices[i] = (uint)i;
            if (identity == 0 || i < 3) continue;
            int triangle = i - i % 3;
            for (int j = triangle - 3; j < triangle; ++j) {
                if (!SameVertex(vertices + i, vertices + j)) continue;
                indices[i] = indices[j];
                break;
            }
        }
        item.mesh.SetIndexBufferData(sceneIndexScratch, 0, 0, item.count, UploadFlags);
        item.indexedGeometry = identity;
    }

    // Check the actual Unity buffers independently of the comparison used
    // above, including every colour, UV and normal word.
    private static unsafe bool SameTriangleStream(NativeArray<SceneVertex> vertices, NativeArray<uint> indices, int count)
    {
        var data = (SceneVertex*)NativeArrayUnsafeUtility.GetUnsafeReadOnlyPtr(vertices);
        for (int i = 0; i < count; ++i) {
            uint index = indices[i];
            if (index >= count || (index != i && UnsafeUtility.MemCmp(data + i, data + index, sizeof(SceneVertex)) != 0)) return false;
        }
        return true;
    }

    private static unsafe void VerifyDepthBatches(List<DepthBatch> batches, Action<bool, string> check)
    {
        foreach (var batch in batches) {
            using var readback = Mesh.AcquireReadOnlyMeshData(batch.drawMesh);
            var mesh = readback[0]; var vertices = mesh.GetVertexData<SceneVertex>();
            var indices = mesh.GetIndexData<uint>(); int offset = 0;
            foreach (var part in batch.parts) {
                var item = part.item;
                check(part.revision == item.geometryRevision && item.depthMaterial == batch.material, "Scenery depth group retained stale geometry/material state.");
                check(item.vertexCache.IsCreated && offset + item.count <= vertices.Length, "Scenery depth group is missing source vertices.");
                check(UnsafeUtility.MemCmp((SceneVertex*)NativeArrayUnsafeUtility.GetUnsafeReadOnlyPtr(vertices) + offset,
                    NativeArrayUnsafeUtility.GetUnsafeReadOnlyPtr(item.vertexCache), (long)item.count * 64) == 0, "Scenery depth group changed source vertex bytes.");
                offset += item.count;
            }
            check(mesh.GetSubMesh(0).indexCount == offset, "Scenery depth group changed its triangle count.");
            check(SameTriangleStream(vertices,indices,offset), "Scenery depth group changed source triangle ordering.");
        }
    }
    // Check the submitted car triangles at the actual render eye. An exterior
    // camera can legitimately have the rear half of the car behind its lens.
    internal unsafe bool DiagnosticPlayerBody(out bool eyeInside, out bool onScreen)
    {
        var frame=CurrentFrame;
        var camera=frame.mainCamera;
        var forward=(camera.target-camera.eye).normalized;
        var right=Vector3.Cross(camera.up,forward).normalized;
        var up=Vector3.Cross(forward,right);
        float aperture=Mathf.Tan(camera.verticalFov*.5f);
        bool submitted=false;eyeInside=false;onScreen=false;
        var ranges=(SceneRange*)frame.ranges.ToPointer();
        var vertices=(SceneVertex*)frame.vertices.ToPointer();
        for(int i=0;i<frame.rangeCount;++i){
            var range=ranges[i];
            if(range.lightScope!=2||(range.viewMask&1)==0||(range.flags&4)!=0)continue;
            submitted=true;
            for(uint j=range.first;j+2<range.first+range.count;j+=3){
                var a=vertices[j].position-camera.eye;
                var b=vertices[j+1].position-camera.eye;
                var c=vertices[j+2].position-camera.eye;
                float depth=Vector3.Dot(a,forward);
                onScreen|=depth>=camera.nearClip&&Mathf.Abs(Vector3.Dot(a,up))<depth*aperture&&Mathf.Abs(Vector3.Dot(a,right))<depth*aperture*camera.aspect;
                // Intersect a vertical ray through the lens with this triangle.
                var ab=b-a;var ac=c-a;
                float det=ab.x*ac.z-ab.z*ac.x;
                if(Mathf.Abs(det)<.000001f)continue;
                float u=(a.z*ac.x-a.x*ac.z)/det,v=(a.x*ab.z-a.z*ab.x)/det;
                if(u>=0&&v>=0&&u+v<=1&&a.y+u*ab.y+v*ac.y>.002f)eyeInside=true;
            }
        }
        return submitted;
    }
    internal unsafe void VerifySceneBuffers(Action<bool, string> check)
    {
        if (FastDrawing) { check(FastDrawStats()[2] == 0, "Quick drawing reported an error."); return; }
        check(!diagnosticPerfBaseline && !rangeCacheOff, "Source mesh verification requires range ownership.");
        var frame=CurrentFrame;
        var seen=new HashSet<RangeObject>();int rank=0;
        foreach(uint list in SourceListOrder)for(int i=0;i<frame.rangeCount;++i) {
            var range=((SceneRange*)frame.ranges.ToPointer())[i];
            uint nativeList=(range.flags&1)!=0?(range.pcw>>24)&7:0;
            if(nativeList!=list||range.count==0||range.viewMask==0)continue;
            var item=selectedRanges[i];
            check(item!=null && item.active && seen.Add(item), "Source ranges share or lost a renderer.");
            check(item.count==range.count && item.parentScope==range.lightScope && SameRange(item.materialRange,range),
                "Source renderer retained incompatible geometry or material state.");
            check(item.material.renderQueue==1000+rank++, "Source draw order changed.");
            using var readback=Mesh.AcquireReadOnlyMeshData(item.mesh);
            var mesh=readback[0];var vertices=mesh.GetVertexData<SceneVertex>();var indices=mesh.GetIndexData<uint>();
            check(vertices.Length==range.count && mesh.GetSubMesh(0).indexCount==range.count, "Source mesh size changed.");
            check(UnsafeUtility.MemCmp(NativeArrayUnsafeUtility.GetUnsafeReadOnlyPtr(vertices),
                (SceneVertex*)frame.vertices.ToPointer()+range.first,(long)range.count*64)==0, "Source mesh contains stale moving vertices.");
            check(SameTriangleStream(vertices,indices,(int)range.count), "Source mesh changed triangle order or attributes.");
        }
        check(rank==ActiveMeshCount,"Source mesh verification missed active ranges.");
    }

    // Match exact vertex bytes before claiming any free renderer: an inserted
    // roadside range must not evict every unchanged range later in the list.
    // Hash collisions are resolved with a full comparison, never treated as hits.
    private static unsafe ulong GeometryKey(SceneVertex* data, int count, bool billboard) {
        ulong hash = (ulong)count ^ (billboard ? 0x9e3779b97f4a7c15UL : 0UL);
        var first=(ulong*)data;var last=(ulong*)(data+count-1);
        unchecked { for(int i=0;i<8;++i) { hash=(hash^first[i])*1099511628211UL; hash=(hash^last[i])*1099511628211UL; } }
        return hash;
    }
    private unsafe void SelectCachedRanges(SceneFrame frame) {
        if(diagnosticPerfBaseline || rangeCacheOff)return;
        ++selectionStamp;freeRangeCursor=0;
        while(selectedRanges.Count<frame.rangeCount)selectedRanges.Add(null);
        if(rangeAllocationReuse) {
            while(movingRangeCandidates.Count<frame.rangeCount)movingRangeCandidates.Add(null);
            for(int i=0;i<frame.rangeCount;++i)movingRangeCandidates[i]=null;
        }
        bool lookupNeeded=false;int visibleRanges=0,selectedCount=0;
        // Most frames keep the same ordering. Immutable identities avoid
        // touching vertex data; other candidates use cheap endpoint words
        // here and a complete byte comparison in the upload pass.
        for(int i=0;i<frame.rangeCount;++i) {
            var previous=selectedRanges[i];selectedRanges[i]=null;
            var r=*(SceneRange*)IntPtr.Add(frame.ranges,i*64);
            uint list=(r.flags&1)!=0?(r.pcw>>24)&7:0;
            if(r.count==0||r.viewMask==0||(list!=0&&list!=4&&list!=2))continue;
            if((ulong)r.first+r.count>frame.vertexCount)throw new InvalidOperationException("Invalid cached range bounds");
            ++visibleRanges;
            var data=(SceneVertex*)frame.vertices.ToPointer()+(int)r.first;
            bool match=false;
            if(previous!=null&&previous.selectedStamp!=selectionStamp&&previous.count==r.count&&previous.vertexCache.IsCreated&&previous.cachedBillboard==((r.flags&4)!=0)) {
                ulong identity=geometryIdsOff?0:((ulong*)geometryIds.ToPointer())[i];
                // Only retain the allocation, never the moving vertex contents.
                // Exact geometry matches get first choice before these fallbacks.
                if(rangeAllocationReuse && identity==0 && previous.geometryId==0 && previous.materialConfigured &&
                    previous.materialTextureGeneration==textureGeneration && SameRange(previous.materialRange,r))
                    movingRangeCandidates[i]=previous;
                if(identity!=0&&identity==previous.geometryId)match=true;
                else {
                var cached=(SceneVertex*)NativeArrayUnsafeUtility.GetUnsafeReadOnlyPtr(previous.vertexCache);
                var a=(ulong*)data;var b=(ulong*)cached;var lastA=(ulong*)(data+r.count-1);var lastB=(ulong*)(cached+r.count-1);
                match=a[0]==b[0]&&a[1]==b[1]&&lastA[0]==lastB[0]&&lastA[1]==lastB[1];
                }
            }
            if(match){previous.selectedStamp=selectionStamp;selectedRanges[i]=previous;++selectedCount;}
            else if(IsCourseGeometry(r))lookupNeeded=true;
        }
        if(lookupNeeded) {
        geometryLookup.Clear();
        foreach(var item in objects) {
            if(!item.vertexCache.IsCreated||item.selectedStamp==selectionStamp)continue;
            geometryLookup.TryGetValue(item.geometryKey,out item.nextGeometry);
            geometryLookup[item.geometryKey]=item;
        }
        for(int i=0;i<frame.rangeCount;++i) {
            if(selectedRanges[i]!=null)continue;
            var r=*(SceneRange*)IntPtr.Add(frame.ranges,i*64);
            uint list=(r.flags&1)!=0?(r.pcw>>24)&7:0;
            if(r.count==0||r.viewMask==0||(list!=0&&list!=4&&list!=2))continue;
            var data=(SceneVertex*)frame.vertices.ToPointer()+(int)r.first;
            bool billboard=(r.flags&4)!=0;
            geometryLookup.TryGetValue(GeometryKey(data,(int)r.count,billboard),out var candidate);
            while(candidate!=null) {
                // A moved list position does not change immutable vertex data.
                // Dynamic/untagged ranges still require a full comparison.
                if(candidate.selectedStamp!=selectionStamp && candidate.count==r.count && candidate.cachedBillboard==billboard &&
                   ((!geometryIdsOff && ((ulong*)geometryIds.ToPointer())[i]!=0 && ((ulong*)geometryIds.ToPointer())[i]==candidate.geometryId) ||
                    UnsafeUtility.MemCmp(data,NativeArrayUnsafeUtility.GetUnsafeReadOnlyPtr(candidate.vertexCache),(long)r.count*64)==0)) {
                    candidate.selectedStamp=selectionStamp;selectedRanges[i]=candidate;++selectedCount;break;
                }
                candidate=candidate.nextGeometry;
            }
        }
        }
        if(rangeAllocationReuse)for(int i=0;i<frame.rangeCount;++i) {
            var candidate=movingRangeCandidates[i];
            if(selectedRanges[i]!=null||candidate==null||candidate.selectedStamp==selectionStamp)continue;
            candidate.selectedStamp=selectionStamp;selectedRanges[i]=candidate;++selectedCount;++DynamicRangeReuseCount;
        }
        // Pool construction costs more than recycling a handful of small
        // ranges. Reserve it for shifts that would otherwise churn many buffers.
        if(rangeAllocationReuse && lookupNeeded && visibleRanges-selectedCount>=8) {
            // A visibility-window change shifts moving cars to other source
            // indices. Reuse compatible allocations after every exact geometry
            // match is reserved. Uploads still compare all vertex bytes, and
            // the submission pass still assigns each exact source-order queue.
            compatibleRanges.Clear();
            foreach(var item in objects) {
                if(item.selectedStamp==selectionStamp || !item.materialConfigured || !item.vertexCache.IsCreated ||
                    item.materialTextureGeneration!=textureGeneration)continue;
                var key=new RangeMaterialKey(item.materialRange);
                compatibleRanges.TryGetValue(key,out item.nextCompatible);compatibleRanges[key]=item;
            }
            for(int i=0;i<frame.rangeCount;++i) {
                if(selectedRanges[i]!=null)continue;
                var range=((SceneRange*)frame.ranges.ToPointer())[i];
                uint list=(range.flags&1)!=0?(range.pcw>>24)&7:0;
                if(range.count==0||range.viewMask==0||(list!=0&&list!=4&&list!=2))continue;
                var key=new RangeMaterialKey(range);
                if(!compatibleRanges.TryGetValue(key,out var item)||item==null)continue;
                compatibleRanges[key]=item.nextCompatible;
                item.selectedStamp=selectionStamp;selectedRanges[i]=item;++CompatibleRangeReuseCount;++selectedCount;
            }
            // Preserve exact geometry and material matches first. A spare
            // with the same vertex count can keep its buffers even if the
            // incoming material is different. The upload pass still checks
            // every identity, vertex, index layout and shader setting.
            if (visibleRanges - selectedCount < 8) return;
            sameSizeRanges.Clear();
            foreach (var item in objects) {
                if (item.selectedStamp == selectionStamp || !item.vertexCache.IsCreated) continue;
                sameSizeRanges.TryGetValue(item.count, out item.nextCompatible);
                sameSizeRanges[item.count] = item;
            }
            for (int i = 0; i < frame.rangeCount; ++i) {
                if (selectedRanges[i] != null) continue;
                var range = ((SceneRange*)frame.ranges.ToPointer())[i];
                uint list = (range.flags & 1) != 0 ? (range.pcw >> 24) & 7 : 0;
                if (range.count == 0 || range.viewMask == 0 || (list != 0 && list != 4 && list != 2)) continue;
                if (!sameSizeRanges.TryGetValue((int)range.count, out var item) || item == null) continue;
                sameSizeRanges[item.count] = item.nextCompatible;
                item.selectedStamp = selectionStamp;
                selectedRanges[i] = item;
            }
        }
    }
    private RangeObject ClaimRangeObject() {
        while(freeRangeCursor<objects.Count&&objects[freeRangeCursor].selectedStamp==selectionStamp)++freeRangeCursor;
        var item=GetRangeObject(freeRangeCursor++);item.selectedStamp=selectionStamp;return item;
    }
    private RangeObject GetRangeObject(int index, bool inactive = false)
    {
        if (index < objects.Count) return objects[index];
        var obj = new GameObject("Original range");
        if (inactive) obj.SetActive(false);
        obj.layer = SceneLayer; obj.transform.SetParent(worldRoot, false);
        var mesh = new Mesh { name = "Original authored geometry" }; mesh.MarkDynamic();
        obj.AddComponent<MeshFilter>().sharedMesh = mesh;
        var renderer = obj.AddComponent<MeshRenderer>(); renderer.shadowCastingMode = ShadowCastingMode.Off;
        renderer.receiveShadows = false; renderer.lightProbeUsage = LightProbeUsage.Off; renderer.reflectionProbeUsage = ReflectionProbeUsage.Off;
        var material = new Material(sceneShader); renderer.sharedMaterial = material;
        var result = new RangeObject { gameObject = obj, mesh = mesh, renderer = renderer, material = material, active = !inactive };
        objects.Add(result); return result;
    }
    // Grade display copies of the arcade packets. Source simulation stays independent.
    internal static void ApplyNightEnvironment(int views, float[] frames, int[] lights, int[] fog)
    {
        const float environment = .25f;
        for (int view = 0; view < views; ++view)
        {
            int frame = view * 92;
            for (int i = 0; i < 3; ++i) frames[frame + 20 + i] *= environment;
            int lightBase = view * 624;
            float dx = frames[frame + 28], dz = frames[frame + 30];
            bool courseView = lights[lightBase + 156 + 152] != 0 || frames[frame + 31] > 0;
            // 1 = Midnight with a car pose, 2 = Midnight without a usable pose.
            frames[frame + 35] = courseView && dx * dx + dz * dz > .01f ? 1 : 2;
            ScaleEnvironmentalLights(lights, lightBase + 156, environment);
            // F(13).w carries separation only while the rival's actual
            // lights are off. The broad fallback beam has a separate enable.
            float gap = frames[frame + 55];
            if (gap > 4)
            {
                float t = Math.Min((gap - 4) / 11, 1);
                float factor = 1 - .975f * t * t * (3 - 2 * t);
                ScaleEnvironmentalLights(lights, lightBase + 3 * 156, factor);
            }
        }
        // Both views share the two fog colors. Preserve density and depth tables.
        for (int i = 0; i < 3; ++i)
        {
            fog[i] = BitConverter.SingleToInt32Bits(BitConverter.Int32BitsToSingle(fog[i]) * environment);
            fog[4 + i] = BitConverter.SingleToInt32Bits(BitConverter.Int32BitsToSingle(fog[4 + i]) * environment);
        }
    }

    private static void ScaleEnvironmentalLights(int[] words, int packet, float factor)
    {
        if (words[packet + 152] == 0) return;
        words[packet + 19] = ScalePackedRgb(words[packet + 19], factor);
        words[packet + 20] = ScalePackedRgb(words[packet + 20], factor);
        words[packet + 22] = ScalePackedRgb(words[packet + 22], factor);
        words[packet + 23] = ScalePackedRgb(words[packet + 23], factor);
        int count = words[packet + 153];
        for (int i = 0; i < count; ++i)
        {
            int light = packet + 24 + i * 8;
            // OriginalCourseLightingPacket sets bit 30 for local point/spot sources.
            if ((words[light + 2] & (1 << 30)) != 0) continue;
            int value = words[light + 1];
            words[light + 1] = (ScalePackedRgb((int)((uint)value >> 8), factor) << 8) | (value & 255);
        }
    }

    private static int ScalePackedRgb(int value, float factor)
    {
        int r = (int)(((value >> 16) & 255) * factor + .5f);
        int g = (int)(((value >> 8) & 255) * factor + .5f);
        int b = (int)((value & 255) * factor + .5f);
        return (value & ~0xffffff) | (r << 16) | (g << 8) | b;
    }

    private static void PackWords(int[] source, UInt4[] target)
    {
        for (int i = 0; i < target.Length; ++i) target[i] = new UInt4 {
            x = unchecked((uint)source[i * 4]), y = unchecked((uint)source[i * 4 + 1]),
            z = unchecked((uint)source[i * 4 + 2]), w = unchecked((uint)source[i * 4 + 3])
        };
    }
    private static unsafe bool SameRange(SceneRange a, SceneRange b) {
        // Source offsets/order do not alter shader state; queue is handled separately.
        a.first=b.first=0;a.sourceIndex=b.sourceIndex=0;
        return UnsafeUtility.MemCmp(&a, &b, 64) == 0;
    }
    private static bool IsProjectedHeadlight(SceneRange r) =>
        (r.flags & 7) == 3 && r.pcw == 0x8a00071eu && (r.gmp & 512) != 0 &&
        r.tsp >> 29 == 2 && ((r.tsp >> 26) & 7) == 1 && ((r.tsp >> 22) & 3) == 2;

    private unsafe void GatherBeam(SceneRange range, SceneVertex* vertices, RangeObject owner)
    {
        // The authored model has two strips, eight triangles, and nine distinct
        // ground samples. A different model/layout keeps its ordinary projector.
        const int vertexCount = 24;
        if (range.count % vertexCount != 0 || range.count / vertexCount > BeamSlots - beamCount ||
            (beamCount != 0 && range.texture != beamTextureIndex) || !EnsureBeamLookup(range.texture))
        {
            beamLayoutValid = false;
            return;
        }
        for (int first = 0; first < range.count; first += vertexCount)
        {
            int seen = 0;
            for (int i = 0; i < vertexCount; ++i)
            {
                var v = vertices[first + i];
                int u = Mathf.RoundToInt(v.uv.x * 2), w = Mathf.RoundToInt(v.uv.y * 2);
                if ((uint)u > 2 || (uint)w > 2 || !(Mathf.Abs(v.uv.x - u * .5f) < .001f) ||
                    !(Mathf.Abs(v.uv.y - w * .5f) < .001f) || !(Mathf.Abs(v.position.y) < 10000000))
                {
                    beamLayoutValid = false;
                    return;
                }
                int index = w * 3 + u;
                beamPoints[index] = v.position;
                beamIntensity[index] = v.color.x;
                seen |= 1 << index;
            }
            Vector3 origin = beamPoints[0], alongU = beamPoints[2] - origin, alongV = beamPoints[6] - origin;
            float determinant = alongU.x * alongV.z - alongU.z * alongV.x;
            if (seen != 511 || !(Mathf.Abs(determinant) > .01f))
            {
                beamLayoutValid = false;
                return;
            }
            // A missed native collision query can leave a point from an older
            // frame. Never extrapolate that footprint onto unrelated scenery.
            for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 3; ++col)
            {
                Vector3 error = beamPoints[row * 3 + col] - origin - alongU * (col * .5f) - alongV * (row * .5f);
                if (!(error.x * error.x + error.z * error.z < .01f)) { beamLayoutValid = false; return; }
            }
            int start = beamCount * BeamStride;
            beamVectors[start] = new Vector4(alongV.z / determinant, -alongV.x / determinant, origin.x, origin.z);
            beamVectors[start + 1] = new Vector4(-alongU.z / determinant, alongU.x / determinant, 0, 0);
            for (int row = 0; row < 3; ++row)
            {
                int firstPoint = row * 3;
                beamVectors[start + 2 + row] = new Vector4(beamPoints[firstPoint].y, beamPoints[firstPoint + 1].y, beamPoints[firstPoint + 2].y, 0);
                beamVectors[start + 5 + row] = new Vector4(beamIntensity[firstPoint], beamIntensity[firstPoint + 1], beamIntensity[firstPoint + 2], 0);
            }
            beamMasks[beamCount] = range.viewMask;
            beamOwners[beamCount++] = owner;
        }
    }

    private unsafe bool EnsureBeamLookup(uint index)
    {
        if (index == beamTextureIndex && textureGeneration == beamTextureGeneration) return true;
        if (index >= textureRecords.Length) return false;
        var image = textureRecords[index];
        if (image.argb == IntPtr.Zero || image.width < BeamResolution || image.height < BeamResolution ||
            image.width > 512 || image.height > 512 || image.pixelCount != (ulong)image.width * image.height ||
            image.width % BeamResolution != 0 || image.height % BeamResolution != 0) return false;
        int width = (int)image.width, sx = width / BeamResolution, sy = (int)image.height / BeamResolution;
        var pixels = (uint*)image.argb.ToPointer();
        for (int row = 0; row < BeamResolution; ++row)
        for (int col = 0; col < BeamResolution; ++col)
        {
            // Linear source bytes in the same row order as Texture(). The
            // RGB565 lamp mask has small differences between its channels.
            float luminance = 0;
            for (int y = 0; y < sy; ++y)
            for (int x = 0; x < sx; ++x)
            {
                uint p = pixels[(row * sy + y) * width + col * sx + x];
                luminance += ((p >> 16) & 255) * .2126f + ((p >> 8) & 255) * .7152f + (p & 255) * .0722f;
            }
            int sample = row * BeamResolution + col;
            beamLut[sample >> 2][sample & 3] = luminance / (255 * sx * sy);
        }
        framesBuffer.SetData(beamLut, 0, BeamLutStart, beamLut.Length);
        beamTextureIndex = index;
        beamTextureGeneration = textureGeneration;
        return true;
    }

    private bool RefreshBeamState(int slot)
    {
        var owner = beamOwners[slot];
        int mask = 0;
        float fill = 0;
        if (owner == null) { fill = .35f; mask = (int)beamMasks[slot]; } // Quick path: the headlight shader's own default.
        else if (owner.renderer.enabled && !owner.renderer.forceRenderingOff && owner.gameObject.activeInHierarchy)
        {
            var material = owner.renderer.sharedMaterial;
            if (material != null && material.shader == headlightShader)
            {
                fill = Mathf.Clamp01(material.GetFloat(BeamFill));
                if (fill > 0) mask = material.GetInteger(ViewMaskId) & (int)owner.materialRange.viewMask;
            }
        }
        int index = slot * BeamStride + 1;
        if (beamVectors[index].z == mask && beamVectors[index].w == fill) return false;
        beamVectors[index].z = mask;
        beamVectors[index].w = fill;
        return true;
    }

    private void UploadBeamFrame()
    {
        if (!beamLayoutValid) beamCount = 0;
        if (beamCount == 0 && !hadBeamData) return;
        for (int slot = 0; slot < beamCount; ++slot) RefreshBeamState(slot);
        for (int slot = beamCount; slot < BeamSlots; ++slot)
        {
            beamOwners[slot] = null;
            beamVectors[slot * BeamStride + 1] = Vector4.zero;
        }
        framesBuffer.SetData(beamVectors, 0, BeamDataStart, beamVectors.Length);
        hadBeamData = beamCount != 0;
    }

    private void ConfigureMaterial(Material m, SceneRange r, int queue)
    {
        bool original = (r.flags & 1) != 0;
        int cullMode = SourceCullMode(r);
        // The geometry stage only rejects authored backfaces or selects the
        // final vertex's flat colors. When neither operation applies its output
        // is exactly the vertex shader's output, including both camera views.
        Shader wanted = !geometryStageBaseline && cullMode < 2 && (!original || (r.pcw & 2) != 0)
            ? directSceneShader : sceneShader;
        // lightobj chunk 7's original noLight, destination-color projector.
        // Keep other emissive effects and course materials on their own path.
        if (IsProjectedHeadlight(r))
            wanted = headlightShader;
        if (m.shader != wanted) m.shader = wanted;
        m.renderQueue = queue;
        ConfigureSourceWords(m, r, cullMode);
        uint source = original ? r.tsp >> 29 : 1, destination = original ? (r.tsp >> 26) & 7 : 0;
        m.SetInt(SrcBlendId, (int)Factor(source, true, false)); m.SetInt(DstBlendId, (int)Factor(destination, false, false));
        m.SetInt(SrcBlendAlphaId, (int)Factor(source, true, true)); m.SetInt(DstBlendAlphaId, (int)Factor(destination, false, true));
        uint list = original ? (r.pcw >> 24) & 7 : 0;
        // Keep cars, skies/unlit artwork, UI, projected headlights and
        // translucent shadow overlays out of the scenery exposure curve.
        m.SetFloat(TrackSurfaceId, (r.flags & 64) != 0 ? -1 : IsCourseGeometry(r) && list != 2 &&
            (r.flags & 2) == 0 && (r.gmp & 512) == 0 ? 1 : 0);
        // The source translucent list is auto-sorted per pixel by the original
        // hardware, which compares greater-or-equal and does not write depth.
        // Punch-through is not auto-sorted on the hardware: only the translucent
        // list compares greater-or-equal. Forcing it on punch-through lets
        // coplanar fragments overwrite by submission order, which is what made
        // signs flicker under motion and let the road show through foliage.
        uint compare = !original || list == 2 ? 6 : r.isp >> 29;
        var depthTest = DepthComparisons[compare];
        // Opt-in actual-player diagnostic: isolate ShaderLab comparison
        // semantics from the existing reversed clip-space depth conversion.
        if (diagnosticFlipDepth) {
            if (depthTest == CompareFunction.Less) depthTest = CompareFunction.Greater;
            else if (depthTest == CompareFunction.Greater) depthTest = CompareFunction.Less;
            else if (depthTest == CompareFunction.LessEqual) depthTest = CompareFunction.GreaterEqual;
            else if (depthTest == CompareFunction.GreaterEqual) depthTest = CompareFunction.LessEqual;
        }
        m.SetInt(ZTestId, (int)depthTest); m.SetInt(ZWriteId, original && list == 2 ? 0 : (!original || list == 4 || ((r.isp >> 26) & 1) == 0 ? 1 : 0));
        uint sampler = original ? ((r.tsp >> 16) & 1) | (((r.tsp >> 15) & 1) << 1) | (((r.tsp >> 18) & 1) << 2) | (((r.tsp >> 17) & 1) << 3) | ((((r.tsp >> 13) & 3) != 0 ? 1u : 0u) << 4) : 16;
        m.mainTexture = Texture(r.texture, sampler);
        bool sourceLighting = sourceCourseLightingReady && original && r.lightScope == 1 && (r.flags & 8) == 0 &&
            (wanted == sceneShader || wanted == directSceneShader);
        bool noClip = sourceLighting && r.viewMask == 3 && list != 4;
        if (sourceLighting && !noClip) m.EnableKeyword("IDAS_NATIVE_SOURCE_COURSE"); else m.DisableKeyword("IDAS_NATIVE_SOURCE_COURSE");
        if (noClip) m.EnableKeyword("IDAS_NATIVE_SOURCE_NOCLIP"); else m.DisableKeyword("IDAS_NATIVE_SOURCE_NOCLIP");
    }
    private int SourceCullMode(SceneRange r) {
        bool original = (r.flags & 1) != 0;
        bool actorCull = !diagnosticActorCullBaseline && ((r.flags & 32) != 0 || diagnosticCarCull);
        return original && (IsCourseGeometry(r) || actorCull) && (r.flags & 4) == 0 && !diagnosticCullBaseline
            ? (int)((r.isp >> 27) & 3) : 0;
    }
    private static void ConfigureSourceWords(Material m, SceneRange r, int cullMode) {
        // SetInt aliases SetFloat in Unity. Source material words require the
        // true integer setter or their low bits are lost above2^24.
        m.SetInteger(PcwId, unchecked((int)r.pcw)); m.SetInteger(TspId, unchecked((int)r.tsp)); m.SetInteger(GmpId, unchecked((int)r.gmp));
        m.SetInteger(OriginalId, (int)(r.flags & 1)); m.SetInteger(EmissiveId, (int)((r.flags >> 1) & 1)); m.SetInteger(BillboardId, (int)((r.flags >> 2) & 1));
        m.SetInteger(CourseLightRangeId, r.lightScope != 0 ? 1 : 0); m.SetInteger(LightScopeId, (int)r.lightScope); m.SetInteger(ViewMaskId, (int)r.viewMask);
        uint g = r.gloss & 255; m.SetFloat(GlossCoefficientId, (1 + (g & 31) / 32f) * Mathf.Pow(2, (int)(g >> 5) - 1));
        var direction = r.lightDirection; direction.w = (r.flags & 8) != 0 ? 1 : 0; m.SetVector(LightOverrideId, direction);
        m.SetInteger(CourseCullModeId, cullMode);
    }
    private void ConfigureDepthSourceWords(Material m, SceneRange r) {
        // Colour variants can compile out these uniforms. The alpha-depth
        // shader still needs all source words to compute original coverage.
        ConfigureSourceWords(m, r, SourceCullMode(r));
        m.DisableKeyword("IDAS_NATIVE_SOURCE_COURSE");
        m.DisableKeyword("IDAS_NATIVE_SOURCE_NOCLIP");
    }
    // Diagnostic only: when a dictionary is installed, count the depth modes
    // the source materials ask for in one frame.
    internal static System.Collections.Generic.Dictionary<string,int> DepthCensus;
    private static void CountDepthMode(SceneRange r)
    {
        // Count source submissions even when cached materials need no setters.
        if (DepthCensus == null || (r.flags & 1) == 0) return;
        uint list = (r.pcw >> 24) & 7, compare = list == 2 ? 6 : r.isp >> 29;
        uint zw = (uint)(list == 2 ? 0 : list == 4 || ((r.isp >> 26) & 1) == 0 ? 1 : 0);
        uint sb = (r.tsp >> 29) & 7, db = (r.tsp >> 26) & 7;
        string k = "list" + list + " compare" + compare + " zwrite" + zw + " src" + sb + " dst" + db
            + " emissive" + ((r.flags >> 1) & 1);
        DepthCensus.TryGetValue(k, out int n); DepthCensus[k] = n + 1;
    }
    private static BlendMode Factor(uint code, bool source, bool alpha)
    {
        switch (code) {
            case 0: return BlendMode.Zero; case 1: return BlendMode.One;
            case 2: return source ? (alpha ? BlendMode.DstAlpha : BlendMode.DstColor) : (alpha ? BlendMode.SrcAlpha : BlendMode.SrcColor);
            case 3: return source ? (alpha ? BlendMode.OneMinusDstAlpha : BlendMode.OneMinusDstColor) : (alpha ? BlendMode.OneMinusSrcAlpha : BlendMode.OneMinusSrcColor);
            case 4: return BlendMode.SrcAlpha; case 5: return BlendMode.OneMinusSrcAlpha; case 6: return BlendMode.DstAlpha; default: return BlendMode.OneMinusDstAlpha;
        }
    }
    private void UpdateMovingTexture()
    {
        if (movingTextureUnavailable) return;
        uint index; ulong revision; IntPtr argb;
        try
        {
            if (Idas3SceneGetMovingTexture(out index, out revision, out argb) == 0 || argb == IntPtr.Zero || index >= textureRecords.Length)
            {
                movingTexture = uint.MaxValue; movingPixels = IntPtr.Zero; return;
            }
        }
        catch (EntryPointNotFoundException) { movingTextureUnavailable = true; return; }
        bool repaint = index != movingTexture || revision != movingRevision;
        movingTexture = index; movingRevision = revision; movingPixels = argb;
        if (!repaint) return;
        foreach (var entry in textureCache)
        {
            if ((uint)(entry.Key >> 32) != index || entry.Value == null || !entry.Value.isReadable) continue;
            SetSourcePixels(entry.Value, argb, textureRecords[index].pixelCount);
            entry.Value.Apply(true, false);
        }
    }
    private static unsafe void SetSourcePixels(Texture2D texture, IntPtr argb, ulong count)
    {
        var pixels = NativeArrayUnsafeUtility.ConvertExistingDataToNativeArray<uint>(argb.ToPointer(), checked((int)count), Allocator.None);
#if ENABLE_UNITY_COLLECTIONS_CHECKS
        var safety = AtomicSafetyHandle.Create(); NativeArrayUnsafeUtility.SetAtomicSafetyHandle(ref pixels, safety);
#endif
        try { texture.SetPixelData(pixels, 0); }
        finally
        {
#if ENABLE_UNITY_COLLECTIONS_CHECKS
            AtomicSafetyHandle.Release(safety);
#endif
        }
    }
    private Texture Texture(uint id, uint sampler)
    {
        if (id >= textureRecords.Length) return Texture2D.whiteTexture;
        ulong key = ((ulong)id << 32) | sampler;
        if (textureCache.TryGetValue(key, out var ready)) return ready;
        Idas3.Multiplayer.Idas3OnlineTransportPump.KeepAliveDuringNativeLoad();
        var image = textureRecords[id];
        if (image.width == 0 || image.height == 0 || image.width > 2048 || image.height > 2048 || image.argb == IntPtr.Zero ||
            image.pixelCount != (ulong)image.width * image.height || image.pixelCount > 4194304)
            throw new InvalidOperationException("Invalid Unity source texture.");
        var texture = new Texture2D((int)image.width, (int)image.height, TextureFormat.BGRA32, true, true) { name = "Original texture " + id + " sampler " + sampler };
        // The original bank carries mip0 only; native D3D GenerateMips builds
        // the rest. LoadRawTextureData expects the ENTIRE allocated mip chain.
        bool moving = id == movingTexture && movingPixels != IntPtr.Zero;
        try { SetSourcePixels(texture, moving ? movingPixels : image.argb, image.pixelCount); }
        catch { Destroy(texture); throw; }
        texture.wrapModeU = (sampler & 1) != 0 ? TextureWrapMode.Clamp : (sampler & 4) != 0 ? TextureWrapMode.Mirror : TextureWrapMode.Repeat;
        texture.wrapModeV = (sampler & 2) != 0 ? TextureWrapMode.Clamp : (sampler & 8) != 0 ? TextureWrapMode.Mirror : TextureWrapMode.Repeat;
        // Point-sampled source materials crawl above the cabinet resolution,
        // which the per-pixel alternation map shows as a fine speckle over the
        // rock face, the guardrails and the road ahead.
        bool filtered = (sampler & 16) != 0 || Screen.height > 480;
        texture.filterMode = filtered ? FilterMode.Trilinear : FilterMode.Point;
        texture.anisoLevel = filtered ? 16 : 1;
        texture.Apply(true, !moving); textureCache.Add(key, texture); return texture;
    }
    private static Matrix4x4 NativeMatrix(float[] words, int offset)
    {
        var matrix = new Matrix4x4(); for (int row = 0; row < 4; ++row) for (int col = 0; col < 4; ++col) matrix[row, col] = words[offset + col * 4 + row]; return matrix;
    }
    // Geometry ownership is independent of the original light-array scope.
    // The opening has authored course meshes but uses its own fallback lights.
    private bool IsCourseGeometry(SceneRange r) => r.lightScope == 1 ||
        ((r.flags & 16) != 0 && !diagnosticIntroFoliageBaseline);
    // Opt-in visual probe: source geometry and its captured lighting stay fixed.
    // Only the main clip/culling camera changes, so opposing sides of the same
    // authored foliage can be compared without moving the physics actor.
    public void SetDiagnosticCameraPose(Vector3 eye, Vector3 target)
    {
        var args = Environment.GetCommandLineArgs();
        if (Array.IndexOf(args, "-idas3-scene-cull-check") < 0 &&
            Array.IndexOf(args, "-idas3-scene-intro-check") < 0 &&
            Array.IndexOf(args, "-idas3-scene-car-door-check") < 0 &&
            Array.IndexOf(args, "-idas3-scene-intro-foliage-check") < 0 &&
            Array.IndexOf(args, "-idas3-sadamine-boundary-check") < 0)
            throw new InvalidOperationException("Diagnostic camera requires the isolated culling check.");
        if ((target-eye).sqrMagnitude < .001f) throw new ArgumentException("Degenerate diagnostic camera.");
        diagnosticEye=eye;diagnosticTarget=target;diagnosticCameraPose=true;
    }
    public void ClearDiagnosticCameraPose() { diagnosticCameraPose=false; }
    public void SetDiagnosticCourseLampVisibility(bool enabled,bool carOnly=false)
    {
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-hakone-smoke")<0)
            throw new InvalidOperationException("Lamp capture requires the isolated Hakone smoke check.");
        if(enabled){framesBuffer.SetData(frameVectors,0,0,frameVectors.Length);return;}
        var sample=(Vector4[])frameVectors.Clone();
        for(int view=0;view<2;view++){
            if(carOnly)sample[view*23+7].w=0;
            else for(int row=14;row<22;row++)sample[view*23+row].w=0;
        }
        framesBuffer.SetData(sample,0,0,sample.Length);
    }
    private void ApplyDiagnosticCamera(ref SceneCamera camera)
    {
        var oldView=NativeMatrix(Array.ConvertAll(lightWords, BitConverter.Int32BitsToSingle),0);
        var projection=NativeMatrix(frameWords,0)*oldView.inverse;
        Vector3 z=(diagnosticEye-diagnosticTarget).normalized;
        Vector3 x=Vector3.Cross(Vector3.up,z).normalized,y=Vector3.Cross(z,x);
        var view=Matrix4x4.identity;
        view.SetRow(0,new Vector4(x.x,x.y,x.z,-Vector3.Dot(x,diagnosticEye)));
        view.SetRow(1,new Vector4(y.x,y.y,y.z,-Vector3.Dot(y,diagnosticEye)));
        view.SetRow(2,new Vector4(z.x,z.y,z.z,-Vector3.Dot(z,diagnosticEye)));
        var vp=projection*view;
        for(int row=0;row<4;++row)for(int col=0;col<4;++col)frameWords[col*4+row]=vp[row,col];
        camera.eye=diagnosticEye;camera.target=diagnosticTarget;camera.up=y;
        for(int i=0;i<3;++i){frameWords[16+i]=diagnosticEye[i];frameWords[32+i]=x[i];frameWords[36+i]=y[i];}
    }
    private static SceneCamera ExpandMainViewport(SceneCamera c, uint width, uint height, float[] words)
    {
        if (width == 0 || height == 0 || c.viewport.z <= 0 || c.viewport.w <= 0)
            throw new InvalidOperationException("Invalid original main camera viewport.");
        if (c.viewport.x == 0 && c.viewport.y == 0 && c.viewport.z == width && c.viewport.w == height)
            return c; // Ordinary race/demo projection remains bit-identical.
        // A panel aperture is a hole in a menu screen, not a narrow window onto
        // the world: widening it would spill the car across the whole screen.
        if ((c.leftHanded & 2) != 0) return c;
        float sx = c.viewport.z / width, sy = c.viewport.w / height;
        float tx = (2 * c.viewport.x + c.viewport.z) / width - 1;
        float ty = 1 - (2 * c.viewport.y + c.viewport.w) / height;
        // Native row-vector VP: x' = sx*x + tx*w, y' = sy*y + ty*w.
        // Converting either result to output pixels produces the SAME position
        // and object proportions as the original smaller viewport. The extra
        // window area reveals additional world instead of stretching/cropping.
        // Including tx/ty also preserves an authored off-center aperture.
        for (int row = 0; row < 4; ++row) {
            int i = row * 4;
            words[i] = sx * words[i] + tx * words[i + 3];
            words[i + 1] = sy * words[i + 1] + ty * words[i + 3];
        }
        c.verticalFov = (float)(2 * Math.Atan(Math.Tan(c.verticalFov * .5) / sy));
        c.aspect *= sy / sx;
        c.viewport = new Vector4(0, 0, width, height);
        return c;
    }
    private void SetCamera(Camera camera, SceneCamera c, int view, Color clear, uint width, uint height)
    {
        camera.enabled = true; camera.backgroundColor = clear;
        camera.transform.SetPositionAndRotation(c.eye, Quaternion.LookRotation(c.target - c.eye, c.up));
        camera.fieldOfView = c.verticalFov * Mathf.Rad2Deg; camera.aspect = c.aspect; camera.nearClipPlane = c.nearClip; camera.farClipPlane = c.farClip;
        camera.rect = new Rect(ViewportRect.x + c.viewport.x / width * ViewportRect.width,
            ViewportRect.y + (1 - (c.viewport.y + c.viewport.w) / height) * ViewportRect.height,
            c.viewport.z / width * ViewportRect.width, c.viewport.w / height * ViewportRect.height);
        if(view==1){
            var rect=camera.rect;float scale=HudOptions.HudGroupScale(4);
            var offset=HudOptions.HudOffset(4);
            camera.rect=new Rect(.5f+(rect.x-.5f)*scale+offset.x,1f+(rect.y-1f)*scale-offset.y,rect.width*scale,rect.height*scale);
        }
        Buffer.BlockCopy(lightWords, view * 4 * 156 * 4, viewWordsScratch, 0, 64);
        var viewWords = viewWordsScratch;
        var matrix = NativeMatrix(viewWords, 0); var viewProjection = NativeMatrix(frameWords, view * 92);
        camera.worldToCameraMatrix = matrix; camera.projectionMatrix = viewProjection * matrix.inverse; camera.cullingMatrix = viewProjection;
    }
    private void UpdateLampObjects()
    {
        for (int i = 0; i < lampObjects.Length; ++i)
        {
            int row = (14 + i) * 4;
            if (lampObjects[i] == null) {
                var obj = new GameObject("Course lamp " + i); obj.transform.SetParent(owners[1], false);
                var light = obj.AddComponent<Light>(); light.type = LightType.Point; light.shadows = LightShadows.None;
                light.color = new Color(1, .91f, .76f); light.intensity = 1.6f; lampObjects[i] = light;
            }
            var lamp = lampObjects[i]; lamp.enabled = frameWords[row + 3] > 0;
            lamp.transform.position = new Vector3(frameWords[row], frameWords[row + 1], frameWords[row + 2]); lamp.range = lamp.enabled ? 1 / Mathf.Sqrt(frameWords[row + 3]) : 0;
            // Original materials evaluate these captured lights themselves;
            // Unity Light objects are inspectable scene controls, not a second
            // additive pass over source ELAN/light-projection illumination.
        }
    }
    private void OnDestroy()
    {
        Camera.onPreRender -= BeforeCamera;
        ClearSharedDepthMaterials();
        if (opaqueAlphaDepth != null) {
            if (main) main.RemoveCommandBuffer(CameraEvent.BeforeForwardOpaque, opaqueAlphaDepth);
            opaqueAlphaDepth.Release(); opaqueAlphaDepth = null;
        }
        if (mirrorAlphaDepth != null) {
            if (mirror) mirror.RemoveCommandBuffer(CameraEvent.BeforeForwardOpaque, mirrorAlphaDepth);
            mirrorAlphaDepth.Release(); mirrorAlphaDepth = null;
        }
        if (fastMain != null) { if (main) main.RemoveCommandBuffer(CameraEvent.AfterForwardOpaque, fastMain); fastMain.Release(); fastMain = null; }
        if (fastMirror != null) { if (mirror) mirror.RemoveCommandBuffer(CameraEvent.AfterForwardOpaque, fastMirror); fastMirror.Release(); fastMirror = null; }
        ChooseWorkers(false);
        if (keepMirror != null) { if (mirror) mirror.RemoveCommandBuffer(CameraEvent.AfterForwardAlpha, keepMirror); keepMirror.Release(); keepMirror = null; }
        if (fastWanted) { FastClose(); Idas3ImportedDraw.SetAvailable(false, true); }
        framesBuffer?.Release(); lightsBuffer?.Release(); fogBuffer?.Release();
        if (sceneIndexScratch.IsCreated) sceneIndexScratch.Dispose();
        foreach (var item in objects) {
            if (item.vertexCache.IsCreated) item.vertexCache.Dispose();
            if (item.material != null) Destroy(item.material);
            if (diagnosticDepthMaterialBaseline && item.depthMaterial != null) Destroy(item.depthMaterial);
            if (item.mesh != null) Destroy(item.mesh);
        }
        foreach (var texture in textureCache.Values) if (texture != null) Destroy(texture);
        if (worldRoot != null) Destroy(worldRoot.gameObject);
        if (mirror != null) Destroy(mirror.gameObject); if (backdrop != null) Destroy(backdrop.gameObject);
        if (canvasClear != null) Destroy(canvasClear.gameObject);
    }
}
