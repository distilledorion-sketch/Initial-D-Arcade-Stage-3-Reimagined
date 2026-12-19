using System;
using System.IO;
using System.Runtime.InteropServices;
using Idas3.Multiplayer;
using UnityEngine;
using Run = Idas3.Multiplayer.Idas3LiveStream.Run;

// The title and the live presentation share one game window. The driver only
// copies a small pose at 15 Hz. No spectator ever controls a simulated car.
internal sealed class Idas3LiveAttract : IDisposable
{
    const string Library="Idas3Unity";
    enum Phase { Inactive, Buffer, Ready }
    [DllImport(Library,CallingConvention=CallingConvention.Cdecl)] static extern Phase Idas3LiveAttractPhase();
    [DllImport(Library,CallingConvention=CallingConvention.Cdecl)] static extern int Idas3LiveRead(out Run run,int size);
    [DllImport(Library,CallingConvention=CallingConvention.Cdecl)] static extern int Idas3LiveStart(ref Run run,int size);
    [DllImport(Library,CallingConvention=CallingConvention.Cdecl)] static extern int Idas3LiveOverlay(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string name,int level,int announce);
    [DllImport(Library,CallingConvention=CallingConvention.Cdecl)] static extern int Idas3LivePose(ref Run run,int size,double tick,int width,int height,out int shot);
    [DllImport(Library,CallingConvention=CallingConvention.Cdecl)] static extern int Idas3SceneReplaySession(int open);
    [DllImport(Library,CallingConvention=CallingConvention.Cdecl)] static extern int Idas3SceneInitialize(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string assets,[MarshalAs(UnmanagedType.LPUTF8Str)] string saves,int width,int height);

    readonly Idas3SceneGame host;
    readonly Idas3LiveStream stream=new Idas3LiveStream();
    readonly Action<byte[],int,double> receive;
    readonly byte[] output=new byte[Idas3LiveStream.Limit];
    readonly string assets,storage;
    Idas3EosTransport transport;
    IIdas3LiveLink link;
    Idas3SceneRenderer scene;
    Idas3UnityUi overlay;
    int overlayWidth,overlayHeight;
    int announced;
    Camera[] previouslyEnabled;
    double nextSend,retryAt,openedAt,nextDraw;
    bool ownsSession;
    Run last;
    int length;
    uint activeSession;
    internal bool Active => ownsSession;
    internal int CameraShot { get; private set; }
    internal double LastTick { get; private set; }
    internal Idas3LiveAttract(Idas3SceneGame game,string assets,string saves)
    {
        host=game; this.assets=assets;
        storage=Path.Combine(saves,"live-attract","replay-viewer-session");
        receive=stream.Receive;
    }
    internal bool Tick(bool canWatch,bool canDrive)
    {
        var session=host.MultiplayerSession;
        var online=session.OnlineTransport;
        double now=Time.realtimeSinceStartupAsDouble;
        try {
            if (online!=transport) {
                Stop(); link?.Dispose(); link=null; transport=online;
            }
            if (now<retryAt || online==null || !online.CanSpectate || (!canWatch&&!canDrive)) {
                if (link!=null) Stop();
                return false;
            }
            if (link==null) link=new Idas3LiveLink(online);
            return UpdateFeed(canWatch,canDrive,online.LocalName,now);
        } catch (Exception e) {
            Fail(e,now); return false;
        }
    }
    void Fail(Exception e,double now)
    {
        retryAt=now+45;
        Debug.LogWarning("Live attract unavailable. Returning to the regular demo. "+e.Message);
        Stop();
    }
    bool UpdateFeed(bool watch,bool driving,string name,double now)
    {
        if (driving) {
            if (Active) CloseView();
            if (now<nextSend) return false;
            nextSend=now+1.0/15;
            if (Idas3LiveRead(out var run,Idas3LiveStream.Size)!=1 || !run.Valid) { Stop(); return false; }
            if (length==0 || !last.SameRace(run) || run.tick<last.tick) {
                link.Stop();
                uint id=unchecked((uint)Guid.NewGuid().GetHashCode())|1u;
                length=Idas3LiveStream.Begin(output,id,name,host.MultiplayerSession.LiveDriverLevel(run.car));
                if (length==0) { retryAt=now+5; return false; }
            }
            last=run;
            link.Poll(true,false,now,receive);
            if (link.HasViewers) {
                Idas3LiveStream.Write(output,run);
                link.Broadcast(output,length);
            }
            return false;
        }
        length=0;
        // The native title clock owns the cut. A feed can connect early,
        // but cannot interrupt the opening, rankings or card explanation.
        var phase=watch ? (Active ? Phase.Ready : Idas3LiveAttractPhase()) : Phase.Inactive;
        if (phase==Phase.Inactive) { Stop(); return false; }
        link.Poll(false,true,now,receive);
        if (phase==Phase.Buffer) return false;
        if (!stream.Sample(now,out var frame,out var tick) || Active && activeSession!=stream.Session) {
            Stop();
            return false;
        }
        if (!Active) Open(ref frame);
        if (now>=nextDraw) {
            Render(ref frame,tick,now-openedAt);
            nextDraw=now+1.0/65;
        }
        return true;
    }
    static void Require(int result)
    {
        if (result!=1) throw new InvalidOperationException(Idas3Native.Error());
    }
    void Open(ref Run frame)
    {
        previouslyEnabled=Array.FindAll(host.GetComponentsInChildren<Camera>(true),c=>c.enabled);
        host.SetReplayPresentation(true);
        try {
            Require(Idas3SceneReplaySession(1)); ownsSession=true;
            foreach (var c in previouslyEnabled) c.enabled=false;
            Require(Idas3SceneInitialize(assets,storage,Screen.width,Screen.height));
            Require(Idas3LiveStart(ref frame,Idas3LiveStream.Size));
            var world=new GameObject("Live attract camera");
            var camera=world.AddComponent<Camera>();
            camera.clearFlags=CameraClearFlags.SolidColor; camera.backgroundColor=Color.black;
            scene=world.AddComponent<Idas3SceneRenderer>();
            scene.Initialize(camera); scene.ShowGameHud=false; scene.HudOptions=host.GameOptions.Current;
            overlay=world.AddComponent<Idas3UnityUi>();
            overlay.Initialize(camera);
            overlayWidth=0;
            Require(Idas3SceneReplaySession(2));
            openedAt=Time.realtimeSinceStartupAsDouble; nextDraw=0; activeSession=stream.Session;
        } catch { CloseView(); throw; }
    }
    void Render(ref Run frame,double tick,double seconds)
    {
        // Only the announcement flashes on a timer. The course owns every cut.
        float phase=(float)(Math.Max(0,seconds)%18);
        Require(Idas3SceneReplaySession(3));
        try {
            Require(Idas3LivePose(ref frame,Idas3LiveStream.Size,tick,Screen.width,Screen.height,out var shot));
            CameraShot=shot;
            scene.ApplyFrame(); LastTick=tick;
            // Retain the arcade UI command buffer between banner changes.
            int announce=phase>=4 ? 0 : phase%1f<.6f ? 1 : 2;
            if (overlayWidth!=Screen.width || overlayHeight!=Screen.height || announced!=announce) {
                Require(Idas3LiveOverlay(stream.Name,stream.Level,announce));
                overlay.ApplyFrame(liveOverlay:true);
                overlayWidth=Screen.width; overlayHeight=Screen.height; announced=announce;
            }
        } finally { Require(Idas3SceneReplaySession(2)); }
    }
    void CloseView()
    {
        if (scene!=null) {
            scene.gameObject.SetActive(false); UnityEngine.Object.Destroy(scene.gameObject); scene=null; overlay=null;
        }
        if (ownsSession) { Idas3SceneReplaySession(0); ownsSession=false; }
        if (previouslyEnabled!=null) {
            foreach (var c in previouslyEnabled) if (c!=null) c.enabled=true;
            previouslyEnabled=null;
            host.SetReplayPresentation(false);
        }
    }
    internal void Stop()
    {
        if (Active) CloseView();
        stream.Clear(); length=0;
        link?.Stop();
    }
    public void Dispose() { Stop(); link?.Dispose(); link=null; }

}
