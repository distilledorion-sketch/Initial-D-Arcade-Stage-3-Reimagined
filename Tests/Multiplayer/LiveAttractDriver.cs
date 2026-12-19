using System;
using System.Collections.Generic;
using System.Threading.Tasks;
using Epic.OnlineServices;
using Idas3.Multiplayer;

namespace UnityEngine {
    internal static class Mathf {
        public const float Deg2Rad=(float)Math.PI/180, Rad2Deg=1/Deg2Rad;
        public static float Abs(float x)=>Math.Abs(x);
        public static float DeltaAngle(float x,float y)=>(float)Math.IEEERemainder(y-x,360);
    }
    internal static class PlayerPrefs {
        public static string GetString(string key,string fallback)=>fallback;
        public static bool HasKey(string key)=>false;
        public static void Save(){}
        public static void DeleteKey(string key){}
        public static void SetString(string key,string value){}
    }
}
namespace Idas3.Multiplayer {
    internal static partial class Idas3EosPlatform { internal static bool IsStopping=>false; }
    internal sealed partial class Idas3EosTransport {
        internal string LocalId=>"local";
        internal string CompatibilityHash=>"0123456789abcdef";
        internal bool ServiceConnected=>true;
        internal bool IsMatching=true, CanSpectate=true;
        internal Action EndLive {get;set;}
        internal readonly Survey Presence=new Survey();
        internal readonly Idas3EosSanctions Access=new Idas3EosSanctions();
    }
    internal sealed class Survey {
        internal class Entry { internal string State,Live; }
        internal readonly Dictionary<string,Entry> LivePeers=new Dictionary<string,Entry>();
        internal void Add(string id,string state,string tag){LivePeers[id]=new Entry{State=state,Live=tag};}
        internal Survey Snapshot=>this;
        internal bool Available=true;
        internal string Tag;
        internal void AdvertiseLive(string tag){Tag=tag;}
    }
    internal sealed class Idas3EosSanctions {
        internal const double FreshSeconds=45,GraceSeconds=180;
        internal bool IsBlocked(ProductUserId id)=>id.ToString()=="blocked";
        internal bool IsClearWithin(ProductUserId id,double age)=>!IsBlocked(id);
        internal Task RequireAllowed(ProductUserId id,bool local,bool force){
            if(IsBlocked(id))throw new InvalidOperationException();
            return Task.CompletedTask;
        }
    }
}

class LiveAttractDriver {
    static void Check(bool success,string label){
        if(!success)throw new Exception(label);
        Console.WriteLine(label);
    }
    static void Main(){
        Idas3EosPlatform.Now=0;
        Idas3EosPlatform.Handle=new P2PTestPlatform();
        var owner=new Idas3EosTransport();
        var p=Idas3EosPlatform.Handle.P2P;
        var survey=owner.Presence;
        string version="1"+owner.CompatibilityHash;
        string driver="D"+version+"0123456789abcdef";
        string watch="W"+version;
        using(var link=new Idas3LiveLink(owner)){
            int received=0;
            Action<byte[],int,double> receive=(bytes,size,now)=>++received;
            survey.Add("local","queuing",driver);
            survey.Add("playing","racing",driver);
            survey.Add("incompatible","queuing",driver.Replace("D1","D2"));
            survey.Add("unlisted","queuing","");
            survey.Add("invalid","queuing","D"+version+"notasocket!!!!!!");
            link.Poll(false,true,0,receive);link.Poll(false,true,1,receive);
            Check(survey.Tag==watch&&p.Sent.Count==0,"No request to self, active matches, opted-out, incompatible or malformed entries");
            link.Stop();
            survey.Add("a","queuing",driver);
            survey.Add("b","queuing",driver);
            survey.Add("c","queuing",driver);
            var seen=new HashSet<string>();
            for(int i=1;i<=120;++i){
                double now=i*3;
                link.Poll(false,true,now,receive);link.Poll(false,true,now+.2,receive);
                var msg=p.Sent[p.Sent.Count-1];
                Check(msg.Data.Length==4&&msg.Channel==73&&msg.Socket=="id3live0123456789abcdef","Watch request uses advertised socket");
                seen.Add(msg.User);
                p.Inject(new byte[Idas3LiveStream.Header],73,"fake",msg.Socket);
                p.Inject(new byte[Idas3LiveStream.Header],73,msg.User,"wrong");
                p.Inject(new byte[Idas3LiveStream.Header],73,msg.User,msg.Socket);
                link.Poll(false,true,now+.3,receive);
                link.Stop();
            }
            Check(seen.SetEquals(new[]{"a","b","c"}),"Random selection covers each eligible driver");
            Check(received==120,"Only packets from selected peer and socket reach decoder");
            Check(survey.Tag=="","Exit clears presence");
            survey.Available=false;link.Poll(false,true,370,receive);link.Poll(false,true,371,receive);
            Check(p.Sent.Count==120,"Stale search fails closed");
            link.Stop();survey.Available=true;p.Sent.Clear();
            link.Poll(true,false,400,receive);
            Check(survey.Tag.StartsWith("D"+version),"Broadcast advertises compatible build");
            string socket="id3live"+survey.Tag.Substring(18);
            foreach(string viewer in new[]{"blocked","one","two","three"})survey.Add(viewer,"online",watch);
            p.Request("unlisted",socket);p.Request("blocked",socket);
            link.Poll(true,false,401.5,receive);
            Check(!link.HasViewers,"Missing opt-in and denied spectators rejected");
            p.Request("one",socket);p.Request("two",socket);
            link.Poll(true,false,403,receive);
            p.Request("two",socket);p.Request("three",socket);
            link.Poll(true,false,405,receive);
            link.Broadcast(new byte[140],140);
            Check(link.HasViewers&&p.Sent.Count==2&&p.Sent[0].User=="one"&&p.Sent[1].User=="two","Two-viewer upload limit");
            owner.EndLive();link.Broadcast(new byte[140],140);
            Check(survey.Tag==""&&!link.HasViewers&&p.Sent.Count==2,"Battle handoff stops transmission immediately");
        }
        Check(owner.EndLive==null,"Dispose clears callback");
        var stream=new Idas3LiveStream();
        var buffer=new byte[Idas3LiveStream.Limit];
        int length=Idas3LiveStream.Begin(buffer,42,"NATE",12);
        Check(length==130,"Compact packet size");
        var frame=new Idas3LiveStream.Run{rival=255};
        for(uint tick=0;tick<=20;tick+=4){
            frame.tick=tick;frame.driver.x=tick;Idas3LiveStream.Write(buffer,frame);
            stream.Receive(buffer,length,tick/60.0);
            stream.Receive(buffer,length,tick/60.0);
        }
        frame.tick=400;frame.driver.yaw=float.NaN;
        Idas3LiveStream.Write(buffer,frame);stream.Receive(buffer,length,.35);
        Check(stream.Sample(.36,out var pose,out var at)&&at==2&&pose.driver.x==2&&stream.Level==12&&stream.Name=="NATE","Interpolate across duplicates and reject malformed pose");
        Check(!stream.Sample(2,out _,out _)&&stream.Session==0,"Lost feed clears playback");
    }
}
