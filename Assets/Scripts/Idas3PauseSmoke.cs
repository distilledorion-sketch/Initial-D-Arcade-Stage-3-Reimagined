using System;
using System.Collections;
using System.Collections.Generic;
using System.IO;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using UnityEngine;
using Idas3.Multiplayer;

// Explicit isolated diagnostic only. Online checks use two normal LAN clients.
public sealed class Idas3PauseSmoke : MonoBehaviour
{
    private static string pendingRoot;
    private static Idas3PauseSmoke active;
    private Idas3SceneGame host;
    private Idas3GameOptions options;
    private Idas3PauseMenu menu;
    private string root;
    private int checks,pulse;
    private uint padPulse;
    private int focusHeldKey;
    private uint focusHeldButtons;
    private bool FocusGapCheck=>Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-menu-focus-check")>=0;
    private ushort boundStartButtons;
    private bool online,finished,driving;
    private double began;
    private readonly List<Observation> observations=new List<Observation>();
    private readonly List<string> captures=new List<string>();
    private readonly List<int> verifiedControllerResponses=new List<int>();
    private readonly List<float> verifiedSteeringSmoothing=new List<float>();
    private readonly List<CameraObservation> cameraObservations=new List<CameraObservation>();
    private readonly List<FovObservation> fovObservations=new List<FovObservation>();
    private string lastCameraCaptureHash;
    private bool NaturalCameraCheck=>Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-natural-camera-check")>=0;
    private bool FovCheck=>Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-fov-check")>=0;
    private bool SceneOnlyCapture=>Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-pause-scene-only-capture")>=0;
    [Serializable] private class CameraObservation {
        public string name,imageSha256;public uint view,playerRanges;public ulong simulationTicks;
        public Vector3 eye,target,up;public float verticalFov;
    }
    [Serializable] private class FovObservation {
        public uint view;public int percent;public ulong simulationTicks;
        public float authoredFov,actualFov,expectedFov,unityDegrees,projectionError,cullingError,mirrorFov;
        public bool mirrorPresent;public string imageSha256;
    }
    [Serializable] private class Observation {
        public string name;public ulong localTicks,remoteTicks;public long received,sent;
        public uint nativeFlags;public double elapsed;public bool menuOpen,applicationFocused;
    }
    [Serializable] private class Report {
        public bool screenshotsSkipped=Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-pause-no-capture")>=0;
        public bool optionsScreenshotsSkipped=Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-pause-no-capture")>=0||Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-pause-scene-only-capture")>=0;
        public string schema="idas3-pause-options-smoke-v1",applicationVersion=Application.version,error,scope;
        public bool passed,online,shutdownComplete;public int checks;public double seconds;
        public Observation[] observations;public string[] captures;public Idas3GameOptions.Values options;
        public int[] verifiedControllerResponses;
        public float[] verifiedSteeringSmoothing;
        public CameraObservation[] cameras;
        public FovObservation[] fov;
    }
    private sealed class OptionsTestPlatform : Idas3GameOptions.IPlatform {
        public int Width=>1280;public int Height=>720;public int DisplayMode=>0;public double Now=>0;
        public Idas3GameOptions.ResolutionChoice[] Resolutions=>new[]{new Idas3GameOptions.ResolutionChoice(1280,720)};
        public void Apply(Idas3GameOptions.Values previous,Idas3GameOptions.Values next,bool displayChanged){}
    }
    [StructLayout(LayoutKind.Sequential)] private struct NativeOptions {
        public uint size,version;public float masterGain,musicGain,engineGain,effectsGain;
        public uint cameraView,paused,managedPauseOverlay,reserved;
    }
    [DllImport("Idas3Unity",CallingConvention=CallingConvention.Cdecl)] private static extern int Idas3SceneGetOptions(ref NativeOptions value);
    [DllImport("Idas3Unity",CallingConvention=CallingConvention.Cdecl)] private static extern int Idas3SceneGetPreRaceStatus(ref Idas3PreRaceSmoke.PreRaceStatus value);
    public static bool Configure(ref string saves){
        var args=Environment.GetCommandLineArgs();int at=Array.IndexOf(args,"-idas3-pause-smoke");if(at<0)return false;
        if(at+1>=args.Length)throw new ArgumentException("Pause diagnostic needs a new output directory.");
        pendingRoot=Path.GetFullPath(args[at+1]);if(Directory.Exists(pendingRoot)||File.Exists(pendingRoot))throw new IOException("Use a new pause diagnostic directory.");
        Directory.CreateDirectory(pendingRoot);saves=Path.Combine(pendingRoot,"userdata");Directory.CreateDirectory(saves);
        File.WriteAllText(Path.Combine(saves,"settings.txt"),"0 0 0 0 0 1 1 0\n");File.WriteAllText(Path.Combine(saves,"native_selection.txt"),"0 0\n");
        File.WriteAllText(Path.Combine(pendingRoot,"ISOLATED_PAUSE_TEST.txt"),"Private diagnostic saves; no ordinary profile loaded.\n");
        Screen.SetResolution(1200,720,FullScreenMode.Windowed);AudioListener.volume=0;return true;
    }
    public static void Attach(Idas3SceneGame game,Idas3GameOptions settings,Idas3PauseMenu pause){
        if(pendingRoot==null)return;active=game.gameObject.AddComponent<Idas3PauseSmoke>();
        active.host=game;active.options=settings;active.menu=pause;active.root=pendingRoot;active.began=Time.realtimeSinceStartupAsDouble;
        active.StartCoroutine(active.Guard(active.Offline()));
    }
    internal static bool PreparePhysicalInput(ref Idas3ControlBindings.PadState pad){
        if(active==null||active.finished)return false;
        // Controller pause now has one owner: the actual binding mapper. Do
        // not bypass it by adding a raw Start bit after action translation.
        pad=new Idas3ControlBindings.PadState{connected=true,buttons=(ushort)(active.padPulse|active.boundStartButtons|
            (active.host.DiagnosticFocusOverride!=false?active.focusHeldButtons:0))};return true;
    }
    internal static bool PrepareFrame(ref Idas3Native.FrameInput frame){
        if(active==null)return true;if(active.finished)return !active.online;
        if(!active.online){uint focused=frame.flags;frame=new Idas3Native.FrameInput{size=(uint)Marshal.SizeOf<Idas3Native.FrameInput>(),flags=focused,deltaSeconds=Math.Min(Time.unscaledDeltaTime,.25)};
            if(active.driving)frame.SetKey(87);}
        if(active.pulse!=0){frame.SetKey(active.pulse);active.pulse=0;}
        if(active.padPulse!=0){frame.padConnected=1;frame.padButtons|=active.padPulse;active.padPulse=0;}
        if(active.host.DiagnosticFocusOverride!=false){
            if(active.focusHeldKey!=0)frame.SetKey(active.focusHeldKey);
            if(active.focusHeldButtons!=0){frame.padConnected=1;frame.padButtons|=active.focusHeldButtons;}
        }
        return true;
    }
    private void Check(bool ok,string reason){++checks;if(!ok)throw new InvalidOperationException(reason+" flags="+host.Status.flags+" ticks="+host.Status.simulationTicks);}
    private IEnumerator Frames(int count){for(int i=0;i<count;++i)yield return null;}
    private IEnumerator Until(Func<bool> predicate,double seconds,string reason){double end=Time.realtimeSinceStartupAsDouble+seconds;while(!predicate()&&Time.realtimeSinceStartupAsDouble<end)yield return null;Check(predicate(),reason);}
    private IEnumerator Guard(IEnumerator routine){
        var stack=new Stack<IEnumerator>();stack.Push(routine);
        while(stack.Count>0&&!finished){object value=null;Exception failure=null;try{if(!stack.Peek().MoveNext()){stack.Pop();continue;}value=stack.Peek().Current;}catch(Exception e){failure=e;}
            if(failure!=null){Finish(false,failure.ToString());yield break;}if(value is IEnumerator child)stack.Push(child);else yield return value;}
    }
    private void Update(){if(active==this&&!online&&!finished){if(host.Failure!=null)Finish(false,host.Failure);else if(Time.realtimeSinceStartupAsDouble-began>150)Finish(false,"Pause diagnostic timeout.");}}
    private void Observe(string name,Idas3MultiplayerSession session=null){observations.Add(new Observation{name=name,elapsed=Time.realtimeSinceStartupAsDouble-began,
        localTicks=session==null?host.Status.simulationTicks:session.LocalSnapshot.raceTicks,remoteTicks=session==null?0:session.RemoteSnapshot.raceTicks,
        received=session==null?0:session.RemoteSnapshotsReceived,sent=session==null?0:session.SnapshotsSent,nativeFlags=host.Status.flags,menuOpen=menu.IsOpen,applicationFocused=Application.isFocused});}
    private IEnumerator Offline(){
        yield return Frames(5);Check(host.Ready,"Game initialized");host.DiagnosticFocusOverride=true;
        Check(options.Current.controllerResponse==0&&Idas3Native.Idas3SceneGetControllerResponse()==0,"Fresh game did not default to Flycast gamepad response");
        Check(host.ControllerDevices.Select("keyboard"),"Could not isolate injected pause controls");yield return Frames(3);driving=true;pulse=116;
        yield return Until(()=>((host.Status.flags&1)==0)&&host.Status.simulationTicks>200,35,"Offline race did not start");
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-close-opponent-check")>=0){
            yield return CloseOpponentChecks();Finish(true,null);yield break;
        }
        if(FocusGapCheck){yield return FocusGapChecks();Finish(true,null);yield break;}
        if(FovCheck){yield return FovChecks();Finish(true,null);yield break;}
        if(NaturalCameraCheck){yield return NaturalCameraChecks();Finish(true,null);yield break;}
        var wheelState=new Idas3Native.WheelState{size=(uint)Marshal.SizeOf<Idas3Native.WheelState>()};
        Check(wheelState.size==40&&Idas3Native.Idas3SceneGetWheelState(ref wheelState)==1&&wheelState.version==1,"Wheel telemetry native ABI");
        var wheelAgain=new Idas3Native.WheelState{size=40};
        Check(Idas3Native.Idas3SceneGetWheelState(ref wheelAgain)==1&&wheelAgain.simulationTicks==wheelState.simulationTicks,"Reading wheel telemetry advanced the simulation");
        var invalidWheel=new Idas3Native.WheelState{size=39};
        Check(Idas3Native.Idas3SceneGetWheelState(ref invalidWheel)==0,"Wheel telemetry accepted an invalid ABI size");
        pulse=27;yield return Frames(5);Check(menu.IsOpen&&(host.Status.flags&2)!=0,"Escape did not open offline pause");
        wheelState.size=40;Check(Idas3Native.Idas3SceneGetWheelState(ref wheelState)==1&&wheelState.flags==0,"Paused source advertised active force feedback");
        ulong frozen=host.Status.simulationTicks;Observe("offline-paused");yield return new WaitForSecondsRealtime(1.2f);
        Check(host.Status.simulationTicks==frozen,"Offline pause advanced the source solver");Check(menu.BlocksGameInput,"Pause does not block driving input");
        yield return Capture("pause");yield return OptionsChecks();
        menu.SetOpen(false);yield return Until(()=>host.Status.simulationTicks>frozen+30,5,"Closing pause did not resume offline race");
        host.DiagnosticFocusOverride=false;yield return Frames(5);frozen=host.Status.simulationTicks;
        yield return new WaitForSecondsRealtime(.8f);Check((host.Status.flags&2)!=0&&host.Status.simulationTicks==frozen,"Offline focus loss did not freeze race");
        Observe("offline-unfocused");host.DiagnosticFocusOverride=true;yield return Frames(3);menu.SetOpen(false);
        yield return Until(()=>host.Status.simulationTicks>frozen+20,5,"Offline race did not resume after focus recovery");
        padPulse=0x10;yield return Frames(5);Check(menu.IsOpen&&(host.Status.flags&2)!=0,"Controller Start did not open offline pause");
        Observe("offline-start-paused");menu.SetOpen(false);host.DiagnosticFocusOverride=null;Finish(true,null);
    }
    private IEnumerator FocusGapChecks(){
        foreach(int control in new[]{13,27,8,0x1000,0x2000,0x10}){
            menu.SetOpen(true);yield return Frames(5);
            host.DiagnosticFocusOverride=false;yield return Frames(3);
            if(control<=27&&control!=0x10)focusHeldKey=control;else focusHeldButtons=(uint)control;
            yield return Frames(3);host.DiagnosticFocusOverride=true;yield return Frames(12);
            Check(menu.IsOpen,"Held menu control activated after neutral focus gap: "+control);
            focusHeldKey=0;focusHeldButtons=0;yield return Frames(5);
            if(control<=27&&control!=0x10)focusHeldKey=control;else focusHeldButtons=(uint)control;
            yield return Frames(5);Check(!menu.IsOpen,"Released menu control failed to resume: "+control);
            if(control==8)Check((host.DiagnosticSubmittedInput.key0&(1u<<8))==0,
                "Held closing Backspace leaked into native gameplay");
            focusHeldKey=0;focusHeldButtons=0;yield return Frames(5);
            Observe("focused-release-control-"+control);
        }
    }
    private NativeOptions CameraOptions(){var value=new NativeOptions{size=(uint)Marshal.SizeOf<NativeOptions>()};Check(Idas3SceneGetOptions(ref value)==1&&value.version==1,"Camera options unavailable");return value;}
    private static bool Finite(float value)=>!float.IsNaN(value)&&!float.IsInfinity(value);
    private static bool Finite(Vector3 value)=>Finite(value.x)&&Finite(value.y)&&Finite(value.z);
    private Idas3PreRaceSmoke.PreRaceStatus CheckCamera(uint expected,bool settled=true){
        var state=new Idas3PreRaceSmoke.PreRaceStatus{size=(uint)Marshal.SizeOf<Idas3PreRaceSmoke.PreRaceStatus>()};
        Check(Idas3SceneGetPreRaceStatus(ref state)==1&&state.version==1,"Camera scene status unavailable");
        Check(CameraOptions().cameraView==expected&&state.cameraView==expected,"Camera mode was collapsed or did not reach the native renderer");
        var camera=host.GetComponent<Idas3SceneRenderer>().CurrentFrame.mainCamera;
        Check(Finite(camera.eye)&&Finite(camera.target)&&Finite(camera.up)&&Finite(camera.verticalFov)&&Finite(camera.aspect)&&Finite(camera.nearClip)&&Finite(camera.farClip),"Camera frame contains a nonfinite value");
        Check((camera.target-camera.eye).sqrMagnitude>.000001f&&camera.up.sqrMagnitude>.1f&&camera.verticalFov>0&&camera.verticalFov<Mathf.PI&&camera.nearClip>0&&camera.farClip>camera.nearClip,"Camera frame has an invalid view or projection");
        var unityCamera=host.GetComponent<Camera>();Check(Finite(unityCamera.transform.position)&&Finite(unityCamera.transform.forward)&&unityCamera.fieldOfView>0&&unityCamera.fieldOfView<179,"Unity did not receive a usable camera");
        if(settled)Check(expected==0?state.playerRanges==0:state.playerRanges>0,expected==0?"Bumper view unexpectedly draws the player car":"External camera omitted the player car");
        return state;
    }
    private void RecordCamera(string name,string imageHash=null,bool settled=true){
        var view=CameraOptions().cameraView;var state=CheckCamera(view,settled);var camera=host.GetComponent<Idas3SceneRenderer>().CurrentFrame.mainCamera;
        cameraObservations.Add(new CameraObservation{name=name,imageSha256=imageHash,view=view,playerRanges=state.playerRanges,simulationTicks=host.Status.simulationTicks,eye=camera.eye,target=camera.target,up=camera.up,verticalFov=camera.verticalFov});
    }
    private void SetRuntimeCamera(uint view){
        var value=new Idas3Native.Options{size=(uint)Marshal.SizeOf<Idas3Native.Options>()};Check(Idas3Native.Idas3SceneGetOptions(ref value)==1,"Native camera options read failed");
        value.cameraView=view;Check(Idas3Native.Idas3SceneApplyOptions(ref value)==1,"Native camera selection failed");
    }
    private void CheckRestoredCamera(string name,Idas3SceneRenderer.SceneCamera expected){
        var actual=host.GetComponent<Idas3SceneRenderer>().CurrentFrame.mainCamera;
        Check((actual.eye-expected.eye).sqrMagnitude<=.00000001f,name+" eye changed after returning from Natural");
        Check((actual.target-expected.target).sqrMagnitude<=.00000001f,name+" target changed after returning from Natural");
        Check((actual.up-expected.up).sqrMagnitude<=.00000001f,name+" up vector changed after returning from Natural");
        Check(Mathf.Abs(actual.verticalFov-expected.verticalFov)<=.000001f,name+" field of view changed after returning from Natural");
        Check(Mathf.Abs(actual.nearClip-expected.nearClip)<=.000001f,name+" near clip changed after returning from Natural");
        Check(Mathf.Abs(actual.aspect-expected.aspect)<=.000001f,name+" aspect changed after returning from Natural");
    }
    private IEnumerator CameraControl(uint expected,bool controller=false,bool reverseEarly=false){
        var scene=host.GetComponent<Idas3SceneRenderer>();
        int middle=0,bodyInFrame=0;bool captured=false;
        ulong start=host.Status.simulationTicks;
        float deadline=Time.realtimeSinceStartup+8f;
        // The source filters its lens and offset with the same coefficient.
        // Use the lens to locate intermediate frames independently of body draws.
        do{
            float fraction=(scene.CurrentFrame.mainCamera.verticalFov-1.0704685f)/(1.2333659f-1.0704685f);
            bool submitted=scene.DiagnosticPlayerBody(out bool inside,out bool onScreen);
            Check(!inside,"View Change entered the player car at "+fraction);
            if(fraction>.16f&&fraction<.95f){
                ++middle;
                Check(submitted,"Player car disappeared mid-switch at "+fraction);
                if(onScreen){
                    ++bodyInFrame;
                    if(!captured&&fraction>.4f&&fraction<.85f){
                        captured=true;
                        yield return CaptureCamera("switch-"+expected+"-"+start,false);
                    }
                }
            }
            if(host.Status.simulationTicks<start+4){if(controller)padPulse=0x8000;else pulse=67;}
            yield return null;
            Check(Time.realtimeSinceStartup<deadline,"Camera transition stopped advancing");
        }while(host.Status.simulationTicks<start+(reverseEarly?7UL:42UL));
        if(!reverseEarly)CheckCamera(expected);
        Check(middle>0&&bodyInFrame>0,"External car never entered the frame during View Change");
        Debug.Log("View Change toward "+expected+" drew the car on all "+middle+" intermediate samples; visible geometry on "+bodyInFrame);
    }
    private IEnumerator NaturalCameraChecks(){
        yield return Until(()=>host.Status.racePhase==2,15,"Race camera fixture did not start");
        CheckCamera(0);
        yield return CameraControl(1);
        yield return CameraControl(0,true);
        Check(options.Current.defaultCamera==0,"View Change overwrote the saved default");
        pulse=27;yield return Frames(5);Check(menu.IsOpen,"Could not pause for the camera options");
        menu.SelectTab(2);menu.NavigateHorizontal(-1);
        Check(options.Draft.defaultCamera==1&&options.Current.defaultCamera==0,"Left from Bumper should propose Chase");
        for(int row=0;row<menu.OptionRows+1;++row)menu.Navigate(1);
        menu.Activate();yield return Frames(4);
        CheckCamera(1);
        var invalid=Idas3Native.ReadOptions();invalid.cameraView=2;
        Check(Idas3Native.Idas3SceneApplyOptions(ref invalid)!=1&&CameraOptions().cameraView==1,"Retired view accepted");
        menu.SetOpen(false);
        yield return CameraControl(0);yield return CameraControl(1,true);
        yield return CameraControl(0,false,true);yield return CameraControl(1,true);
        Check(options.Current.defaultCamera==1,"View Change changed the default");
    }
    private static Matrix4x4 ReadNativeProjection(IntPtr words,int view=0){
        var values=new float[16];Marshal.Copy(IntPtr.Add(words,view*92*sizeof(float)),values,0,16);
        var matrix=new Matrix4x4();for(int row=0;row<4;++row)for(int column=0;column<4;++column)matrix[row,column]=values[column*4+row];return matrix;
    }
    private static float MatrixError(Matrix4x4 actual,Matrix4x4 expected){
        float largest=0,scale=1;for(int row=0;row<4;++row)for(int column=0;column<4;++column){
            largest=Mathf.Max(largest,Mathf.Abs(actual[row,column]-expected[row,column]));scale=Mathf.Max(scale,Mathf.Abs(expected[row,column]));
        }return largest/scale;
    }
    private IEnumerator FovChecks(){
        yield return Until(()=>host.Status.racePhase==2,15,"FOV fixture did not reach a running race");
        Check(options.Current.cameraFovPercent==100,"Fresh FOV preference must retain the authored camera");
        pulse=27;yield return Frames(5);Check(menu.IsOpen&&(host.Status.flags&2)!=0,"FOV fixture could not pause the race");
        driving=false;ulong frozen=host.Status.simulationTicks;
        float speed=host.Status.speedMetresPerSecond,rpm=host.Status.rpm;
        var original=options.Current.Clone();string bindings=JsonUtility.ToJson(host.ControlBindings.Current);
        var scene=host.GetComponent<Idas3SceneRenderer>();var unity=scene.MainCamera;
        string saved=File.Exists(options.FilePath)?File.ReadAllText(options.FilePath):null;
        var beforeDraft=scene.CurrentFrame.mainCamera;Matrix4x4 beforeVp=ReadNativeProjection(scene.CurrentFrame.frameConstants);
        options.BeginEdit();options.Draft.cameraFovPercent=150;yield return Frames(4);
        Check(options.Current.cameraFovPercent==100&&options.HasUnsavedChanges&&scene.CurrentFrame.mainCamera.verticalFov==beforeDraft.verticalFov&&MatrixError(ReadNativeProjection(scene.CurrentFrame.frameConstants),beforeVp)==0,"Unapplied FOV draft changed the live projection");
        options.BeginEdit();yield return Frames(3);
        Check(options.Draft.cameraFovPercent==100&&!options.HasUnsavedChanges&&(File.Exists(options.FilePath)?File.ReadAllText(options.FilePath):null)==saved,"Discarding the FOV draft changed the preference or save file");
        for(uint view=0;view<2;++view){
            options.BeginEdit();options.Draft.defaultCamera=(int)view;options.Draft.cameraFovPercent=100;
            Check(options.ApplyDraft(),"Could not apply the authored FOV baseline");yield return Frames(4);CheckCamera(view);
            var baseline=scene.CurrentFrame;var camera=baseline.mainCamera;var mirror=baseline.mirrorCamera;
            Matrix4x4 baselineVp=ReadNativeProjection(baseline.frameConstants);
            Matrix4x4 mirrorVp=baseline.viewCount>1?ReadNativeProjection(baseline.frameConstants,1):Matrix4x4.identity;
            Check(camera.viewport.x==0&&camera.viewport.y==0&&camera.viewport.z==baseline.width&&camera.viewport.w==baseline.height,"Race FOV check requires the normal full main-camera viewport");
            foreach(int percent in new[]{50,100,150,200}){
                options.BeginEdit();options.Draft.cameraFovPercent=percent;Check(options.ApplyDraft(),"Could not apply FOV "+percent);yield return Frames(4);CheckCamera(view);
                var frame=scene.CurrentFrame;var actual=frame.mainCamera;
                float expected=percent==100?camera.verticalFov:Mathf.Clamp(2*Mathf.Atan(Mathf.Tan(camera.verticalFov*.5f)*(percent/100f)),30*Mathf.Deg2Rad,120*Mathf.Deg2Rad);
                Check(Mathf.Abs(actual.verticalFov-expected)<.00001f,"FOV percent did not scale the authored aperture for view "+view);
                Check((actual.eye-camera.eye).sqrMagnitude<.00000001f&&(actual.target-camera.target).sqrMagnitude<.00000001f&&(actual.up-camera.up).sqrMagnitude<.00000001f,"FOV changed the frozen camera pose");
                Check(actual.viewport==camera.viewport&&actual.aspect==camera.aspect&&actual.farClip==camera.farClip,"FOV changed viewport, aspect or far plane");
                float expectedNear=camera.nearClip*Mathf.Min(1f,Mathf.Tan(camera.verticalFov*.5f)/Mathf.Tan(actual.verticalFov*.5f));
                Check(Mathf.Abs(actual.nearClip-expectedNear)<.00001f,"Wide FOV expanded the near rectangle into the road");
                Check(frame.width==baseline.width&&frame.height==baseline.height&&frame.viewCount==baseline.viewCount,"FOV changed the render canvas or mirror ownership");
                Matrix4x4 nativeVp=ReadNativeProjection(frame.frameConstants);
                float projectionError=MatrixError(unity.projectionMatrix*unity.worldToCameraMatrix,nativeVp),cullingError=MatrixError(unity.cullingMatrix,nativeVp);
                Check(projectionError<.00001f&&cullingError<.00001f&&Mathf.Abs(unity.fieldOfView-actual.verticalFov*Mathf.Rad2Deg)<.0001f,"Unity FOV metadata, GPU projection and culling diverged from the native camera");
                float verticalScale=1/Mathf.Tan(actual.verticalFov*.5f);
                Check(Mathf.Abs(unity.projectionMatrix.m11-verticalScale)<.0001f&&Mathf.Abs(unity.projectionMatrix.m00-verticalScale/actual.aspect)<.0001f,"Projected aperture did not match the reported vertical FOV and aspect");
                if(percent==100)Check(actual.verticalFov==camera.verticalFov&&MatrixError(nativeVp,baselineVp)==0,"100 percent did not preserve the exact original projection");
                if(frame.viewCount>1){
                    Check(frame.mirrorCamera.verticalFov==mirror.verticalFov&&(frame.mirrorCamera.eye-mirror.eye).sqrMagnitude<.00000001f&&MatrixError(ReadNativeProjection(frame.frameConstants,1),mirrorVp)==0,"Main FOV changed the independent mirror camera");
                    Check(MatrixError(scene.MirrorCamera.cullingMatrix,mirrorVp)<.00001f,"Mirror culling diverged while main FOV changed");
                }
                Check(host.Status.simulationTicks==frozen&&host.Status.speedMetresPerSecond==speed&&host.Status.rpm==rpm,"Changing FOV advanced or modified the frozen race");
                yield return CaptureCamera("fov-view-"+view+"-"+percent);
                fovObservations.Add(new FovObservation{view=view,percent=percent,simulationTicks=frozen,authoredFov=camera.verticalFov,actualFov=actual.verticalFov,expectedFov=expected,unityDegrees=unity.fieldOfView,projectionError=projectionError,cullingError=cullingError,mirrorPresent=frame.viewCount>1,mirrorFov=frame.mirrorCamera.verticalFov,imageSha256=lastCameraCaptureHash});
            }
        }
        options.BeginEdit();options.Draft.defaultCamera=original.defaultCamera;options.Draft.cameraFovPercent=100;Check(options.ApplyDraft(),"Could not restore default FOV");yield return Frames(4);
        Check(Idas3GameOptions.Equivalent(original,options.Current)&&JsonUtility.ToJson(host.ControlBindings.Current)==bindings,"FOV checks changed unrelated preferences or controls");
        Check(host.Status.simulationTicks==frozen&&options.Current.cameraFovPercent==100,"Restoring default FOV altered the race clock");
        Observe("fov-restored-default-paused");
    }
    private IEnumerator CloseOpponentChecks(){
        driving=false;
        var config=new Idas3MultiplayerConfig{size=(uint)Marshal.SizeOf<Idas3MultiplayerConfig>(),version=1,remoteCar=8,automatic=1};
        Check(Idas3MultiplayerNative.Idas3MultiplayerStart(ref config)==1,"Could not start the local opponent-camera fixture");
        SetRuntimeCamera(0);
        var local=new Idas3CarSnapshot{size=(uint)Marshal.SizeOf<Idas3CarSnapshot>()};
        Check(Idas3MultiplayerNative.Idas3MultiplayerGetLocalSnapshot(ref local)==1,"Local car pose unavailable");
        var remote=local;remote.car=config.remoteCar;
        var scene=host.GetComponent<Idas3SceneRenderer>();
        foreach(int percent in new[]{100,200}){
            Check(Idas3Native.Idas3SceneSetCameraFov(percent)==1,"Could not set the contact test FOV");
            remote.body=local.body+Vector3.up*50;remote.actor=remote.body+(local.actor-local.body);++remote.sequence;
            Check(Idas3MultiplayerNative.Idas3MultiplayerApplyRemoteSnapshot(ref remote)==1,"Could not move the opponent clear");
            yield return Frames(4);
            var baseline=scene.CurrentFrame.mainCamera;
            var mirror=scene.CurrentFrame.mirrorCamera;
            var direction=(baseline.target-baseline.eye).normalized;
            foreach(float distance in new[]{8f,2.5f,0f,8f}){
                remote.body=baseline.eye+direction*distance-Vector3.up*.55f;
                remote.actor=remote.body+(local.actor-local.body);++remote.sequence;
                Check(Idas3MultiplayerNative.Idas3MultiplayerApplyRemoteSnapshot(ref remote)==1,"Could not place the opponent");
                yield return Frames(4);
                var camera=scene.CurrentFrame.mainCamera;
                Check(CheckCamera(0).rivalRanges>0,"Contact hid the opponent car");
                Check(Vector3.Dot(direction,(camera.target-camera.eye).normalized)>.9999f,"Contact rotated the driving camera");
                yield return CaptureCamera("opponent-"+percent+"-"+distance.ToString("0.0",System.Globalization.CultureInfo.InvariantCulture));
                if(distance==0f)Check(camera.eye.y>baseline.eye.y+.25f,"The driving eye remained inside the opponent");
                if(distance==8f)Check((baseline.eye-camera.eye).sqrMagnitude<.000001f&&baseline.nearClip==camera.nearClip,"The camera failed to return after contact");
            }
            remote.body=mirror.eye-Vector3.up*.55f;
            remote.actor=remote.body+(local.actor-local.body);++remote.sequence;
            Check(Idas3MultiplayerNative.Idas3MultiplayerApplyRemoteSnapshot(ref remote)==1,"Could not arrange mirror contact");
            yield return Frames(4);
            Check(scene.CurrentFrame.viewCount==2&&scene.CurrentFrame.mirrorCamera.eye.y>mirror.eye.y+.25f,"The rear camera remained inside the opponent");
        }
        Check(Idas3MultiplayerNative.Idas3MultiplayerLeave()==1,"Could not leave opponent-camera fixture");
    }
    private IEnumerator OptionsChecks(Idas3MultiplayerSession session=null){
        Idas3WheelFeedbackChecks.Run(root);
        Idas3ControllerVibrationChecks.Run(root);
        string bindingsBefore=JsonUtility.ToJson(host.ControlBindings.Current);
        menu.SelectTab(0);menu.Activate();for(int i=0;i<3;++i)menu.Navigate(1);
        float engineBefore=options.Draft.engineVolume,tireBefore=options.Draft.tireVolume;
        menu.NavigateHorizontal(-1);
        Check(options.Draft.tireVolume<tireBefore&&options.Draft.engineVolume==engineBefore,"Tire row did not edit independently");
        menu.Back();options.BeginEdit();
        for(int tab=0;tab<5;++tab){menu.SelectTab(tab);yield return Frames(3);yield return Capture(new[]{"audio","graphics","gameplay","controls","wheel-disabled"}[tab]);}
        yield return ControllerResponseChecks();
        yield return SteeringSmoothingChecks(session);
        yield return WheelOptionsChecks();
        options.BeginEdit();var draft=options.Draft;draft.masterVolume=.55f;draft.musicVolume=.35f;draft.engineVolume=.75f;draft.effectsVolume=.45f;draft.tireVolume=.2f;
        draft.vSync=false;draft.frameRateLimit=90;draft.antiAliasing=2;draft.defaultCamera=1;draft.showFps=true;draft.muteWhenUnfocused=false;
        Check(options.ApplyDraft(),"Options Apply failed: "+options.LastError);yield return Frames(3);
        Check(QualitySettings.antiAliasing==2&&QualitySettings.vSyncCount==0&&Application.targetFrameRate==-1&&Idas3FramePacing.ActiveLimit==90,"Actual Unity quality settings did not change");
        var native=new NativeOptions{size=(uint)Marshal.SizeOf<NativeOptions>()};Check(native.size==40&&Idas3SceneGetOptions(ref native)==1,"Options native ABI");
        Check(native.masterGain==draft.masterVolume&&native.musicGain==draft.musicVolume&&native.engineGain==draft.engineVolume&&native.effectsGain==draft.effectsVolume,"Native category gains differ from applied values");
        Check(Idas3Native.Idas3SceneGetTireVolume()==draft.tireVolume,"Native tire gain differs from saved value");
        Check(native.cameraView==1,"Native chase default did not apply");Check(native.managedPauseOverlay==1,"Managed pause ownership missing");
        Check(File.Exists(options.FilePath),"Applied settings were not saved");var saved=JsonUtility.FromJson<Idas3GameOptions.Values>(File.ReadAllText(options.FilePath));
        Check(Idas3GameOptions.Equivalent(saved,options.Current),"Saved settings do not match applied settings");
        var reloaded=new Idas3GameOptions();reloaded.Initialize(Path.GetDirectoryName(options.FilePath));Check(Idas3GameOptions.Equivalent(reloaded.Current,options.Current),"Settings did not survive loading a new settings owner");
        if(!online){
            int oldWidth=options.Current.width,oldHeight=options.Current.height;string before=File.ReadAllText(options.FilePath);
            options.BeginEdit();options.Draft.width=oldWidth==1280?1200:1280;options.Draft.height=720;
            Check(options.ApplyDraft()&&options.DisplayConfirmationPending,"Resolution change requires Keep confirmation");
            yield return Frames(12);menu.SelectTab(1);yield return Capture("graphics-confirmation");
            Check(File.ReadAllText(options.FilePath)==before,"Unconfirmed display change persisted");options.RevertDisplay();yield return Frames(12);
            Check(options.Current.width==oldWidth&&options.Current.height==oldHeight&&!options.DisplayConfirmationPending,"Display revert failed");
            options.BeginEdit();options.Draft.width=oldWidth==1280?1200:1280;options.Draft.height=720;
            Check(options.ApplyDraft()&&options.ConfirmDisplay(),"Display Keep failed");yield return Frames(12);
            saved=JsonUtility.FromJson<Idas3GameOptions.Values>(File.ReadAllText(options.FilePath));Check(Idas3GameOptions.Equivalent(saved,options.Current),"Confirmed display settings not saved");
        }
        Check(JsonUtility.ToJson(host.ControlBindings.Current)==bindingsBefore,"Gameplay or wheel options changed controller bindings");
        Observe("options-applied");
    }
    private IEnumerator ControllerResponseChecks(){
        var platform=new OptionsTestPlatform();var fresh=new Idas3GameOptions(platform);
        fresh.Initialize(Path.Combine(root,"response-fresh-options"));
        Check(fresh.Defaults().controllerResponse==0&&fresh.Current.controllerResponse==0,"New options did not default to Flycast gamepad response");
        Check(fresh.Current.steeringSettingsVersion==1&&fresh.Current.steeringDeadzoneGamepad==.1f&&fresh.Current.steeringDeadzonePrevious==.13f&&fresh.Current.steeringDeadzoneWheel==0,"Steering deadzone defaults differ by response");
        string legacyRoot=Path.Combine(root,"response-legacy-options");Directory.CreateDirectory(legacyRoot);
        File.WriteAllText(Path.Combine(legacyRoot,"game-options.json"),"{\"version\":1,\"masterVolume\":0.65,\"width\":1280,\"height\":720,\"defaultCamera\":1,\"showFps\":true,\"antiAliasing\":8}");
        var legacy=new Idas3GameOptions(platform);legacy.Initialize(legacyRoot);
        Check(legacy.LastError==null&&legacy.Current.controllerResponse==0&&legacy.Current.masterVolume==.65f,"Legacy options without response did not load with default response and preserve existing fields");
        Check(legacy.Current.steeringSettingsVersion==1&&legacy.Current.steeringDeadzoneGamepad==.1f&&legacy.Current.steeringDeadzonePrevious==.13f&&legacy.Current.steeringDeadzoneWheel==0,"Old JSON did not migrate steering deadzones");
        Check(legacy.Current.defaultCamera==1&&legacy.Current.showFps&&legacy.Current.antiAliasing==8,"Steering migration reset existing camera or graphics settings");
        Check(!legacy.Current.wheelForceFeedback&&legacy.Current.wheelFeedbackStrength==.35f&&legacy.Current.wheelFeedbackDevice=="","Old JSON lost disabled wheel defaults");
        fresh.BeginEdit();fresh.Draft.steeringDeadzoneGamepad=fresh.Draft.steeringDeadzonePrevious=fresh.Draft.steeringDeadzoneWheel=0;
        Check(fresh.ApplyDraft(),"Could not save explicit zero deadzones");
        var zeroReload=new Idas3GameOptions(platform);zeroReload.Initialize(Path.Combine(root,"response-fresh-options"));
        Check(zeroReload.Current.steeringSettingsVersion==1&&zeroReload.Current.steeringDeadzoneGamepad==0&&zeroReload.Current.steeringDeadzonePrevious==0&&zeroReload.Current.steeringDeadzoneWheel==0,"Saved zero deadzones were treated as missing settings");
        foreach(float invalid in new[]{float.NaN,float.PositiveInfinity,float.NegativeInfinity}){
            var invalidSettings=fresh.Current.Clone();invalidSettings.steeringDeadzoneGamepad=invalidSettings.steeringDeadzonePrevious=invalidSettings.steeringDeadzoneWheel=invalid;
            var normalized=Idas3GameOptions.Normalize(invalidSettings);
            Check(normalized.steeringDeadzoneGamepad==.1f&&normalized.steeringDeadzonePrevious==.13f&&normalized.steeringDeadzoneWheel==0,"Nonfinite deadzones did not use per-response defaults");
        }
        var bounded=fresh.Current.Clone();bounded.steeringDeadzoneGamepad=-1;bounded.steeringDeadzonePrevious=1;bounded.steeringDeadzoneWheel=.2f;
        bounded=Idas3GameOptions.Normalize(bounded);Check(bounded.steeringDeadzoneGamepad==0&&bounded.steeringDeadzonePrevious==.3f&&bounded.steeringDeadzoneWheel==.2f,"Steering deadzone bounds altered another profile");
        foreach(Action<Idas3GameOptions.Values> change in new Action<Idas3GameOptions.Values>[]{
            v=>v.steeringDeadzoneGamepad=.2f,v=>v.steeringDeadzonePrevious=.2f,v=>v.steeringDeadzoneWheel=.2f,
            v=>v.wheelForceFeedback=true,v=>v.wheelFeedbackStrength=.2f,v=>v.wheelFeedbackInvert=true,v=>v.wheelFeedbackDevice="another-device"}){
            var changed=fresh.Current.Clone();change(changed);Check(!Idas3GameOptions.Equivalent(fresh.Current,changed),"New steering or wheel option is absent from equality");
        }
        foreach(int invalid in new[]{-1,3,int.MinValue,int.MaxValue}){
            var invalidOptions=fresh.Current.Clone();invalidOptions.controllerResponse=invalid;
            Check(Idas3GameOptions.Normalize(invalidOptions).controllerResponse==0,"Invalid saved controller response did not normalize to default");
        }
        var different=fresh.Current.Clone();different.controllerResponse=1;
        Check(!Idas3GameOptions.Equivalent(fresh.Current,different),"Controller response is missing from options equality");
        Check(Idas3Native.Idas3SceneGetControllerResponse()==options.Current.controllerResponse,"Native response does not match options at entry");

        // Use the same row navigation and APPLY action as the actual menu.
        // The existing controls tab and binding drafts are not edited here.
        foreach(int expected in new[]{1,2,0}){
            menu.SelectCategory(Idas3PauseMenu.Category.Steering);
            int prior=options.Current.controllerResponse;
            for(int attempt=0;options.Draft.controllerResponse!=expected&&attempt<3;++attempt)menu.NavigateHorizontal(1);
            Check(options.Draft.controllerResponse==expected,"Steering response row could not select "+expected);
            Check(Idas3Native.Idas3SceneGetControllerResponse()==prior,"Draft controller response applied before APPLY");
            Check(options.HasUnsavedChanges==(prior!=expected),"Controller response change was not tracked as an unsaved option");
            float nativeBefore=Idas3Native.Idas3SceneGetSteeringDeadzone();
            float expectedDeadzone=Mathf.Round(options.Draft.SteeringDeadzone*100+1)/100f;
            menu.Navigate(1);menu.NavigateHorizontal(1);
            Check(Mathf.Abs(options.Draft.SteeringDeadzone-expectedDeadzone)<.000001f,"Steering deadzone row did not adjust by one percent");
            Check(Idas3Native.Idas3SceneGetSteeringDeadzone()==nativeBefore,"Draft steering deadzone applied before APPLY");
            yield return Frames(2);yield return Capture("gameplay-response-"+expected);
            // Advance from deadzone to the category Apply action.
            for(int row=2;row<menu.OptionRows+2;++row)menu.Navigate(1);menu.Activate();yield return Frames(3);
            Check(options.LastError==null&&options.Current.controllerResponse==expected&&!options.HasUnsavedChanges,"Menu APPLY failed for controller response "+expected);
            Check(Idas3Native.Idas3SceneGetControllerResponse()==expected,"Native response did not change through menu APPLY: "+expected);
            Check(Mathf.Abs(Idas3Native.Idas3SceneGetSteeringDeadzone()-expectedDeadzone)<.000001f,"Native deadzone did not change through menu APPLY");
            Check(File.Exists(options.FilePath),"Controller response apply did not save options");
            var saved=JsonUtility.FromJson<Idas3GameOptions.Values>(File.ReadAllText(options.FilePath));
            Check(saved.controllerResponse==expected,"Controller response was not persisted: "+expected);
            Check(saved.SteeringDeadzone==expectedDeadzone,"Active profile deadzone was not saved");
            var reloaded=new Idas3GameOptions(platform);reloaded.Initialize(Path.GetDirectoryName(options.FilePath));
            Check(reloaded.LastError==null&&reloaded.Current.controllerResponse==expected,"Controller response did not survive reloading: "+expected);
            Check(reloaded.Current.SteeringDeadzone==expectedDeadzone,"Active profile deadzone did not survive reloading");
            foreach(int invalid in new[]{-1,3,int.MinValue,int.MaxValue}){
                Check(Idas3Native.Idas3SceneSetControllerResponse(invalid)!=1,"Native response setter accepted invalid value "+invalid);
                Check(Idas3Native.Idas3SceneGetControllerResponse()==expected,"Rejected native response changed active setting");
            }
            foreach(float invalid in new[]{-.01f,.31f,float.NaN,float.PositiveInfinity,float.NegativeInfinity}){
                Check(Idas3Native.Idas3SceneSetSteeringDeadzone(invalid)!=1,"Native steering deadzone accepted an invalid value");
                Check(Mathf.Abs(Idas3Native.Idas3SceneGetSteeringDeadzone()-expectedDeadzone)<.000001f,"Rejected native deadzone changed the active setting");
            }
            verifiedControllerResponses.Add(expected);
        }
        Check(options.Current.steeringDeadzoneGamepad==.11f&&options.Current.steeringDeadzonePrevious==.14f&&options.Current.steeringDeadzoneWheel==.01f,"Switching response overwrote another profile's saved deadzone");
        Observe("controller-response-applied");
    }
    private IEnumerator SteeringSmoothingChecks(Idas3MultiplayerSession session){
        var platform=new OptionsTestPlatform();string freshRoot=Path.Combine(root,"smoothing-fresh-options");
        var fresh=new Idas3GameOptions(platform);fresh.Initialize(freshRoot);
        Check(fresh.Defaults().steeringSmoothing==0&&fresh.Current.steeringSmoothing==0,"Steering smoothing must default to off");
        Check(options.Current.steeringSmoothing==0&&Idas3Native.Idas3SceneGetSteeringSmoothing()==0,"Default or response changes enabled steering smoothing");
        string legacyRoot=Path.Combine(root,"smoothing-legacy-options");Directory.CreateDirectory(legacyRoot);
        File.WriteAllText(Path.Combine(legacyRoot,"game-options.json"),"{\"version\":1,\"steeringSettingsVersion\":1,\"controllerResponse\":2,\"steeringDeadzoneGamepad\":0.17,\"steeringDeadzonePrevious\":0.22,\"steeringDeadzoneWheel\":0.03,\"masterVolume\":0.65,\"width\":1280,\"height\":720,\"defaultCamera\":1,\"showFps\":true}");
        var legacy=new Idas3GameOptions(platform);legacy.Initialize(legacyRoot);
        Check(legacy.LastError==null&&legacy.Current.steeringSmoothing==0,"Existing options without smoothing must load with smoothing off");
        Check(legacy.Current.controllerResponse==2&&legacy.Current.steeringDeadzoneGamepad==.17f&&legacy.Current.steeringDeadzonePrevious==.22f&&legacy.Current.steeringDeadzoneWheel==.03f&&legacy.Current.masterVolume==.65f&&legacy.Current.defaultCamera==1&&legacy.Current.showFps,"Adding smoothing changed existing saved options");
        foreach(float invalid in new[]{float.NaN,float.PositiveInfinity,float.NegativeInfinity}){
            var value=fresh.Current.Clone();value.steeringSmoothing=invalid;
            Check(Idas3GameOptions.Normalize(value).steeringSmoothing==0,"Nonfinite smoothing did not normalize to off");
        }
        var bounded=fresh.Current.Clone();bounded.steeringSmoothing=-1;
        Check(Idas3GameOptions.Normalize(bounded).steeringSmoothing==0,"Negative smoothing did not clamp to zero");
        bounded.steeringSmoothing=2;Check(Idas3GameOptions.Normalize(bounded).steeringSmoothing==1,"Smoothing above 100 percent did not clamp");
        fresh.BeginEdit();fresh.Draft.steeringSmoothing=.37f;
        Check(fresh.HasUnsavedChanges&&!Idas3GameOptions.Equivalent(fresh.Current,fresh.Draft),"Smoothing is missing from dirty tracking or equality");
        Check(fresh.ApplyDraft(),"Private smoothing settings did not save");
        foreach(int response in new[]{1,2,0}){
            fresh.BeginEdit();fresh.Draft.controllerResponse=response;Check(fresh.ApplyDraft(),"Private response selection failed");
            var reload=new Idas3GameOptions(platform);reload.Initialize(freshRoot);
            Check(reload.LastError==null&&reload.Current.steeringSmoothing==.37f&&reload.Current.controllerResponse==response,"Global smoothing did not survive profile selection and reload");
        }
        fresh.BeginEdit();fresh.Draft.steeringSmoothing=0;Check(fresh.ApplyDraft(),"Explicit zero smoothing did not save");
        var zeroReload=new Idas3GameOptions(platform);zeroReload.Initialize(freshRoot);
        Check(zeroReload.Current.steeringSmoothing==0,"Saved zero smoothing did not survive reloading");

        // Reach the steering smoothing row, including footer navigation, and
        // use its same one-percent controller actions. No input bindings or
        // live force-feedback settings are changed by this diagnostic.
        menu.SelectCategory(Idas3PauseMenu.Category.Steering);menu.Navigate(1);menu.Navigate(1);
        string beforeCancel=File.ReadAllText(options.FilePath);
        menu.NavigateHorizontal(-1);Check(options.Draft.steeringSmoothing==0&&!options.HasUnsavedChanges,"Smoothing slider escaped its lower bound");
        menu.NavigateHorizontal(1);Check(options.Draft.steeringSmoothing==.01f&&options.HasUnsavedChanges,"Smoothing row did not increment by one percent");
        yield return Frames(3);
        Check(options.Current.steeringSmoothing==0&&Idas3Native.Idas3SceneGetSteeringSmoothing()==0,"Draft smoothing applied before APPLY");
        Check(File.ReadAllText(options.FilePath)==beforeCancel,"Draft smoothing was saved before APPLY");
        menu.Back();Check(menu.CategoryFocused&&options.HasUnsavedChanges,"Returning to categories lost pending settings");menu.Back();
        Check(options.Draft.steeringSmoothing==0&&!options.HasUnsavedChanges&&options.Current.steeringSmoothing==0,"BACK did not discard draft smoothing");
        Check(Idas3Native.Idas3SceneGetSteeringSmoothing()==0&&File.ReadAllText(options.FilePath)==beforeCancel,"Cancel changed active or saved smoothing");
        // BACK deliberately blocks held controls until the next released input
        // sample. Give the normal binding poll time to observe that release.
        yield return Frames(3);
        Check(!host.ControlBindings.SuppressInput,"BACK release latch did not clear before reopening smoothing options");
        foreach(float expected in new[]{.01f,.37f,1f,0f}){
            menu.SelectCategory(Idas3PauseMenu.Category.Steering);menu.Navigate(1);menu.Navigate(1);
            float previous=options.Current.steeringSmoothing;
            for(int step=0;Mathf.Abs(options.Draft.steeringSmoothing-expected)>.000001f&&step<101;++step)
                menu.NavigateHorizontal(options.Draft.steeringSmoothing<expected?1:-1);
            Check(Mathf.Abs(options.Draft.steeringSmoothing-expected)<.000001f,"Smoothing row could not reach requested percentage");
            if(expected==1){menu.NavigateHorizontal(1);Check(options.Draft.steeringSmoothing==1,"Smoothing slider escaped its upper bound");}
            Check(options.HasUnsavedChanges&&options.Current.steeringSmoothing==previous&&Idas3Native.Idas3SceneGetSteeringSmoothing()==previous,"Smoothing draft changed native/current values before APPLY");
            if(expected==.37f||expected==0){yield return Frames(2);yield return Capture(expected==0?"gameplay-smoothing-off":"gameplay-smoothing");}
            for(int row=3;row<menu.OptionRows+2;++row)menu.Navigate(1);menu.Activate();yield return Frames(3);
            Check(options.LastError==null&&!options.HasUnsavedChanges&&Mathf.Abs(options.Current.steeringSmoothing-expected)<.000001f,"Smoothing menu APPLY failed");
            Check(Mathf.Abs(Idas3Native.Idas3SceneGetSteeringSmoothing()-expected)<.000001f,"Smoothing menu APPLY did not update native value");
            var saved=JsonUtility.FromJson<Idas3GameOptions.Values>(File.ReadAllText(options.FilePath));
            var reloaded=new Idas3GameOptions(platform);reloaded.Initialize(Path.GetDirectoryName(options.FilePath));
            Check(saved.steeringSmoothing==expected&&reloaded.LastError==null&&reloaded.Current.steeringSmoothing==expected,"Applied smoothing did not persist and reload");
            if(expected==.37f){
                foreach(float invalid in new[]{-.01f,1.01f,float.NaN,float.PositiveInfinity,float.NegativeInfinity}){
                    Check(Idas3Native.Idas3SceneSetSteeringSmoothing(invalid)!=1,"Native smoothing accepted an invalid value");
                    Check(Idas3Native.Idas3SceneGetSteeringSmoothing()==expected,"Rejected smoothing changed the active native setting");
                }
                if(session!=null){Check(menu.IsOpen&&(host.Status.flags&2)==0,"Smoothing options paused the online race");yield return MeasureOnline(session,"online-steering-smoothing");}
            }
            verifiedSteeringSmoothing.Add(expected);
        }
        Check(!options.Current.wheelForceFeedback,"Smoothing diagnostic enabled live force feedback");
        Observe("steering-smoothing-restored-off",session);
    }
    private IEnumerator WheelOptionsChecks(){
        var platform=new OptionsTestPlatform();var fresh=new Idas3GameOptions(platform);fresh.Initialize(Path.Combine(root,"wheel-fresh-options"));
        Check(!fresh.Current.wheelForceFeedback&&fresh.Current.wheelFeedbackStrength==.35f&&!fresh.Current.wheelFeedbackInvert&&fresh.Current.wheelFeedbackDevice=="","Wheel settings must start disabled, automatic, at35 percent");
        foreach(float invalid in new[]{float.NaN,float.PositiveInfinity,float.NegativeInfinity}){
            var candidate=fresh.Current.Clone();candidate.wheelFeedbackStrength=invalid;
            Check(Idas3GameOptions.Normalize(candidate).wheelFeedbackStrength==.35f,"Nonfinite wheel strength did not use its default");
        }
        var limits=fresh.Current.Clone();limits.wheelFeedbackStrength=2;limits.wheelFeedbackDevice="bad\0device";
        var normalized=Idas3GameOptions.Normalize(limits);Check(normalized.wheelFeedbackStrength==1&&normalized.wheelFeedbackDevice=="","Invalid wheel strength/device were not normalized");
        limits.wheelFeedbackStrength=-1;Check(Idas3GameOptions.Normalize(limits).wheelFeedbackStrength==0,"Negative wheel strength was not clamped");
        // The live diagnostic never enables forces or asks hardware to move.
        // Enabled persistence is checked only through a platform with no FFB.
        fresh.BeginEdit();fresh.Draft.wheelForceFeedback=true;fresh.Draft.wheelFeedbackStrength=.42f;fresh.Draft.wheelFeedbackInvert=true;fresh.Draft.wheelFeedbackDevice="private-test-device";
        Check(fresh.HasUnsavedChanges&&fresh.ApplyDraft(),"Private wheel settings did not save");
        var privateReload=new Idas3GameOptions(platform);privateReload.Initialize(Path.Combine(root,"wheel-fresh-options"));
        Check(Idas3GameOptions.Equivalent(privateReload.Current,fresh.Current),"Private wheel options did not survive reloading");

        Check(!options.Current.wheelForceFeedback,"Live diagnostic must leave wheel feedback disabled");
        menu.SelectTab(4);Check(menu.SelectedTab==4,"Wheel tab is unreachable");
        menu.Back();menu.NavigateHorizontal(1);Check(menu.SelectedTab==5,"Steering-to-online category navigation failed");
        menu.NavigateHorizontal(-1);Check(menu.SelectedTab==4,"Online-to-steering category navigation failed");menu.Activate();for(int row=0;row<3;++row)menu.Navigate(1);
        menu.NavigateHorizontal(1);Check(options.Draft.wheelForceFeedback&&!options.Current.wheelForceFeedback,"Wheel enable toggle did not remain a draft");
        menu.NavigateHorizontal(-1);Check(!options.Draft.wheelForceFeedback,"Could not leave live wheel feedback disabled");
        menu.Navigate(1);menu.NavigateHorizontal(1);string device=options.Draft.wheelFeedbackDevice;
        menu.Navigate(1);float strength=Mathf.Round(options.Draft.wheelFeedbackStrength*100+1)/100f;menu.NavigateHorizontal(1);
        Check(options.Draft.wheelFeedbackStrength==strength,"Wheel strength row did not change by one percent");
        menu.Navigate(1);menu.NavigateHorizontal(1);bool invert=options.Draft.wheelFeedbackInvert;
        Check(invert&&!options.Current.wheelFeedbackInvert&&options.HasUnsavedChanges,"Wheel invert did not remain an unsaved draft");
        menu.Navigate(1);menu.NavigateHorizontal(1);
        Check(!options.Draft.controllerVibration&&options.Current.controllerVibration,"Vibration toggle did not remain a draft");
        menu.Navigate(1);menu.NavigateHorizontal(-1);
        Check(options.Draft.controllerVibrationStrength==.49f,"Vibration strength row did not change");
        yield return Frames(2);yield return Capture("wheel-configured-disabled");
        int vibrationLanguage=Idas3MenuLocalization.Language;
        for(int language=1;language<=2;++language){Idas3MenuLocalization.SetLanguage(language);yield return Frames(2);yield return Capture("vibration-language-"+language);}
        Idas3MenuLocalization.SetLanguage(vibrationLanguage);
        menu.Navigate(1);menu.Navigate(1);menu.Activate();yield return Frames(3);
        Check(options.LastError==null&&!options.Current.wheelForceFeedback&&options.Current.wheelFeedbackStrength==strength&&options.Current.wheelFeedbackInvert==invert&&options.Current.wheelFeedbackDevice==device,"Wheel menu APPLY did not save its four rows");
        Check(!options.Current.controllerVibration&&options.Current.controllerVibrationStrength==.49f,"Vibration options were not saved");
        var reloaded=new Idas3GameOptions(platform);reloaded.Initialize(Path.GetDirectoryName(options.FilePath));
        Check(Idas3GameOptions.Equivalent(reloaded.Current,options.Current),"Wheel menu options did not survive reloading");
        Observe("wheel-options-applied-disabled");
    }
    public static IEnumerator VerifyOnline(Idas3SceneGame host,Idas3MultiplayerSession session,string directory,string role){
        var test=host.gameObject.AddComponent<Idas3PauseSmoke>();active=test;test.online=true;test.host=host;test.options=host.GameOptions;test.menu=host.PauseMenu;
        test.root=directory;test.began=Time.realtimeSinceStartupAsDouble;
        yield return test.Online(session,role);test.finished=true;test.WriteReport(true,null,false);active=null;Destroy(test);
    }
    private IEnumerator Online(Idas3MultiplayerSession session,string role){
        host.DiagnosticFocusOverride=true;Check(host.ControllerDevices.Select("keyboard"),"Could not isolate injected online pause controls");yield return Frames(3);
        pulse=27;yield return Frames(5);Check(menu.IsOpen,"Online Escape did not open options overlay");
        Check((host.Status.flags&2)==0,"Online Escape paused native race");yield return MeasureOnline(session,"online-overlay");
        yield return OptionsChecks(session);menu.SetOpen(false);yield return Frames(3);
        host.DiagnosticFocusOverride=false;yield return MeasureOnline(session,"online-unfocused");
        Check((host.Status.flags&4)==0,"Forced managed focus loss was not forwarded as native unfocused state");
        // Reacquiring focus deliberately requires a neutral input sample;
        // press Start after that release, not on the focus-change frame.
        host.DiagnosticFocusOverride=true;yield return Frames(3);padPulse=0x10;yield return Frames(5);
        Check(menu.IsOpen,"Online controller Start did not open options overlay");Check((host.Status.flags&2)==0,"Online Start paused native race");
        yield return Capture("online-start");yield return MeasureOnline(session,"online-start-overlay");
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-start-check")>=0){
            menu.SetOpen(false);yield return Frames(4);
            var bindings=host.ControlBindings;bindings.BeginEdit();
            Check(bindings.TrySetDraftPad(Idas3ControlBindings.ActionId.Start,Idas3ControlBindings.PadInput.B)&&bindings.ApplyDraft(),
                "Could not bind online race Start to B");
            yield return Frames(4);boundStartButtons=0x2000;yield return Frames(5);
            Check(menu.IsOpen&&(host.Status.flags&2)==0,"Bound Start did not open online options without pausing the native race");
            Check((host.DiagnosticSubmittedInput.padButtons&0x2000)==0,"Bound Start leaked its B alias into the online menu");
            yield return MeasureOnline(session,"online-bound-start-overlay");
            Check(menu.IsOpen,"Held bound Start closed the online options overlay");
            boundStartButtons=0;yield return Frames(4);
        }
        menu.SetOpen(false);host.DiagnosticFocusOverride=null;Observe("online-resumed",session);
    }
    private IEnumerator MeasureOnline(Idas3MultiplayerSession session,string name){
        var local=session.LocalSnapshot.raceTicks;var remote=session.RemoteSnapshot.raceTicks;long received=session.RemoteSnapshotsReceived,sent=session.SnapshotsSent;
        double start=Time.realtimeSinceStartupAsDouble;Observe(name+"-before",session);
        while(Time.realtimeSinceStartupAsDouble-start<1.2){Check((host.Status.flags&2)==0,"Online native pause flag became set");yield return null;}
        Check(session.IsRacing&&session.RaceReleased,"Online race was interrupted");Check(session.LocalSnapshot.raceTicks>local+45&&session.RemoteSnapshot.raceTicks>remote+45,"Both source clocks must advance during options/focus loss");
        Check(session.RemoteSnapshotsReceived>received+15&&session.SnapshotsSent>sent+15,"Snapshot exchange stopped while options open/unfocused");Observe(name+"-after",session);
    }
    private IEnumerator CaptureCamera(string name,bool settled=true){
        lastCameraCaptureHash=null;
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-pause-no-capture")>=0){RecordCamera(name,null,settled);yield break;}
        // Manual Camera.Render and synchronous ReadPixels work without a
        // visible window; no IMGUI or window-present callback is needed.
        if(settled)yield return Frames(1);
        var camera=host.GetComponent<Camera>();var scene=host.GetComponent<Idas3SceneRenderer>();var ui=host.GetComponent<Idas3UnityUi>();
        var previous=camera.targetTexture;var previousActive=RenderTexture.active;RenderTexture target=null;Texture2D image=null;
        try{
            target=new RenderTexture(Screen.width,Screen.height,24,RenderTextureFormat.ARGB32){name="Actual Natural camera comparison",antiAliasing=1};
            Check(target.Create(),"Camera comparison capture target failed");camera.targetTexture=target;scene.ApplyFrame();ui.ApplyFrame();
            var cameras=new List<Camera>();foreach(var item in Resources.FindObjectsOfTypeAll<Camera>())if(item!=null&&item.enabled&&item.gameObject.activeInHierarchy&&item.targetTexture==target)cameras.Add(item);
            cameras.Sort((a,b)=>a.depth.CompareTo(b.depth));foreach(var item in cameras)item.Render();
            RenderTexture.active=target;image=new Texture2D(target.width,target.height,TextureFormat.RGB24,false);image.ReadPixels(new Rect(0,0,target.width,target.height),0,0);image.Apply();
            int visible=0;foreach(var pixel in image.GetPixels32())if(Math.Max(pixel.r,Math.Max(pixel.g,pixel.b))>24)++visible;
            Check(visible>image.width*image.height/100,"Camera comparison capture is blank");
            if(name=="fov-view-0-200"){
                // The nearest strip of asphalt on the start straight used to become solid sky.
                var road=image.GetPixels(image.width*35/100,image.height/100,image.width*30/100,4);
                Check(Array.Exists(road,p=>p!=road[0]),"Wide bumper view clipped the foreground road");
            }
            string file="camera-"+name+".png";byte[] png=image.EncodeToPNG();File.WriteAllBytes(Path.Combine(root,file),png);captures.Add(file);
            using(var hash=SHA256.Create())lastCameraCaptureHash=BitConverter.ToString(hash.ComputeHash(png)).Replace("-","").ToLowerInvariant();
            RecordCamera(name,lastCameraCaptureHash,settled);
        }finally{
            RenderTexture.active=previousActive;camera.targetTexture=previous;scene.ApplyFrame();ui.ApplyFrame();
            if(image!=null)Destroy(image);if(target!=null){target.Release();Destroy(target);}
        }
    }
    private IEnumerator Capture(string name){
        // Hidden standalone players do not receive the normal IMGUI Repaint.
        // The explicit scene-only mode still takes CaptureCamera's real scene
        // images and reports that menu appearance was not captured.
        if(SceneOnlyCapture||Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-pause-no-capture")>=0)yield break;
        bool displayConfirmation=options.DisplayConfirmationPending;
        var camera=host.GetComponent<Camera>();var scene=host.GetComponent<Idas3SceneRenderer>();var ui=host.GetComponent<Idas3UnityUi>();var previous=camera.targetTexture;
        var target=new RenderTexture(Screen.width,Screen.height,24,RenderTextureFormat.ARGB32){name="Actual pause OnGUI capture",antiAliasing=1};
        Check(target.Create(),"Pause capture target failed");camera.targetTexture=target;scene.ApplyFrame();ui.ApplyFrame();
        var cameras=new List<Camera>();foreach(var item in Resources.FindObjectsOfTypeAll<Camera>())if(item!=null&&item.enabled&&item.gameObject.activeInHierarchy&&item.targetTexture==target)cameras.Add(item);
        cameras.Sort((a,b)=>a.depth.CompareTo(b.depth));foreach(var item in cameras)item.Render();
        camera.targetTexture=previous;scene.ApplyFrame();ui.ApplyFrame();menu.RequestDiagnosticCapture(target);
        yield return Until(()=>menu.DiagnosticCaptureReady,5,"Pause menu did not repaint capture target "+name);yield return new WaitForEndOfFrame();
        var old=RenderTexture.active;RenderTexture.active=target;var image=new Texture2D(target.width,target.height,TextureFormat.RGB24,false);
        image.ReadPixels(new Rect(0,0,target.width,target.height),0,0);image.Apply();RenderTexture.active=old;
        var pixels=image.GetPixels32();int visible=0;foreach(var color in pixels)if(Math.Max(color.r,Math.Max(color.g,color.b))>24)++visible;
        File.WriteAllBytes(Path.Combine(root,"options-"+name+".png"),image.EncodeToPNG());captures.Add("options-"+name+".png");
        Check(visible>image.width*image.height/100&&menu.DiagnosticRepaints>0,"Options image is blank or has no actual menu repaint");
        float scale=Mathf.Min(1.5f,Mathf.Min(image.width/1072f,image.height/704f));
        float left=(image.width-1040*scale)*.5f,top=(image.height-680*scale)*.5f;
        int bestRed=0,samples=0,header=Mathf.RoundToInt(top+(displayConfirmation?204:2)*scale);
        float headerLeft=displayConfirmation?238:20,headerRight=displayConfirmation?802:1020;
        // RenderTexture readback orientation differs between graphics paths.
        // Require the long red header at its known edge, in either row order.
        for(int delta=-3;delta<=3;++delta)for(int orientation=0;orientation<2;++orientation){
            int red=0; samples=0;int row=Mathf.Clamp(orientation==0?header+delta:image.height-1-header+delta,0,image.height-1);
            for(int x=Mathf.RoundToInt(left+headerLeft*scale);x<left+headerRight*scale;x+=4){var pixel=pixels[row*image.width+x];++samples;if(pixel.r>160&&pixel.g<110&&pixel.b<120)++red;}
            bestRed=Math.Max(bestRed,red);
        }
        Check(samples>0&&bestRed>samples*.7f,"Capture "+name+" does not contain the actual "+(displayConfirmation?"confirmation":"pause/options")+" header");
        menu.CancelDiagnosticCapture();Destroy(image);target.Release();Destroy(target);
    }
    private void WriteReport(bool passed,string error,bool stopped){File.WriteAllText(Path.Combine(root,online?"pause-options-report.json":"report.json"),JsonUtility.ToJson(new Report{
        passed=passed,error=error,online=online,shutdownComplete=stopped,checks=checks,seconds=Time.realtimeSinceStartupAsDouble-began,options=options.Current,
        observations=observations.ToArray(),captures=captures.ToArray(),verifiedControllerResponses=verifiedControllerResponses.ToArray(),verifiedSteeringSmoothing=verifiedSteeringSmoothing.ToArray(),cameras=cameraObservations.ToArray(),fov=fovObservations.ToArray(),scope=FocusGapCheck?
        "Private native race with normal pause owner and injected keyboard/controller controls. Focus override supplies the neutral input gap seen when hardware is not sampled; held controls must wait for focused release before resuming. No OS Alt-Tab, physical device or visual capture acceptance.":FovCheck?
        "Isolated actual Unity/native race frozen through the ordinary pause owner. Unapplied/cancelled FOV drafts preserve live projection. Production options apply 50/100/150/200 percent to both arcade driving cameras; native camera FOV and VP agree with Unity projection/culling, pose and simulation remain fixed, and any rear-view mirror stays unchanged. Restores authored 100 percent and original view. Scene captures use Camera.Render and omit the managed pause overlay; no live online route or replay camera is exercised.":NaturalCameraCheck?
        "Keyboard C and controller Y switch between the two arcade race views. Checks default selection, persistence and rejection of the retired view.":
        "Actual game/options owners with isolated saves; keyboard/controller input traverses the normal SceneGame pause router. Controller response/deadzone checks use normal gameplay-row navigation and APPLY, native setters/getters, per-response persistence, bounds and isolated legacy JSON migration. Steering smoothing uses the sixth Gameplay slider, one-percent navigation, BACK cancellation, APPLY, native range checks, legacy-off defaults and global save/reload; online clocks and packets are checked while smoothing options remain open. Wheel rows and persistence are tested with live feedback disabled; enabled persistence uses a platform without hardware output. Focus loss uses its diagnostic override through normal managed/native gates. Options images use real OnGUI Repaint on AA1 target. Online snapshots use normal two-client LAN transport; this is not Steam internet or OS Alt-Tab event coverage."},true));}
    private void Finish(bool passed,string error){
        if(finished)return;finished=true;host.DiagnosticFocusOverride=null;bool stopped=false;
        try{host.StopNative();stopped=!host.Ready;}catch(Exception e){error=(error??"")+e.Message;passed=false;}
        WriteReport(passed&&stopped,error,stopped);Debug.Log((passed?"PASS":"FAIL")+" pause options "+error);
#if UNITY_EDITOR
        UnityEditor.EditorApplication.isPlaying=false;
#else
        Application.Quit(passed?0:1);
#endif
    }
}
