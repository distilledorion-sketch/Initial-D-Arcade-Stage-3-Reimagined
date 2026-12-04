using System;
using System.IO;
using System.Net;
using System.Net.Sockets;
using Idas3.Multiplayer;

internal static partial class RaceLoadingDriver
{
    static partial void MidnightRoom()
    {
        using(var oldPeer=new Fixture(true)){
            typeof(Idas3MultiplayerSession).GetMethod("RetireNativeRace",Private).Invoke(oldPeer.Session,null);
            Set(oldPeer.Session,"state","Lobby");
            oldPeer.Session.SetMidnightMode(true);
            Check(oldPeer.Session.HandshakeComplete&&!oldPeer.Session.CanSetMidnightMode&&!oldPeer.Session.MidnightModeEnabled,
                "A peer without a Midnight capability completes a normal handshake and cannot opt in");
        }
        foreach(bool capable in new[]{false,true})using(var f=new Fixture(false,capable)){
            typeof(Idas3MultiplayerSession).GetMethod("RetireNativeRace",Private).Invoke(f.Session,null);
            Set(f.Session,"state","Lobby");Set(f.Session,"localReady",true);Set(f.Session,"remoteReady",true);
            f.Transport.Deliver(f.Packet(4,w=>{
                w.Write(100UL);w.Write((uint)Get(f.Session,"revision"));w.Write(0);
                w.Write(3);w.Write(false);w.Write(false);w.Write(true);w.Write(true);
            }));
            Check(!f.Session.IsRacing&&f.Session.ErrorText.Contains("Midnight Mode")&&Idas3MultiplayerNative.Starts==1,
                capable?"A mismatched Midnight setting cannot start the guest's race":"A legacy peer cannot inject Midnight into a race start");
        }
        var reserve=new TcpListener(IPAddress.Loopback,0);reserve.Start();
        int port=((IPEndPoint)reserve.LocalEndpoint).Port;reserve.Stop();
        UnityEngine.Time.realtimeSinceStartupAsDouble=10;
        using(var host=new Idas3MultiplayerSession(8,Path.Combine(Path.GetTempPath(),"idas3-midnight-host-unavailable")))
        using(var guest=new Idas3MultiplayerSession(8,Path.Combine(Path.GetTempPath(),"idas3-midnight-guest-unavailable"))){
            Set(host,"compatibility","fixture-build");Set(guest,"compatibility","fixture-build");
            host.ConfigureLocalTest(port,"Host");guest.ConfigureLocalTest(port,"Guest");
            host.HostRoom();host.SetMidnightMode(true);
            Check(!host.CanSetMidnightMode&&!host.MidnightModeEnabled,"A host cannot opt an unknown peer into Midnight Mode");
            guest.JoinRoom(host.RoomCode);
            Action pump=()=>{host.BeforeFrame();guest.BeforeFrame();};
            PumpUntil(()=>host.HandshakeComplete&&guest.HandshakeComplete,pump);pump();
            host.CompleteChallengerPresentation();guest.CompleteChallengerPresentation();
            PumpUntil(()=>host.CanReady&&guest.CanReady,pump);
            guest.SetMidnightMode(true);pump();
            Check(host.CanSetMidnightMode&&!guest.CanSetMidnightMode&&!host.MidnightModeEnabled&&!guest.MidnightModeEnabled,
                "Both sides default to normal lighting and the guest cannot change the room rule");
            host.SetReady(true);guest.SetReady(true);PumpUntil(()=>host.CanStart,pump);
            host.SetMidnightMode(true);
            PumpUntil(()=>guest.MidnightModeEnabled,pump);
            Check(!host.LocalReady&&!guest.LocalReady&&!host.CanStart,"Enabling Midnight Mode invalidates both ready choices");
            host.SetReady(true);guest.SetReady(true);PumpUntil(()=>host.CanStart,pump);
            host.StartRace();PumpUntil(()=>host.IsRacing&&guest.IsRacing,pump);
            guest.SetMidnightMode(false);host.SetMidnightMode(false);
            Check(host.Night&&guest.Night&&host.RaceMidnightMode&&guest.RaceMidnightMode,
                "The agreed night race uses Midnight Mode on both drivers and its rule stays locked");
            foreach(var s in new[]{host,guest}) {Set(s,"recordCommitted",true);Set(s,"state","Results");}
            guest.ReturnToLobby();PumpUntil(()=>host.RemoteContinueRequested,pump);
            host.ReturnToLobby();PumpUntil(()=>host.IsRematch&&guest.IsRematch&&host.CanReady&&guest.CanReady,pump);
            Check(host.MidnightModeEnabled&&guest.MidnightModeEnabled&&!host.RaceMidnightMode&&!guest.RaceMidnightMode,
                "A rematch remembers the room preference and clears the previous race's lighting");
            host.SetRaceOptions(1,false,false,false);guest.SetRaceOptions(1,false,false,false);
            PumpUntil(()=>host.CanReady&&guest.CanReady&&host.RemoteChoice.Course==1&&guest.RemoteChoice.Course==1,pump);
            host.SetReady(true);guest.SetReady(true);PumpUntil(()=>host.CanStart,pump);
            host.StartRace();PumpUntil(()=>host.IsRacing&&guest.IsRacing,pump);
            Check(!host.Night&&!guest.Night&&host.MidnightModeEnabled&&guest.MidnightModeEnabled&&!host.RaceMidnightMode&&!guest.RaceMidnightMode,
                "A daytime rematch keeps normal daylight for both players with the room rule still enabled");
            host.LeaveRoom();guest.LeaveRoom();
            Check(!host.MidnightModeEnabled&&!guest.MidnightModeEnabled,"Leaving the room resets Midnight Mode before a new opponent");
        }
    }
}
