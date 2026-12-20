using System;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Diagnostics;
using System.Net;
using System.Net.Sockets;
using System.Threading;
using Idas3.Multiplayer;
internal static partial class RaceLoadingDriver
{
    const BindingFlags Private=BindingFlags.Instance|BindingFlags.NonPublic;
    static void Check(bool value,string text){if(!value)throw new InvalidOperationException(text);Console.WriteLine("PASS\t"+text);}
    static object Get(object target,string field)=>target.GetType().GetField(field,Private).GetValue(target);
    static void Set(object target,string field,object value)=>target.GetType().GetField(field,Private).SetValue(target,value);
    sealed class Fixture:IDisposable
    {
        internal readonly Idas3MultiplayerSession Session;
        internal readonly Idas3EosTransport Transport;
        readonly bool midnightCapable;
        internal Fixture(bool host=false,bool midnightCapable=false){
            this.midnightCapable=midnightCapable;
            UnityEngine.Time.realtimeSinceStartupAsDouble=10;
            Idas3MultiplayerNative.Starts=Idas3MultiplayerNative.Releases=0;
            Session=new Idas3MultiplayerSession(8,Path.Combine(Path.GetTempPath(),"idas3-loading-fixture-unavailable"));
            var showcase=new ShowcaseProbe(Session);
            Set(Session,"compatibility","fixture-build");Session.InitializeOnlinePresence();
            Transport=(Idas3EosTransport)Get(Session,"transport");Transport.FinishInitialization=true;Session.BeforeFrame();
            Session.QuickMatch();Transport.EstablishRoute(host);
            Transport.AssignedEffects[host?Transport.LocalId:Transport.RemoteId]="Wing-T";
            Transport.Deliver(Packet(1,w=>{
                w.Write("fixture-build");w.Write(!host);w.Write("Fixture peer");w.Write(8);w.Write(0u);
                Choice(w);w.Write(0u);w.Write(0u);w.Write(1u);w.Write(0u);
                var car=new Idas3OnlineCar{Selection=13};car.Words[4]=8;car.Write(w);w.Write(Idas3RankedMaps.AvailableMask);
                if(midnightCapable)w.Write((byte)1);
            }));
            Check(Session.HandshakeComplete,"Production compatibility handshake admitted the fixture peer");
            Check(showcase.Calls==0,"The handshake alone does not start the presentation");
            Session.BeforeFrame();Session.CompleteChallengerPresentation();
            Set(Session,"localReady",true);Set(Session,"remoteReady",true);Set(Session,"bestRtt",.1);
            if(host)Session.StartRace();else Load(99);
            Check(Session.StateName=="Loading"&&Session.ErrorText==""&&Idas3MultiplayerNative.Starts==1,"Production Load path started the native race");
            Check(showcase.Calls==1&&showcase.Local==(host?"Wing-T":null)&&showcase.Remote==(host?null:"Wing-T"),
                "Only the assigned host receives the effect from the local and peer perspectives");
        }
        static void Choice(BinaryWriter w){w.Write(3);w.Write(false);w.Write(false);w.Write(true);}
        internal byte[] Packet(byte kind,Action<BinaryWriter> payload){
            using(var m=new MemoryStream())using(var w=new BinaryWriter(m)){
                w.Write(0x504D3349u);w.Write((ushort)14);w.Write(kind);w.Write(202UL);
                w.Write(kind==1?0UL:(ulong)Get(Session,"localNonce"));payload(w);return m.ToArray();
            }
        }
        internal void Load(ulong race){
            Transport.Deliver(Packet(4,w=>{w.Write(race);w.Write((uint)Get(Session,"revision"));w.Write(0);Choice(w);if(midnightCapable)w.Write(false);}));
        }
        internal int Sent(byte kind)=>Transport.Sent.Count(p=>p[6]==kind);
        internal void Present(ulong race){
            var method=typeof(Idas3MultiplayerSession).GetMethod("ConfirmRacePresentation",Private);
            Check(method!=null,"Session exposes a race-bound presentation completion boundary");method.Invoke(Session,new object[]{race});
        }
        internal void Frame(double elapsed){
            UnityEngine.Time.realtimeSinceStartupAsDouble+=elapsed;
            Transport.Deliver(Packet(9,w=>w.Write(UnityEngine.Time.realtimeSinceStartupAsDouble)));
            Session.BeforeFrame();
        }
        internal void Release(double when){Transport.Deliver(Packet(6,w=>{w.Write(Session.CurrentRaceId);w.Write(when);}));}
        public void Dispose(){Set(Session,"nativeRace",false);Session.Dispose();}
    }
    static void Baseline(){
        using(var f=new Fixture()){
            Check(f.Sent(5)==1,"Baseline sends Loaded immediately after native initialization, before scenery presentation");
            UnityEngine.Time.realtimeSinceStartupAsDouble+=3;
            f.Release(11);
            Check(f.Session.DisconnectedFinish&&f.Session.StatusText.Contains("outside the allowed window"),"A start buffered during a three-second scenery load reproduces the synchronization failure");
        }
    }
    static void Guest(){
        using(var f=new Fixture()){
            Check(f.Sent(5)==0,"Guest does not announce Loaded while scenery is pending");
            f.Frame(20);Check(f.Sent(5)==0&&!f.Session.RaceReleased&&!f.Session.DisconnectedFinish&&f.Session.ErrorText=="","Twenty-second scenery delay stays in loading without releasing the race");
            f.Present(98);f.Frame(0);Check(f.Sent(5)==0,"A stale race's presentation cannot release the next race");
            f.Present(99);f.Frame(0);Check(f.Sent(5)==1,"Completed scenery sends exactly one Loaded acknowledgement");
            f.Present(99);f.Frame(.1);Check(f.Sent(5)==1,"Repeated presentation frames do not resend Loaded");
            f.Release(UnityEngine.Time.realtimeSinceStartupAsDouble+1);
            Check(f.Sent(7)==1&&f.Session.ErrorText=="","Start is acknowledged after presentation completes");
            f.Frame(1.01);Check(f.Session.RaceReleased&&Idas3MultiplayerNative.Releases==1,"Guest releases native gameplay once at the agreed start");
            typeof(Idas3MultiplayerSession).GetMethod("RetireNativeRace",Private).Invoke(f.Session,null);
            Check(!f.Session.HasCourseDraw&&!f.Session.LocalReady,"Rematch returns to an editable lobby");
            Set(f.Session,"localReady",true);Set(f.Session,"remoteReady",true);f.Load(100);
            f.Present(99);f.Frame(0);Check(f.Sent(5)==1,"Rematch discards the preceding race's ready marker");
            f.Present(100);f.Frame(0);Check(f.Sent(5)==2,"Rematch requires its own completed presentation");
        }
    }
    static void Host(){
        using(var f=new Fixture(true)){
            f.Transport.Deliver(f.Packet(5,w=>w.Write(f.Session.CurrentRaceId)));
            f.Frame(20);Check(f.Sent(6)==0&&!f.Session.DisconnectedFinish&&f.Session.ErrorText=="","A ready guest cannot release the host's unfinished scenery");
            f.Present(f.Session.CurrentRaceId);f.Frame(0);
            Check(f.Sent(6)==1&&f.Session.StateName=="Countdown","Host publishes a fresh start time only after both presentations are ready");
            f.Transport.Deliver(f.Packet(7,w=>w.Write(f.Session.CurrentRaceId)));f.Frame(1.01);
            Check(f.Session.RaceReleased&&Idas3MultiplayerNative.Releases==1,"Host releases once after the ready guest acknowledges");
        }
    }
    static void Timeout(){
        using(var f=new Fixture()){
            f.Frame(66);Check(f.Session.DisconnectedFinish&&f.Sent(5)==0,"A genuinely unfinished load still ends through the bounded neutral timeout");
        }
    }
    static void PumpUntil(Func<bool> done,Action pump){
        var clock=Stopwatch.StartNew();
        while(!done()&&clock.Elapsed.TotalSeconds<3){pump();UnityEngine.Time.realtimeSinceStartupAsDouble+=.001;Thread.Sleep(1);}
        if(!done())throw new TimeoutException("Local session did not reach its expected loading state");
    }
    static void LeaveNotice(){
        using(var f=new Fixture()){
            f.Transport.Deliver(f.Packet(20,w=>w.Write(98UL)));
            Check(!f.Session.DisconnectedFinish,"A delayed leave from a different race cannot interrupt this race");
            f.Session.LeaveBattle();f.Session.LeaveBattle();
            var packet=f.Transport.Sent.Single(p=>p[6]==20);
            Check(BitConverter.ToUInt64(packet,23)==99&&f.Transport.Reliable[f.Transport.Sent.IndexOf(packet)],
                "Confirming Leave sends one reliable notice for this race");
            Check(!f.Session.IsRacing&&f.Session.Busy&&f.Transport.Connected,"Local race exits while the leave notice is in flight");
            f.Frame(4);
            Check(!f.Session.Busy&&!f.Session.InLobby&&!f.Session.DisconnectedFinish,"An unresponsive peer cannot keep the departing player in the room");
        }
    }
    static void TcpHostLoad(bool breakConnection){
        var reservation=new TcpListener(IPAddress.Loopback,0);reservation.Start();
        int port=((IPEndPoint)reservation.LocalEndpoint).Port;reservation.Stop();
        UnityEngine.Time.realtimeSinceStartupAsDouble=10;
        using(var host=new Idas3MultiplayerSession(8,Path.Combine(Path.GetTempPath(),"idas3-tcp-host-loading-unavailable")))
        using(var guest=new Idas3MultiplayerSession(8,Path.Combine(Path.GetTempPath(),"idas3-tcp-guest-loading-unavailable"))){
            try {
                Set(host,"compatibility","fixture-build");Set(guest,"compatibility","fixture-build");
                host.ConfigureLocalTest(port,"Host");guest.ConfigureLocalTest(port,"Guest");
                host.HostRoom();guest.JoinRoom(host.RoomCode);
                Action pump=()=>{host.BeforeFrame();guest.BeforeFrame();};
                PumpUntil(()=>host.HandshakeComplete&&guest.HandshakeComplete,pump);pump();
                host.CompleteChallengerPresentation();guest.CompleteChallengerPresentation();
                host.SetRaceOptions(1,false,true,false);
                guest.SetRaceOptions(2,true,false,true);
                PumpUntil(()=>host.RemoteChoice.Course==2&&guest.RemoteChoice.Course==1&&host.CanReady&&guest.CanReady,pump);
                host.SetBoost(false);
                PumpUntil(()=>!guest.BoostEnabled,pump);
                host.SetReady(true);guest.SetReady(true);PumpUntil(()=>host.CanStart,pump);
                Check(host.CanStart,"Real TCP sessions complete Hello, lobby and Ready before native loading");
                bool checkedSlowLoad=false;
                Idas3MultiplayerNative.StartAction=()=>{
                    Idas3MultiplayerNative.StartAction=null;
                    // The host stays inside its native call: only the guest can poll.
                    UnityEngine.Time.realtimeSinceStartupAsDouble+=2;
                    PumpUntil(()=>guest.StateName=="Loading",guest.BeforeFrame);
                    Check(!host.IsRacing&&guest.IsRacing,"Guest receives Load while the host is still initializing its native race");
                    UnityEngine.Time.realtimeSinceStartupAsDouble+=20;
                    guest.BeforeFrame();
                    checkedSlowLoad=guest.IsRacing&&!guest.DisconnectedFinish&&guest.ErrorText=="";
                    Check(checkedSlowLoad,"Twenty-second host load does not expire the guest's lobby timeout");
                    guest.ConfirmRacePresentation(guest.CurrentRaceId);guest.BeforeFrame();
                    Check(!(bool)Get(host,"remoteLoaded"),"Guest Loaded reply is not dispatched into the unfinished native host");
                };
                host.StartRace();
                Check(host.CourseWinnerSlot==guest.CourseWinnerSlot&&host.SelectedChoice.Equals(guest.SelectedChoice)
                    &&host.SelectedChoice.Equals(host.CourseWinnerSlot==0?host.LocalChoice:guest.LocalChoice),"Both drivers use the complete winning course pick");
                Check(!host.BoostEnabled&&!guest.BoostEnabled,"Host boost setting survives loading");
                Check(checkedSlowLoad&&host.IsRacing&&host.ErrorText=="","Host finishes native initialization and retains the connected guest");
                host.ConfirmRacePresentation(host.CurrentRaceId);
                PumpUntil(()=>(bool)Get(host,"releaseAck"),pump);
                UnityEngine.Time.realtimeSinceStartupAsDouble+=2;pump();
                Check(host.RaceReleased&&guest.RaceReleased,"Both real TCP sessions release after loading and presentation complete");
                // The native result/points animation has its own tests. Exercise the production
                // Continue handshake from its committed result boundary through the next race.
                ulong firstRace=host.CurrentRaceId;
                string room=host.RoomCode;
                foreach(var driver in new[]{host,guest}){
                    Set(driver,"recordCommitted",true);Set(driver,"state","Results");
                }
                guest.ReturnToLobby();
                PumpUntil(()=>host.RemoteContinueRequested,pump);
                Check(host.CanReturnToLobby&&guest.IsRacing,"One Continue waits for the other driver");
                host.ReturnToLobby();
                PumpUntil(()=>host.IsRematch&&guest.IsRematch&&host.CanReady&&guest.CanReady,pump);
                Check(host.RoomCode==room&&!host.HasCourseDraw&&!guest.HasCourseDraw,"Both Continue choices reopen the same lobby");
                host.SetRaceOptions(1,true,true,false);guest.SetRaceOptions(1,true,true,false);
                PumpUntil(()=>host.CanReady&&guest.CanReady&&host.RemoteChoice.Equals(host.LocalChoice)&&guest.RemoteChoice.Equals(guest.LocalChoice),pump);
                host.SetReady(true);guest.SetReady(true);PumpUntil(()=>host.CanStart,pump);
                host.StartRace();PumpUntil(()=>host.IsRacing&&guest.IsRacing,pump);
                Check(host.CurrentRaceId!=firstRace&&host.Course==1&&guest.Course==1,"Rematch uses fresh agreed selections");
                host.ConfirmRacePresentation(host.CurrentRaceId);guest.ConfirmRacePresentation(guest.CurrentRaceId);
                PumpUntil(()=>(bool)Get(host,"releaseAck"),pump);
                UnityEngine.Time.realtimeSinceStartupAsDouble+=2;pump();
                Check(host.RaceReleased&&guest.RaceReleased,"Both drivers release into their second race");
                foreach(var driver in new[]{host,guest}){
                    Set(driver,"recordCommitted",true);Set(driver,"state","Results");
                }
                host.ReturnToMode();PumpUntil(()=>guest.ResultPeerLeft,pump);
                guest.ReturnToLobby();
                Check(!host.InLobby&&!guest.InLobby&&!host.IsRacing&&!guest.IsRacing,"Declining the rematch frees both sessions for a fresh opponent");
                guest.HostRoom();host.JoinRoom(guest.RoomCode);
                PumpUntil(()=>host.ChallengerPending&&guest.ChallengerPending,pump);
                host.CompleteChallengerPresentation();guest.CompleteChallengerPresentation();
                Check(!host.LocalReady&&!guest.LocalReady,"New room clears both Ready flags");
                PumpUntil(()=>host.CanReady&&guest.CanReady,pump);
                Check(!host.IsRematch&&!guest.IsRematch&&guest.IsHost&&!host.IsHost,"Both sessions accept a fresh challenge with reversed host roles");
                host.SetReady(true);guest.SetReady(true);PumpUntil(()=>guest.CanStart,pump);
                guest.StartRace();PumpUntil(()=>host.IsRacing&&guest.IsRacing,pump);
                host.ConfirmRacePresentation(host.CurrentRaceId);guest.ConfirmRacePresentation(guest.CurrentRaceId);
                PumpUntil(()=>(bool)Get(guest,"releaseAck"),pump);
                UnityEngine.Time.realtimeSinceStartupAsDouble+=2;pump();
                Check(host.RaceReleased&&guest.RaceReleased,"The fresh match reaches GO on both original sessions");
                // The second room has reversed roles. Exercise a real socket
                // closure from its guest and a confirmed Leave from its host.
                var departing=breakConnection?host:guest;
                var remaining=breakConnection?guest:host;
                if(breakConnection)((Idas3TcpTransport)Get(departing,"transport")).Leave();
                else departing.LeaveBattle();
                PumpUntil(()=>remaining.DisconnectedFinish&&!departing.InLobby,pump);
                var expected=breakConnection?"PLAYER DISCONNECTED":"PLAYER LEFT THE RACE";
                Check(remaining.InterruptedRaceTitle==expected&&remaining.ResultText.StartsWith(expected+" — NO RESULT RECORDED"),
                    "Opponent sees "+expected+" on the interrupted race screen");
                remaining.ReturnToLobby();
                Check(!remaining.DisconnectedFinish&&remaining.InterruptedRaceTitle==""&&!remaining.InLobby,"Acknowledging the notice clears the previous race's reason");
            } finally {
                Idas3MultiplayerNative.StartAction=null;
                Set(host,"nativeRace",false);Set(guest,"nativeRace",false);
            }
        }
    }
    static partial void MidnightRoom();
    static int Main(string[] args){try{if(args.Contains("baseline"))Baseline();else{Guest();Host();Timeout();LeaveNotice();TcpHostLoad(false);TcpHostLoad(true);MidnightRoom();}return 0;}catch(Exception e){Console.Error.WriteLine(e);return 1;}}
}
