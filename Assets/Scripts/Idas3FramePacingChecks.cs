using System;
using UnityEngine;
using UnityEngine.LowLevel;

internal static class Idas3FramePacingChecks
{
    internal static void Run(){
        CheckFullscreenStartup();
        const long frequency=10000000;
        foreach(int cap in new[]{30,60,90,120,144,165,240,360}){
            var schedule=new Idas3FramePacing.Schedule();long start=12345678;
            Check(schedule.Target(start,cap,frequency)==start,"First frame must not wait");
            schedule.Advance(start,cap,frequency);
            for(int i=1;i<=600;++i){
                double target=schedule.Target(start,cap,frequency);
                Check(Math.Abs(target-(start+i*(double)frequency/cap))<.01,"Fractional deadlines drifted");
                schedule.Advance((long)Math.Ceiling(target),cap,frequency);
            }
            long stalled=start+30*frequency;
            schedule.Advance(stalled,cap,frequency);
            Check(Math.Abs(schedule.Target(stalled,cap,frequency)-(stalled+(double)frequency/cap))<.01,"Stall caused catch-up frames");
            schedule.Reset();Check(schedule.Target(stalled,cap,frequency)==stalled,"Focus/cap reset retained an old deadline");
        }
    }
    private static void CheckFullscreenStartup(){
        var startup=new Idas3GameOptions.StartupFullscreen();
        startup.Begin();
        for(int i=0;i<20;++i)
            Check(startup.Advance(1,i,true,1)==Idas3GameOptions.StartupFullscreen.Step.Wait,"Repeated ticks counted as displayed frames");
        for(int i=2;i<60;++i)startup.Advance(i,i,false,1);
        Check(startup.Attempts==0,"Changed display without focus");
        for(int i=60;i<100;++i)startup.Advance(i,i/120.0+60,true,1);
        Check(startup.Attempts==0,"Changed display before focus settled");
        for(int i=100;i<120;++i)startup.Advance(i,i/120.0+60,true,1);
        Check(startup.Attempts==1&&startup.Pending,"Startup skipped the first switch or never verified it");
        for(int i=120;i<125;++i)startup.Advance(i,i/120.0+60,true,2);
        for(int i=125;i<240;++i)startup.Advance(i,i/120.0+60,true,1);
        Check(startup.Attempts==2&&startup.Pending,"An asynchronous fullscreen rejection was ignored");
        for(int i=240;i<330;++i)startup.Advance(i,i/120.0+60,true,2);
        Check(!startup.Pending&&startup.Attempts==2,"A verified display kept switching");
        startup.Begin();
        for(int i=0;i<600;++i)startup.Advance(i,i/120.0,true,1);
        Check(!startup.Pending&&startup.Attempts==3,"Fullscreen requests must have a retry limit");
        startup.Begin();
        for(int i=0;i<120;++i)startup.Advance(i,i/120.0,true,2);
        Check(!startup.Pending&&startup.Attempts==0,"Already exclusive display was switched again");
    }
    internal static void RunPlatform(Idas3GameOptions options){
        foreach(int cap in new[]{30,60,90,120,144,165,240,360}){
            options.BeginEdit();options.Draft.vSync=false;options.Draft.frameRateLimit=cap;
            Check(options.ApplyDraft(),"Cap Apply failed");
            Check(Application.targetFrameRate==-1&&Idas3FramePacing.ActiveLimit==cap,"Cap did not replace Unity timer");
            Check(Count(PlayerLoop.GetCurrentPlayerLoop())==1,"Duplicate frame limiters installed");
        }
        var loaded=new Idas3GameOptions();loaded.Initialize(System.IO.Path.GetDirectoryName(options.FilePath));
        Check(loaded.Current.frameRateLimit==360&&Idas3FramePacing.ActiveLimit==360,"Saved cap did not reload");
        int depth=QualitySettings.maxQueuedFrames;
        options.BeginEdit();options.Draft.vSync=true;options.Draft.frameRateLimit=120;
        Check(options.ApplyDraft(),"VSync Apply failed");
        Check(QualitySettings.vSyncCount==1&&Idas3FramePacing.ActiveLimit==0,"VSync stacked two limiters");
        if(Application.platform==RuntimePlatform.WindowsPlayer && depth>1 &&
            SystemInfo.graphicsDeviceType==UnityEngine.Rendering.GraphicsDeviceType.Direct3D11 &&
            Screen.currentResolution.refreshRateRatio.value>=119.5)
            Check(QualitySettings.maxQueuedFrames==1,"High-refresh display kept the extra queued frame");
        options.BeginEdit();options.Draft.vSync=false;options.Draft.frameRateLimit=0;Check(options.ApplyDraft(),"Unlimited Apply failed");
        Check(QualitySettings.vSyncCount==0&&Application.targetFrameRate==-1&&Idas3FramePacing.ActiveLimit==0,"Unlimited still waits");
        Check(QualitySettings.maxQueuedFrames==depth,"Leaving VSync did not restore the original render queue");
    }
    private static int Count(PlayerLoopSystem loop){
        int count=loop.type?.FullName=="Idas3FramePacing+FramePacingLoop"?1:0;
        if(loop.subSystemList!=null)foreach(var child in loop.subSystemList)count+=Count(child);
        return count;
    }
    private static void Check(bool ok,string error){if(!ok)throw new InvalidOperationException(error);}
}
