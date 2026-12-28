using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using UnityEngine;
using UnityEngine.Rendering;

// Hands an added track's scenery to Idas3Draw.dll, which draws the same meshes,
// textures and shader without one Unity renderer per object. The course keeps
// deciding what is shown; while this owns it, the Unity objects are asleep.
internal sealed unsafe class Idas3ImportedDraw
{
    [StructLayout(LayoutKind.Sequential)] struct Look {
        public fixed float v[44]; public IntPtr texture, shadow, cells, lights;
        public uint sampler, shadowSampler, queue, blend, zwrite, coverage, geometry, faces, plain, reserved;
    }
    [StructLayout(LayoutKind.Sequential)] struct Placed { public fixed float m[12]; public uint material; public int part; public uint visible, facing; public float scale, x, z, pad; }
    [StructLayout(LayoutKind.Sequential)] struct Attribute { public int semantic, format, components, stream, offset; }
    const string Library = "Idas3Draw";
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)] static extern void SceneryBegin();
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)] static extern int SceneryPart(IntPtr[] streams, int[] strides, int streamCount, Attribute[] attributes, int attributeCount, IntPtr index, int wide, uint first, uint count, uint baseVertex, float[] bounds);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)] static extern int SceneryLooks(Look[] looks, int count);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)] static extern int SceneryTint(Look[] looks, int count);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)] static extern int SceneryPlace(int[] at, Placed[] items, int changed, int total);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)] static extern void SceneryAttach(int slot, float* eye);

    // Set by the scene renderer: whether quick drawing works, and which lifetime of it.
    internal static bool Available { get; private set; }
    static int generation;
    static Idas3ImportedDraw owner;
    internal static void SetAvailable(bool value, bool closed = false) { Available = value; if (closed) { ++generation; owner = null; } }
    internal static void Attach(int slot)
    {
        if (owner != null && owner.shown) { fixed (Vector3* eye = &owner.eyePosition) SceneryAttach(slot, (float*)eye); }
        else SceneryAttach(slot, null);
    }

    // Billboards turn to the main camera, the sky moves with it, everything else stands still.
    internal enum Mode : uint { Still = 0, Facing = 1, Sky = 2 }
    sealed class Item { public MeshRenderer renderer; public MeshFilter filter; public Transform transform; public GameObject parent; public Mode mode; }
    readonly List<Item> items = new List<Item>();
    readonly Dictionary<MeshRenderer, int> places = new Dictionary<MeshRenderer, int>();
    readonly HashSet<GameObject> asleep = new HashSet<GameObject>();
    readonly Dictionary<Mesh, int> parts = new Dictionary<Mesh, int>();
    readonly Dictionary<Material, int> lookIndex = new Dictionary<Material, int>();
    readonly HashSet<int> changed = new HashSet<int>();
    IList<Material> materials; Look[] looks; ComputeBuffer cells, lights;
    int takenGeneration = -1; bool shown, allChanged, tintChanged, looksChanged, refused; Vector3 eyePosition;
    internal bool Active => owner == this && takenGeneration == generation && Available;
    internal bool Sleeping(GameObject item) => asleep.Contains(item);
    internal bool Refused => refused;
    internal bool Asleep => asleep.Count != 0;
    internal bool HasItems => items.Count != 0;
    internal void Hide() { shown = false; }

    static float Anisotropy(Texture texture) => QualitySettings.anisotropicFiltering == AnisotropicFiltering.Disable ? 1 :
        QualitySettings.anisotropicFiltering == AnisotropicFiltering.ForceEnable && texture.anisoLevel > 0 ? Mathf.Clamp(texture.anisoLevel, 9, 16) : Mathf.Clamp(texture.anisoLevel, 1, 16);
    static uint Sampler(Texture texture) => texture == null ? 1u : (uint)Anisotropy(texture) | (uint)texture.wrapModeU << 8 | (uint)texture.wrapModeV << 12;
    static void Put(ref Look look, int row, Vector4 value) { fixed (float* v = look.v) { v[row * 4] = value.x; v[row * 4 + 1] = value.y; v[row * 4 + 2] = value.z; v[row * 4 + 3] = value.w; } }
    static void ReadWords(Material m, ref Look l)
    {
        Put(ref l, 0, new Vector4(m.GetFloat("_ImportedCoverage"), m.GetFloat("_ImportedCutoff"), m.GetFloat("_ImportedHasShadow"), m.GetFloat("_ImportedSky")));
        Put(ref l, 1, new Vector4(m.GetFloat("_ImportedNight"), m.GetFloat("_ImportedShadowOnly"), m.GetFloat("_ImportedShadowUv"), m.GetFloat("_ImportedAuthoredNormals")));
        Put(ref l, 2, m.GetVector("_ImportedAreaFog")); Put(ref l, 3, m.GetVector("_ImportedAreaFogColor"));
        Put(ref l, 4, new Vector4(m.GetFloat("_ImportedPs2Lighting"), m.HasFloat("_ImportedSponsorSigns") ? m.GetFloat("_ImportedSponsorSigns") : 0, m.GetFloat("_TrackSurface"), 0));
        Put(ref l, 5, m.GetVector("_ImportedLampGrid")); Put(ref l, 6, m.GetVector("_ImportedNightAmbient")); Put(ref l, 7, m.GetVector("_ImportedUntexturedShadow"));
        Put(ref l, 8, m.GetVector("_ImportedSunDirection")); Put(ref l, 9, m.GetVector("_ImportedFogColor")); Put(ref l, 10, m.GetVector("_ImportedFogRange"));
    }
    bool ReadLooks()
    {
        for (int i = 0; i < looks.Length; ++i) {
            var m = materials[i]; var l = new Look(); ReadWords(m, ref l);
            var texture = m.mainTexture; var shadow = m.GetTexture("_ImportedShadowTex");
            l.texture = texture != null ? texture.GetNativeTexturePtr() : IntPtr.Zero; l.shadow = shadow != null ? shadow.GetNativeTexturePtr() : IntPtr.Zero;
            l.sampler = Sampler(texture); l.shadowSampler = Sampler(shadow);
            l.cells = cells != null ? cells.GetNativeBufferPtr() : IntPtr.Zero; l.lights = lights != null ? lights.GetNativeBufferPtr() : IntPtr.Zero;
            var from = (BlendMode)(int)m.GetFloat("_SrcBlend"); var to = (BlendMode)(int)m.GetFloat("_DstBlend");
            if (from == BlendMode.One && to == BlendMode.Zero) l.blend = 0;
            else if (from == BlendMode.SrcAlpha && to == BlendMode.OneMinusSrcAlpha) l.blend = 1;
            else if (from == BlendMode.DstColor && to == BlendMode.Zero) l.blend = 2;
            else return false;
            if (m.GetFloat("_ZTest") != 4) return false;
            bool direct = m.shader.name == "IDAS3/Original Scene Direct Material";
            l.queue = (uint)m.renderQueue; l.zwrite = m.GetFloat("_ZWrite") != 0 ? 1u : 0; l.coverage = m.GetFloat("_AlphaToMask") != 0 ? 1u : 0; l.geometry = direct ? 0u : 1;
            l.faces = direct && m.IsKeywordEnabled("IDAS_IMPORTED_VERTEX_FACES") ? 1u : 0; l.plain = direct && m.IsKeywordEnabled("IDAS_IMPORTED_OPAQUE_PLAIN") ? 1u : 0;
            looks[i] = l;
        }
        return SceneryLooks(looks, looks.Length) == 1;
    }
    bool AddPart(Mesh mesh)
    {
        if (mesh == null || parts.ContainsKey(mesh)) return true;
        if (mesh.vertexCount == 0 || mesh.GetIndexCount(0) == 0) { parts.Add(mesh, -1); return true; }
        int count = mesh.vertexBufferCount; var streams = new IntPtr[count]; var strides = new int[count];
        for (int i = 0; i < count; ++i) { streams[i] = mesh.GetNativeVertexBufferPtr(i); strides[i] = mesh.GetVertexBufferStride(i); }
        var source = mesh.GetVertexAttributes(); var attributes = new Attribute[source.Length];
        for (int i = 0; i < source.Length; ++i) attributes[i] = new Attribute { semantic = (int)source[i].attribute, format = (int)source[i].format, components = source[i].dimension, stream = source[i].stream, offset = mesh.GetVertexAttributeOffset(source[i].attribute) };
        var shape = mesh.GetSubMesh(0); var b = mesh.bounds;
        int part = SceneryPart(streams, strides, count, attributes, attributes.Length, mesh.GetNativeIndexBufferPtr(), mesh.indexFormat == IndexFormat.UInt32 ? 1 : 0,
            (uint)shape.indexStart, (uint)shape.indexCount, (uint)shape.baseVertex, new[] { b.center.x, b.center.y, b.center.z, b.extents.x, b.extents.y, b.extents.z });
        if (part < 0) return false;
        parts.Add(mesh, part); return true;
    }
    internal void Add(MeshRenderer renderer, Mode mode)
    {
        places.Add(renderer, items.Count);
        items.Add(new Item { renderer = renderer, filter = renderer.GetComponent<MeshFilter>(), transform = renderer.transform, parent = renderer.transform.parent.gameObject, mode = mode });
    }
    internal bool Take(IList<Mesh> meshes, IList<Material> all, ComputeBuffer lampCells, ComputeBuffer lampLights)
    {
        materials = all; cells = lampCells; lights = lampLights; parts.Clear(); lookIndex.Clear(); looks = new Look[all.Count];
        for (int i = 0; i < all.Count; ++i) lookIndex[all[i]] = i;
        SceneryBegin(); owner = this; takenGeneration = generation;
        bool good = ReadLooks(); for (int i = 0; good && i < meshes.Count; ++i) good = AddPart(meshes[i]);
        if (!good) { Debug.Log("IDAS3 quick drawing left this track's scenery to Unity."); Release(); refused = true; return false; }
        foreach (var item in items) { asleep.Add(item.renderer.gameObject); item.renderer.gameObject.SetActive(false); }
        allChanged = true; tintChanged = looksChanged = false; return true;
    }
    // Gives everything back to Unity's own renderers.
    internal void Release()
    {
        if (owner == this) { SceneryBegin(); owner = null; }
        foreach (var item in items) if (item.renderer != null) item.renderer.gameObject.SetActive(true);
        Forget();
    }
    // The course is unloading: its objects go away anyway.
    internal void Clear() { if (owner == this) { SceneryBegin(); owner = null; } Forget(); refused = false; items.Clear(); places.Clear(); parts.Clear(); lookIndex.Clear(); materials = null; cells = lights = null; }
    void Forget() { asleep.Clear(); changed.Clear(); allChanged = tintChanged = looksChanged = shown = false; takenGeneration = -1; }
    internal void Changed(MeshRenderer renderer, Mode mode) { if (asleep.Count != 0 && places.TryGetValue(renderer, out int at)) { items[at].mode = mode; changed.Add(at); } else if (places.TryGetValue(renderer, out at)) items[at].mode = mode; }
    internal void AllChanged() { allChanged = true; }
    internal void LooksChanged() { looksChanged = true; }
    internal void TintChanged() { tintChanged = true; }
    internal void AreaFog(Vector4 fog, Vector4 color)
    {
        if (looks == null || asleep.Count == 0) return;
        for (int i = 0; i < looks.Length; ++i) { Put(ref looks[i], 2, fog); Put(ref looks[i], 3, color); }
        fogChanged = true;
    }
    bool fogChanged;
    void Describe(int at, ref Placed p)
    {
        var item = items[at]; var mesh = item.filter.sharedMesh; var material = item.renderer.sharedMaterial;
        p.part = mesh != null && parts.TryGetValue(mesh, out int part) ? part : -1; p.material = 0; p.visible = 0;
        if (p.part < 0 || material == null || !lookIndex.TryGetValue(material, out int look)) return;
        p.material = (uint)look; p.visible = item.renderer.enabled && item.parent.activeInHierarchy ? 1u : 0; p.facing = (uint)item.mode;
        var matrix = item.transform.localToWorldMatrix; p.scale = item.transform.localScale.x;
        fixed (float* m = p.m) for (int row = 0; row < 3; ++row) for (int column = 0; column < 4; ++column) m[row * 4 + column] = matrix[row, column];
    }
    static Placed[] work = new Placed[256]; static int[] workAt = new int[256];
    // Once per frame while the course is loaded.
    internal void Show(bool visible, Vector3 eye)
    {
        shown = visible; eyePosition = eye; if (!visible) return;
        bool good = true;
        if (looksChanged) good = ReadLooks();
        else if (tintChanged || fogChanged) {
            if (tintChanged) for (int i = 0; i < looks.Length; ++i) ReadWords(materials[i], ref looks[i]);
            good = SceneryTint(looks, looks.Length) == 1;
        }
        looksChanged = tintChanged = fogChanged = false;
        int count = allChanged ? items.Count : changed.Count;
        if (good && count != 0) {
            if (work.Length < count) { work = new Placed[count]; workAt = new int[count]; }
            int n = 0;
            if (allChanged) for (; n < count; ++n) Describe(n, ref work[n]);
            else foreach (int at in changed) { workAt[n] = at; Describe(at, ref work[n++]); }
            good = SceneryPlace(allChanged ? null : workAt, work, count, items.Count) == 1;
        }
        allChanged = false; changed.Clear();
        if (!good) { Debug.Log("IDAS3 quick drawing gave this track's scenery back to Unity."); Release(); refused = true; }
    }
}
