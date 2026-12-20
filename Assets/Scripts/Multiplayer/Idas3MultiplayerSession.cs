#if IDAS3_PORTABLE_PLAYER && UNITY_STANDALONE_WIN && !UNITY_EDITOR
using PlayerStorage = Idas3DiscStorage;
#else
using PlayerStorage = UnityEngine.Application;
#endif
using System;
using System.Collections.Generic;
using System.IO;
using System.Security.Cryptography;
using System.Text;
using UnityEngine;

namespace Idas3.Multiplayer
{
    public readonly struct Idas3RaceChoice : IEquatable<Idas3RaceChoice>
    {
        public readonly int Course;
        public readonly bool Reverse,Wet,Night;
        public Idas3RaceChoice(int course,bool reverse,bool wet,bool night) {
            if(course<0||course>=Idas3CourseCatalog.Count)throw new ArgumentOutOfRangeException(nameof(course));
            Course=course;Reverse=reverse;Wet=wet||course==8;Night=night||Idas3CourseCatalog.RequiresNight(course);
        }
        public bool Equals(Idas3RaceChoice other)=>Course==other.Course&&Reverse==other.Reverse&&Wet==other.Wet&&Night==other.Night;
        public override bool Equals(object other)=>other is Idas3RaceChoice choice&&Equals(choice);
        public override int GetHashCode()=>Course|(Reverse?16:0)|(Wet?32:0)|(Night?64:0);
    }

    public sealed class Idas3PlayerInfo
    {
        public string Name, CarName;
        public bool Connected, Ready, IsLocal, IsHost;
        public int PingMilliseconds;
    }

    // All transport callbacks, protocol transitions and native calls run on the
    // Unity main thread. Both cars share the same verified input simulation.
    public sealed class Idas3MultiplayerSession : IDisposable
    {
        const uint Magic = 0x504D3349;
        const ushort Protocol = 14;
        const byte MidnightCapability = 1;
        bool peerSupportsMidnight;
        int sentCourseMask,commonCourses;
        enum Packet : byte { Hello=1, Lobby, Player, Load, Loaded, Release, ReleaseAck, Pose, Ping, Pong, Finish, Results, Leave, ReturnRequest, ReturnLobby, ReturnAck, RecordUpdate, AuthorityInputs, LobbyChat, LeaveRace }
        const double RaceLeaveTimeout = 3;
        // Retain this diagnostic property name; shared simulation is now the
        // normal online path, including rooms with car collisions switched off.
        public bool ExperimentalAuthority { get; } = true;
        public Idas3AuthorityStatus AuthorityStatus { get; private set; }
        const int AuthorityPacketCapacity=1064;
        readonly byte[] authorityPacket=new byte[AuthorityPacketCapacity];
        // Main-thread receive is synchronous. Only the validated prefix is passed to native.
        readonly byte[] incomingAuthorityPacket=new byte[AuthorityPacketCapacity];
        ulong authorityPacketFrame;
        const double AuthorityRecoveryDelay=1,AuthorityRecoveryInterval=.25,AuthorityProgressTimeout=15;
        bool authorityProgressStarted,authorityRecovering,authorityReliableFallback;
        ulong authorityLastConfirmed;
        double authorityProgressAt,authorityRecoverySentAt;
        internal int AuthorityRecoveryPacketsSent { get; private set; }
        internal int AuthorityRecoveries { get; private set; }
        int pendingAuthorityWinner=-3;
        Idas3BattleRecord? pendingAuthorityRecord;
        ulong pendingAuthorityHostTicks,pendingAuthorityClientTicks;
        IIdas3Transport transport;
        readonly Idas3NetworkImpairment impairment;
        public double DiagnosticRttMs=>impairment.RttMs;
        public double DiagnosticJitterMs=>impairment.JitterMs;
        public double DiagnosticLossPercent=>impairment.LossPercent;
        public long DiagnosticDroppedPackets=>impairment.Dropped;
        internal void SetDiagnosticRaceInputOutage(bool enabled,bool includeReliable)=>impairment.SetRaceInputOutage(enabled,includeReliable);
        Idas3QuickMatch quickMatch;
        string matchmakingTestScope = "";
        readonly Idas3PlayerInfo[] players = { new Idas3PlayerInfo(), new Idas3PlayerInfo() };
        readonly List<Idas3Room> emptyRooms = new List<Idas3Room>();
        readonly Idas3LobbyChat lobbyChat=new Idas3LobbyChat();
        static readonly UTF8Encoding ChatEncoding=new UTF8Encoding(false,true);
        public const int LobbyChatMaxCharacters=Idas3LobbyChat.MaxCharacters;
        public IReadOnlyList<Idas3LobbyChatMessage> LobbyChatMessages=>lobbyChat.Messages;
        public event Action LobbyChatChanged;
        public bool CanChat=>HandshakeComplete&&InLobby&&transport.Connected&&state=="Lobby"&&!nativeRace&&!HasCourseDraw&&!Busy;
        ulong localNonce, remoteNonce, raceId;
        ulong returnRaceId;
        uint returnRevision;
        readonly HashSet<ulong> retiredRaceIds = new HashSet<ulong>();
        uint revision,localPlayerSerial,remotePlayerSerial,localSelectionSerial,acknowledgedLocalPlayerSerial;
        Idas3RaceChoice selectedChoice;
        int remoteCar = 8;
        readonly List<Idas3OnlineCar> garage=new List<Idas3OnlineCar>();
        public IReadOnlyList<Idas3OnlineCar> Garage=>garage;
        public Idas3OnlineCar LocalSavedCar {get;private set;}
        public Idas3OnlineCar RemoteSavedCar {get;private set;}
        public void RefreshGarage(){
            if(nativeRace||HasCourseDraw||Busy)return;
            garage.Clear();
            Idas3OnlineCar ReadCar(int id){
                var item=new Idas3OnlineCar{Selection=id};
                int found=Idas3MultiplayerNative.Idas3MultiplayerReadCar(id,item.Words,307);
                if(found<0)throw new InvalidOperationException(Idas3Native.Error());
                if(found==0)return null;
                item.Saved=found==1;item.Automatic=item.Words[17]==0;
                if(LocalSavedCar!=null&&item.SaveSlot==LocalSavedCar.SaveSlot&&item.Car==LocalSavedCar.Car){
                    item.Automatic=LocalSavedCar.Automatic;
                    if(!item.Saved&&!LocalSavedCar.Saved)item.Words[16]=LocalSavedCar.Words[16];
                }
                return item;
            }
            for(int slot=0;slot<5;++slot){
                var primary=ReadCar(slot);if(primary==null)continue;
                garage.Add(primary);
                // A slot may contain other driven cars as well as the car on
                // its file-screen card. Never substitute the legacy directory.
                for(int car=0;car<35;++car){
                    if(car==primary.Car)continue;
                    var item=ReadCar(40+slot*35+car);if(item!=null)garage.Add(item);
                }
            }
            for(int car=0;car<35;++car){
                var item=ReadCar(5+car);if(item==null)continue;
                // Distinct saved builds stay selectable, even for the same
                // model. Only redundant stock fallback entries are hidden.
                if(!item.Saved&&garage.Exists(c=>c.Car==item.Car))continue;
                garage.Add(item);
            }
            int preferred=LocalSavedCar?.Selection??Idas3MultiplayerNative.Idas3MultiplayerCurrentCar();
            // Starting a race makes this car the slot's primary entry. Its
            // selector can therefore change from 40+slot*35+car to slot. Keep
            // the same file/car before considering a same-model fallback.
            var chosen=LocalSavedCar==null?null:garage.Find(c=>c.SaveSlot==LocalSavedCar.SaveSlot&&c.Car==LocalSavedCar.Car);
            chosen=chosen??garage.Find(c=>c.Selection==preferred)??garage.Find(c=>c.Saved&&c.Car==LocalCar)??garage.Find(c=>c.Saved)??garage.Find(c=>c.Car==LocalCar);
            if(LocalSavedCar==null&&chosen!=null&&chosen.SaveSlot<0)
                chosen=garage.Find(c=>c.SaveSlot>=0&&c.Car==LocalCar)??garage.Find(c=>c.SaveSlot>=0)??chosen;
            if(chosen!=null)SelectSavedCar(chosen);
        }
        public void SetAutomatic(bool automatic){
            if(nativeRace||HasCourseDraw||Busy||LocalSavedCar==null||LocalSavedCar.Automatic==automatic)return;
            LocalSavedCar.Automatic=automatic;localReady=remoteReady=false;++localPlayerSerial;localSelectionSerial=localPlayerSerial;
            if(!HandshakeComplete)return;
            if(IsHost){++revision;SendLobby();}else SendPlayer();
        }
        public void CycleCar(int direction){
            if(garage.Count==0)RefreshGarage();
            if(garage.Count==0)return;
            int index=garage.FindIndex(c=>c.Selection==LocalSavedCar?.Selection);
            SelectSavedCar(garage[(Math.Max(0,index)+direction+garage.Count)%garage.Count]);
        }
        public void SelectSavedCar(Idas3OnlineCar car){
            if(nativeRace||HasCourseDraw||Busy||car==null||!garage.Contains(car))return;
            if(LocalSavedCar!=null&&LocalSavedCar.Same(car,true))return;
            LocalSavedCar=car;LocalCar=car.Car;localReady=remoteReady=false;++localPlayerSerial;localSelectionSerial=localPlayerSerial;
            if(!HandshakeComplete)return;
            if(IsHost){++revision;SendLobby();}else SendPlayer();
        }
        readonly Idas3MultiplayerRecords records;
        Idas3BattleRecord remoteRecord=Idas3BattleRecord.Fresh;
        bool recordCommitted;
        Idas3BattleRecordSettlement settlement;
        string lastRecordSaveFailure;
        double resultPresentationRetryAt;
        bool ResultSettled => recordCommitted || settlement != null;
        public bool ResultSavePending => nativeRace && settlement != null && !recordCommitted;
        public string ResultRecoveryMessage => settlement!=null&&settlement.Complete?
            "Your rewards are saved. Retry the result screen or exit the game.":settlement!=null&&settlement.DurableIntent?
            "Your result is saved for recovery. Retry saving, or exit and recover it next launch.":
            "The result has not been saved. Check free space and folder access, then retry. Exiting now may lose this result.";
        public void RetryResultSave()
        {
            if(!ResultSavePending)return;
            settlement.TrySave(Now,true);resultPresentationRetryAt=0;CompleteResultRecord();
        }
        public bool LocalContinueRequested { get; private set; }
        public bool RemoteContinueRequested { get; private set; }
        public bool ResultPeerLeft { get; private set; }
        public int TuningPointsEarned { get; private set; }
        public int BattlePointsEarned { get; private set; }
        public event Action ReturnedToMode;
        public Idas3BattleRecord LocalRecord => records.Read(LocalCar);
        public Idas3BattleRecord ReadCarBattleRecord(int car) => records.Read(car);
        public Idas3BattleRecord RemoteRecord => remoteRecord;
        public Idas3BattleRecord RaceLocalRecord { get; private set; }
        public Idas3BattleRecord RaceRemoteRecord { get; private set; }
        public ulong CurrentRaceId => raceId;
        public int RemoteCar => remoteCar;
        string remoteName = "Other driver", compatibility;
        bool localReady, remoteReady, nativeRace, remoteLoaded, releaseAck, disposing, leaving, helloSent, finishSent, resultSent, polling;
        bool localPresentationReady, loadedSent;
        bool remoteFinished, remoteTimeUp;
        ulong remoteFinishTicks;
        double lastHeard, lastPing, lastPose, releaseAt, operationAt, peerOffset, bestRtt = double.MaxValue;
        double lastPingStamp, previousPoseAt, newestPoseAt;
        Idas3CarSnapshot previousPose;
        readonly Idas3CarSnapshot[] poseBuffer = new Idas3CarSnapshot[8];
        readonly double[] poseTimes = new double[8];
        int poseCount;
        readonly Dictionary<double, byte> pendingPings = new Dictionary<double, byte>();
        string status = "Press Host to open a two-driver room.";
        string state = "Offline";
        Exception terminalFailure;
        public bool Available => transport != null && transport.Available;
        internal bool SupportsMatchmaking => transport is IIdas3MatchmakingTransport;
        public bool InLobby => transport != null && !string.IsNullOrEmpty(transport.RoomCode);
        public bool IsHost => transport != null && transport.IsHost;
        public bool IsRacing => nativeRace;
        public bool IsQuickMatching => transport is IIdas3QueuedMatchmakingTransport queued && queued.IsMatching || quickMatch != null && quickMatch.IsActive;
        // EOS leaves its queue as soon as it assigns a peer. The player can
        // still cancel that assignment until the game announces the opponent.
        internal bool QuickMatchPending {get;private set;}
        bool matchAnnounced;
        public bool ChallengerPending { get; private set; }
        public event Action ChallengerFound;
        public void CompleteChallengerPresentation(){ChallengerPending=false;}
        public bool Busy => IsQuickMatching || state == "Connecting" || state == "Loading" || state == "Returning" || state == "Leaving" || (transport is IIdas3MatchmakingTransport matchmaking && matchmaking.IsBusy);
        public bool LocalReady => localReady;
        public bool CanReady => HandshakeComplete&&matchAnnounced&&!ChallengerPending&&!nativeRace&&!HasCourseDraw&&!Busy&&
            (IsHost||acknowledgedLocalPlayerSerial>=localSelectionSerial);
        public bool CanStart => IsHost && HandshakeComplete && localReady && remoteReady && !nativeRace && !HasCourseDraw && state=="Lobby" && bestRtt < 2;
        public bool HandshakeComplete { get; private set; }
        public bool RaceReleased { get; private set; }
        public string StateName => state;
        public string StatusText => IsQuickMatching ? transport is IIdas3QueuedMatchmakingTransport ? transport.Status : quickMatch.Status : state=="Returning" || state=="Leaving" || !string.IsNullOrEmpty(ErrorText) ? status : Busy && transport != null ? transport.Status : status;
        public string ErrorText { get; private set; } = "";
        public string RoomCode => transport?.RoomCode ?? "";
        public string TransportName => transport?.Kind ?? "Online";
        public bool HasOnlinePlayerDetails => transport is Idas3EosTransport;
        internal Idas3EosTransport OnlineTransport => transport as Idas3EosTransport;
        internal uint LiveDriverLevel(int car) => records.Read(car).level;
        public string OnlineUsername => Idas3OnlineUsername.Saved;
        public bool RequiresOnlineUsername => (transport is Idas3EosTransport || transport == null && TransportIndex == 0) &&
            !Idas3EosOnlineConfig.DiagnosticRun && OnlineUsername.Length == 0;
        public bool CanChangeOnlineUsername => HasOnlinePlayerDetails && !InLobby && !Busy && !nativeRace && !DisconnectedFinish;
        public bool SaveOnlineUsername(string input, out string error)
        {
            error = "Leave the room or queue before changing your online username.";
            // Initial service sign-in may still be running while the first-use
            // prompt is open. It reads this preference when authentication ends.
            if (!HasOnlinePlayerDetails || InLobby || IsQuickMatching || nativeRace || DisconnectedFinish ||
                Busy && !RequiresOnlineUsername) return false;
            if (!Idas3OnlineUsername.TrySave(input, out error)) return false;
            ((Idas3EosTransport)transport).RefreshPlayerName(); ClearError(); return true;
        }
        bool RequireOnlineUsername()
        {
            if (!RequiresOnlineUsername) return true;
            ErrorText = Idas3OnlineUsername.Empty; return false;
        }
        public string OnlinePlayerId => HasOnlinePlayerDetails ? transport.LocalId : "";
        // One admitted opponent, retained only for this game session so a
        // disconnect does not remove the ID needed for a moderation report.
        public string RecentOpponentPlayerId { get; private set; } = "";
        public string RecentOpponentPlayerName { get; private set; } = "";
        public string StatsResetNotice { get; private set; } = "";
        public bool HasCurrentOpponentPlayerId => HasOnlinePlayerDetails && HandshakeComplete &&
            transport.Connected && RecentOpponentPlayerId.Length != 0 && transport.RemoteId == RecentOpponentPlayerId;
        public bool ActivityRequested {get;set;}
        bool publishActivity;
        internal bool PublishActivity {set {publishActivity=value;if(transport is IIdas3OnlineActivityTransport activity)activity.PublishActivity=value&&string.IsNullOrEmpty(matchmakingTestScope);}}
        public Idas3OnlineActivity Activity=>transport is IIdas3OnlineActivityTransport activity?activity.Activity:default;
        public string LobbyName=>Idas3LobbyNames.ForHost(IsHost?transport?.LocalName:remoteName);
        public string ResultText { get; private set; } = "";
        public bool DisconnectedFinish { get; private set; }
        public string InterruptedRaceTitle { get; private set; } = "";
        public event Action RaceDisconnected;
        public bool CanReturnToLobby => nativeRace && recordCommitted && !DisconnectedFinish && state=="Results" && HandshakeComplete && transport!=null && transport.Connected;
        public event Action ReturnedToLobby;
        public string CountdownText => nativeRace && !RaceReleased && !DisconnectedFinish && state!="Returning" ? "SYNCHRONIZING START" : "";
        public int PingMilliseconds { get; private set; } = -1;
        readonly Queue<double> recentRtt=new Queue<double>();
        public double RecentRttMilliseconds { get; private set; }
        public double JitterMilliseconds { get; private set; }
        public string ConnectionQuality => recentRtt.Count<3?"Measuring connection":RecentRttMilliseconds>180||JitterMilliseconds>40?"High latency — contact corrections may be noticeable":RecentRttMilliseconds>100?"Moderate latency":"Low latency";

        public Idas3RaceChoice LocalChoice { get; private set; } = new Idas3RaceChoice(3,false,false,true);
        public Idas3RaceChoice RemoteChoice { get; private set; } = new Idas3RaceChoice(3,false,false,true);
        public int CourseWinnerSlot { get; private set; } = -1;
        internal bool IsRematch=>retiredRaceIds.Count!=0;
        public bool HasCourseDraw => CourseWinnerSlot>=0;
        public Idas3RaceChoice SelectedChoice => HasCourseDraw?selectedChoice:LocalChoice;
        public string CourseDrawText => HasCourseDraw?"RANDOM SELECTION: "+(CourseWinnerSlot==(IsHost?0:1)?Clean(transport?.LocalName):remoteName)+"'S PICK":"Each driver's course pick has a 50% chance.";
        public int Course => SelectedChoice.Course;
        public int LocalCar { get; private set; }
        public int TransportIndex { get; private set; }
        public bool Reverse => SelectedChoice.Reverse;
        public bool Wet => SelectedChoice.Wet;
        public bool Night => SelectedChoice.Night;
        public bool MidnightModeEnabled { get; private set; }
        public bool CanSetMidnightMode => IsHost && peerSupportsMidnight && HandshakeComplete && state=="Lobby" && !nativeRace && !HasCourseDraw && !Busy;
        public bool RaceMidnightMode => HasCourseDraw && selectedChoice.Night && MidnightModeEnabled;
        public void SetMidnightMode(bool enabled) {
            if(!CanSetMidnightMode || MidnightModeEnabled==enabled)return;
            MidnightModeEnabled=enabled;localReady=remoteReady=false;++revision;
            SendLobby();
        }
        public bool BoostEnabled { get; private set; } = true;
        public bool CollisionsEnabled { get; private set; } = true;
        public void SetCollisions(bool enabled) {
            if(!IsHost||nativeRace||HasCourseDraw||Busy||CollisionsEnabled==enabled)return;
            CollisionsEnabled=enabled;localReady=remoteReady=false;++revision;
            if(HandshakeComplete)SendLobby();
        }
        public void SetBoost(bool enabled) {
            if(!IsHost||nativeRace||HasCourseDraw||Busy||BoostEnabled==enabled)return;
            BoostEnabled=enabled;localReady=remoteReady=false;++revision;
            if(HandshakeComplete)SendLobby();
        }
        public long RemoteSnapshotsReceived { get; private set; }
        public long SnapshotsSent { get; private set; }
        public Idas3CarSnapshot LocalSnapshot { get; private set; }
        public Idas3CarSnapshot RemoteSnapshot { get; private set; }
        public IReadOnlyList<Idas3Room> Rooms => transport?.Rooms ?? emptyRooms;
        public bool EnnaAvailable=>CourseAvailable(11);
        internal bool CourseAvailable(int id)=>Idas3CourseCatalog.Available(id)&&(!HandshakeComplete||(commonCourses&(1<<id))!=0);
        public int NextAvailableCourse(int course,int step)=>Idas3CourseCatalog.NextAvailable(course,step,CourseAvailable);
        public int AvailableCourseCount { get {int count=0;for(int i=0;i<Idas3CourseCatalog.Count;++i)if(CourseAvailable(i))++count;return count;} }
        public IReadOnlyList<Idas3PlayerInfo> Players { get { UpdatePlayers(); return players; } }
        public static readonly string[] CarNames = {
            "AE86 TRUENO","AE86 LEVIN","AE85 LEVIN","SW20 MR2","ZZW30 MR-S","SXE10 ALTEZZA","ST205 CELICA",
            "BNR32 SKYLINE","BNR34 SKYLINE","S13 SILVIA","S14 SILVIA Q's","S14 SILVIA K's","S15 SILVIA",
            "RPS13 180SX","RPS13 SILEIGHTY","EK9 CIVIC","EG6 CIVIC","DC2 INTEGRA","AP1 S2000",
            "CE9A LANCER","CN9A LANCER","CT9A LANCER","FD3S RX-7 Spirit R","FD3S RX-7 Type R","FC3S RX-7",
            "NA6CE ROADSTER","NB8C ROADSTER","GC8 IMPREZA","GDB IMPREZA","GC8 IMPREZA Type R",
            "EA11R CAPPUCCINO","ER34 SKYLINE","CP9A LANCER V","CP9A LANCER VI","SE3P RX-8"
        };
        static double Now => Time.realtimeSinceStartupAsDouble;
        static ulong Nonce() { var b = new byte[8]; using (var r = RandomNumberGenerator.Create()) r.GetBytes(b); return BitConverter.ToUInt64(b,0) | 1UL; }
        // One unbiased bit per accepted start. Do not use Nonce(), whose low
        // bit is deliberately forced to 1, or redraw independently on peers.
        static int ChooseCourseSlot() { var b=new byte[1];using(var r=RandomNumberGenerator.Create())r.GetBytes(b);return b[0]&1; }
        public Idas3MultiplayerSession(int selectedCar=0,string saveRoot=null)
            : this(new Idas3MultiplayerRecords(saveRoot??Path.Combine(PlayerStorage.persistentDataPath,"userdata-unity-scene")),selectedCar) { }
        internal Idas3MultiplayerSession(Idas3MultiplayerRecords recordStore,int selectedCar) {
            impairment=new Idas3NetworkImpairment(()=>Now);
            LocalCar=Mathf.Clamp(selectedCar,0,34);
            records=recordStore??throw new ArgumentNullException(nameof(recordStore));
        }
        public void OpenMenu()
        {
            if(DisconnectedFinish)return;
            RefreshGarage();InitializeOnlinePresence();
        }
        public void InitializeOnlinePresence()
        {
            if(DisconnectedFinish)return;
            if (transport == null) SetTransport(TransportIndex == 0 ? (IIdas3Transport)new Idas3EosTransport() : new Idas3TcpTransport());
            if (transport is IIdas3MatchmakingTransport matchmaking) matchmaking.BuildCompatibility=Idas3BuildCompatibility.ForMatchmaking(Compatibility())+matchmakingTestScope;
            if (!Available) { ClearError(); transport.Initialize(); }
        }
        void SetTransport(IIdas3Transport next)
        {
            if (transport != null) { LeaveRoom(); transport.Message -= Receive; transport.PeerChanged -= PeerChanged; transport.Error -= Fail; transport.Dispose(); }
            if (next is Idas3EosTransport online) online.ApplyStatsResets = ApplyAdministrativeStatsResets;
            impairment.Clear();transport = next; PublishActivity=publishActivity; transport.Message += Receive; transport.PeerChanged += PeerChanged; transport.Error += Fail;
            state = "Offline"; localNonce = Nonce();
        }
        bool ApplyAdministrativeStatsResets(string playerId, string[] levelIds, string[] fullIds)
        {
            const string notice = "An administrator reset your online battle stats. You can earn them again by racing.";
            bool changed = records.ApplyAdministrativeResets(playerId, levelIds, fullIds, () => {
                if(settlement!=null&&!settlement.TrySave(Now,true))
                    throw new IOException("The earned race result must be saved before resetting its history.",settlement.Failure);
                // A frozen race must never commit its old record after reset.
                // The neutral finish awards no result; already-settled tuning
                // points stay with the car, independently of online history.
                if (nativeRace && !ResultSettled) DisconnectRace(notice,"RACE ENDED");
                else if (InLobby || nativeRace || IsQuickMatching) LeaveRoom();
            });
            if (changed) {
                settlement=null;lastRecordSaveFailure=null;
                if(ErrorText=="Battle record could not be saved.")ErrorText="";
                StatsResetNotice = notice; localReady = remoteReady = false;
            }
            return changed;
        }
        public bool CanSelectTransport(int index)
        {
            if (nativeRace || DisconnectedFinish || InLobby || IsQuickMatching || index < 0 || index > 1) return false;
            // A local room must not depend on completing Internet sign-in.
            // SetTransport retires the old provider and detaches its callbacks.
            // Room creation/join, matchmaking and race transitions remain locked.
            return !Busy || index == 1 && TransportIndex == 0 && transport is Idas3EosTransport && !Available && state == "Offline";
        }
        public void SelectTransport(int index)
        {
            if (!CanSelectTransport(index)) return;
            if (TransportIndex == index && Available) return;
            TransportIndex = index;
            SetTransport(index == 0 ? (IIdas3Transport)new Idas3EosTransport() : new Idas3TcpTransport()); OpenMenu();
        }
        public void ConfigureLocalTest(int port, string name)
        {
            TransportIndex = 1;
            SetTransport(Array.IndexOf(Environment.GetCommandLineArgs(),"-idas3-multiplayer-challenger-check")>=0?
                (IIdas3Transport)new Idas3ChallengerTestTransport(port,name):new Idas3TcpTransport(port,true,name)); OpenMenu();
        }
        public bool SupportsPrivateRooms => transport is IIdas3PrivateRoomTransport;
        public bool PrivateRoom => transport is IIdas3PrivateRoomTransport privacy && privacy.PrivateRoom;
        public void HostRoom(bool privateRoom = false)
        {
            OpenMenu(); if (!RequireOnlineUsername() || nativeRace || DisconnectedFinish || !Available || Busy || InLobby) return;
            if (privateRoom && !SupportsPrivateRooms) return;
            ResetPeer(); localNonce = Nonce(); ClearError(); state = "Connecting"; operationAt=Now;
            if(privateRoom) ((IIdas3PrivateRoomTransport)transport).HostPrivate(Idas3LobbyNames.ForHost(transport.LocalName));
            else transport.Host(Idas3LobbyNames.ForHost(transport.LocalName));
            if (IsHost) { state="Lobby"; status="Share the room code. Both drivers must select Ready before the host starts."; }
        }
        public void JoinRoom(string code)
        {
            OpenMenu(); if (!RequireOnlineUsername() || nativeRace || DisconnectedFinish || !Available || Busy || InLobby) return;
            ResetPeer(); localNonce=Nonce(); ClearError(); state="Connecting"; operationAt=Now; transport.Join(code);
        }
        private bool roomBrowserVisible;
        private double nextRoomRefresh;
        internal void PollRoomBrowser(bool visible,double now)
        {
            if(!visible){roomBrowserVisible=false;return;}
            if(!roomBrowserVisible){roomBrowserVisible=true;nextRoomRefresh=0;}
            // Wait for sign-in/other operations instead of losing the initial
            // request. Background discovery must not dismiss a connection error.
            if(TransportIndex!=0||!Available||Busy||InLobby||nativeRace||DisconnectedFinish||now<nextRoomRefresh)return;
            nextRoomRefresh=now+15;
            transport.Browse();
        }
        public void RefreshRooms() {
            OpenMenu();
            if (!nativeRace && !DisconnectedFinish && Available && !InLobby && !Busy) {
                ClearError();nextRoomRefresh=Time.realtimeSinceStartupAsDouble+15;transport.Browse();
            }
        }
        public void QuickMatch()=>QuickMatch(false);
        internal bool OnlineQueueOffline => TransportIndex==0 &&
            (Application.internetReachability==NetworkReachability.NotReachable ||
             Available && transport is IIdas3MatchmakingServiceState service && !service.ServiceConnected);
        internal void QuickMatch(bool useDrivingCar)
        {
            if(OnlineQueueOffline){ErrorText=status="The network connection is unavailable.";return;}
            OpenMenu();if(!RequireOnlineUsername()||nativeRace||DisconnectedFinish||!Available||Busy||InLobby||!(transport is IIdas3MatchmakingTransport matchmaking))return;
            if(useDrivingCar){
                int selection=Idas3MultiplayerNative.Idas3MultiplayerCurrentCar();
                var car=garage.Find(item=>item.Selection==selection);
                if(car!=null){SelectSavedCar(car);SetAutomatic(car.Words[17]==0);}
            }
            ResetPeer();localNonce=Nonce();ClearError();state="Matching";ResultText="";QuickMatchPending=true;
            if(transport is IIdas3QueuedMatchmakingTransport queued){quickMatch=null;queued.StartMatchmaking();return;}
            quickMatch=new Idas3QuickMatch(matchmaking,()=>Now,()=>UnityEngine.Random.value,Idas3LobbyNames.ForHost(transport.LocalName));
            quickMatch.Failed+=Fail;
            quickMatch.Matched+=()=>{state="Lobby";status="Opponent found.";};
            quickMatch.Start();
        }
        public void CancelQuickMatch()
        {
            if(!QuickMatchPending)return;LeaveRoom();status="Quick Match cancelled.";
        }
        void CancelMatchmaking()
        {
            quickMatch?.Cancel();
            if(transport is IIdas3QueuedMatchmakingTransport queued&&queued.IsMatching)queued.CancelMatchmaking();
        }
        internal void ConfigureOnlineSmokeScope()
        {
            var args=Environment.GetCommandLineArgs();
            if(InLobby||Busy||Array.IndexOf(args,"-idas3-multiplayer-online-check")<0&&Array.IndexOf(args,"-idas3-multiplayer-unity-check")<0)
                throw new InvalidOperationException("Online test scope requires an idle diagnostic session.");
            // An isolated build key prevents automated tests from joining or
            // advertising to any real player's compatible room search.
            matchmakingTestScope="-online-smoke-"+Guid.NewGuid().ToString("N");
        }
        internal void ConfigureP2pSmokeScope(string scope)
        {
            var args=Environment.GetCommandLineArgs();
            if(nativeRace||DisconnectedFinish||InLobby||Busy||Array.IndexOf(args,"-idas3-multiplayer-p2p-check")<0&&Array.IndexOf(args,"-idas3-multiplayer-relay-check")<0)
                throw new InvalidOperationException("Online P2P test scope requires an idle diagnostic session.");
            if(scope==null||scope.Length<6||scope.Length>64)
                throw new ArgumentException("Online P2P test scope must contain 6–64 ASCII letters, digits, hyphens or underscores.",nameof(scope));
            foreach(char c in scope)if(!(c>='A'&&c<='Z'||c>='a'&&c<='z'||c>='0'&&c<='9'||c=='-'||c=='_'))
                throw new ArgumentException("Online P2P test scope must contain 6–64 ASCII letters, digits, hyphens or underscores.",nameof(scope));
            // Both isolated players need the same discovery key. Finish any
            // idle cleanup before the next OpenMenu initializes that identity.
            LeaveRoom();matchmakingTestScope="-p2p-smoke-"+scope;PublishActivity=false;
        }
        public void ClearError() { if(!ResultSavePending)ErrorText=""; }
        public bool SendLobbyChat(string text)
        {
            if(!CanChat||!lobbyChat.TryLocal(Clean(transport.LocalName),text,Now,out string clean))return false;
            byte[] content=ChatEncoding.GetBytes(clean);
            Send(Packet.LobbyChat,w=>{w.Write(returnRaceId);w.Write(lobbyChat.LocalSequence);w.Write((ushort)content.Length);w.Write(content);});
            if(!CanChat)return false;
            LobbyChatChanged?.Invoke();return true;
        }
        public void SetReady(bool value)
        {
            if (!CanReady || localReady==value) return;
            localReady=value;++localPlayerSerial;
            if (IsHost) SendLobby(); else SendPlayer();
        }
        internal string OpponentName=>remoteName;
        internal Idas3OnlineCar StockCar(int id){
            // The saved garage hides duplicate stock models. Read the stock selector explicitly.
            var car=garage.Find(c=>c.Selection==5+id);
            if(car==null){
                car=new Idas3OnlineCar{Selection=5+id};
                int found=Idas3MultiplayerNative.Idas3MultiplayerReadCar(car.Selection,car.Words,307);
                if(found<=0)throw new InvalidOperationException("Could not select the car.");
                car.Automatic=car.Words[17]==0;car.Saved=found==1;garage.Add(car);
            }
            return car;
        }
        internal void SelectStockCar(Idas3OnlineCar car,int paint){
            if(!car.Saved&&car.Words[16]!=(uint)paint){
                var chosen=new Idas3OnlineCar{Selection=car.Selection,Automatic=car.Automatic,Words=(uint[])car.Words.Clone()};
                chosen.Words[16]=(uint)paint;
                garage[garage.IndexOf(car)]=chosen;car=chosen;
            }
            SelectSavedCar(car);
        }
        public void SetCar(int car)
        {
            if(nativeRace||HasCourseDraw||Busy||car<0||car>=CarNames.Length)return;
            if(garage.Count==0)RefreshGarage();
            var chosen=garage.Find(c=>c.Car==car&&c.Saved)??garage.Find(c=>c.Car==car);
            if(chosen!=null)SelectSavedCar(chosen);
        }
        public void SetRaceOptions(int course, bool reverse, bool wet, bool night)
        {
            if (nativeRace || HasCourseDraw || Busy || course < 0 || course >= Idas3CourseCatalog.Count) return;
            if(!CourseAvailable(course))return;
            var choice=new Idas3RaceChoice(course,reverse,wet,night);
            if(LocalChoice.Equals(choice))return;
            LocalChoice=choice;localReady=remoteReady=false;++localPlayerSerial;localSelectionSerial=localPlayerSerial;
            if(IsHost){++revision;if(HandshakeComplete)SendLobby();}
            else if(HandshakeComplete)SendPlayer();
        }
        void SendPlayer() { Send(Packet.Player,w=>{w.Write(revision);w.Write(localPlayerSerial);w.Write(LocalCar);WriteChoice(w,LocalChoice);w.Write(localReady);WriteRecord(w,LocalRecord);LocalSavedCar.Write(w);}); }
        void SendLobby()
        {
            Send(Packet.Lobby,w=>{w.Write(revision);w.Write(remotePlayerSerial);WriteChoice(w,LocalChoice);WriteChoice(w,RemoteChoice);w.Write(LocalCar);w.Write(remoteCar);w.Write(localReady);w.Write(remoteReady);WriteRecord(w,LocalRecord);LocalSavedCar.Write(w);w.Write(BoostEnabled);w.Write(CollisionsEnabled);if(peerSupportsMidnight)w.Write(MidnightModeEnabled);});
        }
        static void WriteRecord(BinaryWriter writer,Idas3BattleRecord record) {
            writer.Write(record.battles);writer.Write(record.wins);writer.Write(record.level);writer.Write(record.streak);
        }
        static Idas3BattleRecord ReadRecord(BinaryReader reader) {
            var record=new Idas3BattleRecord{battles=reader.ReadUInt32(),wins=reader.ReadUInt32(),level=reader.ReadUInt32(),streak=reader.ReadUInt32()};
            Require(record.Valid,"Invalid driver battle record.");return record;
        }
        static void WriteChoice(BinaryWriter w,Idas3RaceChoice choice) {w.Write(choice.Course);w.Write(choice.Reverse);w.Write(choice.Wet);w.Write(choice.Night);}
        bool ReadMidnightRule(BinaryReader reader)
        {
            long remaining=reader.BaseStream.Length-reader.BaseStream.Position;
            Require(remaining==(peerSupportsMidnight?1:0),"Unexpected Midnight Mode data for this peer.");
            if(!peerSupportsMidnight)return false;
            byte value=reader.ReadByte();
            Require(value<=1,"Invalid Midnight Mode setting.");
            return value==1;
        }
        Idas3RaceChoice ReadChoice(BinaryReader r,bool negotiated=true)
        {
            int course=r.ReadInt32(); bool reverse=r.ReadBoolean(),wet=r.ReadBoolean(),night=r.ReadBoolean();
            Require(course>=0 && course<Idas3CourseCatalog.Count && (!Idas3CourseCatalog.RequiresNight(course) || night) && (course!=8 || wet&&night),"Invalid course options.");
            if(negotiated&&HandshakeComplete)Require((commonCourses&(1<<course))!=0,"This course is not installed for both drivers.");
            return new Idas3RaceChoice(course,reverse,wet,night);
        }
        void PeerChanged()
        {
            if (leaving || disposing || DisconnectedFinish || state=="Leaving") return;
            if (transport.Connected) {
                if (!helloSent) { ResetPeer(); helloSent=true; lastHeard=Now; operationAt=Now; state="Connecting";
                    sentCourseMask=Idas3RankedMaps.AvailableMask;
                    Send(Packet.Hello,w=>{w.Write(Compatibility());w.Write(IsHost);w.Write(Clean(transport.LocalName));w.Write(LocalCar);w.Write(localPlayerSerial);WriteChoice(w,LocalChoice);WriteRecord(w,LocalRecord);LocalSavedCar.Write(w);w.Write(sentCourseMask);w.Write(MidnightCapability);}); }
            } else if (HandshakeComplete || nativeRace || helloSent) {
                if(state=="Returning"&&recordCommitted){ReturnToMode();return;}
                if(nativeRace){DisconnectRace("Connection to the other driver was lost.");return;}
                StopRace(); ResetPeer(); state=InLobby ? "Lobby" : "Offline";
                status="The other driver left. Race ended; single-player progress was preserved.";
            } else if (IsHost) { state="Lobby";status="Room open. Share the room code with the second driver."; }
        }
        string Compatibility()
        {
            if (compatibility!=null) return compatibility;
            string path=Path.Combine(Application.dataPath,"Plugins/x86_64/Idas3Unity.dll");
            string complete;
            using(var hash=SHA256.Create()) {
                using(var file=File.OpenRead(path)) complete="idas3-mp9-"+Convert.ToBase64String(hash.ComputeHash(file));
                using(var file=File.OpenRead(typeof(Idas3MultiplayerSession).Assembly.Location)) complete+="-"+Convert.ToBase64String(hash.ComputeHash(file));
            }
            complete+=ExperimentalAuthority?"-authority1":"-pose1";
            return compatibility=complete;
        }
        internal static string GunsaiFingerprint(string folder)=>IdZeroFingerprint(folder,"course.id","gunsai_path.bin","gunsai_path_l.bin","gunsai_path_r.bin","gunsai.rcl","gunsai-reverse.rcl","race.bin");
        internal static string OdawaraFingerprint(string folder)=>IdZeroFingerprint(folder,"course.id","odawara_path.bin","odawara_path_l.bin","odawara_path_r.bin","odawara_reverse_path.bin","odawara_reverse_path_l.bin","odawara_reverse_path_r.bin","odawara.rcl","odawara-reverse.rcl","race.bin");
        static string IdZeroFingerprint(string folder,params string[] names){
            if(!File.Exists(Path.Combine(folder,"menu.idastex")))return "absent";
            using(var hash=SHA256.Create())using(var combined=new MemoryStream()){
                foreach(var name in names){
                    using(var file=File.OpenRead(Path.Combine(folder,name))){var part=hash.ComputeHash(file);combined.Write(part,0,part.Length);}
                }
                return Convert.ToBase64String(hash.ComputeHash(combined.ToArray()));
            }
        }
        internal static string EnnaFingerprint(string folder)=>SpecialStageFingerprint(folder,"enna",false);
        internal static string SpecialStageFingerprint(string folder,string slug,bool scaledTimers,bool stage8=false)
        {
            if(!File.Exists(Path.Combine(folder,"menu.idastex")))return "absent";
            // Hash only simulation inputs, once per handshake. Two peers must
            // not run different paths/collision meshes under identical code.
            using(var hash=SHA256.Create())using(var combined=new MemoryStream()){
                var names=new List<string>{"course.id",slug+"_path.bin",slug+"_path_l.bin",slug+"_path_r.bin"};
                names.AddRange(stage8?new[]{"race.bin",slug+".rcl"}:new[]{"race-markers.bin","collision-0.rcl","collision-1.rcl"});
                if(scaledTimers)names.Add("timer-scale.bin");
                foreach(string name in names){
                    using(var file=File.OpenRead(Path.Combine(folder,name))){var part=hash.ComputeHash(file);combined.Write(part,0,part.Length);}
                }
                return Convert.ToBase64String(hash.ComputeHash(combined.ToArray()));
            }
        }
        static string Clean(string name)
        {
            var s=new StringBuilder();foreach(char c in name??"Driver") if(!char.IsControl(c)&&c!='<'&&c!='>') { s.Append(c);if(s.Length>=32)break; }
            return s.Length==0?"Driver":s.ToString();
        }
        void Send(Packet type, Action<BinaryWriter> payload=null, bool reliable=true)
        {
            if (DisconnectedFinish || transport==null || !transport.Connected) return;
            using(var m=new MemoryStream(256)) using(var w=new BinaryWriter(m,Encoding.UTF8,true)) {
                w.Write(Magic);w.Write(Protocol);w.Write((byte)type);w.Write(localNonce);w.Write(type==Packet.Hello?0UL:remoteNonce);
                payload?.Invoke(w);impairment.Send(transport,m.ToArray(),reliable,type==Packet.AuthorityInputs);
            }
        }
        static void Require(bool condition,string message) { if(!condition)throw new InvalidDataException(message); }
        // Fetching the native error allocates an 8 KiB buffer. Do it only on failure.
        static void RequireNative(bool condition) { if(!condition)throw new InvalidDataException(Idas3Native.Error()); }
        void Receive(byte[] bytes)
        {
            if(leaving||disposing||DisconnectedFinish||state=="Leaving")return;
            try {
                Require(bytes!=null && bytes.Length>=23 && bytes.Length<=4096,"Invalid packet size.");
                using(var m=new MemoryStream(bytes,false)) using(var r=new BinaryReader(m,Encoding.UTF8)) {
                    Require(r.ReadUInt32()==Magic && r.ReadUInt16()==Protocol,"The other game uses a different multiplayer protocol.");
                    Packet type=(Packet)r.ReadByte();ulong sender=r.ReadUInt64(),recipient=r.ReadUInt64();
                    if(type==Packet.Hello&&(!helloSent||!transport.Connected))return;
                    if(type!=Packet.Hello && (sender!=remoteNonce || recipient!=localNonce || !HandshakeComplete)) return;
                    lastHeard=Now;
                    if(IsRacePacket(type)){
                        Require(m.Length-m.Position>=8,"Missing race identity.");
                        ulong packetRace=r.ReadUInt64();m.Position-=8;
                        if(retiredRaceIds.Contains(packetRace)||state=="Returning")return;
                    }
                    switch(type) {
                    case Packet.Hello:
                        Require(sender!=0 && recipient==0,"Invalid handshake.");
                        string build=r.ReadString();bool host=r.ReadBoolean();string name=r.ReadString();int car=r.ReadInt32();
                        uint helloSerial=r.ReadUInt32();var helloChoice=ReadChoice(r,false);var helloRecord=ReadRecord(r);var helloCar=Idas3OnlineCar.Read(r,car);
                        Require(build==Compatibility(),"Both drivers need the same game build. Copy the complete Current folder to the other PC.");
                        Require(host!=IsHost && name.Length<=128 && car>=0 && car<35,"Invalid driver handshake.");
                        int advertised=r.ReadInt32();
                        byte capabilities=m.Position<m.Length?r.ReadByte():(byte)0;
                        if (HandshakeComplete) { Require(sender==remoteNonce,"Driver session changed unexpectedly."); break; }
                        peerSupportsMidnight=(capabilities & MidnightCapability)!=0;
                        Require((advertised&Idas3RankedMaps.ArcadeMask)==Idas3RankedMaps.ArcadeMask&&(advertised>>Idas3CourseCatalog.Count)==0,"Invalid course list.");
                        commonCourses=sentCourseMask&advertised;
                        var fallback=new Idas3RaceChoice(3,false,false,true);
                        if((commonCourses&(1<<LocalChoice.Course))==0)LocalChoice=fallback;
                        if((commonCourses&(1<<helloChoice.Course))==0)helloChoice=fallback;
                        remoteNonce=sender;remoteName=Clean(name);RemoteSavedCar=helloCar;remoteCar=car;remoteRecord=helloRecord;remotePlayerSerial=helloSerial;RemoteChoice=helloChoice;HandshakeComplete=true;state="Lobby";
                        if(HasOnlinePlayerDetails && transport.Connected && !string.IsNullOrEmpty(transport.RemoteId)) {
                            RecentOpponentPlayerId=transport.RemoteId;RecentOpponentPlayerName=remoteName;
                        }
                        status="Choose your car and course, then Ready.";
                        if(IsHost)SendLobby(); break;
                    case Packet.Lobby:
                        Require(!IsHost,"Unexpected room configuration.");
                        uint rev=r.ReadUInt32(),ackSerial=r.ReadUInt32();var hostChoice=ReadChoice(r);var guestChoice=ReadChoice(r);
                        int hostCar=r.ReadInt32(),guestCar=r.ReadInt32();
                        Require(hostCar>=0&&hostCar<35&&guestCar>=0&&guestCar<35,"Invalid car selection.");
                        bool hostReady=r.ReadBoolean(),guestReady=r.ReadBoolean();var hostRecord=ReadRecord(r);var hostSavedCar=Idas3OnlineCar.Read(r,hostCar);bool hostBoost=r.ReadBoolean(),hostCollisions=r.ReadBoolean();
                        bool hostMidnight=ReadMidnightRule(r);
                        Require(ackSerial<=localPlayerSerial,"Invalid player acknowledgement.");
                        Require(rev!=revision||hostMidnight==MidnightModeEnabled,"Midnight Mode changed without a new room revision.");
                        if(nativeRace||HasCourseDraw){
                            Require(rev<=revision,"Race settings changed after the selection was locked.");break;
                        }
                        if(rev>=revision) {
                            acknowledgedLocalPlayerSerial=Math.Max(acknowledgedLocalPlayerSerial,ackSerial);
                            bool changed=rev!=revision;revision=rev;RemoteSavedCar=hostSavedCar;remoteCar=hostCar;remoteRecord=hostRecord;RemoteChoice=hostChoice;BoostEnabled=hostBoost;CollisionsEnabled=hostCollisions;MidnightModeEnabled=hostMidnight;
                            if(ackSerial==localPlayerSerial){
                                Require(guestCar==LocalCar&&guestChoice.Equals(LocalChoice),"Acknowledged pick differs from your selection.");
                                localReady=guestReady;remoteReady=hostReady;
                            }else{
                                // A queued lobby update must not erase a newer
                                // local pick or Ready request. Resend against
                                // the latest host revision until acknowledged.
                                if(changed)localReady=false;
                                remoteReady=false;SendPlayer();
                            }
                        }break;
                    case Packet.Player:
                        Require(IsHost,"Unexpected driver configuration.");
                        uint playerRev=r.ReadUInt32(),playerSerial=r.ReadUInt32();int selected=r.ReadInt32();var playerChoice=ReadChoice(r);
                        bool ready=r.ReadBoolean();var selectedRecord=ReadRecord(r);var selectedSavedCar=Idas3OnlineCar.Read(r,selected);Require(selected>=0&&selected<35,"Invalid car selection.");
                        if(nativeRace||HasCourseDraw){
                            Require(playerSerial<=remotePlayerSerial,"Driver selection changed after race start.");break;
                        }
                        if(playerSerial>remotePlayerSerial){
                            remotePlayerSerial=playerSerial;remoteRecord=selectedRecord;
                            if(remoteCar!=selected||!RemoteChoice.Equals(playerChoice)||!selectedSavedCar.Same(RemoteSavedCar)){
                                RemoteSavedCar=selectedSavedCar;remoteCar=selected;RemoteChoice=playerChoice;localReady=remoteReady=false;++revision;
                            }else remoteReady=ready&&playerRev==revision;
                        }
                        SendLobby();break;
                    case Packet.LobbyChat:
                        ulong chatRound=r.ReadUInt64(),chatSequence=r.ReadUInt64();
                        int chatSize=r.ReadUInt16();
                        Require(chatSize>0&&chatSize<=Idas3LobbyChat.MaxUtf8Bytes&&m.Length-m.Position==chatSize,"Invalid lobby chat message.");
                        string chatText=ChatEncoding.GetString(r.ReadBytes(chatSize));
                        Require(chatText.Length<=LobbyChatMaxCharacters,"Lobby chat message is too long.");
                        // Chat has no sender/name fields. The admitted peer and
                        // nonce-checked session determine who authored it.
                        if(CanChat&&chatRound==returnRaceId&&lobbyChat.TryRemote(remoteName,chatText,chatSequence,Now))LobbyChatChanged?.Invoke();
                        break;
                    case Packet.Load:
                        Require(!IsHost&&!nativeRace&&localReady&&remoteReady,"Unexpected race start.");
                        ulong incomingRace=r.ReadUInt64();Require(incomingRace!=0,"Invalid race identity.");
                        uint loadRev=r.ReadUInt32();Require(loadRev==revision,"Race settings changed before start.");
                        int winnerSlot=r.ReadInt32();var winningChoice=ReadChoice(r);
                        Require(!HasCourseDraw&&winnerSlot>=0&&winnerSlot<=1,"Invalid course selection result.");
                        Require(winningChoice.Equals(winnerSlot==0?RemoteChoice:LocalChoice),"Selected race does not match that driver's agreed course pick.");
                        Require(ReadMidnightRule(r)==(winningChoice.Night&&MidnightModeEnabled),"Midnight Mode changed after the drivers readied.");
                        Require(m.Position==m.Length,"Unexpected extra race selection data.");
                        raceId=incomingRace;CourseWinnerSlot=winnerSlot;selectedChoice=winningChoice;
                        LoadRace();break;
                    case Packet.Loaded:
                        if(r.ReadUInt64()!=raceId)break;Require(IsHost&&nativeRace&&!RaceReleased,"Unexpected loading acknowledgement.");
                        remoteLoaded=true;lastHeard=Now;break;
                    case Packet.Release:
                        ulong startId=r.ReadUInt64();double hostAt=r.ReadDouble();
                        if(startId!=raceId)break;
                        Require(!IsHost&&nativeRace&&localPresentationReady&&loadedSent&&!RaceReleased&&Finite(hostAt)&&bestRtt<2,"Invalid start synchronization.");
                        releaseAt=hostAt-peerOffset;Require(releaseAt>Now-.1&&releaseAt<Now+10,"Start synchronization arrived outside the allowed window. Please retry.");
                        state="Countdown";Send(Packet.ReleaseAck,w=>w.Write(raceId));break;
                    case Packet.ReleaseAck:
                        if(r.ReadUInt64()==raceId) {Require(IsHost&&nativeRace,"Unexpected start acknowledgement.");releaseAck=true;}break;
                    case Packet.Pose:
                        Require(!ExperimentalAuthority,"Pose authority is disabled in this room.");
                        ulong poseRace=r.ReadUInt64();var pose=Idas3CarSnapshot.Read(r);
                        if(!nativeRace||poseRace!=raceId)break;
                        Require(pose.Valid((uint)remoteCar),"Rejected an invalid car snapshot.");
                        if(pose.sequence>RemoteSnapshot.sequence) {
                            previousPose=RemoteSnapshot.sequence==0?pose:RemoteSnapshot;previousPoseAt=newestPoseAt;newestPoseAt=Now;
                            RemoteSnapshot=pose;++RemoteSnapshotsReceived;
                            if(poseCount==poseBuffer.Length) {Array.Copy(poseBuffer,1,poseBuffer,0,--poseCount);Array.Copy(poseTimes,1,poseTimes,0,poseCount);}
                            poseBuffer[poseCount]=pose;poseTimes[poseCount++]=Now;
                        }break;
                    case Packet.AuthorityInputs:
                        ulong authorityRace=r.ReadUInt64();int byteCount=r.ReadInt32();
                        Require(byteCount>=40&&byteCount<=incomingAuthorityPacket.Length,"Invalid authority packet length.");
                        Require(r.Read(incomingAuthorityPacket,0,byteCount)==byteCount,"Truncated authority packet.");
                        Require(m.Length-m.Position>=12,"Truncated opponent headlight state.");
                        ulong headlightSequence=r.ReadUInt64();uint headlightsEnabled=r.ReadUInt32();
                        Require(headlightSequence>0&&headlightsEnabled<=1,"Invalid opponent headlight state.");
                        if(!nativeRace||authorityRace!=raceId)break;
                        Require(ExperimentalAuthority,"Unexpected authority packet.");
                        RequireNative(Idas3MultiplayerNative.Idas3MultiplayerAuthorityReceive(incomingAuthorityPacket,(uint)byteCount)==1);
                        RequireNative(Idas3MultiplayerNative.Idas3MultiplayerSetRemoteHeadlights(headlightSequence,headlightsEnabled)==1);
                        ++RemoteSnapshotsReceived;
                        break;
                    case Packet.Ping:
                        double stamp=r.ReadDouble();Require(Finite(stamp),"Invalid clock packet.");Send(Packet.Pong,w=>{w.Write(stamp);w.Write(Now);},false);break;
                    case Packet.Pong:
                        double echoed=r.ReadDouble(),peerAt=r.ReadDouble();double rtt=Now-echoed;
                        Require(Finite(echoed)&&Finite(peerAt),"Invalid clock reply.");
                        if(pendingPings.Remove(echoed)&&rtt>=0&&rtt<5) {PingMilliseconds=(int)(rtt*1000);recentRtt.Enqueue(rtt*1000);if(recentRtt.Count>12)recentRtt.Dequeue();
                            double sum=0,spread=0,prior=-1;foreach(double sample in recentRtt){sum+=sample;if(prior>=0)spread+=Math.Abs(sample-prior);prior=sample;}
                            RecentRttMilliseconds=sum/recentRtt.Count;JitterMilliseconds=recentRtt.Count>1?spread/(recentRtt.Count-1):0;
                            if(rtt<bestRtt){bestRtt=rtt;peerOffset=peerAt-(echoed+Now)*.5;}}break;
                    case Packet.Finish:
                        Require(!ExperimentalAuthority,"Client finish claims are disabled in this room.");
                        ulong finishId=r.ReadUInt64(),ticks=r.ReadUInt64();bool timeUp=r.ReadBoolean();
                        if(nativeRace&&finishId==raceId&&!remoteFinished){remoteFinished=true;remoteFinishTicks=ticks;remoteTimeUp=timeUp;}
                        break;
                    case Packet.Results:
                        ulong resultId=r.ReadUInt64();int winner=r.ReadInt32();ulong hostTicks=r.ReadUInt64(),guestTicks=r.ReadUInt64();
                        Require(!IsHost&&winner>=-1&&winner<=2,"Invalid race result.");
                        if(nativeRace&&resultId==raceId) {
                            if(ExperimentalAuthority){pendingAuthorityWinner=winner;pendingAuthorityHostTicks=hostTicks;pendingAuthorityClientTicks=guestTicks;}
                            else ShowResult(winner,hostTicks,guestTicks);
                        }break;
                    case Packet.RecordUpdate:
                        ulong recordRace=r.ReadUInt64();var completedRecord=ReadRecord(r);
                        if(nativeRace&&recordRace==raceId){
                            if(ResultSettled)remoteRecord=completedRecord;
                            else if(ExperimentalAuthority)pendingAuthorityRecord=completedRecord;
                            else Require(false,"Driver record arrived before the result.");
                        }
                        break;
                    case Packet.LeaveRace:
                        ulong leavingRace=r.ReadUInt64();
                        Require(m.Position==m.Length,"Unexpected race leave data.");
                        if(nativeRace&&leavingRace==raceId)
                            DisconnectRace("The other driver left the race.","PLAYER LEFT THE RACE");
                        break;
                    case Packet.Leave:
                        if(state=="Returning"&&recordCommitted)ReturnToMode();
                        else if(nativeRace&&ResultSettled)ResultPeerDeparted();
                        else if(nativeRace)DisconnectRace("The other driver disconnected.");
                        else {status="The other driver left the room.";LeaveRoom();}break;
                    case Packet.ReturnRequest:
                        ulong requestedReturn=r.ReadUInt64();Require(m.Position==m.Length,"Unexpected lobby return data.");
                        if(requestedReturn==returnRaceId&&retiredRaceIds.Contains(requestedReturn)){
                            if(IsHost)SendReturnCommit();break;
                        }
                        if(requestedReturn!=raceId)break;
                        Require(nativeRace,"The race has not finished.");
                        RemoteContinueRequested=true;
                        if(IsHost&&state=="Results"&&LocalContinueRequested)BeginLobbyReturn();break;
                    case Packet.ReturnLobby:
                        ulong committedReturn=r.ReadUInt64();uint committedRevision=r.ReadUInt32();
                        Require(!IsHost&&m.Position==m.Length,"Invalid lobby return commit.");
                        if(retiredRaceIds.Contains(committedReturn)){
                            if(committedReturn==returnRaceId&&committedRevision==returnRevision)SendReturnAck();
                            break;
                        }
                        if(committedReturn!=raceId)break;
                        Require(nativeRace&&recordCommitted&&LocalContinueRequested&&state=="Results"&&committedRevision==unchecked(revision+1),"Unexpected lobby return commit.");
                        returnRaceId=committedReturn;returnRevision=revision=committedRevision;
                        RetireNativeRace();state="Lobby";status="Both drivers returned to the lobby. Choose Ready for another race.";
                        RefreshGarage();SendReturnAck();
                        if(HandshakeComplete&&InLobby&&!DisconnectedFinish)ReturnedToLobby?.Invoke();
                        break;
                    case Packet.ReturnAck:
                        ulong acknowledgedReturn=r.ReadUInt64();uint acknowledgedRevision=r.ReadUInt32();
                        var returningRecord=ReadRecord(r);
                        Require(IsHost&&m.Position==m.Length,"Invalid lobby return acknowledgement.");
                        if(acknowledgedReturn!=returnRaceId||acknowledgedRevision!=returnRevision||state!="Returning")break;
                        remoteRecord=returningRecord;
                        state="Lobby";status="Both drivers returned to the lobby. Choose Ready for another race.";
                        RefreshGarage();SendLobby();
                        if(HandshakeComplete&&InLobby&&!DisconnectedFinish)ReturnedToLobby?.Invoke();
                        break;
                    default: throw new InvalidDataException("Unknown multiplayer packet.");
                    }
                    Require(m.Position==m.Length,"Unexpected extra packet data.");
                }
            } catch(Exception e) { Fail("Connection stopped: "+e.Message); }
        }
        static bool Finite(double x)=>!double.IsNaN(x)&&!double.IsInfinity(x);
        static bool IsRacePacket(Packet type) => type==Packet.Load||type==Packet.Loaded||type==Packet.Release||type==Packet.ReleaseAck||type==Packet.Pose||type==Packet.AuthorityInputs||type==Packet.Finish||type==Packet.Results||type==Packet.RecordUpdate;
        public void ReturnToLobby()
        {
            if(DisconnectedFinish){LeaveRoom();ReturnedToLobby?.Invoke();return;}
            if(nativeRace&&recordCommitted&&ResultPeerLeft){ReturnToMode();return;}
            if(!CanReturnToLobby||LocalContinueRequested)return;
            try{
                LocalContinueRequested=true;returnRaceId=raceId;
                status="Waiting for the other driver…";
                Send(Packet.ReturnRequest,w=>w.Write(returnRaceId));
                if(IsHost&&RemoteContinueRequested&&state=="Results")BeginLobbyReturn();
            }catch(Exception e){Fail("Could not return to the lobby: "+e.Message);}
        }
        public void ReturnToMode()
        {
            if((!nativeRace&&state!="Returning")||!recordCommitted)return;
            LeaveRoom();ReturnedToMode?.Invoke();
        }
        void ResultPeerDeparted()
        {
            if(ResultPeerLeft)return;
            ResultPeerLeft=true;HandshakeComplete=false;pendingPings.Clear();
            leaving=true;
            try{CancelMatchmaking();transport?.Leave();impairment.Clear();}
            finally{leaving=false;}
            // A completed race keeps its result and awards, even if the other
            // driver chooses No while this driver is reading the points page.
            status="The other driver left.";
            if(LocalContinueRequested)ReturnToMode();
        }
        void SendReturnCommit() => Send(Packet.ReturnLobby,w=>{w.Write(returnRaceId);w.Write(returnRevision);});
        // The host may retire its race before the peer's RecordUpdate arrives.
        // This acknowledgement also publishes the peer's committed history.
        void SendReturnAck() => Send(Packet.ReturnAck,w=>{w.Write(returnRaceId);w.Write(returnRevision);WriteRecord(w,LocalRecord);});
        void BeginLobbyReturn()
        {
            Require(IsHost&&recordCommitted&&LocalContinueRequested&&RemoteContinueRequested,"Both drivers must choose Continue.");
            returnRaceId=raceId;returnRevision=unchecked(revision+1);
            RetireNativeRace();revision=returnRevision;state="Returning";operationAt=Now;
            status="Returning both drivers to the lobby...";SendReturnCommit();
        }
        void RetireNativeRace()
        {
            RequireNative(nativeRace&&Idas3MultiplayerNative.Idas3MultiplayerLeave()==1);
            retiredRaceIds.Add(raceId);raceId=0;nativeRace=false;RaceReleased=false;
            localPresentationReady=loadedSent=false;
            localReady=remoteReady=remoteLoaded=releaseAck=finishSent=resultSent=remoteFinished=remoteTimeUp=false;
            releaseAt=lastPose=previousPoseAt=newestPoseAt=0;remoteFinishTicks=0;poseCount=0;
            LocalSnapshot=RemoteSnapshot=previousPose=default;RemoteSnapshotsReceived=SnapshotsSent=0;
            Array.Clear(poseBuffer,0,poseBuffer.Length);Array.Clear(poseTimes,0,poseTimes.Length);
            CourseWinnerSlot=-1;selectedChoice=default;ResultText="";ErrorText="";
            LocalContinueRequested=RemoteContinueRequested=ResultPeerLeft=false;
        }
        public void StartRace()
        {
            try {
                PollTransport();if(!CanStart)return;
                raceId=Nonce();CourseWinnerSlot=ChooseCourseSlot();selectedChoice=CourseWinnerSlot==0?LocalChoice:RemoteChoice;
                state="Loading";operationAt=Now;
                Send(Packet.Load,w=>{w.Write(raceId);w.Write(revision);w.Write(CourseWinnerSlot);WriteChoice(w,selectedChoice);if(peerSupportsMidnight)w.Write(RaceMidnightMode);});
                if(!HandshakeComplete||!HasCourseDraw)return;
                // Native loading initializes remoteLoaded. Only poll after it
                // finishes, so a fast peer's Loaded reply cannot be rejected
                // or erased before our own waiting race exists.
                LoadRace();PollTransport();
            }catch(Exception e){Fail("Could not load multiplayer race: "+e.Message);}
        }
        void LoadRace()
        {
            Require(HasCourseDraw,"Race requires a shared course selection.");
            RaceLocalRecord=LocalRecord;RaceRemoteRecord=remoteRecord;recordCommitted=false;settlement=null;lastRecordSaveFailure=null;resultPresentationRetryAt=0;
            LocalContinueRequested=RemoteContinueRequested=ResultPeerLeft=false;
            TuningPointsEarned=BattlePointsEarned=0;
            state="Loading";operationAt=Now;releaseAt=0;RaceReleased=remoteLoaded=releaseAck=finishSent=resultSent=remoteFinished=false;
            localPresentationReady=loadedSent=false;
            LocalSnapshot=RemoteSnapshot=previousPose=default;RemoteSnapshotsReceived=SnapshotsSent=0;ResultText="";
            poseCount=0;
            var config=new Idas3MultiplayerConfig{size=40,version=ExperimentalAuthority?2u:1u,course=(uint)Course,reverse=Reverse?1u:0u,wet=Wet?1u:0u,night=Night?1u:0u,
                localCar=(uint)LocalCar,remoteCar=(uint)remoteCar,localSlot=IsHost?0u:1u,automatic=LocalSavedCar.Automatic?1u:0u};
            Require(LocalSavedCar!=null&&RemoteSavedCar!=null,"Both drivers must choose a car before starting.");
            if(Idas3MultiplayerNative.Idas3MultiplayerStartSaved(ref config,LocalSavedCar.Selection,LocalSavedCar.Words,RemoteSavedCar.Words,307)!=1) {
                string error=Idas3Native.Error();Idas3MultiplayerNative.Idas3MultiplayerLeave();throw new InvalidOperationException(error);
            }
            nativeRace=true;
            pendingAuthorityWinner=-3;pendingAuthorityRecord=null;AuthorityStatus=default;
            authorityProgressStarted=authorityRecovering=authorityReliableFallback=false;
            AuthorityRecoveryPacketsSent=AuthorityRecoveries=0;
            if(ExperimentalAuthority)RequireNative(Idas3MultiplayerNative.Idas3MultiplayerEnableAuthorityRules(raceId,RemoteSavedCar.Automatic?1:0,BoostEnabled?1:0,CollisionsEnabled?1:0)==1);
            RequireNative(Idas3Native.Idas3SceneSetPreRaceNames(Clean(transport?.LocalName),remoteName)==1);
            var localStats=RaceLocalRecord;var remoteStats=RaceRemoteRecord;
            var online = transport as Idas3EosTransport;
            ulong localAura = online?.AuraFor(online.LocalId) ?? 0;
            ulong remoteAura = online?.AuraFor(online.RemoteId) ?? 0;
            RequireNative(Idas3MultiplayerNative.Idas3MultiplayerSetBattlePresentation(ref localStats,ref remoteStats,localAura,remoteAura)==1);
            // Never use a peer-supplied value, card level or streak as an assignment.
            SetShowcaseEffects?.Invoke(online?.EffectFor(online.LocalId), online?.EffectFor(online.RemoteId));
            lastHeard=Now;operationAt=Now;status=CourseDrawText+". Loading both cars, then the showcase and countdown.";
        }
        internal Action<string,string> SetShowcaseEffects;
        // Called on the Unity update AFTER a frame presented this race. The
        // native load alone is insufficient: imported scenery loads later in
        // LateUpdate. Do not send Loaded or choose a start time before that
        // work has returned. Race identity rejects stale rematch callbacks.
        internal void ConfirmRacePresentation(ulong presentedRace)
        {
            if(nativeRace&&!DisconnectedFinish&&state=="Loading"&&presentedRace!=0&&presentedRace==raceId)
                localPresentationReady=true;
        }
        public void BeforeFrame()
        {
            if(terminalFailure!=null)throw terminalFailure;
            try { BeforeFrameCore(); } catch(Exception e) { Fail("Multiplayer stopped: "+e.Message); }
            if(terminalFailure!=null)throw terminalFailure;
        }
        void PollTransport()
        {
            if(polling||transport==null)return;polling=true;
            try {
                if(transport is IIdas3OnlineActivityTransport activity){activity.ActivityRequested=ActivityRequested;activity.ActivityState=Idas3OnlineActivity.StateFor(nativeRace,state,IsQuickMatching,InLobby,HandshakeComplete,DisconnectedFinish);}
                impairment.Flush(transport);transport.Poll();} finally {polling=false;}
        }
        void BeforeFrameCore()
        {
            if(state=="Leaving"){
                PollTransport();
                if(state=="Leaving"&&(!transport.Connected||Now-operationAt>=RaceLeaveTimeout))LeaveRoom();
                return;
            }
            // Persistence retries continue even after the peer or route leaves.
            if(ResultSavePending)CompleteResultRecord();
            // Keep service initialization, cleanup and presence progressing
            // while a neutral finish blocks further race work.
            if(DisconnectedFinish){PollTransport();return;}
            if(transport==null){if(nativeRace)DisconnectRace("The network connection is unavailable.");return;}
            if(QuickMatchPending&&!HandshakeComplete&&OnlineQueueOffline){
                CancelQuickMatch();ErrorText=status="The network connection is unavailable.";
            }
            PollTransport();
            if(DisconnectedFinish)return;
            if(!Available){if(nativeRace)DisconnectRace("The network connection is unavailable.");return;}
            quickMatch?.Tick(HandshakeComplete);
            // Creating a service-hosted room completes before a peer route
            // exists. Waiting alone must not expire the connection handshake.
            if(state=="Connecting"&&InLobby&&IsHost&&!transport.Connected&&!IsQuickMatching&&
                !(transport is IIdas3MatchmakingTransport matchmaking&&matchmaking.IsBusy)){
                state="Lobby";status="Room open. Share the room code with the second driver.";
            }
            // Announce only an admitted, compatible peer, once per connection.
            // Transport retries and lobby membership alone are not a match.
            if(HandshakeComplete&&!matchAnnounced&&!nativeRace){
                QuickMatchPending=false;matchAnnounced=true;ChallengerPending=true;ChallengerFound?.Invoke();
            }
            double now=Now;
            if(state=="Connecting" && !(transport is IIdas3MatchmakingTransport pending&&pending.IsBusy) && now-operationAt>35) {Fail("The other driver did not complete the connection.");return;}
            if(!HandshakeComplete)return;
            if(state=="Returning"&&now-operationAt>30){Fail("The other driver did not return to the lobby.");return;}
            if(now-lastHeard>(state=="Loading"?60:15)) {Fail("Connection to the other driver timed out.");return;}
            if(now-lastPing>.35) {
                lastPing=lastPingStamp=now;
                if(pendingPings.Count>=20)pendingPings.Clear();
                pendingPings[lastPingStamp]=0;Send(Packet.Ping,w=>w.Write(lastPingStamp),false);
            }
            if(DisconnectedFinish)return;
            if(state=="Returning")return;
            if(nativeRace&&!RaceReleased) {
                if(now-operationAt>65) {Fail("The second driver did not finish loading the race.");return;}
                if(!IsHost&&localPresentationReady&&!loadedSent){
                    loadedSent=true;Send(Packet.Loaded,w=>w.Write(raceId));
                }
                if(DisconnectedFinish)return;
                if(IsHost&&localPresentationReady&&remoteLoaded&&releaseAt==0&&bestRtt<2) {
                    releaseAt=now+Math.Max(1.0,bestRtt*4);state="Countdown";
                    Send(Packet.Release,w=>{w.Write(raceId);w.Write(releaseAt);});
                }
                if(DisconnectedFinish)return;
                if(releaseAt>0&&now>=releaseAt) {
                    if(IsHost&&!releaseAck) {Fail("Start acknowledgement was not received. Please reconnect and retry.");return;}
                    RequireNative(Idas3MultiplayerNative.Idas3MultiplayerSetGo(1)==1);
                    RaceReleased=true;state="Racing";status="Race live. Car collisions "+(CollisionsEnabled?"ON":"OFF")+". Boost "+(BoostEnabled?"ON":"OFF")+". F1 opens the room.";
                }
            }
            if(nativeRace&&!ExperimentalAuthority&&poseCount>0) {
                double target=now-.075;
                while(poseCount>2&&poseTimes[1]<=target) {Array.Copy(poseBuffer,1,poseBuffer,0,--poseCount);Array.Copy(poseTimes,1,poseTimes,0,poseCount);}
                previousPose=poseBuffer[0];var pose=poseBuffer[poseCount>1?1:0];
                float t=poseCount>1&&poseTimes[1]>poseTimes[0]?(float)((target-poseTimes[0])/(poseTimes[1]-poseTimes[0])):1;
                t=Mathf.Clamp01(t);pose.body=Vector3.Lerp(previousPose.body,pose.body,t);pose.actor=Vector3.Lerp(previousPose.actor,pose.actor,t);
                pose.yaw=Angle(previousPose.yaw,pose.yaw,t);pose.pitch=Angle(previousPose.pitch,pose.pitch,t);pose.roll=Angle(previousPose.roll,pose.roll,t);
                pose.steering=Mathf.Lerp(previousPose.steering,pose.steering,t);pose.suspension=Vector4.Lerp(previousPose.suspension,pose.suspension,t);
                for(int i=0;i<4;i++)pose.rotation[i]=Angle(previousPose.rotation[i],pose.rotation[i],t);
                RequireNative(Idas3MultiplayerNative.Idas3MultiplayerApplyRemoteSnapshot(ref pose)==1);
            }
        }
        static float Angle(float a,float b,float t)=>Mathf.LerpAngle(a*Mathf.Rad2Deg,b*Mathf.Rad2Deg,t)*Mathf.Deg2Rad;
        public void AfterFrame()
        {
            if(terminalFailure!=null)throw terminalFailure;
            try { AfterFrameCore(); } catch(Exception e) { Fail("Multiplayer stopped: "+e.Message); }
            if(terminalFailure!=null)throw terminalFailure;
        }
        bool CheckAuthorityProgress(Idas3AuthorityStatus snapshot,out bool recover)
        {
            recover=false;
            // Ping, chat and duplicate input packets prove that the route is
            // alive, not that either car can advance. Only newly confirmed
            // simulation frames reset this deadline.
            if(!RaceReleased||state!="Racing"||snapshot.winner!=-3){
                authorityProgressStarted=authorityRecovering=authorityReliableFallback=false;return true;
            }
            // SetGo releases the opening sequence. Frame zero before its
            // first neutral input tick is not packet loss; subsequent opening
            // frames use the same progress watchdog as the countdown/race.
            if(!authorityProgressStarted&&snapshot.frame==0)return true;
            double now=Now;
            if(!authorityProgressStarted||snapshot.confirmed!=authorityLastConfirmed){
                if(authorityRecovering){
                    ++AuthorityRecoveries;
                    Debug.Log("IDAS3 race input recovery completed: frame="+snapshot.frame+" confirmed="+snapshot.confirmed);
                }
                if(!authorityProgressStarted)authorityRecoverySentAt=now;
                authorityProgressStarted=true;authorityRecovering=false;
                authorityLastConfirmed=snapshot.confirmed;authorityProgressAt=now;
            }
            if(now-authorityProgressAt>=AuthorityProgressTimeout){
                Debug.LogWarning("IDAS3 race input progress timeout: frame="+snapshot.frame+" confirmed="+snapshot.confirmed+
                    " verified="+snapshot.verified+" stalled="+snapshot.stalled+" recoveryPackets="+AuthorityRecoveryPacketsSent);
                Fail("Race synchronization stopped responding. No result or points were recorded. Please rejoin the room.");
                return false;
            }
            if(now-authorityProgressAt>=AuthorityRecoveryDelay){
                if(!authorityRecovering)Debug.LogWarning("IDAS3 race input recovery started: frame="+snapshot.frame+
                    " confirmed="+snapshot.confirmed+" verified="+snapshot.verified+" stalled="+snapshot.stalled);
                authorityRecovering=authorityReliableFallback=true;
            }
            // A confirmed burst can have arrived over the reliable route; it
            // does not prove the unreliable stream recovered. Retain a bounded
            // reliable copy of history for this race, replacing at most four
            // ordinary packets per second. The native history and physics are
            // unchanged, and loading/the next race clears this fallback.
            if(authorityReliableFallback&&now-authorityRecoverySentAt>=AuthorityRecoveryInterval){
                authorityRecoverySentAt=now;recover=true;
            }
            return true;
        }
        void AfterAuthorityFrame()
        {
            var status=new Idas3AuthorityStatus{size=96,version=1};
            RequireNative(Idas3MultiplayerNative.Idas3MultiplayerAuthorityStatus(ref status)==1);AuthorityStatus=status;
            if(!CheckAuthorityProgress(status,out bool recover))return;
            // Publish each newly simulated input frame. A wall-clock 30Hz
            // threshold made a 60Hz peer predict two (sometimes three) ticks
            // between updates. Retransmit while stalled so recovery still works.
            if(recover||status.frame!=authorityPacketFrame||Now-lastPose>=1.0/30) {
                authorityPacketFrame=status.frame;
                lastPose=Now;int count=Idas3MultiplayerNative.Idas3MultiplayerAuthorityPacket(authorityPacket,(uint)authorityPacket.Length);
                RequireNative(count>=40&&count<=authorityPacket.Length);
                // Repeat absolute lamp state with every input packet so loss cannot
                // lose a toggle; its sequence prevents reordered packets reverting it.
                // A bounded reliable retry carries the same verified history;
                // it never guesses missing controls or resets either car.
                Send(Packet.AuthorityInputs,w=>{w.Write(raceId);w.Write(count);w.Write(authorityPacket,0,count);
                    w.Write(LocalSnapshot.sequence);w.Write((LocalSnapshot.flags&16u)!=0?1u:0u);},recover);++SnapshotsSent;
                if(recover)++AuthorityRecoveryPacketsSent;
            }
            var remote=new Idas3CarSnapshot{size=128,version=1};
            RequireNative(Idas3MultiplayerNative.Idas3MultiplayerGetRemoteSnapshot(ref remote)==1);RemoteSnapshot=remote;
            if(status.winner==-3)return;
            if(IsHost&&!resultSent){
                resultSent=true;Send(Packet.Results,w=>{w.Write(raceId);w.Write(status.winner);w.Write(status.hostFinishTicks);w.Write(status.clientFinishTicks);});
                if(!DisconnectedFinish)ShowResult(status.winner,status.hostFinishTicks,status.clientFinishTicks);
            } else if(!IsHost&&pendingAuthorityWinner!=-3){
                Require(pendingAuthorityWinner==status.winner&&pendingAuthorityHostTicks==status.hostFinishTicks&&pendingAuthorityClientTicks==status.clientFinishTicks,"Host result does not match the confirmed race.");
                pendingAuthorityWinner=-3;ShowResult(status.winner,status.hostFinishTicks,status.clientFinishTicks);
            }
        }
        void AfterFrameCore()
        {
            if(DisconnectedFinish||state=="Returning"||!nativeRace||!HandshakeComplete)return;
            AfterRaceFrame();
        }
        // Keep packet closures below the idle/offline guard. Otherwise the C#
        // compiler allocates their captured pose before the early return.
        void AfterRaceFrame()
        {
            var pose=new Idas3CarSnapshot{size=128,version=1};
            RequireNative(Idas3MultiplayerNative.Idas3MultiplayerGetLocalSnapshot(ref pose)==1);LocalSnapshot=pose;
            if(ExperimentalAuthority){AfterAuthorityFrame();return;}
            if(Now-lastPose>=1.0/30) {lastPose=Now;Send(Packet.Pose,w=>{w.Write(raceId);pose.Write(w);},false);++SnapshotsSent;}
            if(DisconnectedFinish)return;
            if((pose.Finished||pose.TimeUp)&&!finishSent) {
                finishSent=true;Send(Packet.Finish,w=>{w.Write(raceId);w.Write(pose.raceTicks);w.Write(pose.TimeUp);});
                if(DisconnectedFinish)return;
                status="Finished. Waiting for the other driver to finish; F1 shows the result.";
            }
            if(IsHost&&finishSent&&remoteFinished&&!resultSent) {
                resultSent=true;int winner=pose.TimeUp?(remoteTimeUp?-1:1):remoteTimeUp?0:pose.raceTicks==remoteFinishTicks?2:pose.raceTicks<remoteFinishTicks?0:1;
                Send(Packet.Results,w=>{w.Write(raceId);w.Write(winner);w.Write(pose.raceTicks);w.Write(remoteFinishTicks);});
                ShowResult(winner,pose.raceTicks,remoteFinishTicks);
            }
        }
        void ShowResult(int winner,ulong hostTicks,ulong guestTicks)
        {
            if(DisconnectedFinish||state=="Returning"||!nativeRace)return;
            if(settlement!=null){
                Require(settlement.Matches(winner,hostTicks,guestTicks),"Conflicting result for a settled race.");
                CompleteResultRecord();return;
            }
            settlement=new Idas3BattleRecordSettlement(records,LocalCar,raceId,winner,winner==(IsHost?0:1),
                RaceRemoteRecord,RaceLocalRecord,hostTicks,guestTicks);
            if(pendingAuthorityRecord.HasValue){remoteRecord=pendingAuthorityRecord.Value;pendingAuthorityRecord=null;}
            state="Results";ResultText=winner==-1?"TIME UP":winner==2?"DRAW":winner==(IsHost?0:1)?"YOU WIN":"YOU LOSE";
            CompleteResultRecord();
        }
        void CompleteResultRecord()
        {
            if(recordCommitted||settlement==null)return;
            const string saveError="Battle record could not be saved.";
            bool saved=settlement.TrySave(Now);TuningPointsEarned=settlement.TuningPointsEarned;
            if(!saved){
                ErrorText=saveError;
                string failure=settlement.Failure?.ToString();
                if(failure!=lastRecordSaveFailure){lastRecordSaveFailure=failure;Debug.LogError("IDAS3 completed race record: "+failure);}
                return;
            }
            if(Now<resultPresentationRetryAt)return;
            BattlePointsEarned=settlement.PointsEarned;
            const string screenError="Race result screen could not be prepared.";
            if(Idas3MultiplayerNative.Idas3MultiplayerResultRecord(BattlePointsEarned,settlement.Record.level)!=1){
                ErrorText=screenError;resultPresentationRetryAt=Now+1;
                Debug.LogError("IDAS3 result presentation: "+Idas3Native.Error());return;
            }
            recordCommitted=true;lastRecordSaveFailure=null;
            if(ErrorText==saveError||ErrorText==screenError)ErrorText="";
            // A transport failure cannot undo an already-earned result. Save
            // retries never repeat the native tuning award or require a peer.
            if(settlement.ChangesHistory&&HandshakeComplete&&transport!=null&&transport.Connected&&!ResultPeerLeft)
                Send(Packet.RecordUpdate,w=>{w.Write(raceId);WriteRecord(w,settlement.Record);});
            if(ResultPeerLeft&&LocalContinueRequested){ReturnToMode();return;}
            if(IsHost&&LocalContinueRequested&&RemoteContinueRequested)BeginLobbyReturn();
        }
        void UpdatePlayers()
        {
            for(int i=0;i<2;i++) {
                bool local=i==(IsHost?0:1);var p=players[i];p.IsLocal=local;p.IsHost=i==0;p.Connected=local?InLobby:HandshakeComplete;
                p.Name=local?Clean(transport?.LocalName):remoteName;p.CarName=CarNames[local?LocalCar:remoteCar];p.Ready=local?localReady:remoteReady;p.PingMilliseconds=local?0:PingMilliseconds;
            }
        }
        void ResetPeer()
        {
            lobbyChat.Clear();
            matchAnnounced=false;ChallengerPending=false;
            peerSupportsMidnight=false;
            MidnightModeEnabled=false;
            HandshakeComplete=false;helloSent=false;remoteNonce=0;localReady=remoteReady=false;bestRtt=double.MaxValue;PingMilliseconds=-1;recentRtt.Clear();RecentRttMilliseconds=JitterMilliseconds=0;
            remoteLoaded=releaseAck=false;releaseAt=0;lastPing=0;
            localPresentationReady=loadedSent=false;
            pendingPings.Clear();
            revision=localPlayerSerial=remotePlayerSerial=localSelectionSerial=acknowledgedLocalPlayerSerial=0;CourseWinnerSlot=-1;selectedChoice=default;
            RemoteChoice=new Idas3RaceChoice(3,false,false,true);
            remoteRecord=Idas3BattleRecord.Fresh;
            raceId=returnRaceId=0;returnRevision=0;retiredRaceIds.Clear();
            LocalContinueRequested=RemoteContinueRequested=ResultPeerLeft=false;
            LobbyChatChanged?.Invoke();
        }
        void StopRace()
        {
            if(nativeRace) {Idas3MultiplayerNative.Idas3MultiplayerLeave();nativeRace=false;}
            localPresentationReady=loadedSent=false;
            RaceReleased=false;releaseAt=0;
        }
        void DisconnectRace(string reason,string title="PLAYER DISCONNECTED")
        {
            if(!nativeRace||DisconnectedFinish||leaving||disposing)return;
            if(ResultSettled){ResultPeerDeparted();return;}
            Debug.LogWarning("IDAS3 race disconnected: "+reason);
            // Commit the neutral terminal state before transport cleanup can
            // deliver another callback. Keep nativeRace and its save barrier.
            DisconnectedFinish=true;RaceReleased=false;state="Disconnected";
            finishSent=resultSent=true;remoteFinished=false;releaseAt=0;poseCount=0;
            HandshakeComplete=false;helloSent=false;pendingPings.Clear();
            localReady=remoteReady=false;ErrorText="";
            InterruptedRaceTitle=title;
            ResultText=title+" — NO RESULT RECORDED — 0 POINTS AWARDED";
            status=reason;
            try {
                RequireNative(Idas3MultiplayerNative.Idas3MultiplayerDisconnect()==1);
                var stopped=new Idas3CarSnapshot{size=128,version=1};
                if(Idas3MultiplayerNative.Idas3MultiplayerGetLocalSnapshot(ref stopped)==1)LocalSnapshot=stopped;
            }catch(Exception e){
                Debug.LogError("IDAS3 neutral finish failed; ending native race safely: "+e.Message);
                try {RequireNative(Idas3MultiplayerNative.Idas3MultiplayerLeave()==1);nativeRace=false;}
                catch(Exception stop){terminalFailure=new InvalidOperationException("Could not stop the disconnected native race.",stop);}
            }
            leaving=true;
            try {CancelMatchmaking();transport?.Leave();}
            catch(Exception e){Debug.LogWarning("IDAS3 disconnect cleanup: "+e.Message);}
            finally {impairment.Clear();leaving=false;}
            RaceDisconnected?.Invoke();
        }
        void Fail(string message)
        {
            if(disposing||leaving||DisconnectedFinish)return;
            if(state=="Leaving"){LeaveRoom();return;}
            if(nativeRace){DisconnectRace(message);return;}
            if(quickMatch!=null&&quickMatch.IsActive&&quickMatch.HandleTransportError(message))return;
            LeaveRoom();ErrorText=message;status=message;Debug.LogWarning("IDAS3 multiplayer: "+message);
        }
        public void LeaveBattle()
        {
            if(state=="Leaving")return;
            if(!nativeRace||ResultSettled||DisconnectedFinish||!HandshakeComplete||!transport.Connected){LeaveRoom();return;}
            // The other client closes its route when it processes LeaveRace. Keep
            // polling until then so EOS room teardown cannot overtake the message.
            state="Leaving";status="Leaving the race…";operationAt=Now;
            HandshakeComplete=false;
            StopRace();
            try{Send(Packet.LeaveRace,w=>w.Write(raceId));}
            catch(Exception e){Fail("Could not send the race leave notice: "+e.Message);}
        }
        public void LeaveRoom()
        {
            if(leaving)return;
            if(!disposing&&settlement!=null&&!settlement.TrySave(Now,true))
                throw new IOException("The earned race result is still being saved. Retry saving or close the game to recover it next launch.",settlement.Failure);
            leaving=true;QuickMatchPending=false;
            try { CancelMatchmaking();if(HandshakeComplete){Send(Packet.Leave);PollTransport();}StopRace();transport?.Leave();ResetPeer();DisconnectedFinish=false;InterruptedRaceTitle="";terminalFailure=null;ResultText="";state="Offline";status="Room closed."; }
            finally {leaving=false;}
        }
        public void Dispose()
        {
            if(disposing)return;disposing=true;
            try{LeaveRoom();}finally{transport?.Dispose();transport=null;}
        }
    }
}
