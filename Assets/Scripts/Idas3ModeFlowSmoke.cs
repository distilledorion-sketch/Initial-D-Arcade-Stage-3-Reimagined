using System;
using System.Collections;
using System.Collections.Generic;
using System.IO;
using System.Runtime.InteropServices;
using UnityEngine;

// Explicit private visual fixtures plus App-level source finish/timeout tests.
public sealed partial class Idas3ModeFlowSmoke : MonoBehaviour {
    private static bool MenuHighlightCheck => Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-menu-highlight-check")>=0;
    private static bool MenuPresentationCheck => MenuHighlightCheck || Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-menu-presentation-check")>=0;
    private static bool StartCheck => Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-start-check")>=0;
    private static readonly bool ChallengeChoiceCheck=Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-challenger-choice-check")>=0;
    private bool headlightsCheck;
    private KeyCode headlightKey;
    private ushort headlightPad;
    private Idas3ControlBindings headlightBindings;
    private ulong lastHighlightHash;
    private static bool LoadingTransitionCheck => Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-loading-transition-check")>=0;
    [DllImport("Idas3Unity",CallingConvention=CallingConvention.Cdecl)] private static extern int Idas3SceneModeFlowFixture(int scene);
    [DllImport("Idas3Unity",CallingConvention=CallingConvention.Cdecl)] private static extern int Idas3SceneModeFlowValue(int field);
    [DllImport("Idas3Unity",CallingConvention=CallingConvention.Cdecl)] private static extern int Idas3SceneGetPreRaceStatus(ref Idas3PreRaceSmoke.PreRaceStatus status);
    private Idas3PreRaceSmoke.PreRaceStatus StartStatus(){
        var status=new Idas3PreRaceSmoke.PreRaceStatus{size=(uint)Marshal.SizeOf<Idas3PreRaceSmoke.PreRaceStatus>()};
        Check(Idas3SceneGetPreRaceStatus(ref status)!=0,"Read countdown presentation");return status;
    }
    [Serializable] private class Report {
        public string schema="idas3-mode-flow-smoke-v1",applicationVersion,error,scope;
        public bool passed,shutdownComplete; public int checks; public string[] captures;
    }
    [Serializable] private class CommunityQueue {public Idas3CommunityTimes.Run[] runs;}
    private static string pendingRoot; private static Idas3ModeFlowSmoke active;
    private Idas3SceneGame host; private string root; private int checks; private uint padPulse; private ushort boundStartButtons;
    private bool finished,frozen; private double began; private long submittedFrames; private readonly List<string> captures=new List<string>();
    public static bool Configure(ref string saves){
        var args=Environment.GetCommandLineArgs();int at=Array.IndexOf(args,"-idas3-mode-flow-smoke");if(at<0)return false;
        if(at+1>=args.Length)throw new ArgumentException("Mode-flow diagnostic requires a NEW output directory.");
        pendingRoot=Path.GetFullPath(args[at+1]);if(Directory.Exists(pendingRoot)||File.Exists(pendingRoot))throw new IOException("Use a NEW mode-flow diagnostic directory.");
        Directory.CreateDirectory(pendingRoot);saves=Path.Combine(pendingRoot,"userdata");Directory.CreateDirectory(saves);
        File.WriteAllText(Path.Combine(pendingRoot,"ISOLATED_MODE_FLOW_TEST.txt"),"Private mode-flow fixtures. No ordinary saves loaded.\n");
        File.WriteAllText(Path.Combine(saves,"settings.txt"),"0 0 0 0 0 1 1 0\n");
        File.WriteAllText(Path.Combine(saves,"native_selection.txt"),"6 0\n");
        ConfigureInspectionLanguage(args,saves);
        Screen.SetResolution(1280,720,FullScreenMode.Windowed);AudioListener.volume=0;return true;
    }
    public static void Attach(Idas3SceneGame game){
        if(pendingRoot==null)return;active=game.gameObject.AddComponent<Idas3ModeFlowSmoke>();
        active.host=game;game.DiagnosticFocusOverride=true;active.root=pendingRoot;active.began=Time.realtimeSinceStartupAsDouble;active.StartCoroutine(active.Guard(active.Run()));
    }
    internal static bool PreparePhysicalInput(ref Func<KeyCode,bool> key,ref Idas3ControlBindings.PadState pad){
        if(active==null)return false;
        // Isolate the private frame fixtures before bindings/pause/music read
        // hardware; the user may still be playing the ordinary desktop build.
        key=_=>false;pad=StartCheck||ChallengeChoiceCheck?new Idas3ControlBindings.PadState{connected=true,buttons=active.boundStartButtons}:default;return true;
    }
    internal static bool PrepareFrame(ref Idas3Native.FrameInput frame){
        if(active==null)return true;if(active.finished||active.frozen)return false;
        var mapped=frame;
        frame=new Idas3Native.FrameInput{size=(uint)Marshal.SizeOf<Idas3Native.FrameInput>(),flags=1,deltaSeconds=1.0/60};
        if(StartCheck&&active.boundStartButtons!=0){frame.padConnected=mapped.padConnected;frame.padButtons=mapped.padButtons;}
        if(active.headlightsCheck){
            active.headlightBindings.Poll(k=>k==active.headlightKey,new Idas3ControlBindings.PadState{connected=true,buttons=active.headlightPad},Time.realtimeSinceStartupAsDouble);
            active.headlightBindings.ApplyDriving(ref frame);
        }
        ++active.submittedFrames;
        if(active.padPulse!=0){frame.padConnected=1;frame.padButtons=active.padPulse;active.padPulse=0;}return true;
    }
    private void Check(bool ok,string message){++checks;if(!ok)throw new InvalidOperationException(message+"; "+Idas3Native.Error());}
    private IEnumerator Frames(int count){for(int i=0;i<count;++i)yield return null;}
    private IEnumerator Pad(uint value){padPulse=value;yield return null;yield return null;}
    private void BindStart(){
        var bindings=host.ControlBindings;bindings.BeginEdit();
        Check(bindings.TrySetDraftPad(Idas3ControlBindings.ActionId.Start,Idas3ControlBindings.PadInput.B)&&bindings.ApplyDraft(),
            "Could not bind result/story Start to controller B");
    }
    private IEnumerator BoundStart(){
        boundStartButtons=0x2000;yield return Frames(2);
        Check((host.DiagnosticSubmittedInput.padButtons&0x10)!=0&&(host.DiagnosticSubmittedInput.padButtons&0x2000)==0,
            "Bound result/story Start did not reach native without its B alias");
    }
    private IEnumerator ReleaseBoundStart(){boundStartButtons=0;yield return Frames(4);}
    private IEnumerator Until(Func<bool> predicate,int count,string message){for(int i=0;i<count&&!predicate();++i)yield return null;Check(predicate(),message);}
    private IEnumerator Fixture(int scene){Check(Idas3SceneModeFlowFixture(scene)==1,"Fixture "+scene);yield return Frames(2);}
    private IEnumerator ChooseFullTuneCar(){
        foreach(int stage in new[]{2,3}){
            yield return Until(()=>Idas3SceneModeFlowValue(5)==stage&&Idas3SceneModeFlowValue(27)==1,300,"Saved driver still visits make/car selection "+stage);
            yield return Capture(stage==2?"full-tune-select-make":"full-tune-select-car");
            yield return Pad(0x1000);
        }
        yield return Until(()=>Idas3SceneModeFlowValue(23)==1||(Idas3SceneModeFlowValue(5)==12&&Idas3SceneModeFlowValue(27)==1),300,"Saved car opens upgrades or its stock tuning-route choice");
        if(Idas3SceneModeFlowValue(5)==12){
            yield return Capture("full-tune-stock-route");yield return Pad(0x1000);
        }
        yield return Until(()=>Idas3SceneModeFlowValue(23)==1,300,"Established car skips setup and enters upgrades");
    }
    private IEnumerator SelectFullTuneSavedCar(int car){
        Check(Idas3SceneModeFlowValue(5)==1,"Full Tune opens save selection");yield return Pad(0x1000);
        yield return Until(()=>Idas3SceneModeFlowValue(5)==2&&Idas3SceneModeFlowValue(27)==1,300,"Full Tune opens manufacturer selection");
        yield return Pad(0x1000);
        yield return Until(()=>Idas3SceneModeFlowValue(5)==3&&Idas3SceneModeFlowValue(27)==1,300,"Full Tune opens saved car selection");
        for(int i=0;i<35&&Idas3SceneModeFlowValue(43)!=car;++i)yield return Pad(8);
        Check(Idas3SceneModeFlowValue(43)==car,"Select the independent saved car");yield return Pad(0x1000);
    }
    private IEnumerator PerCarFullTune(){
        yield return Until(()=>host.Ready,600,"Scene initialized");
        yield return Fixture(350);yield return Fixture(365);
        foreach(int car in new[]{2,3}){
            if(car==3)yield return Fixture(369);
            yield return SelectFullTuneSavedCar(car);
            yield return Until(()=>Idas3SceneModeFlowValue(5)==12&&Idas3SceneModeFlowValue(27)==1,300,"Stock saved car gets an independent tuning route");
            yield return Fixture(366);yield return Capture("car-"+car+"-choose-route");
            yield return Pad(8);yield return Pad(0x2000);
            yield return Until(()=>Idas3SceneModeFlowValue(5)==3&&Idas3SceneModeFlowValue(27)==1,100,"Cancelling route selection returns to cars");
            yield return Fixture(366);yield return Pad(0x1000);
            yield return Until(()=>Idas3SceneModeFlowValue(5)==12&&Idas3SceneModeFlowValue(27)==1,300,"Cancelled stock route can be selected again");
            yield return Fixture(366);yield return Pad(8);yield return Capture("car-"+car+"-route-b");yield return Pad(0x1000);
            for(int frame=0;frame<300&&Idas3SceneModeFlowValue(23)!=1;++frame){
                Check(Idas3SceneModeFlowValue(5)!=11&&Idas3SceneModeFlowValue(5)!=4,"Saved driver bypasses name and transmission setup");yield return null;
            }
            Check(Idas3SceneModeFlowValue(23)==1,"Selected route starts Full Tune");
            frozen=true;Check(Idas3SceneModeFlowFixture(367)==1,"Independent B route upgrades persist and all other cars remain unchanged");frozen=false;
            yield return Frames(3);yield return Capture("car-"+car+"-tuned-mode");
            Check(Idas3Native.Idas3SceneFullTune()==1,"Reopen Full Tune for established B car");yield return Frames(3);
            yield return SelectFullTuneSavedCar(car);
            yield return Until(()=>Idas3SceneModeFlowValue(29)==0,300,"Previously tuned car bypasses route selection");
            frozen=true;Check(Idas3SceneModeFlowFixture(368)==1,"Previously tuned B route and fitted parts remain intact");frozen=false;
        }
        Finish(true,null);
    }
    private IEnumerator SaveClick(float x,float y){
        float scale=Math.Min(Screen.width/640f,Screen.height/480f);
        float left=(Screen.width-640f*scale)*.5f,top=(Screen.height-480f*scale)*.5f;
        Check(Idas3Native.Idas3SceneSaveMenuPointer(left+x*scale,top+y*scale,Screen.width,Screen.height,1)==1,"Save menu owns its pointer click");
        yield return Frames(3);
    }
    private IEnumerator SaveHover(float x,float y){
        float scale=Math.Min(Screen.width/640f,Screen.height/480f);
        float left=(Screen.width-640f*scale)*.5f,top=(Screen.height-480f*scale)*.5f;
        Check(Idas3Native.Idas3SceneSaveMenuPointer(left+x*scale,top+y*scale,Screen.width,Screen.height,2)==1,"Save menu owns its pointer hover");
        yield return Frames(3);
    }
    private IEnumerator SaveStage(int stage,string message){
        for(int i=0;i<350;++i){
            int current=Idas3SceneModeFlowValue(5);
            Check(current!=11&&current!=12,"Saved-driver selection skips name and tuning-package entry");
            if(current==stage&&Idas3SceneModeFlowValue(27)==1)break;
            yield return null;
        }
        Check(Idas3SceneModeFlowValue(5)==stage&&Idas3SceneModeFlowValue(27)==1,message);
    }
    private IEnumerator SaveTransmissionToMode(bool automatic,string message){
        if(Idas3SceneModeFlowValue(5)==13)yield return SavedDataToTransmission();
        yield return SaveStage(4,"Saved driver chooses Automatic or Manual before mode selection");
        if((Idas3SceneModeFlowValue(51)==1)!=automatic)yield return Pad(8);
        Check((Idas3SceneModeFlowValue(51)==1)==automatic,"Select the requested saved-car transmission");
        yield return Pad(0x1000);
        var entry=host.GetComponent<Idas3.Multiplayer.Idas3MultiplayerMenu>().BattleEntry;
        yield return Until(()=>entry.ChoosingChallengers,350,"Confirmed transmission opens the challenger choice");
        yield return Frames(2);yield return Pad(0x1000);
        yield return Until(()=>!entry.Active,350,"Refuse continues the saved-car setup");
        yield return Until(()=> (Idas3SceneModeFlowValue(5)==5||Idas3SceneModeFlowValue(5)==12)&&Idas3SceneModeFlowValue(27)==1,
            350,"Confirmed transmission reaches mode selection or an untuned car's route choice");
        if(Idas3SceneModeFlowValue(5)==12){
            yield return Capture("saved-stock-car-route");yield return Pad(0x1000);
            yield return Until(()=>Idas3SceneModeFlowValue(5)!=12,350,"Confirm the stock car's own tuning route");
        }
        yield return SaveStage(5,message);
    }
    private IEnumerator SavedDataToTransmission(bool inspect=false){
        yield return SaveStage(13,"Continue opens the original Saved Data screen");yield return Frames(20);
        bool japanese=Idas3GameOptions.UsesJapaneseDisc(Path.Combine(Application.streamingAssetsPath,"IDAS3"));
        if(inspect)foreach(int page in japanese?new[]{0,1,2,3,4,5,6,7}:new[]{0,1,2,3,5,6,7}){
            Check(Idas3SceneModeFlowValue(58)==page,"Saved Data page order: "+page);
            yield return Capture("saved-data-page-"+page);
            yield return Pad(0x8000);
        }
        yield return Pad(0x1000);yield return SaveStage(4,"Saved Data End resumes transmission selection");
    }
    private IEnumerator SaveBackToFiles(){
        yield return Pad(0x2000);yield return SaveStage(4,"Back from mode reopens transmission selection");
        yield return Pad(0x2000);yield return SaveStage(1,"Back from transmission returns to save actions");
        Check(Idas3SceneModeFlowValue(42)==1,"Returning from a confirmed saved car keeps its save actions open");
    }
    private IEnumerator SaveCancelCarTransmission(){
        yield return Pad(0x2000);yield return SaveStage(3,"Unconfirmed Change Car transmission returns to car selection");
        yield return Pad(0x2000);yield return SaveStage(2,"Cancelling the candidate car returns to manufacturer selection");
        yield return Pad(0x2000);yield return SaveStage(1,"Cancelling the manufacturer returns to save actions");
        Check(Idas3SceneModeFlowValue(42)==1,"Cancelled Change Car keeps the existing save actions open");
    }
    private IEnumerator SaveChooseMake(int make){
        yield return SaveStage(2,"Change Car reaches manufacturer selection");
        for(int i=0;i<7&&Idas3SceneModeFlowValue(44)!=make;++i)yield return Pad(8);
        Check(Idas3SceneModeFlowValue(44)==make,"Select requested manufacturer");
        yield return Capture("change-car-make-"+make);yield return Pad(0x1000);
        yield return SaveStage(3,"Selected manufacturer opens its cars without name entry");
    }
    private IEnumerator SaveChooseCar(int car){
        for(int i=0;i<35&&Idas3SceneModeFlowValue(43)!=car;++i)yield return Pad(8);
        Check(Idas3SceneModeFlowValue(43)==car,"Select requested saved-driver car");
        Check(Idas3SceneModeFlowValue(48)==1,"Car preview keeps the selected driver's name");
        yield return Capture("change-car-model-"+car);
    }
    private IEnumerator SaveCheckAllCarRosters(){
        // Every manufacturer retains its complete catalog, including cars that
        // have never been saved and stock cars without fitted parts.
        int[][] rosters={new[]{16,15,17,18},new[]{22,23,24,34,25,26},new[]{19,20,32,33,21},
            new[]{7,8,31,9,10,11,12,13,14},new[]{27,28,29},new[]{30},new[]{0,1,2,3,4,5,6}};
        var allCars=new HashSet<int>();
        for(int make=0;make<rosters.Length;++make){
            yield return SaveChooseMake(make);
            var visited=new HashSet<int>();
            int first=Idas3SceneModeFlowValue(43);
            for(int i=0;i<rosters[make].Length;++i){
                int car=Idas3SceneModeFlowValue(43);
                Check(Array.IndexOf(rosters[make],car)>=0&&visited.Add(car),"Manufacturer exposes each original car exactly once");
                Check(Idas3SceneModeFlowValue(48)==1,"Every car preview retains the existing driver name");
                allCars.Add(car);yield return Pad(8);
            }
            Check(Idas3SceneModeFlowValue(43)==first,"Complete manufacturer roster wraps to its first car");
            yield return Pad(0x2000);yield return SaveStage(2,"Catalog browsing returns to manufacturer selection");
        }
        Check(allCars.Count==35,"Change Car allows all 35 cars");
    }
    private static uint LegendProfileWord(byte[] bytes,int offset){return BitConverter.ToUInt32(bytes,24+offset);}
    private static void LegendProfileWord(byte[] bytes,int offset,uint value){for(int i=0;i<4;++i)bytes[24+offset+i]=(byte)(value>>(8*i));}
    private static void SealLegendProfile(byte[] bytes){
        uint hash=2166136261;unchecked{for(int i=0;i<bytes.Length;++i)if(i<20||i>=24){hash^=bytes[i];hash*=16777619;}}
        for(int i=0;i<4;++i)bytes[20+i]=(byte)(hash>>(8*i));
    }
    private static bool SameBytes(byte[] a,byte[] b){if(a.Length!=b.Length)return false;for(int i=0;i<a.Length;++i)if(a[i]!=b[i])return false;return true;}
    private IEnumerator LegendCycle(){
        yield return Until(()=>host.Ready,600,"Scene initialized");yield return Fixture(350);
        string saves=Path.Combine(root,"userdata","saves"),profile=Path.Combine(saves,"slot_1","driver_profiles_v1","car_00.profile");
        Check(File.Exists(profile),"Completed-story fixture has an existing tuned driver");
        byte[] completed=File.ReadAllBytes(profile);Check(completed.Length==24+1228,"Completed-story profile size");
        for(int enemy=0;enemy<31;++enemy)completed[24+116+enemy]=0x20;
        completed[24+147]=0x5a; // Canary next to the rival-result bytes.
        LegendProfileWord(completed,148,2);LegendProfileWord(completed,1180,LegendProfileWord(completed,1180)|0x0800c000u);
        SealLegendProfile(completed);File.WriteAllBytes(profile,completed);
        File.WriteAllBytes(Path.Combine(root,"legend-completed-before.profile"),completed);
        var others=new Dictionary<string,byte[]>();
        foreach(string file in Directory.GetFiles(saves,"*",SearchOption.AllDirectories)){
            string name=Path.GetFileName(file);
            if(file==profile||file==profile+".bak"||name=="save.txt"||name=="save.txt.bak")continue;
            others.Add(file,File.ReadAllBytes(file));
        }
        // Only the private fixture bytes are prepared above. All acceptance,
        // cancellation, mode/course choices and race loading use ordinary input.
        for(int visit=0;visit<2;++visit){
            yield return SaveClick(150,130);yield return SaveClick(380,380);
            yield return SaveStage(13,"Completed story opens Saved Data through Continue");
            byte[] saved=File.ReadAllBytes(profile);
            Check(LegendProfileWord(saved,148)==3,"Continue awards exactly one completed story cycle, including a second visit");
            Check(LegendProfileWord(saved,1180)==LegendProfileWord(completed,1180),"Continue retains unlocked rivals and fitted-car flags");
            for(int enemy=0;enemy<31;++enemy)Check(saved[24+116+enemy]==0,"Continue clears rival results "+enemy);
            for(int offset=0;offset<1228;++offset){
                if((offset>=80&&offset<147)||(offset>=148&&offset<152)||(offset>=1180&&offset<1184))continue;
                Check(saved[24+offset]==completed[24+offset],"Continue preserves car/tuning/points/rank byte "+offset);
            }
            foreach(var pair in others)Check(File.Exists(pair.Key)&&SameBytes(File.ReadAllBytes(pair.Key),pair.Value),"Continue preserves other cars, setup markers and save profiles");
            yield return Capture("legend-cycle-saved-data-"+visit);
            yield return SavedDataToTransmission();yield return SaveTransmissionToMode(false,"Completed-story driver reaches mode selection");
            if(visit==0){yield return SaveBackToFiles();yield return Pad(0x2000);yield return SaveStage(1,"Close save actions before the second Continue");}
        }
        // The source mode-menu initializer selects Legend (index zero) on
        // entry, regardless of Frontend's default member value.
        yield return Capture("legend-cycle-select-mode");yield return Pad(0x1000);
        yield return SaveStage(6,"Select Legend course");
        for(int i=0;i<12&&Idas3SceneModeFlowValue(30)!=0;++i)yield return Pad(4);
        Check(Idas3SceneModeFlowValue(30)==0,"Select Myogi after resetting the story");yield return Pad(0x1000);
        yield return SaveStage(10,"Legend opens its rival selection");
        yield return Until(()=> (host.GetComponent<Idas3SceneRenderer>().CurrentFrame.screenFadeArgb>>24)==0,60,"Rival selection completes its entry fade");
        yield return Capture("legend-cycle-rivals");yield return Pad(0x1000);
        yield return Until(()=> (host.Status.flags&512u)!=0,600,"Legend rival dialogue begins");
        for(int i=0;i<1200&&(host.Status.flags&512u)!=0;++i){padPulse=0x10;yield return null;}
        Check((host.Status.flags&512u)==0,"Held Start closes rival dialogue");
        yield return Until(()=>StartStatus().phase==1,1200,"Reset story reaches the actual race showcase");
        Check((Idas3SceneModeFlowValue(31)&1)==0,"Reset story starts a dry race");
        Check(StartStatus().playerRanges>0&&StartStatus().rivalRanges>0,"Both cars load into the reset story's race");
        yield return Capture("legend-cycle-dry-race");
        File.WriteAllBytes(Path.Combine(root,"legend-completed-after.profile"),File.ReadAllBytes(profile));
        Finish(true,null);
    }
    private IEnumerator ChallengerChoice(){
        Check(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-multiplayer-challenger-check")>=0,"Use isolated local matchmaking");
        yield return Until(()=>host.Ready,600,"Scene initialized");
        var session=host.MultiplayerSession;
        session.ConfigureLocalTest(41237,"SMOKE HOST");
        var entry=host.GetComponent<Idas3.Multiplayer.Idas3MultiplayerMenu>().BattleEntry;
        yield return Fixture(350);
        yield return SaveClick(150,366);
        foreach(int stage in new[]{2,3,4,12,11}){
            yield return Until(()=>Idas3SceneModeFlowValue(5)==stage&&Idas3SceneModeFlowValue(27)==1,350,"New card reaches setup stage "+stage);
            Check(!entry.Active,"New card setup still owns input at stage "+stage);
            if(stage!=11)yield return Pad(0x1000);
        }
        int slot=Idas3SceneModeFlowValue(28),car=Idas3SceneModeFlowValue(43);
        string card=Path.Combine(root,"userdata","saves","slot_"+(slot+1));
        string setup=Path.Combine(card,"driver_profiles_v1","car_"+car.ToString("D2")+".setup");
        Check(slot>=2&&!File.Exists(setup),"Fresh card is still being created during name entry");
        for(int i=0;i<6;++i)yield return Pad(0x1000);
        yield return Until(()=>entry.ChoosingChallengers,350,"Finished name entry opens the challenger choice");
        Check(File.Exists(setup)&&File.Exists(Path.Combine(card,"save.txt")),"Card and completed setup are saved before the prompt");
        yield return Frames(3);yield return Pad(0x1000);
        yield return Until(()=>!entry.Active,350,"New driver can refuse challengers");
        yield return SaveStage(5,"New driver continues to mode selection");
        Check(!entry.Active&&!session.IsQuickMatching,"The prompt appears once for a new card");
        yield return Fixture(351);yield return Fixture(370);
        yield return SaveClick(150,130);yield return SaveClick(380,380);yield return SavedDataToTransmission();
        yield return Pad(0x2000);yield return SaveStage(1,"Back from transmission returns to the card");
        Check(!entry.Active,"Backing out of transmission skips the challenger choice");
        yield return SaveClick(380,380);yield return SavedDataToTransmission();
        foreach(bool automatic in new[]{false,true}){
            if((Idas3SceneModeFlowValue(51)==1)!=automatic)yield return Pad(8);
            yield return Pad(0x1000);
            yield return Until(()=>entry.ChoosingChallengers,350,"Confirmed gearbox opens the challenger choice");
            Check(!entry.AcceptSelected,"Refuse is highlighted on entry");
            yield return Frames(30);
            int cues=Idas3SceneModeFlowValue(66);
            if(!automatic)yield return Capture("refuse-challengers");
            else{
                boundStartButtons=0x10;yield return Frames(3);boundStartButtons=0;yield return Frames(2);
                Check(entry.AcceptSelected,"Start toggles the challenger choice");
                Check(Idas3SceneModeFlowValue(66)==++cues,"Holding Start plays one selection sound");
                yield return Pad(4);Check(!entry.AcceptSelected,"Steer left selects Refuse");
                Check(Idas3SceneModeFlowValue(66)==++cues,"Selecting Refuse plays one change sound");
                yield return Pad(8);Check(entry.AcceptSelected,"Steer right selects Accept");
                Check(Idas3SceneModeFlowValue(66)==++cues,"Selecting Accept plays one change sound");
                yield return Pad(8);
                Check(Idas3SceneModeFlowValue(66)==cues,"Steering toward the selected option stays quiet");
                yield return Capture("accept-challengers");
            }
            // A steer-right edge on the same frame as acceleration must confirm
            // the displayed Refuse choice, even on a combined wheel/pedal report.
            yield return Pad(automatic?0x1000u:0x1008u);
            Check(Idas3SceneModeFlowValue(66)==cues+1,"Confirming the displayed option plays one confirmation sound");
            yield return Until(()=>!entry.Active,350,"Confirmed challenger choice dismisses");
            yield return SaveStage(5,"The original mode selection resumes");
            Check(session.IsQuickMatching==automatic,"Only Accept starts the local match search");
            if(automatic)Check(session.LocalSavedCar.Automatic,"The search uses the confirmed transmission");
            if(!automatic){yield return Pad(0x2000);yield return SaveStage(4,"Reopen the gearbox selection");}
        }
        yield return Pad(0x2000);yield return SaveStage(4,"Revisit the current challenger preference");
        yield return Pad(0x1000);yield return Until(()=>entry.ChoosingChallengers,350,"Choices reopen");
        Check(entry.AcceptSelected,"Existing search is reflected when revisiting");
        Check(!session.QuickMatchPending&&!session.IsQuickMatching,"Reopened prompt suspends the previous search before an opponent can take over");
        yield return Frames(2);yield return Pad(4);yield return Pad(0x1000);
        yield return Until(()=>!entry.Active,350,"Refuse dismisses");
        Check(!session.IsQuickMatching,"Refuse cancels the previous search");
        yield return Fixture(6);yield return Frames(30);yield return Pad(0x1000);
        yield return Until(()=>host.Status.frontendStage==6,160,"Time Attack course selection opens");
        yield return Frames(30);yield return Capture("built-in-course");
        yield return Fixture(240);
        yield return Until(()=>host.Status.racePhase==2&&(host.Status.flags&3)==0,160,"Solo race is running");
        Check(!session.QuickMatchPending&&!session.IsQuickMatching,"Refuse stays in effect through course selection and into the solo race");
        foreach(bool expected in new[]{true,false}){
            // With default controller bindings, Menu pauses and left-stick click
            // is cabinet Start during a race. Menu is cabinet Start in the frontend.
            boundStartButtons=0x40;yield return Frames(3);
            Check(host.ControlBindings.RaceCabinetStartHeld,"Left-stick click reaches the race Start binding");
            boundStartButtons=0;yield return Frames(3);
            Check((host.Status.flags&3)==0&&session.IsQuickMatching==expected,"Start toggles matchmaking while the solo race continues");
        }
        Finish(true,null);
    }
    private IEnumerator SaveChange(){
        yield return Until(()=>host.Ready,600,"Scene initialized");yield return Fixture(350);yield return Fixture(370);
        Check(Idas3SceneModeFlowValue(5)==1&&Idas3SceneModeFlowValue(42)==0,"Occupied saves open in the file list");
        yield return Capture("save-file-list");
        yield return SaveClick(305,380);
        Check(Idas3SceneModeFlowValue(5)==1&&Idas3SceneModeFlowValue(42)==0,"Blank panel click does not continue a save");
        yield return SaveClick(150,130);
        Check(Idas3SceneModeFlowValue(42)==1,"Clicking a save opens its right-hand actions");
        yield return Capture("save-continue");yield return Pad(2);
        Check(Idas3SceneModeFlowValue(50)==1,"Controller selects Change Car");
        yield return Capture("save-change-car");yield return Pad(0x2000);
        Check(Idas3SceneModeFlowValue(42)==0&&Idas3SceneModeFlowValue(5)==1,"Back closes the action panel first");
        yield return SaveClick(150,130);yield return SaveClick(380,380);
        yield return SavedDataToTransmission(true);yield return Fixture(370);
        Check(Idas3SceneModeFlowValue(43)==0&&Idas3SceneModeFlowValue(48)==1,"Continue keeps the current saved car and driver");
        Check(Idas3SceneModeFlowValue(51)==0,"Continue restores the saved manual transmission");
        yield return Capture("continue-choose-manual");
        yield return Pad(8);yield return Capture("continue-choose-automatic");yield return Fixture(371);
        yield return Pad(0x2000);yield return SaveStage(1,"Cancelling Continue transmission returns to save actions");
        yield return Fixture(371);yield return SaveClick(380,380);yield return SavedDataToTransmission();yield return Fixture(370);
        Check(Idas3SceneModeFlowValue(51)==0,"Cancelled Automatic preview does not replace the saved Manual default");
        yield return SaveTransmissionToMode(true,"Continue confirms Automatic and reaches mode selection");yield return Fixture(372);
        yield return Pad(0x2000);yield return SaveStage(4,"Mode Back reopens Continue transmission");
        Check(Idas3SceneModeFlowValue(51)==1,"Reopened transmission defaults to the confirmed Automatic setting");
        yield return Fixture(370);yield return Pad(8);yield return Fixture(371);
        yield return Pad(0x2000);yield return SaveStage(1,"Cancel a Manual preview without replacing Automatic");yield return Fixture(371);
        yield return SaveClick(380,380);yield return SavedDataToTransmission();yield return Fixture(370);
        Check(Idas3SceneModeFlowValue(51)==1,"Cancelled Manual preview does not replace saved Automatic");
        yield return Capture("continue-saved-automatic");yield return SaveTransmissionToMode(false,"Continue can change back to Manual");yield return Fixture(373);
        yield return SaveBackToFiles();yield return Fixture(374);

        // Browse every car, including an absent profile, then cancel before a
        // durable selection. No driver profile should be created by browsing.
        yield return SaveClick(520,380);yield return SaveCheckAllCarRosters();
        yield return SaveChooseMake(6);yield return SaveChooseCar(2);
        yield return Pad(0x2000);yield return SaveStage(2,"Back from a saved-driver car returns to its make");
        yield return Pad(0x2000);yield return Frames(3);
        Check(Idas3SceneModeFlowValue(5)==1&&Idas3SceneModeFlowValue(42)==1,"Cancelling car change returns to save actions");
        Check(Idas3SceneModeFlowFixture(353)==1,"Browsing and cancelling leave all saved profiles unchanged");

        yield return Fixture(370);yield return SaveClick(520,380);yield return SaveChooseMake(1);yield return SaveChooseCar(22);
        yield return Pad(0x1000);yield return SaveStage(4,"Previously tuned car opens its own transmission choice");
        Check(Idas3SceneModeFlowValue(51)==0,"Existing candidate defaults to its saved Manual transmission");
        yield return Pad(8);yield return Capture("change-car-choose-automatic");yield return Fixture(371);
        yield return SaveCancelCarTransmission();yield return Fixture(371);
        yield return SaveClick(520,380);yield return SaveChooseMake(1);yield return SaveChooseCar(22);yield return Pad(0x1000);
        yield return SaveStage(4,"Cancelled existing car can be selected again");
        Check(Idas3SceneModeFlowValue(51)==0,"Cancelled candidate Automatic setting was not persisted");
        yield return SaveTransmissionToMode(true,"Changed car confirms Automatic and reaches mode selection");yield return Fixture(372);
        yield return Pad(0x2000);yield return SaveStage(4,"Changed car mode reopens its persisted transmission");
        Check(Idas3SceneModeFlowValue(51)==1,"Changed car reopens with Automatic selected");
        yield return SaveTransmissionToMode(false,"Changed car can restore Manual without repeating manufacturer or name");yield return Fixture(373);
        Check(Idas3SceneModeFlowFixture(352)==1,"Changing to an existing car preserves its saved tuning, parts, and driver name");
        Check(Idas3SceneModeFlowValue(51)==0,"Changed saved car retains its manual transmission");
        yield return Capture("existing-car-select-mode");
        yield return Fixture(351);yield return SaveClick(150,130);yield return SaveClick(520,380);
        yield return SaveChooseMake(6);yield return SaveChooseCar(1);yield return Pad(0x1000);
        yield return SaveTransmissionToMode(false,"Existing stock car reaches mode selection after transmission confirmation");
        Check(Idas3SceneModeFlowFixture(354)==1,"Existing stock car stays stock with its saved paint, points and driver name");
        Check(Idas3SceneModeFlowValue(51)==0,"Existing stock car retains its saved manual transmission");
        yield return Capture("stock-car-select-mode");
        yield return Fixture(351);yield return SaveClick(150,130);yield return Fixture(370);yield return SaveClick(520,380);
        yield return SaveChooseMake(6);yield return SaveChooseCar(2);yield return Pad(0x1000);
        yield return SaveStage(4,"Never-saved car offers transmission before creating its profile");
        Check(Idas3SceneModeFlowValue(51)==0,"Fresh candidate initially inherits the driver's Manual transmission");
        yield return Pad(8);yield return Fixture(375);yield return Fixture(371);
        yield return SaveCancelCarTransmission();yield return Fixture(375);yield return Fixture(371);
        yield return SaveClick(520,380);yield return SaveChooseMake(6);yield return SaveChooseCar(2);yield return Pad(0x1000);
        yield return SaveStage(4,"Cancelled fresh car still offers its first transmission choice");
        Check(Idas3SceneModeFlowValue(51)==0,"Cancelled fresh-car Automatic preview does not survive reopening");
        yield return Capture("fresh-car-choose-manual");yield return SaveTransmissionToMode(false,"Never-saved car is committed only after transmission confirmation");yield return Fixture(373);
        Check(Idas3SceneModeFlowFixture(356)==1,"Never-saved car stays stock and persists with the existing driver name");
        Check(Idas3SceneModeFlowValue(51)==0,"Never-saved car inherits the driver's manual transmission");
        yield return Capture("fresh-car-select-mode");
        yield return Fixture(351);yield return Pad(1);yield return Capture("save-empty-slot");
        yield return SaveClick(150,366);yield return Frames(8);
        Check(Idas3SceneModeFlowValue(5)==2&&!Convert.ToBoolean(Idas3SceneModeFlowValue(46)),"Empty slot retains normal new-driver setup");
        yield return Fixture(351);yield return Fixture(357);
        yield return SaveClick(150,130);yield return SaveClick(400,410);
        Check(Idas3SceneModeFlowValue(52)==1&&Idas3SceneModeFlowValue(53)==0&&Idas3SceneModeFlowValue(54)==0,"Delete confirmation opens with No selected");
        yield return Capture("save-delete-no");yield return Pad(0x1000);
        Check(Idas3SceneModeFlowValue(52)==0&&Idas3SceneModeFlowValue(42)==1,"Default No closes the confirmation and keeps save actions open");
        Check(Idas3SceneModeFlowFixture(358)==1,"Confirming default No preserves every file in both saves");
        yield return SaveClick(400,410);yield return Pad(2);
        Check(Idas3SceneModeFlowValue(52)==1&&Idas3SceneModeFlowValue(53)==1,"Yes requires an explicit selection");
        yield return Capture("save-delete-yes");yield return Pad(0x2000);
        Check(Idas3SceneModeFlowValue(52)==0&&Idas3SceneModeFlowValue(42)==1,"Back cancels deletion even when Yes is selected");
        Check(Idas3SceneModeFlowFixture(358)==1,"Back preserves all per-car profiles and the other save");
        yield return SaveClick(400,410);
        Check(Idas3SceneModeFlowValue(52)==1&&Idas3SceneModeFlowValue(53)==0,"Reopening the confirmation resets its selection to No");
        yield return SaveClick(150,189);yield return SaveClick(380,380);yield return SaveClick(320,250);
        Check(Idas3SceneModeFlowValue(52)==1&&Idas3SceneModeFlowValue(5)==1,"Delete confirmation blocks underlying save rows and Continue");
        Check(Idas3SceneModeFlowFixture(358)==1,"Blocked modal clicks do not alter either save");
        yield return SaveHover(390,288);
        Check(Idas3SceneModeFlowValue(52)==1&&Idas3SceneModeFlowValue(53)==1,"Manually hovering Yes changes only the highlight");
        Check(Idas3SceneModeFlowFixture(358)==1,"Hovering Yes cannot delete or modify either save");
        yield return Capture("save-delete-pointer-yes");yield return SaveHover(240,288);
        Check(Idas3SceneModeFlowValue(53)==0,"Hovering No restores the safe highlight");
        yield return SaveClick(240,288);
        Check(Idas3SceneModeFlowValue(52)==0,"Clicking No cancels deletion");
        Check(Idas3SceneModeFlowFixture(358)==1,"Pointer No preserves the selected save");
        yield return SaveClick(400,410);yield return SaveClick(390,288);
        Check(Idas3SceneModeFlowValue(52)==0&&Idas3SceneModeFlowValue(42)==0&&Idas3SceneModeFlowValue(54)==0&&Idas3SceneModeFlowValue(5)==1,"Explicit Yes deletes the selected save and returns to the list");
        Check(Idas3SceneModeFlowValue(28)==-1,"Deleted save is no longer the active profile store");
        Check(Idas3SceneModeFlowFixture(359)==1,"Deletion removes every selected-save file and leaves the other save byte-identical");
        yield return Capture("save-deleted-slot");yield return Frames(120);
        Check(Idas3SceneModeFlowFixture(359)==1,"Further menu frames do not recreate the deleted save");
        yield return SaveClick(150,130);yield return SaveStage(2,"Deleted slot can begin a fresh driver");
        Check(Idas3SceneModeFlowValue(28)==0&&Idas3SceneModeFlowValue(46)==0,"The deleted slot starts ordinary setup rather than restoring its old driver");
        Check(Idas3SceneModeFlowFixture(359)==1,"Entering fresh setup does not restore deleted profiles or alter the other save");
        Finish(true,null);
    }
    private IEnumerator SaveLevel(int car,int level,string message){
        yield return Until(()=>Idas3SceneModeFlowValue(5)==1&&Idas3SceneModeFlowValue(56)==car&&
            Idas3SceneModeFlowValue(43)==car&&Idas3SceneModeFlowValue(55)==level,120,message);
    }
    private IEnumerator SaveLastUsedLevel(){
        yield return Until(()=>host.Ready,600,"Scene initialized");
        string saveRoot=Path.Combine(root,"userdata");
        Idas3.Multiplayer.Idas3MultiplayerRecords.SeedSaveMenuDiagnostic(saveRoot,0,
            new Idas3.Multiplayer.Idas3BattleRecord{battles=40,wins=30,level=12,streak=2});
        Idas3.Multiplayer.Idas3MultiplayerRecords.SeedSaveMenuDiagnostic(saveRoot,22,
            new Idas3.Multiplayer.Idas3BattleRecord{battles=90,wins=70,level=27,streak=4});
        Idas3.Multiplayer.Idas3MultiplayerRecords.SeedSaveMenuDiagnostic(saveRoot,8,
            new Idas3.Multiplayer.Idas3BattleRecord{battles=20,wins=12,level=6,streak=1});
        string damagedPath=Path.Combine(saveRoot,"online_records_v1","car_02.json");
        const string damagedRecord="{\"state\":null,\"sha256\":\"invalid\"}";
        File.WriteAllText(damagedPath,damagedRecord);
        yield return Fixture(350);yield return SaveLevel(0,12,"Save details show the remembered car and its aura level");
        yield return Capture("save-last-car-level-12");
        var invalidLevels=new uint[35];invalidLevels[0]=99;
        Check(Idas3Native.Idas3SceneSetSaveCarLevels(invalidLevels,34)==0&&Idas3SceneModeFlowValue(55)==12,"Malformed level count is rejected without changing the displayed level");
        invalidLevels[34]=100;
        Check(Idas3Native.Idas3SceneSetSaveCarLevels(invalidLevels,35)==0&&Idas3SceneModeFlowValue(55)==12,"Out-of-range level array is rejected atomically");
        Check(Idas3Native.Idas3SceneSetSaveCarLevels(null,35)==0&&Idas3SceneModeFlowValue(55)==12,"Null level array is rejected without changing saved-car details");
        yield return SaveClick(150,189);yield return SaveLevel(8,6,"Another save shows its own remembered car and level");
        yield return Capture("save-other-car-level-6");
        yield return SaveClick(150,130);yield return SaveClick(380,380);
        yield return SaveTransmissionToMode(false,"Continue opens mode selection with the remembered car after transmission confirmation");
        Check(Idas3SceneModeFlowValue(43)==0,"Continue uses the car shown in save details");
        yield return SaveBackToFiles();yield return SaveLevel(0,12,"Returning from Continue preserves the remembered car and level");yield return Fixture(374);
        yield return SaveClick(520,380);yield return SaveChooseMake(1);yield return SaveChooseCar(22);
        yield return Pad(0x1000);yield return SaveTransmissionToMode(false,"Selecting an owned car reaches mode selection after its transmission choice");
        yield return SaveBackToFiles();yield return SaveLevel(22,27,"Changing cars updates the remembered car and its aura level");
        Check(Idas3SceneModeFlowFixture(362)==1,"Changed remembered car retains its saved parts and tuning");
        yield return Capture("save-last-car-level-27");
        yield return SaveClick(520,380);yield return SaveChooseMake(6);yield return SaveChooseCar(0);
        yield return Pad(0x2000);yield return SaveStage(2,"Cancelling a preview returns to manufacturer selection");
        yield return Pad(0x2000);yield return SaveLevel(22,27,"Cancelled browsing restores the remembered car and level");
        Check(Idas3SceneModeFlowFixture(364)==1,"Cancelled browsing preserves the remembered car and all profile files");
        yield return SaveClick(520,380);yield return SaveChooseMake(6);yield return SaveChooseCar(1);
        yield return Pad(0x1000);yield return SaveTransmissionToMode(false,"Stock car reaches mode selection after its transmission choice");
        yield return SaveBackToFiles();yield return SaveLevel(1,1,"A car with no online history shows the fresh aura level");
        Check(Idas3SceneModeFlowFixture(363)==1,"Stock remembered car remains stock and keeps its own tuning points");
        yield return Capture("save-last-car-level-1");
        yield return SaveClick(520,380);yield return SaveChooseMake(1);yield return SaveChooseCar(22);
        yield return Pad(0x2000);yield return SaveStage(2,"Stock-car browsing can be cancelled");
        yield return Pad(0x2000);yield return SaveLevel(1,1,"Cancelled browsing does not replace the stock remembered car");
        Check(Idas3SceneModeFlowFixture(364)==1,"Cancelling a second car preview preserves the saved choice and other drivers");
        yield return Fixture(360);yield return SaveLevel(22,27,"The post-race helper persists the actual raced car for next menu entry");
        Check(Idas3SceneModeFlowFixture(361)==1,"Fresh storage reload retains the last raced car without touching tuning or another save");
        yield return Capture("save-last-raced-car-level-27");
        yield return SaveClick(150,130);yield return SaveClick(520,380);
        yield return SaveChooseMake(6);yield return SaveChooseCar(2);
        yield return Pad(0x1000);yield return SaveTransmissionToMode(false,"Car with unreadable online history can still be selected normally");
        yield return SaveBackToFiles();yield return SaveLevel(2,0,"Unreadable aura history displays an unknown level instead of inventing progression");
        Check(File.ReadAllText(damagedPath)==damagedRecord,"Unreadable aura history is preserved unchanged");
        yield return Capture("save-last-car-level-unavailable");
        yield return SaveClick(150,189);yield return SaveLevel(8,6,"Other save keeps its remembered car and aura level after changes");
        Finish(true,null);
    }
    private sealed class PerformancePlatform : Idas3GameOptions.IPlatform {
        public int Width=>1280;public int Height=>720;public int DisplayMode=>0;public double Now=>0;
        public Idas3GameOptions.ResolutionChoice[] Resolutions=>Array.Empty<Idas3GameOptions.ResolutionChoice>();
        public void Apply(Idas3GameOptions.Values a,Idas3GameOptions.Values b,bool displayChanged){}
    }
    private IEnumerator Run(){
        if(ChallengeChoiceCheck){yield return ChallengerChoice();yield break;}
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ending-leaf-check")>=0){yield return EndingLeaves();yield break;}
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ending-tire-check")>=0){yield return EndingTires();yield break;}
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ending-glare-check")>=0){yield return EndingGlare();yield break;}
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ending-flare-check")>=0){yield return EndingFlare();yield break;}
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ending-backfire-check")>=0){yield return EndingBackfire();yield break;}
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ending-weather-check")>=0){yield return EndingWeather();yield break;}
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ghost-check")>=0){
            yield return Until(()=>host.Ready,600,"Scene initialized");yield return Frames(3);frozen=true;
            Check(Marshal.SizeOf<Idas3Native.GhostState>()==48,"Ghost ABI layout");
            Check(Idas3SceneModeFlowFixture(-15)==1,"Native best-run capture and lifecycle checks");
            typeof(Idas3SceneGame).GetMethod("RefreshScene",System.Reflection.BindingFlags.Instance|System.Reflection.BindingFlags.NonPublic).Invoke(host,null);
            var ghost=host.GetComponent<Idas3TimeAttackGhost>();
            Check(ghost.Visible&&ghost.BestTimeSeconds>0,"Saved best ghost appears in production renderer");
            var first=new Idas3Native.GhostState{size=48};Check(Idas3Native.Idas3SceneGetGhostState(ref first)==1,"Read ghost pose");
            for(int i=0;i<144;++i)ghost.ApplyFrame();
            var last=new Idas3Native.GhostState{size=48};Check(Idas3Native.Idas3SceneGetGhostState(ref last)==1,"Reread ghost pose");
            Check(first.x==last.x&&first.y==last.y&&first.z==last.z&&first.yaw==last.yaw,"Extra render frames do not advance paused ghost");
            yield return Capture("ghost-on");
            ghost.ShowGhost=false;Check(!ghost.Visible,"Off hides immediately");yield return Capture("ghost-off");ghost.ShowGhost=true;ghost.ApplyFrame();
            var folder=Path.Combine(root,"legacy-options");Directory.CreateDirectory(folder);File.WriteAllText(Path.Combine(folder,"game-options.json"),"{\"version\":1}");
            var legacy=new Idas3GameOptions(new PerformancePlatform());legacy.Initialize(folder);Check(legacy.Current.timeAttackGhost,"Old settings default ghost on");
            var menu=host.PauseMenu;menu.SetOpen(true);menu.SelectTab(2);
            for(int i=0;i<3;++i)menu.Navigate(1);
            Check(menu.DiagnosticSelection==4&&host.GameOptions.Draft.timeAttackGhost,"Gameplay controller reaches ghost toggle");
            // Optional interactive capture: hidden Windows players do not send
            // OnGUI repaint events. Controller/settings checks run in both.
            if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ghost-menu-capture")>=0)yield return Capture("gameplay-ghost-setting");
            menu.Activate();
            Check(!host.GameOptions.Draft.timeAttackGhost&&host.GameOptions.Current.timeAttackGhost&&host.GameOptions.HasUnsavedChanges,"Toggle remains draft before Apply");
            for(int row=4;row<menu.OptionRows+2;++row)menu.Navigate(1);Check(menu.DiagnosticSelection==menu.OptionRows+2,"Apply remains reachable");menu.Activate();yield return Frames(2);
            Check(!host.GameOptions.Current.timeAttackGhost&&!ghost.ShowGhost&&!ghost.Visible,"Apply turns live ghost off");
            var reload=new Idas3GameOptions(new PerformancePlatform());reload.Initialize(Path.GetDirectoryName(host.GameOptions.FilePath));
            Check(!reload.Current.timeAttackGhost,"Ghost off survives restart");
            host.GameOptions.BeginEdit();host.GameOptions.Draft.timeAttackGhost=true;Check(host.GameOptions.ApplyDraft(),"Enable ghost again");ghost.ApplyFrame();
            Check(ghost.Visible&&ghost.BestTimeSeconds==first.finishTicks6000/6000.0,"Enable resumes same best at race time");
            host.GameOptions.BeginEdit();host.GameOptions.Draft.timeAttackGhost=false;host.GameOptions.BeginEdit();
            Check(host.GameOptions.Draft.timeAttackGhost,"Cancelled toggle preserves saved value");
            menu.SetOpen(false);Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-tsubaki-check")>=0){
            yield return Until(()=>host.Ready,600,"Scene initialized");yield return Frames(3);frozen=true;
            for(int fixture=400;fixture<=424;++fixture){
                Check(Idas3SceneModeFlowFixture(fixture)==1,"Tsubaki scene fixture");
                typeof(Idas3SceneGame).GetMethod("RefreshScene",System.Reflection.BindingFlags.Instance|System.Reflection.BindingFlags.NonPublic).Invoke(host,null);
                yield return Frames(3);
                if(fixture>400){
                    int variant=(fixture-401)/3;
                    var course=FindAnyObjectByType<Idas8HakoneCourse>();
                    Check(course.LoadedCourse=="TSUBAKI","Tsubaki scenery identity");
                    Check(Idas3CourseCatalog.SceneName(host.Status)=="Tsubaki Line","Tsubaki pause identity");
                    Check(course.LoadedVariant==(variant>=4?"night":"day")+((variant&2)!=0?"_wet":"_dry"),"Tsubaki weather/time identity");
                    Check(!Idas3CourseCatalog.RequiresNight(15),"Tsubaki allows day and night");
                }
                yield return Capture("tsubaki-"+fixture);
                if(fixture==404){
                    var camera=host.GetComponent<Camera>();var oldTarget=camera.targetTexture;int oldMask=camera.cullingMask;
                    var rt=new RenderTexture(1280,720,24);var image=new Texture2D(1280,720,TextureFormat.RGB24,false);var previous=RenderTexture.active;
                    try{camera.targetTexture=rt;camera.cullingMask=1<<28;camera.Render();RenderTexture.active=rt;image.ReadPixels(new Rect(0,0,1280,720),0,0);image.Apply();File.WriteAllBytes(Path.Combine(root,"menu-background.png"),image.EncodeToPNG());}
                    finally{RenderTexture.active=previous;camera.targetTexture=oldTarget;camera.cullingMask=oldMask;rt.Release();Destroy(rt);Destroy(image);}
                }
            }
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-sadamine-boundary-check")>=0){
            yield return Until(()=>host.Ready,600,"Scene initialized");yield return Frames(3);frozen=true;
            for(int fixture=380;fixture<=391;++fixture){
                yield return Fixture(fixture);
                typeof(Idas3SceneGame).GetMethod("RefreshScene",System.Reflection.BindingFlags.Instance|System.Reflection.BindingFlags.NonPublic).Invoke(host,null);
                yield return Frames(3);yield return Capture("sadamine-boundary-"+fixture);
                int paired=FindAnyObjectByType<Idas8HakoneCourse>().PairedRoadsideTriangles;
                bool baseline=Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-roadside-foliage-baseline")>=0;
                Check(baseline?paired==0:paired>17000,"Requested baseline/corrected roadside forest and bush faces loaded");
                if(fixture==380){
                    var renderer=host.GetComponent<Idas3SceneRenderer>();var camera=renderer.CurrentFrame.mainCamera;
                    for(int frame=0;frame<50;++frame){
                        bool jitter=frame>=25;int tick=frame%25;
                        float wave=Mathf.Sin(tick*Mathf.PI/12),offset=wave*(jitter?.0003f:.03f);
                        Vector3 eye=camera.eye+new Vector3(offset,0,0);
                        renderer.SetDiagnosticCameraPose(eye,eye+Quaternion.AngleAxis(jitter?wave*.005f:(tick-12)*.3f,Vector3.up)*(camera.target-camera.eye));
                        renderer.ApplyFrame();yield return Frames(1);yield return Capture((jitter?"sadamine-tree-jitter-":"sadamine-tree-motion-")+tick.ToString("D2"));
                    }
                    renderer.ClearDiagnosticCameraPose();renderer.ApplyFrame();
                }
            }
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-sadamine-stability-check")>=0){
            yield return Until(()=>host.Ready,600,"Scene initialized");yield return Frames(3);frozen=true;
            Check(Idas3SceneModeFlowFixture(-14)==1,"Sadamine live driving, camera routing and unchanged source physics");
            typeof(Idas3SceneGame).GetMethod("RefreshScene",System.Reflection.BindingFlags.Instance|System.Reflection.BindingFlags.NonPublic).Invoke(host,null);
            yield return Frames(3);yield return Capture("sadamine-live-road-presentation");
            foreach(int fixture in new[]{230,231,232,233,234,235,236,237}){
                yield return Fixture(fixture);
                typeof(Idas3SceneGame).GetMethod("RefreshScene",System.Reflection.BindingFlags.Instance|System.Reflection.BindingFlags.NonPublic).Invoke(host,null);
                yield return Frames(3);yield return Capture("sadamine-trees-"+fixture);
            }
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-imported-shadow-check")>=0){
            yield return Until(()=>host.Ready,600,"Scene initialized");yield return Frames(3);frozen=true;
            string shadowGpuError=null;
            try{Idas8ImportedShadowChecks.Gpu(Check,root);}catch(Exception e){shadowGpuError=e.ToString();}
            foreach(int first in new[]{260,230})for(int i=0;i<8;i++){
                Check(Idas3SceneModeFlowFixture(first+i)==1,"Imported shadow scene fixture");
                typeof(Idas3SceneGame).GetMethod("RefreshScene",System.Reflection.BindingFlags.Instance|System.Reflection.BindingFlags.NonPublic).Invoke(host,null);
                yield return Frames(3);
                string pack=first==260?"HAKONE":"SADAMINE";
                string variant=new[]{"day_dry","day_wet","night_dry","night_wet"}[i/2];
                var course=FindAnyObjectByType<Idas8HakoneCourse>();
                Idas8ImportedShadowChecks.Scene(Check,course,pack,(i&1)!=0,variant);
                yield return Capture(pack.ToLowerInvariant()+"-"+(first+i));
            }
            Check(shadowGpuError==null,"GPU shadow checks: "+shadowGpuError);
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ta-leaderboard-check")>=0){
            yield return Until(()=>host.Ready,600,"Scene initialized");yield return Frames(3);frozen=true;
            Check(Idas3SceneModeFlowFixture(-2)==1,"Actual TA finish, personal records and nonqualifying leaderboard handoff");frozen=false;
            yield return Frames(120);
            Check(Idas3SceneModeFlowValue(1)==2,"Leaderboard is visible after a finish outside the top ten");
            yield return Capture("time-attack-outside-top-ten");
            yield return Pad(0x1000);yield return Until(()=>Idas3SceneModeFlowValue(1)==5,60,"Leaderboard confirm reaches Password");
            yield return Frames(20);yield return Capture("time-attack-password");yield return Pad(0x1000);
            yield return Until(()=>Idas3SceneModeFlowValue(1)==3,60,"Password confirm reaches Continue");
            yield return Capture("time-attack-continue");yield return Pad(0x1000);
            yield return Until(()=>Idas3SceneModeFlowValue(0)==0&&Idas3SceneModeFlowValue(4)==1,100,"Continue returns to course selection");
            int leaderboardCourseStage=Idas3SceneModeFlowValue(5);
            yield return Fixture(6);yield return Pad(0x8);yield return Pad(0x1000);
            yield return Until(()=>Idas3SceneModeFlowValue(0)==0&&Idas3SceneModeFlowValue(4)==1,900,"Continue No shows card retrieval and Game Over, then exits");
            Check(Idas3SceneModeFlowValue(5)!=leaderboardCourseStage,"Continue No returns to title");
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-hud-drift-check")>=0){
            yield return Until(()=>host.Ready,600,"Scene initialized");yield return Frames(3);frozen=true;
            Check(Idas3SceneModeFlowFixture(-13)==1,"Live drift detector, contact gating and physics isolation");
            Check(Idas3ArcadeHud.Read(out var telemetry)&&telemetry.version>=4&&(telemetry.flags&8)!=0&&telemetry.driftOpacity>.99f,"Native graded drift telemetry reaches managed HUD");
            Check(((telemetry.flags>>16)&7)>=5&&((telemetry.flags>>16)&7)<=6,"Native HUD exposes the selected car's maximum gear");
            Check(Idas3ArcadeHud.DriftLevel(telemetry)<4,"Native drift grade reaches managed HUD");
            File.WriteAllText(Path.Combine(root,"drift-grades.txt"),Idas3MeterDriftChecks.RunChecks());
            Check(Idas3ArcadeHud.LampOpacity(new Idas3ArcadeHud.Telemetry{version=1,driftOpacity=1})==0,"Old telemetry cannot light drift lamp");
            Check(Idas3ArcadeHud.LampOpacity(new Idas3ArcadeHud.Telemetry{version=2,driftOpacity=float.NaN})==0,"Invalid opacity cannot reach shader");
            Check(Idas3ArcadeHud.LampOpacity(new Idas3ArcadeHud.Telemetry{version=2,driftOpacity=.4f})==.4f,"Release fade continues with active flag clear");
            var options=host.GameOptions;options.BeginEdit();options.Draft.hudMeterStyle=1;Check(options.ApplyDraft(),"Enable Stuttgart meter");
            var ui=host.GetComponent<Idas3UnityUi>();ui.ApplyFrame();
            Check(ui.ArcadeMeterVisible&&ui.ArcadeDriftLampOpacity>.99f,"Rendered meter receives live lamp opacity");
            yield return Capture("stuttgart-live-drift");frozen=true;
            Check(Mathf.Abs(ui.ArcadeDriftLampOpacity-telemetry.driftOpacity)<.001f,"Paused lamp remains stable");
            Check(VerifyDriftLampPixels(0,"lamp-off")<VerifyDriftLampPixels(.5f,"lamp-fading"),"Fade brightens the recovered lamp");
            Check(VerifyDriftLampPixels(.5f,null)<VerifyDriftLampPixels(1,"lamp-on"),"Full lamp is brighter than half fade");
            options.BeginEdit();options.Draft.hudMeterStyle=0;Check(options.ApplyDraft(),"Original HUD can be restored");ui.ApplyFrame();
            Check(!ui.ArcadeMeterVisible&&ui.ArcadeDriftLampOpacity==0,"Lamp stays inside optional meter");
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-per-car-full-tune-check")>=0){yield return PerCarFullTune();yield break;}
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-save-level-check")>=0){yield return SaveLastUsedLevel();yield break;}
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-legend-cycle-check")>=0){yield return LegendCycle();yield break;}
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-roadside-dust-sequence-check")>=0){yield return RoadsideDustSequence();yield break;}
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-moving-mirror-check")>=0){yield return MovingMirror();yield break;}
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-stopped-mirror-check")>=0){yield return StoppedMirror();yield break;}
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-roadside-dust-check")>=0){yield return RoadsideDust();yield break;}
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-car-inspection-check")>=0){yield return CarInspection();yield break;}
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-save-change-check")>=0){yield return SaveChange();yield break;}
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-pause-course-check")>=0){
            yield return Until(()=>host.Ready,600,"Scene initialized");yield return Frames(3);
            if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-release-presence-check")>=0)Idas3DiscordChecks.Run(Check);
            for(int course=0;course<9;++course)
                Check(Idas3CourseCatalog.SceneName(new Idas3Native.Status{course=course,flags=128u|131072u})==Idas3CourseCatalog.Names[course],"Original course pause identity");
            int[] fixtures={308,311,320,323,332,335,284,288,260,261,230,231,250};
            string[] names={"Myogi (Special Stage)","Myogi (Special Stage)","Usui (Special Stage)","Usui (Special Stage)",
                "Momiji Line","Momiji Line","Enna Skyline","Enna Skyline","Hakone","Hakone","Sadamine","Sadamine","Akina"};
            var field=typeof(Idas3PauseMenu).GetField("courseName",System.Reflection.BindingFlags.Instance|System.Reflection.BindingFlags.NonPublic);
            for(int i=0;i<fixtures.Length;++i){
                host.PauseMenu.SetOpen(false);frozen=true;
                Check(Idas3SceneModeFlowFixture(fixtures[i])==1,"Pause course fixture");
                typeof(Idas3SceneGame).GetMethod("RefreshScene",System.Reflection.BindingFlags.Instance|System.Reflection.BindingFlags.NonPublic).Invoke(host,null);
                yield return Frames(3);host.PauseMenu.SetOpen(true);yield return Frames(2);
                Check(host.PauseMenu.IsOpen,"Course pause opens");
                Check((string)field.GetValue(host.PauseMenu)==names[i],"Pause header uses actual map: "+names[i]);
                var status=host.Status;status.flags|=128u|131072u;
                Check(Idas3CourseCatalog.SceneName(status)==names[i],"Online/wet flags preserve course name");
                if(i%2==0&&Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-pause-no-capture")<0)yield return Capture("pause-course-"+fixtures[i]);
            }
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-special-stage-check")>=0){
            yield return Until(()=>host.Ready,600,"Scene initialized");yield return Frames(3);
            for(int courseId=0;courseId<Idas3CourseCatalog.Count;++courseId)for(int direction=0;direction<2;++direction){
                var metadata=new Idas3ReplayData.Details{condition=courseId*2+direction,playerName="TEST",mode=0,night=1,weather=0};
                string stem=Idas3ReplayLibrary.FileStem(metadata);
                Check(stem.Contains("_"+Idas3CourseCatalog.DirectionToken(courseId,direction!=0)+"_"),"Every supported replay filename has a direction");
            }
            for(int fixture=308;fixture<=343;++fixture){
                frozen=true;Check(Idas3SceneModeFlowFixture(fixture)==1,"Special Stage fixture: "+Idas3Native.Error());
                typeof(Idas3SceneGame).GetMethod("RefreshScene",System.Reflection.BindingFlags.Instance|System.Reflection.BindingFlags.NonPublic).Invoke(host,null);
                yield return Frames(3);
                var course=FindAnyObjectByType<IdasSpecialStageEnnaCourse>();
                Check(course!=null&&course.LoadedCourseId==12+(fixture-308)/12,"Correct Special Stage scenery loaded");course.VerifyPresentation();
                yield return Capture("special-stage-"+fixture);
            }
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-selection-defaults-check")>=0){
            yield return Until(()=>host.Ready,600,"Scene initialized");yield return Frames(3);
            int[] stages={7,8,9,9,7,8,6,6},conditions={0,0,0,7,6,4,4,4};
            for(int fixture=300;fixture<=307;++fixture){
                frozen=true;Check(Idas3SceneModeFlowFixture(fixture)==1,"Selection defaults fixture");
                typeof(Idas3SceneGame).GetMethod("RefreshScene",System.Reflection.BindingFlags.Instance|System.Reflection.BindingFlags.NonPublic).Invoke(host,null);
                yield return Frames(3);
                Check(Idas3SceneModeFlowValue(5)==stages[fixture-300],"Expected course setup screen");
                Check(Idas3SceneModeFlowValue(41)==conditions[fixture-300],"Left defaults, explicit choices and forced conditions");
                yield return Capture("selection-"+fixture);
            }
            // Enna is night-only. Pick the reverse route and rain, then launch from the popup.
            frozen=false;
            yield return Pad(8);yield return Pad(0x1000);
            yield return Pad(8);yield return Pad(0x1000);
            Check(Idas3SceneModeFlowValue(41)==7,"Mods picker kept uphill, wet and forced night");
            yield return Pad(0x1000);
            yield return Until(()=>(host.Status.flags&1u)==0&&(host.Status.flags&1048576u)!=0,900,"Selected Enna race loads from Mods");
            Finish(true,null);yield break;
        }

        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-enna-gates-check")>=0){
            yield return Until(()=>host.Ready,600,"Scene initialized");yield return Frames(3);
            bool baseline=Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-enna-gates-baseline")>=0;
            for(int fixture=284;fixture<=299;++fixture){
                frozen=true;Check(Idas3SceneModeFlowFixture(fixture)==1,"Enna gate fixture");
                typeof(Idas3SceneGame).GetMethod("RefreshScene",System.Reflection.BindingFlags.Instance|System.Reflection.BindingFlags.NonPublic).Invoke(host,null);
                yield return Frames(3);
                var course=FindAnyObjectByType<IdasSpecialStageEnnaCourse>();
                Check(course!=null&&course.Loaded,"Enna course loaded");course.VerifyPresentation();
                int paired=0;
                foreach(var renderer in course.GetComponentsInChildren<MeshRenderer>()){
                    var material=renderer.sharedMaterial;
                    if(material==null||!material.name.StartsWith("Enna ")||!IdasSpecialStageEnnaCourse.IsPairedGateTexture(material.name.Substring(5)))continue;
                    paired++;
                    Check(material.shader.name==Resources.Load<Shader>(baseline?"Idas3SceneDirect":"Idas3Scene").name,"Gate face selection shader");
                }
                Check(paired==10,"All active start and finish paired gate skins present");
                yield return Capture("enna-gates-"+fixture);
            }
            Finish(true,null);yield break;
        }

        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-hakone-signs-check")>=0){
            yield return Until(()=>host.Ready,600,"Scene initialized");yield return Frames(3);
            bool startPoles=Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-hakone-start-check")>=0;
            int first=startPoles?268:Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-hakone-straight-check")>=0?276:260;
            for(int fixture=first;fixture<=first+7;++fixture){
                frozen=true;Check(Idas3SceneModeFlowFixture(fixture)==1,"Hakone sponsor fixture: "+Idas3Native.Error());
                typeof(Idas3SceneGame).GetMethod("RefreshScene",System.Reflection.BindingFlags.Instance|System.Reflection.BindingFlags.NonPublic).Invoke(host,null);
                yield return Frames(3);
                int downhill=0,uphill=0;
                foreach(var renderer in FindObjectsByType<MeshRenderer>(FindObjectsSortMode.None)){
                    if(renderer.sharedMaterial==null)continue;
                    int direction=Idas8HakoneCourse.SceneryDirection("HAKONE",renderer.sharedMaterial.name);
                    if(direction==0)continue;
                    if(direction>0)uphill++;else downhill++;
                    Check(renderer.enabled==((direction>0)==((fixture&1)!=0)),"Exactly one directional gate/scenery version is rendered");
                }
                Check(downhill>0&&uphill>0,"Both authored directional groups are present");
                if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-signs-baseline")>=0){
                    foreach(var renderer in FindObjectsByType<MeshRenderer>(FindObjectsSortMode.None))foreach(var material in renderer.sharedMaterials)
                        if(material!=null&&material.IsKeywordEnabled("IDAS_IMPORTED_COURSE"))material.SetFloat("_ImportedSponsorSigns",0);
                }
                yield return Capture("hakone-"+fixture);
            }
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-driving-effects-check")>=0){
            yield return Until(()=>host.Ready,600,"Scene initialized");yield return Frames(3);frozen=true;
            for(int fixture=250;fixture<=253;++fixture){
                Check(Idas3SceneModeFlowFixture(fixture)==1,"Driving effects fixture");
                frozen=false;yield return Frames(3);frozen=true;
                Check(Idas3SceneModeFlowValue(38)>0,"Road-contact skid marks exist");
                Check(Idas3SceneModeFlowValue(39)>0,"Recovered-texture tire smoke exists");
                yield return Capture("effects-"+fixture);
                if(fixture==251){
                    string name="Original texture "+(Idas3SceneModeFlowValue(40)+4)+" sampler ";
                    foreach(var tex in Resources.FindObjectsOfTypeAll<Texture2D>())if(tex.name.StartsWith(name)){
                        var rt=new RenderTexture(tex.width,tex.height,0,RenderTextureFormat.ARGB32);rt.Create();Graphics.Blit(tex,rt);
                        var prior=RenderTexture.active;RenderTexture.active=rt;
                        var copy=new Texture2D(tex.width,tex.height,TextureFormat.RGBA32,false);copy.ReadPixels(new Rect(0,0,tex.width,tex.height),0,0);copy.Apply();
                        File.WriteAllBytes(Path.Combine(root,"gpu-smoke.png"),copy.EncodeToPNG());
                        bool transparent=true;
                        for(int edge=0;edge<copy.width;++edge)transparent&=copy.GetPixel(edge,0).a<.01f&&copy.GetPixel(edge,copy.height-1).a<.01f&&copy.GetPixel(0,edge).a<.01f&&copy.GetPixel(copy.width-1,edge).a<.01f;
                        Check(transparent,"Entire smoke GPU boundary is transparent");
                        RenderTexture.active=prior;Destroy(copy);rt.Release();Destroy(rt);break;
                    }
                }
            }
            Check(Idas3SceneModeFlowFixture(-11)==1,"Live original driving effects and physics isolation");
            Finish(true,null);yield break;
        }

        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-headlight-toggle-check")>=0){
            yield return Until(()=>host.Ready,600,"Scene initialized");yield return Frames(3);
            headlightsCheck=true;headlightBindings=new Idas3ControlBindings();headlightBindings.Initialize(Path.Combine(root,"binding-test"));
            for(int fixture=240;fixture<=242;++fixture){
                Check(Idas3SceneModeFlowFixture(fixture)==1,"Headlight race fixture");yield return Frames(65);
                Check(Idas3SceneModeFlowValue(36)==1,"Night race starts with headlights on");yield return Capture("headlights-"+fixture+"-on");
                headlightKey=KeyCode.H;yield return Frames(65);
                Check(Idas3SceneModeFlowValue(36)==0,"Held H switches lights off once");
                if(fixture!=241)Check(Idas3SceneModeFlowValue(37)==0,"Pop-up headlights close");
                yield return Capture("headlights-"+fixture+"-off");headlightKey=KeyCode.None;yield return Frames(3);
                headlightPad=0x80;yield return Frames(65);
                Check(Idas3SceneModeFlowValue(36)==1,"Right-stick click switches lights back on once");
                yield return Capture("headlights-"+fixture+"-restored");headlightPad=0;yield return Frames(3);
            }
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-signs-enna-check")>=0){
            yield return Until(()=>host.Ready,600,"Scene initialized");yield return Frames(3);
            frozen=true;Check(Idas3SceneModeFlowFixture(208)==1,"Enna selection");yield return Capture("enna-course");
            for(int fixture=230;fixture<=237;++fixture){
                frozen=true;Check(Idas3SceneModeFlowFixture(fixture)==1,"Sadamine sponsor fixture: "+Idas3Native.Error());
                typeof(Idas3SceneGame).GetMethod("RefreshScene",System.Reflection.BindingFlags.Instance|System.Reflection.BindingFlags.NonPublic).Invoke(host,null);
                yield return Frames(3);yield return Capture("sadamine-"+fixture);
            }
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-map-weather-check")>=0){
            yield return Until(()=>host.Ready,600,"Scene initialized");
            yield return Frames(3); // Imported pack registration completes after diagnostic attachment.
            bool baseline=Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-weather-baseline")>=0;
            if(baseline)File.WriteAllText(Path.Combine(root,"UNSHELTERED_BASELINE.txt"),"Diagnostic emitter without shelter");
            frozen=true;Check(Idas3SceneModeFlowFixture(207)==1,"Sadamine selection");yield return Capture("sadamine-course");
            for(int fixture=210;fixture<=(baseline?213:225);++fixture){
                frozen=true;Check(Idas3SceneModeFlowFixture(fixture)==1,"Tunnel fixture: "+Idas3Native.Error());
                yield return Capture("tsuchisaka-"+fixture);
            }
            Finish(true,null);yield break;
        }

        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-akagi-intro-check")>=0){
            yield return Until(()=>host.Ready,600,"Scene initialized");
            for(int fixture=200;fixture<=205;++fixture){
                frozen=true;Check(Idas3SceneModeFlowFixture(fixture)==1,"Akagi intro fixture: "+Idas3Native.Error());
                yield return Capture("akagi-"+fixture);
            }
            frozen=true;Check(Idas3SceneModeFlowFixture(206)==1,"All original course starting cells: "+Idas3Native.Error());
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-bunta-difficulty-check")>=0){
            yield return Frames(3);Check(host.Ready,"Scene initialized");
            Check(Idas3SceneModeFlowFixture(-10)==1,"Bunta difficulty regression: "+Idas3Native.Error());
            Finish(true,null);yield break;
        }
        yield return Until(()=>host.Ready,600,"Game initialization");
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-replay-performance-check")>=0){
            yield return Frames(3);frozen=true;
            Check(Idas3CommunityTimes.SubmissionBuild(Idas3CommunityTimes.ClientBuild),"Player version must match the Time Attack submission policy");
            Check(Idas3SceneModeFlowFixture(-8)==1,"Online/Legend capture keeps exact opponent telemetry");
            var library=host.GetComponent<Idas3ReplayLibrary>();
            yield return Until(()=>Idas3ReplayLibrary.Files(library.Folder).Length==1,600,"Background local save");
            var source=File.ReadAllBytes(Path.Combine(root,"online-player.idr"));
            const int count=18000;var raw=new byte[96+160*count];Array.Copy(source,raw,96);
            Array.Copy(BitConverter.GetBytes(count*100),0,raw,4,4);Array.Copy(BitConverter.GetBytes(count),0,raw,8,4);
            for(int i=0;i<count;i++){Array.Copy(source,96,raw,96+i*160,160);Array.Copy(BitConverter.GetBytes(i+1),0,raw,96+i*160,4);Array.Copy(BitConverter.GetBytes((i+1)*100),0,raw,192+i*160,4);}
            var meta=new Idas3ReplayData.Details{mode=0,condition=0,car=0,ticks6000=count*100,playerName="PERF TEST"};
            var watch=System.Diagnostics.Stopwatch.StartNew();
            string synchronous=Idas3ReplayLibrary.Save(Path.Combine(root,"sync"),meta,raw,Array.Empty<byte>());
            double syncMs=watch.Elapsed.TotalMilliseconds;watch.Restart();
            var job=Idas3ReplayLibrary.SaveAsync(Path.Combine(root,"async"),meta,raw,Array.Empty<byte>());
            double dispatchMs=watch.Elapsed.TotalMilliseconds;int updateFrames=0;
            while(!job.IsCompleted){updateFrames++;yield return null;}
            string asynchronous=job.GetAwaiter().GetResult();double asyncMs=watch.Elapsed.TotalMilliseconds;
            var data=Idas3ReplayData.Load(asynchronous);Check(data.Frames.Length==count,"All 18000 samples survive background save");
            byte[] packet=File.ReadAllBytes(asynchronous);int offset=4+BitConverter.ToInt32(packet,0);var stored=new byte[packet.Length-offset];Array.Copy(packet,offset,stored,0,stored.Length);
            var decoded=Idas3ReplayCodec.Decode(stored);Check(decoded.Length==raw.Length,"Replay length preserved");
            for(int i=0;i<raw.Length;i++)if(raw[i]!=decoded[i])throw new InvalidOperationException("Replay bits changed at "+i);
            Check(updateFrames>0,"Game frames continued during save");
            var run=new Idas3CommunityTimes.Run{ticks6000=count*100};
            var upload=System.Threading.Tasks.Task.Run(()=>Idas3CommunityTimes.ReplayEnvelope(run,Idas3ReplayCodec.Encode(raw)));
            while(!upload.IsCompleted)yield return null;
            Check(upload.GetAwaiter().GetResult().Length>0,"Legacy replay codec compatibility helper runs off thread");
            File.WriteAllText(Path.Combine(root,"performance.json"),"{\"syncSaveMs\":"+syncMs.ToString(System.Globalization.CultureInfo.InvariantCulture)+",\"asyncDispatchMs\":"+dispatchMs.ToString(System.Globalization.CultureInfo.InvariantCulture)+",\"asyncTotalMs\":"+asyncMs.ToString(System.Globalization.CultureInfo.InvariantCulture)+",\"framesDuringSave\":"+updateFrames+",\"samples\":"+count+",\"exactBytes\":true}");
            Check(Idas3SceneModeFlowFixture(-5)==1,"Actual Time Attack finish publishes a time without a leaderboard replay");
            host.GameOptions.Current.communityTimes=true;
            var community=host.gameObject.AddComponent<Idas3CommunityTimes>();
            string storage=Path.Combine(root,"community");community.Initialize(host,host.GameOptions,host.PauseMenu,storage,true);
            yield return Until(()=>community.PendingCount==1,1200,"Community time queue commit");
            Check(Directory.GetFiles(storage,"*.idr").Length==0,"Time queued without a replay upload cache");
            var pending=File.ReadAllText(Path.Combine(storage,"pending.json"));Check(pending.Contains(Application.version),"Queue keeps current build policy");
            community.StopAllCoroutines();
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-record-separation-check")>=0){
            yield return Frames(3);frozen=true;
            var entry=new Idas3CommunityTimes.Run{id=Guid.NewGuid().ToString(),ruleset=Idas3CommunityTimes.Ruleset,build=Application.version,epoch=2,replayVersion=2,replayAvailable=true,condition=0,weather=0,car=0,ticks6000=60000,nameGlyphs=new[]{164,169,179,170,180},splits=new[]{20000,40000,60000,0}};
            var cache=new Idas3CommunityTimes.Snapshot{ruleset=Idas3CommunityTimes.Ruleset,epoch=2,entries=new[]{entry}};
            Check(Idas3CommunityTimes.UsableCommunitySnapshot(cache),"New replay-backed records remain visible");
            cache.epoch=1;entry.epoch=1;Check(!Idas3CommunityTimes.UsableCommunitySnapshot(cache),"Old season cache rejected");
            cache.epoch=2;entry.epoch=2;entry.build="0.3.94-player-replays.4";Check(!Idas3CommunityTimes.UsableCommunitySnapshot(cache),"Old build cache rejected");
            entry.build=Application.version;entry.replayAvailable=false;Check(Idas3CommunityTimes.UsableCommunitySnapshot(cache),"Time-only snapshot accepted");
            entry.replayAvailable=true;
            Check(!Idas3CommunityTimes.UseCommunityRecords(true,cache,10,0),"Offline startup does not trust a disk cache");
            Check(Idas3CommunityTimes.UseCommunityRecords(true,cache,10,85),"Successful current fetch enables remote records");
            Check(!Idas3CommunityTimes.UseCommunityRecords(true,cache,86,85),"Expired connection falls back to personal records");
            Check(!Idas3CommunityTimes.UseCommunityRecords(true,cache,10,0),"Failed fetch clears remote display eligibility");
            Check(!Idas3CommunityTimes.UseCommunityRecords(false,cache,10,85),"Disabling community times selects personal records");
            Check(Idas3CommunityTimes.UseCommunityRecords(true,cache,86,160),"Reconnection restores current remote records");
            cache.entries=Array.Empty<Idas3CommunityTimes.Run>();Check(Idas3CommunityTimes.UsableCommunitySnapshot(cache),"Empty fresh board accepted");
            Check(Idas3SceneModeFlowFixture(-9)==1,"Native personal/community record separation");
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-performance-options-check")>=0){
            yield return Frames(3);frozen=true;
            string folder=Path.Combine(root,"options-test");Directory.CreateDirectory(folder);
            File.WriteAllText(Path.Combine(folder,"game-options.json"),"{\"version\":1,\"musicVolume\":0.4}");
            var options=new Idas3GameOptions(new PerformancePlatform());options.Initialize(folder);
            Check(options.Current.rainDetail==0&&options.Current.importedSceneryDetail==0,"Older settings retain original visuals");
            options.BeginEdit();options.SetPerformancePreset(2);
            Check(options.Current.rainDetail==0&&options.Draft.musicVolume==.4f,"Preset only edits draft graphics");
            Check(options.ApplyDraft()&&options.DisplayConfirmationPending,"Low resolution uses display confirmation");
            options.Tick(16);Check(options.Current.rainDetail==0&&options.Current.width==1280,"Timeout reverts every preset setting");
            options.SetPerformancePreset(2);Check(options.ApplyDraft()&&options.ConfirmDisplay(),"Low preset can be confirmed");
            var reloaded=new Idas3GameOptions(new PerformancePlatform());reloaded.Initialize(folder);
            Check(Idas3GameOptions.PerformancePreset(reloaded.Current)==2,"Low settings survive reload");
            options.BeginEdit();options.SetPerformancePreset(1);Check(Idas3GameOptions.PerformancePreset(options.Draft)==1,"Balanced preset values");
            options.SetPerformancePreset(0);Check(Idas3GameOptions.PerformancePreset(options.Draft)==0&&options.Draft.musicVolume==.4f,"Original restores effects without audio changes");
            var invalid=new Idas3GameOptions.Values{rainDetail=99,importedSceneryDetail=-5};var normalized=Idas3GameOptions.Normalize(invalid);
            Check(normalized.rainDetail==1&&normalized.importedSceneryDetail==0,"Malformed detail values clamped; rain always visible");
            foreach(int detail in new[]{0,1,2}){
                float d=Idas8HakoneCourse.SceneryDistanceSquared(200*200,detail);
                Check(Idas8HakoneCourse.TreeLod(d,-2)==(detail==0?0:1),"Scenery detail changes real mesh LOD");
            }
            Check(Idas8HakoneCourse.TreeLod(Idas8HakoneCourse.SceneryDistanceSquared(900*900,2),-2)==-1,"Low culls distant decorative trees");
            var menu=host.PauseMenu;menu.OpenAttractOptions();menu.SelectTab(1);
            for(int i=0;i<5;++i)menu.Navigate(1);
            Check(menu.DiagnosticSelection==6,"Graphics controller reaches quality preset after existing options");menu.Activate();
            Check(Idas3GameOptions.PerformancePreset(host.GameOptions.Draft)==1,"Controller selects Balanced preset");
            menu.Navigate(1);menu.Activate();Check(host.GameOptions.Draft.rainDetail==0,"Controller rain detail toggle");
            menu.Navigate(1);menu.Activate();Check(host.GameOptions.Draft.importedSceneryDetail==2,"Controller scenery toggle");
            menu.Navigate(1);Check(menu.DiagnosticSelection==9,"Graphics controller reaches FPS display");
            menu.Navigate(1);Check(menu.DiagnosticSelection==10,"Graphics controller reaches Reset Defaults");
            menu.Navigate(1);Check(menu.DiagnosticSelection==11,"Graphics controller reaches Apply");
            menu.Navigate(1);Check(menu.DiagnosticSelection==12,"Graphics controller reaches Back");
            menu.SetOpen(false);Check(host.GameOptions.Current.rainDetail==0,"Leaving without Apply discards graphics edits");
            Check(Idas3Native.Idas3SceneSetPerformance(-1)==0&&Idas3Native.Idas3SceneSetPerformance(2)==0,"Native quality boundary rejects invalid values");
            Check(Idas3SceneModeFlowFixture(-7)==1,"Native weather/mirror and race invariance regression");
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-player-replays-check")>=0){
            yield return Frames(3);frozen=true;
            Check(Idas3SceneModeFlowFixture(-8)==1,"Both modes capture private recordings");yield return Frames(4);
            var library=host.GetComponent<Idas3ReplayLibrary>();yield return Until(()=>library!=null&&Idas3ReplayLibrary.Files(library.Folder).Length==1,600,"Asynchronous personal replay save");Check(library!=null&&Idas3ReplayLibrary.Files(library.Folder).Length==1,"Pending personal replay automatically saved locally");
            var saved=Idas3ReplayData.Load(Idas3ReplayLibrary.Files(library.Folder)[0]);Check(saved.Metadata.mode==1&&saved.Opponent!=null,"Stored online replay retains both cars");
            var original=Idas3Native.ReadStatus();
            var menuCamera=Array.Find(host.GetComponentsInChildren<Camera>(true),c=>c.name=="Original UI foreground");
            Check(menuCamera!=null,"Live game owns its credit/HUD overlay camera");
            menuCamera.enabled=true;
            library.OpenViewer();yield return Frames(3);
            var viewer=Idas3ReplayViewer.Instance;
            Check(library.ViewerOpen&&viewer!=null&&!host.GetComponent<Camera>().enabled,"Library opens inside the game's window");
            viewer.SelectFile(Idas3ReplayLibrary.Files(library.Folder)[0]);yield return Frames(6);
            Check(viewer.OrnamentReplay!=null&&viewer.OrnamentReplay.Metadata.mode==1&&viewer.PlaybackSeconds>0,"In-game replay advances both-car recording");
            yield return new WaitForEndOfFrame();
            var playbackImage=ScreenCapture.CaptureScreenshotAsTexture();
            File.WriteAllBytes(Path.Combine(root,"in-game-replay.png"),playbackImage.EncodeToPNG());
            UnityEngine.Object.Destroy(playbackImage);
            Check(!menuCamera.enabled,"Live credit/HUD overlay stays hidden during saved replay playback");
            viewer.CloseViewer();yield return Frames(3);
            var restored=Idas3Native.ReadStatus();
            Check(!library.ViewerOpen&&host.GetComponent<Camera>().enabled&&original.frontendStage==restored.frontendStage&&original.simulationTicks==restored.simulationTicks,
                "Closing replay restores the original native session, camera and clock");
            library.OpenViewer();yield return Frames(2);library.CloseViewer();yield return Frames(2);
            Check(!library.ViewerOpen&&host.Ready,"Empty library round trip leaves game ready");
            var menu=host.PauseMenu;menu.OpenAttractOptions();menu.SelectTab(6);Check(menu.SelectedTab==6,"Replays category selectable");menu.Activate();
            Check(menu.TryConsumeCommand(out var command)&&command==Idas3PauseMenu.Command.Replays,"Controller can open library");
            host.GameOptions.Draft.communityTimes=true;host.GameOptions.Draft.replayTimeAttack=false;menu.Navigate(1);menu.Activate();
            Check(host.GameOptions.Draft.replayTimeAttack&&host.GameOptions.Draft.TimeAttackReplayRequired,"Local capture can be enabled while sharing times");
            menu.Activate();Check(!host.GameOptions.Draft.replayTimeAttack&&!host.GameOptions.Draft.TimeAttackReplayRequired,"Local capture can be disabled while sharing times");
            menu.Navigate(1);menu.Activate();Check(host.GameOptions.Draft.replayOnline,"Controller toggles online capture");menu.Navigate(1);menu.Activate();Check(host.GameOptions.Draft.replayLegend,"Controller toggles Legend capture");
            menu.Back();Check(menu.DiagnosticSelection==0,"Back returns to categories");menu.Navigate(-1);Check(menu.SelectedTab==5,"Other categories remain reachable");menu.SelectTab(6);
            yield return Capture("replays-options");
            menu.SetOpen(false);Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-online-hud-policy-check")>=0){
            yield return Frames(3);frozen=true;
            var menu=host.PauseMenu;menu.OpenAttractOptions();menu.SelectTab(5);menu.Navigate(1);Check(menu.DiagnosticSelection==2,"Controller reaches rankings");
            menu.Navigate(1);Check(menu.DiagnosticSelection==3,"Controller reaches Discord presence");
            menu.Navigate(1);Check(menu.DiagnosticSelection==4&&menu.OptionRows==4,"Controller reaches Live Replays");
            menu.Navigate(1);Check(menu.DiagnosticSelection==5,"Controller reaches Reset after Online options");
            menu.Navigate(1);menu.Navigate(1);Check(menu.DiagnosticSelection==7,"Controller reaches Back");
            Idas3ControllerMenuChecks.CheckLegacyLightsOffOptions(Path.Combine(root,"legacy-online-options"));
            menu.SetOpen(false);
            Check(Idas3SceneModeFlowFixture(-17)==1,"Night battle headlight state and HUD follow both drivers");
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-replay-policy-check")>=0){
            yield return Frames(3);frozen=true;
            var fresh=new Idas3CommunityTimes.Run{id=Guid.NewGuid().ToString(),ruleset=Idas3CommunityTimes.Ruleset,build=Application.version,epoch=2,replayVersion=2,condition=0,weather=0,car=0,ticks6000=120000,nameGlyphs=new[]{181,166,180,181,220},splits=new[]{40000,80000,120000,0}};
            var old=JsonUtility.FromJson<Idas3CommunityTimes.Run>(JsonUtility.ToJson(fresh));old.id=Guid.NewGuid().ToString();old.replayVersion=1;old.build="0.3.95-community-replays.49";
            var imported=JsonUtility.FromJson<Idas3CommunityTimes.Run>(JsonUtility.ToJson(fresh));imported.id=Guid.NewGuid().ToString();imported.imported=1;
            Check(Idas3CommunityTimes.Uploadable(fresh)&&!Idas3CommunityTimes.Uploadable(old)&&!Idas3CommunityTimes.Uploadable(imported),"Only current-build non-imported times are uploadable");
            foreach(string build in new[]{"0.3.93-replay-detail.1","0.3.94-player-replays.4","0.3.95-community-replays.0","0.3.95-other.99","invalid",null})Check(!Idas3CommunityTimes.SupportedBuild(build),"Older/unknown build rejected: "+build);
            foreach(string build in new[]{Application.version,"0.3.95-community-replays.2","0.3.95-community-replays.10","0.3.95","0.3.96","0.4.0"})Check(Idas3CommunityTimes.SupportedBuild(build),"Current/newer build accepted: "+build);
            Check(Idas3CommunityTimes.ClientBuild==Idas3CommunityTimes.RequiredSubmissionBuild&&Idas3CommunityTimes.SubmissionBuild(Idas3CommunityTimes.ClientBuild),"Current player exactly matches the upload release");
            foreach(string build in new[]{"0.3.95-community-replays.1","0.3.95-community-replays.36","0.3.95-community-replays.37","0.3.95-community-replays.38","0.3.95-community-replays.39","0.3.95-community-replays.40","0.3.95-community-replays.41","0.3.95-community-replays.42","0.3.95-community-replays.43","0.3.95-community-replays.44","0.3.95-community-replays.45","0.3.95-community-replays.46","0.3.95-community-replays.47","0.3.95-community-replays.48","0.3.95-community-replays.49","0.3.95-community-replays.50","0.3.95-community-replays.51","0.3.95-community-replays.53","0.3.96","0.4.0","0.3.95-community-replays.050","0.3.95-community-replays.50 ",null}){
                var wrongBuild=JsonUtility.FromJson<Idas3CommunityTimes.Run>(JsonUtility.ToJson(fresh));wrongBuild.build=build;
                Check(!Idas3CommunityTimes.SubmissionBuild(build)&&!Idas3CommunityTimes.Uploadable(wrongBuild),"Only exact build can submit: "+build);
            }
            var previousBuild=JsonUtility.FromJson<Idas3CommunityTimes.Run>(JsonUtility.ToJson(fresh));previousBuild.id=Guid.NewGuid().ToString();previousBuild.build="0.3.95-community-replays.36";
            previousBuild.ticks6000=60000;previousBuild.splits=new[]{20000,40000,60000,0};
            var futureBuild=JsonUtility.FromJson<Idas3CommunityTimes.Run>(JsonUtility.ToJson(fresh));futureBuild.id=Guid.NewGuid().ToString();futureBuild.build="0.3.95-community-replays.53";
            var previousSeason=JsonUtility.FromJson<Idas3CommunityTimes.Run>(JsonUtility.ToJson(fresh));previousSeason.id=Guid.NewGuid().ToString();previousSeason.epoch=1;
            Check(!Idas3CommunityTimes.Uploadable(previousBuild)&&!Idas3CommunityTimes.Uploadable(previousSeason),"Old build and season queues cannot re-enter rankings");
            Check(Idas3CommunityTimes.Flatten(new Idas3CommunityTimes.Snapshot{ruleset=Idas3CommunityTimes.Ruleset,entries=new[]{old,imported}}).Length==28,"Existing leaderboard history remains readable");
            previousBuild.replayAvailable=true;
            Check(Idas3CommunityTimes.UsableCommunitySnapshot(new Idas3CommunityTimes.Snapshot{ruleset=Idas3CommunityTimes.Ruleset,epoch=2,entries=new[]{previousBuild}}),"Posted scores from the preceding release remain usable community records");
            string community=Path.Combine(root,"community");Directory.CreateDirectory(community);
            File.WriteAllText(Path.Combine(community,"pending.json"),"{\"runs\":["+JsonUtility.ToJson(old)+","+JsonUtility.ToJson(imported)+","+JsonUtility.ToJson(previousBuild)+","+JsonUtility.ToJson(futureBuild)+","+JsonUtility.ToJson(previousSeason)+","+JsonUtility.ToJson(fresh)+"]}");
            int replayFrames=fresh.ticks6000/100;byte[] replay=new byte[96+replayFrames*160];
            foreach(var item in new[]{(0,0x32524449),(4,fresh.ticks6000),(8,replayFrames),(12,60),(16,96),(20,160),(24,1),(28,12)})Array.Copy(BitConverter.GetBytes(item.Item2),0,replay,item.Item1,4);
            for(int i=0;i<replayFrames;i++){Array.Copy(BitConverter.GetBytes(i+1),0,replay,96+160*i,4);Array.Copy(BitConverter.GetBytes((i+1)*100),0,replay,192+160*i,4);Array.Copy(BitConverter.GetBytes(4),0,replay,220+160*i,4);}
            replay=Idas3ReplayCodec.Encode(replay);
            File.WriteAllBytes(Path.Combine(community,fresh.id+".idr"),replay);
            host.GameOptions.Current.communityTimes=true;
            var client=host.gameObject.AddComponent<Idas3CommunityTimes>();client.Initialize(host,host.GameOptions,host.PauseMenu,community,true);client.StopAllCoroutines();
            Check(client.PendingCount==1,"Faster old-release time is discarded without blocking the current-release queue");
            string saved=File.ReadAllText(Path.Combine(community,"pending.json"));Check(saved.Contains(fresh.id)&&!saved.Contains(old.id)&&!saved.Contains(imported.id)&&!saved.Contains(previousBuild.id)&&!saved.Contains(futureBuild.id),"Queue migration keeps only the exact-release run");
            Check(!File.Exists(Path.Combine(community,fresh.id+".idr")),"Obsolete replay cache removed while its eligible queued time is preserved");
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-replay-local-check")>=0){
            yield return Frames(3);frozen=true;
            Check(Idas3SceneModeFlowFixture(-5)==1,"Native finish/replay fixtures");
            int[] courses={0,1,3,9,10};int index=0;
            foreach(var line in File.ReadAllLines(Path.Combine(root,"native-finishes.jsonl"))){
                var run=JsonUtility.FromJson<Idas3CommunityTimes.Run>(line);
                byte[] replay=File.ReadAllBytes(Path.Combine(root,"native-replay-"+courses[index++]+".idr"));
                Check(Idas3CommunityTimes.ReplayEnvelope(run,replay).Length>replay.Length,"Native replay matches finished run");
            }
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-community-check")>=0){
            yield return Frames(3);frozen=true;
            Check(Idas3SceneModeFlowFixture(-5)==1,"Shared time App regression");
            foreach(var line in File.ReadAllLines(Path.Combine(root,"native-finishes.jsonl"))){
                var run=JsonUtility.FromJson<Idas3CommunityTimes.Run>(line);Check(Idas3CommunityTimes.Valid(run),"Actual native finish validates for upload");
                var snapshot=new Idas3CommunityTimes.Snapshot{ruleset=Idas3CommunityTimes.Ruleset,entries=new[]{run}};
                Check(Idas3CommunityTimes.Flatten(snapshot).Length==14,"Shared snapshot packs native records");
            }
            var menu=host.PauseMenu;menu.OpenAttractOptions();menu.SelectTab(5);bool before=host.GameOptions.Draft.communityTimes;
            menu.Activate();Check(host.GameOptions.Draft.communityTimes!=before,"Controller toggles community sharing");
            menu.Navigate(1);Check(menu.DiagnosticSelection==2,"Controller reaches shared rankings button");
            menu.SetOpen(false);Check(host.GameOptions.Current.communityTimes==before,"Unapplied sharing changes are discarded");
            string community=Path.Combine(root,"community");
            host.GameOptions.Current.communityTimes=true;
            var uploading=host.gameObject.AddComponent<Idas3CommunityTimes>();uploading.Initialize(host,host.GameOptions,menu,community);
            yield return Frames(3);
            string queued=File.ReadAllText(Path.Combine(community,"pending.json"));
            Check(queued.Contains("\"replayVersion\":0"),"Time-only result persisted before network upload");
            Check(Directory.GetFiles(community,"*.idr").Length==0,"No recording queued for network upload");
            string submittedId=JsonUtility.FromJson<CommunityQueue>(queued).runs[0].id;
            // Recreate the uploader before its initial network delay expires:
            // the finish was acknowledged, so only disk can recover the time.
            uploading.StopAllCoroutines();Destroy(uploading);yield return Frames(1);
            uploading=host.gameObject.AddComponent<Idas3CommunityTimes>();uploading.Initialize(host,host.GameOptions,menu,community);
            Check(uploading.PendingCount==1,"Restart reloads the acknowledged time from disk");
            double deadline=Time.realtimeSinceStartupAsDouble+60;
            while(Time.realtimeSinceStartupAsDouble<deadline&&!File.Exists(Path.Combine(community,"snapshot.json")))yield return null;
            Check(File.Exists(Path.Combine(community,"snapshot.json")),"Unity HTTPS registration/upload/download completed");
            var downloaded=JsonUtility.FromJson<Idas3CommunityTimes.Snapshot>(File.ReadAllText(Path.Combine(community,"snapshot.json")));
            Check(Array.Exists(downloaded.entries,r=>r.id==submittedId&&!r.replayAvailable),"Uploaded native finish is ranked without a replay");
            Check(File.ReadAllText(Path.Combine(community,"pending.json")).Contains("\"runs\":[]"),"Acknowledged upload removed from durable queue");
            Check(Directory.GetFiles(community,"*.idr").Length==0,"Acknowledged replay file removed from queue");
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-imported-car-light-check")>=0){
            // Attach runs before the host registers the installed course packs.
            yield return Frames(3);
            frozen=true;Check(Idas3SceneModeFlowFixture(-4)==1,"Imported car lighting App regression");
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-full-tune-check")>=0){
            yield return Fixture(140);
            var menu=(Idas3PauseMenu)typeof(Idas3SceneGame).GetField("pauseMenu",System.Reflection.BindingFlags.Instance|System.Reflection.BindingFlags.NonPublic).GetValue(host);
            menu.OpenAttractOptions();menu.SelectTab(2);yield return Frames(3);
            Check(menu.FullTuneAvailable,"Gameplay Full Tune available for selected saved driver");
            for(int i=0;i<4;++i)menu.Navigate(1);
            // Hidden diagnostic windows do not receive IMGUI repaint events.
            // Exercise the real menu's navigation/action; capture native screens below.
            menu.Activate();yield return Frames(8);
            Check(!menu.IsOpen&&Idas3SceneModeFlowValue(29)==1&&Idas3SceneModeFlowValue(5)==1,"Gameplay action opens save selection");
            yield return Capture("full-tune-save-select");yield return Pad(0x1000);yield return Frames(8);
            yield return ChooseFullTuneCar();
            Check(Idas3SceneModeFlowValue(23)==1&&Idas3SceneModeFlowValue(28)==0,"Existing save goes directly to tuning");
            yield return Frames(75);yield return Capture("forced-upgrade");
            frozen=true;Check(Idas3SceneModeFlowFixture(141)==1,"Actual mandatory upgrade chain and persistence");frozen=false;
            yield return Frames(12);yield return Capture("optional-upgrade");
            yield return Pad(4);yield return Pad(0x1000);yield return Frames(350);yield return Fixture(142);
            yield return Pad(0x2000);yield return Frames(3);
            Check(Idas3SceneModeFlowValue(23)==0&&Idas3SceneModeFlowValue(4)==1,"Controller Back finishes optional tuning");
            yield return Capture("choose-a-mode");
            // Run a second visit to exercise natural completion of every optional offer.
            Check(Idas3Native.Idas3SceneFullTune()==1,"Repeat Full Tune on fully tuned driver");yield return Frames(3);yield return Pad(0x1000);yield return Frames(3);yield return ChooseFullTuneCar();
            frozen=true;Check(Idas3SceneModeFlowFixture(143)==1,"Optional choices naturally finish at mode select, preserve saves and records");frozen=false;
            yield return Frames(2);
            Check(Idas3Native.Idas3SceneFullTune()==1,"Full Tune for a different car in the same save");yield return Frames(3);yield return Pad(0x1000);
            foreach(int stage in new[]{2,3,4,12}){
                yield return Until(()=>Idas3SceneModeFlowValue(5)==stage&&Idas3SceneModeFlowValue(27)==1,300,"Normal new-car setup stage "+stage);
                if(stage==3){yield return Pad(8);yield return Frames(3);yield return Pad(0x8000);yield return Capture("new-car-color-selection");}
                yield return Pad(0x1000);
            }
            yield return Until(()=>Idas3SceneModeFlowValue(5)==11&&Idas3SceneModeFlowValue(27)==1,300,"Normal new-driver name entry");
            for(int i=0;i<6;++i)yield return Pad(0x1000);
            yield return Until(()=>Idas3SceneModeFlowValue(23)==1,100,"New driver goes to upgrades after setup");
            yield return Capture("new-car-forced-upgrade");frozen=true;Check(Idas3SceneModeFlowFixture(145)==1,"New save full flow and retained color/name");frozen=false;
            yield return Frames(2);yield return Capture("new-save-choose-a-mode");yield return Fixture(144);
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-menu-car-flicker-check")>=0){
            foreach(int car in new[]{0,3,8,20,30}){
                yield return Fixture(100+car);yield return Frames(35);
                for(int angle=0;angle<8;angle++){
                    yield return Capture("menu-car-"+car+"-angle-"+angle);
                    if(car==0&&angle==2)for(int f=0;f<12;f++)yield return Capture("menu-car-motion-"+f);
                    yield return Frames(62);
                }
            }
            Finish(true,null);yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-finish-transition-check")>=0){yield return FinishTransition();yield break;}
        if(LoadingTransitionCheck){yield return LoadingTransition();yield break;}
        if(MenuPresentationCheck){
            yield return MenuPresentation();yield break;
        }
        if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-analysis-banner-check")>=0){
            frozen=true;Check(Idas3SceneModeFlowFixture(-1)==1,"Actual race driving-path recording");frozen=false;
            yield return Fixture(15);yield return Frames(30);yield return Capture("myogi-reverse-driving-line");
            yield return Fixture(16);yield return Frames(30);yield return Capture("akina-driving-line");
            for(int map=1;map<=3;++map){yield return Pad(0x8000);yield return Frames(3);yield return Capture("akina-driving-line-zoom-"+map);}
            for(int scene=17;scene<=20;++scene){yield return Fixture(scene);yield return Capture("legend-banner-"+scene);}
            Finish(true,null);yield break;
        }
        frozen=true;Check(Idas3SceneModeFlowFixture(-1)==1,"Native App finish/timeup and Bunta regression");frozen=false;
        frozen=true;Check(Idas3SceneModeFlowFixture(-2)==1,"Native App original coaching and personal record sequence");frozen=false;
        frozen=true;Check(Idas3SceneModeFlowFixture(-3)==1,"Native App solo and multiplayer finish music routing");frozen=false;
        if(StartCheck)BindStart();
        yield return Fixture(0);yield return Frames(120);
        Check(Idas3SceneModeFlowValue(3)==4,"Bunta four-star progress");yield return Capture("bunta-course-four-stars");
        yield return Fixture(1);yield return Frames(100);
        Check(Idas3SceneModeFlowValue(0)==1&&Idas3SceneModeFlowValue(2)==33,"Bunta challenge scene/music");
        yield return Capture("bunta-challenge");if(StartCheck)yield return BoundStart();else yield return Pad(0x10);
        yield return Until(()=>Idas3SceneModeFlowValue(0)==0,100,"Controller START closes challenge into loading");
        if(StartCheck){yield return Frames(8);Check(Idas3SceneModeFlowValue(0)==0,"Held bound Start skipped a second story owner");yield return ReleaseBoundStart();}
        for(int scene=2;scene<=3;++scene){
            yield return Fixture(scene);yield return Frames(100);
            Check(Idas3SceneModeFlowValue(0)==1&&Idas3SceneModeFlowValue(2)==(scene==2?34:35),"Bunta result scene/music");
            yield return Capture(scene==2?"bunta-win":"bunta-loss");if(StartCheck)yield return BoundStart();else yield return Pad(0x10);
            yield return Until(()=>Idas3SceneModeFlowValue(0)==0&&Idas3SceneModeFlowValue(4)==1,100,"Bunta result returns to course selection");
            if(StartCheck){yield return Frames(8);Check(Idas3SceneModeFlowValue(0)==0,"Held bound Start skipped a second story result owner");yield return ReleaseBoundStart();}
        }
        yield return Fixture(4);yield return Frames(60);
        Check(Idas3SceneModeFlowValue(1)==1&&Idas3SceneModeFlowValue(2)==2,"TA analysis scene/music");
        yield return Capture("time-attack-analysis");yield return Pad(0x1000);
        yield return Until(()=>Idas3SceneModeFlowValue(0)==0,100,"TA analysis accepts controller confirm");
        yield return Fixture(5);yield return Frames(120);
        Check(Idas3SceneModeFlowValue(1)==2,"TA named local ranking");yield return Capture("time-attack-ranking");
        yield return Pad(0x1000);yield return Until(()=>Idas3SceneModeFlowValue(1)==5,60,"Ranking fades to Password");
        yield return Frames(20);yield return Capture("time-attack-password");yield return Pad(0x1000);
        yield return Until(()=>Idas3SceneModeFlowValue(1)==3,60,"Password fades to Continue");
        yield return Capture("time-attack-continue");yield return Pad(0x1000);
        yield return Until(()=>Idas3SceneModeFlowValue(0)==0&&Idas3SceneModeFlowValue(4)==1,100,"Continue YES returns to course menu");
        int courseStage=Idas3SceneModeFlowValue(5);
        yield return Fixture(6);yield return Pad(0x8);Check(Idas3SceneModeFlowValue(6)==1,"Controller chooses NO");
        yield return Pad(0x1000);yield return Until(()=>Idas3SceneModeFlowValue(0)==0&&Idas3SceneModeFlowValue(4)==1,900,"Continue NO shows card retrieval and Game Over, then exits");
        Check(Idas3SceneModeFlowValue(5)!=courseStage,"Continue NO returns to title");
        for(int kind=0;kind<3;++kind){
            yield return Fixture(7+kind);yield return Frames(60);
            Check(Idas3SceneModeFlowValue(9)==kind,"Original coaching kind "+kind);
            yield return Capture("time-attack-coaching-"+kind);
        }
        for(int page=0;page<4;++page){
            yield return Fixture(10+page);yield return Frames(160);
            Check(Idas3SceneModeFlowValue(13)==12&&Idas3SceneModeFlowValue(11)==1&&Idas3SceneModeFlowValue(12)==page,"Original attract model page "+page);
            yield return Capture("time-attack-model-ranking-"+page);
        }
        yield return Fixture(10);yield return Pad(0x200);
        Check(Idas3SceneModeFlowValue(12)==1,"Controller shoulder advances model detail");
        int condition=Idas3SceneModeFlowValue(14);yield return Pad(0x8000);
        Check(Idas3SceneModeFlowValue(14)!=condition,"Controller view changes ranking condition");
        yield return Pad(0x1000);
        yield return Until(()=>Idas3SceneModeFlowValue(5)!=0,120,"Controller confirm leaves attract for game menu");
        yield return Fixture(14);yield return Frames(160);yield return Capture("time-attack-points");
        Finish(true,null);
    }
    private IEnumerator FinishTransition(){
        string[] names={"course","model","personal","none"};
        int[] flags={0x78000000,0x68000000,0x48000000,0};
        for(int variant=0;variant<4;++variant){
        yield return Fixture(66+variant);
        Check(Idas3SceneModeFlowValue(18)==flags[variant],"Finish derives "+names[variant]+" record flags from earlier clocks");
        yield return Capture("finish-road-"+names[variant],0);
        var scene=host.GetComponent<Idas3SceneRenderer>();
        int samples=0;
        while(Idas3SceneModeFlowValue(15)<120){
            Check(Idas3SceneModeFlowValue(16)==0,"Finish remains until two seconds");
            Check((scene.CurrentFrame.screenFadeArgb>>24)==0,"No fade before result handoff");
            ++samples;yield return null;
        }
        Check(samples>100,"Observed finish sequence, not just a settled fixture");
        if(variant==3){
            Check(Idas3SceneModeFlowValue(16)==0,"No-record FINISH remains visible while WIN audio plays");
            Check(Idas3SceneModeFlowValue(17)==0,"No empty summary hold when no record was beaten");
        }else{
        Check(Idas3SceneModeFlowValue(15)==120&&Idas3SceneModeFlowValue(16)==1,"Direct record handoff at 120 ticks");
        Check(Idas3SceneModeFlowValue(0)==0,"Record message stays on the road before analysis");
        Check(Idas3SceneModeFlowValue(17)<=2,"Record panel begins immediately at handoff");
        yield return Capture("new-"+names[variant]+"-record-immediate",0);
        yield return Frames(30);yield return Capture("new-"+names[variant]+"-record-road",0);
        foreach(var size in new[]{new Vector2Int(640,480),new Vector2Int(2560,1080)})
            yield return Capture("new-"+names[variant]+"-record-"+size.x+"x"+size.y,0,size.x,size.y);
        }
        Check(Idas3SceneModeFlowValue(19)==0&&Idas3SceneModeFlowValue(20)==2,"Finish stream still playing after the initial banner");
        // The ordinary controller confirm/accelerator input must not skip.
        yield return Pad(0x1000);
        Check(Idas3SceneModeFlowValue(0)==0&&Idas3SceneModeFlowValue(22)==0,"Confirm cannot skip finish audio");
        int previousCursor=Idas3SceneModeFlowValue(21),audioSamples=0;bool sawAudioEnd=false;
        while(Idas3SceneModeFlowValue(0)==0&&audioSamples<3600){
            Check(Idas3SceneModeFlowValue(20)==2,"WIN stays selected until its natural completion");
            int cursor=Idas3SceneModeFlowValue(21);
            Check(cursor>=previousCursor,"Finish audio cursor never restarts");previousCursor=cursor;
            sawAudioEnd|=Idas3SceneModeFlowValue(19)!=0;
            Check((scene.CurrentFrame.screenFadeArgb>>24)==0,"No fade while finish audio completes");
            ++audioSamples;yield return null;
        }
        Check(sawAudioEnd,"Observed the actual WIN stream endpoint before analysis replaced it");
        Check(Idas3SceneModeFlowValue(0)==1&&Idas3SceneModeFlowValue(22)==0,"Natural audio completion reaches analysis without a skip");
        yield return Frames(30);yield return Capture("analysis-after-audio-"+names[variant],0);
        File.AppendAllText(Path.Combine(root,"finish-audio.txt"),names[variant]+": waited "+audioSamples+" frames, last WIN sample "+previousCursor+", endpoint observed "+sawAudioEnd+"\n");
        }
        // Start skips from either FINISH or the subsequent record message.
        if(StartCheck)BindStart();
        foreach(int wait in new[]{30,180}){
            yield return Fixture(66);yield return Frames(wait);
            Check(Idas3SceneModeFlowValue(19)==0,"Start test begins during audio playback");
            if(StartCheck)yield return BoundStart();else yield return Pad(0x10);
            yield return Until(()=>Idas3SceneModeFlowValue(0)==1,4,"Start promptly skips finish audio into analysis");
            Check(Idas3SceneModeFlowValue(22)==1,"Start explicitly marks the audio skip");
            if(StartCheck){yield return Frames(8);Check(Idas3SceneModeFlowValue(0)==1,"Held bound Start skipped past analysis");yield return ReleaseBoundStart();}
        }
        Finish(true,null);
    }
    private IEnumerator LoadingTransition(){
        // Reach ordinary Time Attack selection with a private completed-run
        // fixture, then use the real confirmation/loading/race path.
        yield return Fixture(6);yield return Frames(30);yield return Pad(0x1000);
        yield return Until(()=>host.Status.frontendStage==6&&(host.Status.flags&1)!=0,160,"Continue reaches course selection");
        yield return Frames(30);
        for(int stage=6;stage<=9;++stage){
            Check(host.Status.frontendStage==stage,"Loading test selection stage "+stage);
            yield return Pad(0x1000);
            if(stage<9){yield return Until(()=>host.Status.frontendStage==stage+1,120,"Next selection stage");yield return Frames(30);}
        }
        yield return Until(()=>(host.Status.flags&1024u)!=0,120,"Loading artwork entered");
        var scene=host.GetComponent<Idas3SceneRenderer>();
        yield return Capture("loading-artwork",0);
        ulong frozenTicks=host.Status.simulationTicks;
        bool fadeOut=false,blackCapture=false;long firstBlack=-1,lastBlack=-1;
        for(int i=0;i<420&&(host.Status.flags&1024u)!=0;++i){
            uint alpha=scene.CurrentFrame.screenFadeArgb>>24;
            Check(host.Status.simulationTicks==frozenTicks,"Loading and black hold must not advance race physics");
            if(alpha==255){
                if(firstBlack<0)firstBlack=submittedFrames;
                lastBlack=submittedFrames;
                if(!blackCapture){yield return Capture("loading-black-hold",255);blackCapture=true;}
            }else if(firstBlack>=0)Check(false,"Loading artwork reappeared during black hold");
            else if(!fadeOut&&alpha>=100&&alpha<=160){yield return Capture("loading-artwork-fading",(int)alpha);fadeOut=true;}
            yield return null;
        }
        Check((host.Status.flags&1024u)==0&&firstBlack>=0&&fadeOut,"Loading fades out and releases race");
        // Capture may consume a presentation frame, but no native update while
        // frozen. Count submitted 1/60s inputs, never screenshot wall time.
        long blackFrames=submittedFrames-firstBlack;
        Check(blackFrames>=120&&blackFrames<=121,"Black hold is two seconds at 60 Hz; actual frames="+blackFrames);
        Check((scene.CurrentFrame.screenFadeArgb>>24)==0,"Race intro appears immediately without an incoming fade");
        Check((host.Status.flags&(1u|1024u))==0,"Race remains active after loading transition");
        yield return Capture("loading-race-visible",0);
        foreach(uint age in new uint[]{2,45,62,105,122,165,182,215,235}){
            yield return Until(()=>StartStatus().countdownRemaining<=240-age,900,"Countdown sample "+age);
            yield return Capture("countdown-age-"+age,0);
            if(age==182)foreach(var size in new[]{new Vector2Int(640,480),new Vector2Int(1280,720),new Vector2Int(1920,1080),new Vector2Int(2560,1080)})
                yield return Capture("countdown-go-"+size.x+"x"+size.y,0,size.x,size.y);
        }
        yield return Until(()=>host.Status.racePhase==2,900,"Intro and countdown release driving");
        yield return Capture("loading-countdown-complete",0);
        File.WriteAllText(Path.Combine(root,"loading-timing.json"),"{\"blackFrames\":"+blackFrames+",\"lastBlackFrame\":"+lastBlack+",\"deltaSeconds\":0.016666666666666666,\"scope\":\"Actual App transition through fixed 60 Hz diagnostic inputs and Unity pixel captures\"}");
        Finish(true,null);
    }
    // Exercise the existing owners and Unity overlay, including the 3D car.
    // The full-black assertion catches a missing fade even if native timing passes.
    private IEnumerator MenuPresentation(){
        yield return Pad(0x1000);yield return Until(()=>host.Status.frontendStage==1,120,"Attract reaches save selection");
        yield return Pad(0x1000);yield return Until(()=>host.Status.frontendStage==2,120,"Empty slot reaches manufacturer selection");
        yield return Frames(20);yield return Capture("make-settled");
        yield return MenuTransition(2,3,"make-to-car");
        yield return Frames(20);yield return Capture("car-settled");
        yield return MenuTransition(3,4,"car-to-transmission");
        // Existing isolated Continue fixture enters the real course-selection
        // owner with a completed driver, avoiding synthetic name-entry shortcuts.
        yield return Fixture(6);yield return Frames(30);yield return Pad(0x1000);
        yield return Until(()=>host.Status.frontendStage==6&&(host.Status.flags&1)!=0,160,"Continue reaches Time Attack course selection");
        yield return Frames(20);
        for(int stage=6;stage<9;++stage){
            yield return Capture("choice-"+stage+"-settled");
            yield return ContinuousChoice(stage,stage+1,"choice-"+stage);
            yield return Frames(20);
        }
        if(MenuHighlightCheck){
            Check(host.Status.frontendStage==9,"Final time-of-day choice");
            yield return Capture("choice-9-settled");
            yield return Pad(0x1000);
            yield return ConfirmationHighlights(9,"choice-9");
            bool partial=false,black=false;
            for(int frame=0;frame<120&&(host.Status.flags&1024u)==0;++frame){
                uint alpha=host.GetComponent<Idas3SceneRenderer>().CurrentFrame.screenFadeArgb>>24;
                if(!partial&&alpha>=100&&alpha<=200){yield return Capture("final-choice-fading",(int)alpha);partial=true;}
                else if(!black&&alpha==255){yield return Capture("final-choice-black",255);black=true;}
                yield return null;
            }
            Check(partial&&black,"Only final choice fades through black before loading");
            Check((host.Status.flags&1024u)!=0,"Final choice reaches loading artwork");
            yield return Capture("final-choice-loading-artwork",0);
        }
        Finish(true,null);
    }
    private IEnumerator ConfirmationHighlights(int stage,string name){
        var images=new HashSet<ulong>();
        for(int sample=0;sample<8;++sample){
            Check(host.Status.frontendStage==stage,"Confirmation remains on selected page "+name);
            yield return Capture(name+"-highlight-"+sample,0);images.Add(lastHighlightHash);
            yield return Frames(1);
        }
        Check(images.Count==2,"Exactly two visible confirmation-glow states in actual Unity pixels "+name+": "+images.Count);
    }
    private IEnumerator ContinuousChoice(int from,int to,string name){
        Check(host.Status.frontendStage==from,"Choice starting stage "+name);
        yield return Pad(0x1000);
        if(MenuHighlightCheck)yield return ConfirmationHighlights(from,name);
        for(int frame=0;frame<240&&host.Status.frontendStage==from;++frame){
            Check(host.GetComponent<Idas3SceneRenderer>().CurrentFrame.screenFadeArgb==0,"Choice remains visible "+name);
            yield return null;
        }
        Check(host.Status.frontendStage==to,"Choice target stage "+name);
        for(int frame=0;frame<20;++frame){
            Check(host.GetComponent<Idas3SceneRenderer>().CurrentFrame.screenFadeArgb==0,"Next choice appears without black "+name);
            yield return null;
        }
        yield return Capture(name+"-continuous",0);
    }
    private IEnumerator MenuTransition(int from,int to,string name){
        Check(host.Status.frontendStage==from,"Transition starting stage "+name);
        yield return Pad(0x1000);bool partial=false,black=false;
        for(int frame=0;frame<240&&host.Status.frontendStage==from;++frame){
            uint alpha=host.GetComponent<Idas3SceneRenderer>().CurrentFrame.screenFadeArgb>>24;
            if(!partial&&alpha>=100&&alpha<=200){yield return Capture(name+"-fading",(int)alpha);partial=true;}
            else if(!black&&alpha==255){yield return Capture(name+"-black",255);black=true;}
            yield return null;
        }
        Check(partial&&black,"Visible outgoing fade and black handoff "+name);
        Check(host.Status.frontendStage==to,"Transition target stage "+name);
        yield return Frames(20);
        Check((host.GetComponent<Idas3SceneRenderer>().CurrentFrame.screenFadeArgb>>24)==0,"Next menu fades fully in "+name);
    }
    private float VerifyDriftLampPixels(float opacity,string name){
        var go=new GameObject("Drift lamp render check");var camera=go.AddComponent<Camera>();
        var target=new RenderTexture(1280,720,24);target.Create();camera.targetTexture=target;
        camera.clearFlags=CameraClearFlags.SolidColor;camera.backgroundColor=Color.black;camera.cullingMask=0;camera.allowHDR=false;
        var commands=new UnityEngine.Rendering.CommandBuffer();var meter=new Idas3ArcadeHud();
        var values=new Idas3GameOptions.Values{hudMeterStyle=1};
        var data=new Idas3ArcadeHud.Telemetry{version=3,flags=1|256,gear=3,speedKmh=100,rpm=5000,revLimit=8500,driftOpacity=opacity};
        Texture2D picture=null;
        try{
            meter.Build(values,data,1280,720,0,true,out var bounds);meter.Render(commands,1280,720);
            camera.AddCommandBuffer(UnityEngine.Rendering.CameraEvent.BeforeForwardOpaque,commands);camera.Render();
            var previous=RenderTexture.active;RenderTexture.active=target;picture=new Texture2D(1280,720,TextureFormat.RGB24,false);
            picture.ReadPixels(new Rect(0,0,1280,720),0,0);picture.Apply();RenderTexture.active=previous;
            float scale=bounds.width/692;int x=Mathf.RoundToInt(bounds.x+134*scale),y=719-Mathf.RoundToInt(bounds.y+110*scale);float green=0;
            for(int dy=-40;dy<=40;++dy)for(int dx=-40;dx<=40;++dx)green+=picture.GetPixel(x+dx,y+dy).g;
            if(name!=null){File.WriteAllBytes(Path.Combine(root,name+".png"),picture.EncodeToPNG());captures.Add(name+".png");}
            return green;
        }finally{camera.RemoveAllCommandBuffers();camera.targetTexture=null;commands.Dispose();meter.Dispose();if(picture)Destroy(picture);target.Release();Destroy(target);Destroy(go);}
    }
    private IEnumerator Capture(string name,int expectedFade=-1,int width=0,int height=0){
        frozen=true;var camera=host.GetComponent<Camera>();var scene=host.GetComponent<Idas3SceneRenderer>();var ui=host.GetComponent<Idas3UnityUi>();
        var previous=camera.targetTexture;var target=new RenderTexture(width>0?width:Screen.width,height>0?height:Screen.height,24,RenderTextureFormat.ARGB32){antiAliasing=1};
        Check(target.Create(),"Capture target");camera.targetTexture=target;
        if(width>0){frozen=false;yield return Frames(2);frozen=true;Check(scene.CurrentFrame.width==width&&scene.CurrentFrame.height==height,"Native HUD capture resolution");}
        scene.ApplyFrame();ui.ApplyFrame();endingCaptureFilter?.Invoke();
        var cameras=new List<Camera>();foreach(var item in Resources.FindObjectsOfTypeAll<Camera>())if(item!=null&&item.enabled&&item.gameObject.activeInHierarchy&&item.targetTexture==target)cameras.Add(item);
          cameras.Sort((a,b)=>a.depth.CompareTo(b.depth));foreach(var item in cameras)item.Render();
          Idas3PauseMenu captureMenu=null;
          if(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-full-tune-check")>=0||Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-player-replays-check")>=0||Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-pause-course-check")>=0||Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ghost-check")>=0){
              captureMenu=(Idas3PauseMenu)typeof(Idas3SceneGame).GetField("pauseMenu",System.Reflection.BindingFlags.Instance|System.Reflection.BindingFlags.NonPublic).GetValue(host);
              if(captureMenu.IsOpen){camera.targetTexture=previous;scene.ApplyFrame();ui.ApplyFrame();captureMenu.RequestDiagnosticCapture(target);
                  yield return Until(()=>captureMenu.DiagnosticCaptureReady,300,"Gameplay menu repaint (open="+captureMenu.IsOpen+", active="+captureMenu.isActiveAndEnabled+")");yield return new WaitForEndOfFrame();}
          }
        var old=RenderTexture.active;RenderTexture.active=target;var image=new Texture2D(target.width,target.height,TextureFormat.RGB24,false);
        image.ReadPixels(new Rect(0,0,target.width,target.height),0,0);image.Apply();RenderTexture.active=old;
        if(MenuHighlightCheck){
            // Only the original course/choice widget strip, excluding countdown,
            // backdrop animation and any moving live car outside this band.
            var pixels=image.GetPixels32();float fit=Mathf.Min(image.width/640f,image.height/480f);
            int x0=Mathf.RoundToInt((image.width-640*fit)*.5f),y0=Mathf.RoundToInt((image.height-480*fit)*.5f);
            ulong hash=14695981039346656037UL;
            unchecked{for(int y=92;y<164;++y)for(int x=32;x<608;++x){var p=pixels[(image.height-1-y0-Mathf.FloorToInt(y*fit))*image.width+x0+Mathf.FloorToInt(x*fit)];hash=(hash^p.r)*1099511628211UL;hash=(hash^p.g)*1099511628211UL;hash=(hash^p.b)*1099511628211UL;}}
            lastHighlightHash=hash;
        }
        int visible=0;foreach(var pixel in image.GetPixels32())if(Math.Max(pixel.r,Math.Max(pixel.g,pixel.b))>24)++visible;
        if(LoadingTransitionCheck&&(name=="loading-race-visible"||name=="loading-countdown-complete")){
            int strip=Mathf.FloorToInt(55*Mathf.Min(image.width/640f,image.height/480f)),lit=0;
            for(int y=0;y<strip-1;++y)for(int x=0;x<image.width;++x){var p=image.GetPixel(x,y);if(Math.Max(p.r,Math.Max(p.g,p.b))>.01f)++lit;}
            Check(name=="loading-race-visible"?lit==0:lit>image.width,"Bottom intro bar covers the frame only before countdown: "+name);
        }
        if(expectedFade==255)Check(visible==0,"Full-black Unity fade covers menu and car "+name);
        else Check(visible>image.width*image.height/20,"Nonblank Unity scene "+name);
        if(expectedFade>=0){
            Check((scene.CurrentFrame.screenFadeArgb>>24)==expectedFade,"Captured native fade alpha "+name);
            foreach(var pixel in image.GetPixels32())
                if(Math.Max(pixel.r,Math.Max(pixel.g,pixel.b))>256-expectedFade)
                    throw new InvalidOperationException("Unity fade did not attenuate every scene pixel: "+name);
            ++checks;
        }
        string file=name+".png";File.WriteAllBytes(Path.Combine(root,file),image.EncodeToPNG());captures.Add(file);
        if(captureMenu!=null)captureMenu.CancelDiagnosticCapture();
        camera.targetTexture=previous;scene.ApplyFrame();ui.ApplyFrame();Destroy(image);target.Release();Destroy(target);
        frozen=Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ending-glare-check")>=0||Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ending-tire-check")>=0||Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ending-leaf-check")>=0||Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ending-flare-check")>=0||Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ending-backfire-check")>=0||Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ending-weather-check")>=0||Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ghost-check")>=0||
            Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-moving-mirror-check")>=0||Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-roadside-dust-check")>=0||Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-stopped-mirror-check")>=0||Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-roadside-dust-sequence-check")>=0;yield return null;
    }
    private IEnumerator Guard(IEnumerator routine){
        var stack=new Stack<IEnumerator>();stack.Push(routine);
        while(stack.Count>0&&!finished){object value=null;Exception failure=null;
            try{if(!stack.Peek().MoveNext()){stack.Pop();continue;}value=stack.Peek().Current;}catch(Exception e){failure=e;}
            if(failure!=null){Finish(false,failure.ToString());yield break;}if(value is IEnumerator child)stack.Push(child);else yield return value;
        }
    }
    private void Update(){if(finished)return;if(host.Failure!=null)Finish(false,host.Failure);else if(Time.realtimeSinceStartupAsDouble-began>240)Finish(false,"Mode-flow timeout");}
    private void Finish(bool passed,string error){
        if(finished)return;finished=true;bool stopped=false;
        try{host.StopNative();stopped=!host.Ready;}catch(Exception e){error=(error??"")+e;passed=false;}
        File.WriteAllText(Path.Combine(root,"report.json"),JsonUtility.ToJson(new Report{passed=passed,shutdownComplete=stopped,applicationVersion=Application.version,
            checks=checks,error=error,captures=captures.ToArray(),scope=ChallengeChoiceCheck?
            "Automatic and Manual through the real card menus, original challenger artwork, accept/refuse and Start controls, and background matchmaking using a private loopback transport.":
            (Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-roadside-dust-sequence-check")>=0||Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-roadside-dust-check")>=0)?
            "Actual source driving from a Tsuchisaka shoulder in both directions across a full five-tick emission interval and two later times, with night/rain controls. Full Unity camera/material stack; source brown-emitter admission and paired particle removal/restoration. Isolated muted player; no full-lap, tunnel, Internet peer or full-cabinet parity claim.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-stopped-mirror-check")>=0?
            "Six isolated stationary original-course scenes through the actual Unity main/mirror/HUD stack, including braking from driving. Paired smoke/dust removal and restoration. No ordinary save, online peer or claim to reproduce the reported field issue.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ending-glare-check")>=0?
            "Genuine night Akagi ending poses viewed from an arranged frontal inspection camera. Optical headlights removed/restored without changing the recording or live physics; native texture bindings, main-view geometry and paired Unity pixels. Private, muted and hidden; not a claim of original ending camera parity.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ending-tire-check")>=0?
            "Real recorded Usui rear-wheel slip through the original ending tyre-mark owner, with arranged early highlight. Paired Unity geometry/pixel removal/restoration, unchanged RNG/physics. Muted isolated player; no installed-build change or full cabinet-parity claim.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ending-leaf-check")>=0?
            "Recorded Usui Legend contacts and poses with an arranged early highlight. Original ending leaf geometry through Unity cameras/materials, visible pixel contribution, exact removal/restoration and preserved RNG/physics. Isolated muted player; no ordinary saves, online peers or full cabinet-parity claim.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ending-flare-check")>=0?
            "Recorded moving Myogi Legend poses with an arranged early highlight. Daytime flare through native geometry and Unity materials/camera, paired removal/restoration, night/rain exclusion. Silent isolated player, no ordinary saves or full cabinet-parity claim.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ending-backfire-check")>=0?
            "Source-driven tuned Evo III Legend poses with arranged early highlights. Three exhaust mounts in the ending camera, plus a diagnostic rival-centered view of a real recorded rival trigger. Native backfire states/geometry/lighting through Unity, paired disable/restore pixels and isolated flame-only pixels. Muted hidden private player; no ordinary save, live peer or full cabinet-parity claim.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ending-weather-check")>=0?
            "Source-driven Akagi night poses with an arranged early highlight trigger. Dry/wet ending at two recorded frames, actual native rain geometry and Unity camera/material capture, exact rain disable/restore pixel comparison. Isolated muted player, no ordinary save or online service. Not a completed final Legend race or full cabinet comparison.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-roadside-dust-check")>=0?
            "Actual source driving from an arranged Tsuchisaka shoulder pose in both directions, then native geometry through Unity cameras/materials. Paired dust/baseline/restored pixel captures, brown tint, exact repaint restoration, and excluded night/rain. Private muted player; no full-lap, online-peer, replay or native-hardware visual-parity claim.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-car-inspection-check")>=0?
            "Card acceptance consumes one use; zero at next entry offers original transmission/package renewal selectors. Keeping choices preserves progress; durable renewal resets to 50 before the summary. Cancellation, writer failure, retry and subsequent entry checked in isolated saves with muted background captures. No live online service.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-legend-cycle-check")>=0?
            "Completed private story loaded through actual Continue twice, one persisted cycle increment, 31 cleared rival results, preserved car/tuning/points/rank and other profiles, then ordinary Legend/course/rival/dialogue input reaches a dry Myogi race with both cars. No ordinary saves changed.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ghost-check")>=0?
            "Personal-best ghost capture/finish/persistence, save/course/direction/weather separation, car/transmission changes, imported-course loading, optional replay recording independence, pause/frame independence, runtime blue mesh rendering and Gameplay controller toggle/apply/reload/cancel. Isolated native gate finish and scripted driving; no ordinary saves or online submissions.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-tsubaki-check")>=0?
            "Tsubaki Line course selection and paused native camera fixtures at three route positions in both directions across all four day/night/dry/wet variants. Checks actual loaded course identity, pause labels, variant selection and orderly shutdown. Isolated saves; this visual check does not establish a full driven lap or live online service compatibility.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-sadamine-boundary-check")>=0?
            "Sadamine roadside reproduction using actual source driving, both steering directions and three contact durations in bumper/chase cameras. Roadside face coverage checked on the loaded course, with 25 camera-pan and 25 subpixel-motion frames at the reported start area. Native fixtures verify wall contacts and unchanged driving state after rendering. Isolated saves; not a full-route collision audit.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-sadamine-stability-check")>=0?
            "Actual source driving on Sadamine in both directions, Hakone and original Akina; road-relative pose attenuation, original physics isolation, chase/bumper camera inputs and all three render paths. Eight Sadamine condition/direction captures. Private scripted driving, no live network peer.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-imported-shadow-check")>=0?
            "Production A8/DXT5 DDS decoding and GPU pixels for baked and standalone shadow visibility, UV0/UV1 routing, then both directions and all day/night/dry/wet variants of Hakone and Sadamine. Directional fence/gate visibility and shared scenery checked on actual loaded assets with scene captures. Controlled native camera fixtures and isolated saves; no live submissions.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-ta-leaderboard-check")>=0?
            "Native gate finishes, personal-record preservation, timeout exclusion, qualifying and nonqualifying leaderboard entry, production common-results handoff, Unity capture and controller Continue/Exit. Isolated saves and synthetic offline leaderboard snapshot; no live submissions.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-hud-drift-check")>=0?
            "Original-solver drift detector calibration on FR/FF/AWD cars in dry/wet conditions, source-state preservation, native/managed lamp data, paused live race capture, additive lamp fade pixel checks and original HUD restoration. Private saves, scripted input; no live network peer or replay drift detection.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-per-car-full-tune-check")>=0?
            "Full Tune route selection through actual controller frames for a second stock car created by Change Car and a legacy stock save. Route cancellation, independent B selection, skipped driver setup, persisted upgrades, repeat tuning and untouched first-car A tuning/other saves are verified. Mandatory upgrades use controlled native fixture ticks; no ordinary saves or physical controller hardware are used.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-save-level-check")>=0?
            "Save menu last-used-car preview and model-keyed online aura level through actual Unity pointer/controller selection. Continue, Change Car, cancelled previews, stock level 1, unreadable history shown as unknown without rewriting it, another save, malformed native level arrays and post-race remembering helper persistence are checked. The helper is invoked directly instead of driving a race; only isolated diagnostic saves and online history are used.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-save-change-check")>=0?
            "Save-file Continue/Change Car/Delete Save actions through the actual pointer export and controller frame path, all 35 cars across every manufacturer, existing tuning retention, stock and never-saved cars remaining untuned, per-car Automatic/Manual confirmation and persisted defaults, skipped name/tuning-package entry, transmission preview/cancel with unchanged profiles and no early fresh-car creation, empty-slot setup and persisted driver identity. Delete defaults to No; explicit Yes removes the entire selected save, cancel/blocked inputs preserve all files, another save stays byte-identical, and deleted profiles stay absent on subsequent frames and fresh setup. Actual Unity captures with isolated fixture saves; no ordinary saves changed.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-pause-course-check")>=0?
            "Pause headers through real native race fixtures and Unity menus for every imported course in both directions, followed by an original course; online/wet identity flags checked without a network peer. Isolated saves.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-driving-effects-check")>=0?
            "Controlled Akina/Enna before/after race captures, recovered smoke texture binding and full GPU alpha boundary, plus1800 frames of original driving with real slip/road contacts and unchanged320-word physics state. No physical input device or network peer used.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-performance-options-check")>=0?
            "Performance options migration, persistence, display rollback, controller navigation, imported foliage LOD and native mirror/weather geometry with unchanged race ticks/car/profile/driving RNG/wet state. Isolated fixtures, not a low-end hardware FPS benchmark.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-import-times-check")>=0?
            "Personal import from isolated multi-slot and legacy fixtures, fastest-record deduplication, unknown metadata, exclusion of aggregate-only rows, read-only saves, controller action, live HTTPS uploads, persistent acknowledgments and sharing-off behavior. Disposable remote times require cleanup.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-community-check")>=0?
            "Actual native gate finishes on original and imported courses, shared target selection, timeout exclusion, one-shot upload, C# validation/packing, controller settings and live Unity HTTPS registration/upload/snapshot. Controlled gate traversal in isolated saves; not a human driven race. Disposable remote installation requires moderation cleanup.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-imported-car-light-check")>=0?
            "Native App lighting sweeps for both imported tracks, both directions, day/night, dry/wet and solo/online. Real race startup and complete path-coordinate coverage; controlled projection near reported crash. No network peer or full driving playthrough. Isolated saves.":Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-full-tune-check")>=0?
            "Gameplay Full Tune action through existing save selection, mandatory upgrade chain and optional purchases/declines; new-driver normal color/transmission/package/name setup; same-save return to mode selection and persistence. Controller inputs use normal native frame routing. Only isolated diagnostic saves changed.":LoadingTransitionCheck?
            "Actual loading artwork fade, two-second full-black hold and immediate race intro through normal selection/loading APIs with fixed 60 Hz diagnostic inputs. Unity pixels validate outgoing fade, full black, visible race without incoming fade, and bottom letterbox removal by driving. Isolated saves; no original timing parity claim beyond the requested two-second hold.":MenuPresentationCheck?
            "Actual menu-owner input transitions and Unity fade-pixel checks for manufacturer/car and continuous Time Attack course/route/weather choices. Optional menu-highlight check samples eight confirmation frames per choice and asserts two distinct widget-strip pixel states. Continue uses an isolated controlled fixture to reach course selection. No ordinary saves or physical devices modified; full original timing parity is a separate native check.":
            "Native App actual finish/timeout, solo and multiplayer finish-music routing, original coaching inputs and per-driver record sequence plus private Unity visual fixtures. Controller input uses the normal frame path. Visual fixtures use controlled source inputs; production analysis uses source race statistics. No ordinary saves or physical devices modified."},true));
        Debug.Log((passed?"PASS":"FAIL")+" mode-flow "+error);Application.Quit(passed?0:1);
    }
}
