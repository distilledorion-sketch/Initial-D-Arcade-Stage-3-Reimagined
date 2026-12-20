using System;
using System.Collections.Generic;

namespace Idas3.Multiplayer
{
    // Service boundary only. Production session, packet parser, car validation,
    // records and LAN transport are compiled alongside this deterministic fake.
    public sealed class Idas3EosTransport : IIdas3MatchmakingTransport,
        IIdas3QueuedMatchmakingTransport, IIdas3OnlineActivityTransport, IIdas3MatchmakingServiceState
    {
        public string Kind=>"Online";
        internal ulong AuraFor(string id)=>0;
        internal readonly Dictionary<string,string> AssignedEffects=new Dictionary<string,string>();
        internal string EffectFor(string id)=>Connected&&AssignedEffects.TryGetValue(id,out var effect)?effect:null;
        internal Func<string,string[],string[],bool> ApplyStatsResets {get;set;}
        public bool Available {get;private set;}
        public bool ServiceConnected {get;set;}=true;
        public bool Connected {get;private set;}
        public bool IsHost {get;private set;}
        public bool IsBusy {get;private set;}
        public bool IsMatching {get;private set;}
        public bool InLobby=>RoomCode.Length!=0;
        public ulong RoomOrder=>InLobby?1UL:0UL;
        public int RoomMembers=>Connected?2:InLobby?1:0;
        public string LocalId=>"fixture-local";
        public string LocalName=>"Local driver";
        internal string PeerIdentity="fixture-peer";
        public string RemoteId=>Connected?PeerIdentity:"";
        public string RemoteName=>Connected?"Other driver":"";
        public string RoomCode {get;private set;}="";
        public string Status {get;private set;}="Not initialized";
        public string BuildCompatibility {get;set;}
        public IReadOnlyList<Idas3Room> Rooms=>Array.Empty<Idas3Room>();
        public bool ActivityRequested {get;set;}
        public bool PublishActivity {get;set;}
        public string ActivityState {get;set;}
        public Idas3OnlineActivity Activity=>default;
        public event Action<byte[]> Message;
        public event Action PeerChanged;
        public event Action<string> Error;
        internal int Initializations,Polls,Starts,Cancellations,Leaves,Disposals,NameRefreshes;
        internal void RefreshPlayerName(){++NameRefreshes;}
        internal bool FinishInitialization,ReentrantCancellation=false;
        internal Action PollAction;
        internal readonly List<byte[]> Sent=new List<byte[]>();
        internal readonly List<bool> Reliable=new List<bool>();
        public bool Initialize(){
            if(Available||IsBusy)return Available;
            ++Initializations;IsBusy=true;Status="Signing in";return false;
        }
        public void Poll(){
            ++Polls;
            if(FinishInitialization){FinishInitialization=false;Available=true;IsBusy=false;Status="Online ready";}
            var action=PollAction;PollAction=null;action?.Invoke();
        }
        public void StartMatchmaking(){++Starts;IsMatching=IsBusy=true;Status="Finding a compatible driver";}
        public void CancelMatchmaking(){
            ++Cancellations;IsMatching=IsBusy=false;
            if(ReentrantCancellation){Error?.Invoke("Late cancelled operation");PeerChanged?.Invoke();}
        }
        internal void Fail(string reason)=>Error?.Invoke(reason);
        internal void AttachRoom(){IsHost=true;RoomCode="ABC123";if(!IsMatching)IsBusy=false;}
        internal void EstablishRoute(bool host=true){
            IsMatching=IsBusy=false;Connected=true;IsHost=host;RoomCode="ABC123";
            Status="Peer route established";PeerChanged?.Invoke();
        }
        internal void Deliver(byte[] packet)=>Message?.Invoke(packet);
        public void Leave(){++Leaves;IsMatching=IsBusy=Connected=IsHost=false;RoomCode="";PeerChanged?.Invoke();}
        public void Dispose(){++Disposals;Available=false;}
        public void Send(byte[] data,bool reliable){Sent.Add((byte[])data.Clone());Reliable.Add(reliable);}
        public void Host(string name){IsBusy=true;Status="Creating room";}
        public void HostQuickMatch(string name)=>throw new InvalidOperationException("Queue must not create a fallback room");
        public void Join(string code)=>throw new InvalidOperationException("Queue must not join a discovered room");
        internal bool AllowBrowse = false;
        internal int Browses;
        public void Browse(){if(!AllowBrowse)throw new InvalidOperationException("Queue must not use legacy discovery");++Browses;}
    }

    // No native library is loaded. Only reading one synthetic stock car is
    // allowed; entering the real simulation makes this fixture fail loudly.
    internal static class Idas3MultiplayerNative
    {
        static Exception Unexpected()=>new InvalidOperationException("Lifecycle fixture must not enter the native race or save progression");
        internal static int Idas3MultiplayerReadCar(int selection,uint[] words,uint count){
            if(selection!=13)return 0;words[4]=8;return 2;
        }
        internal static int Idas3MultiplayerCurrentCar()=>13;
#if IDAS3_RACE_LOADING_TEST
        internal static int Starts,Releases;
        internal static int Idas3MultiplayerEnableAuthorityRules(ulong race,int automatic,int boost,int collisions)=>1;
#else
        internal static int Idas3MultiplayerEnableAuthorityRules(ulong race,int automatic,int boost,int collisions)=>throw Unexpected();
#endif
#if IDAS3_RACE_PROGRESS_TEST
        internal static Idas3AuthorityStatus Sample=new Idas3AuthorityStatus{size=96,version=1,winner=-3};
        internal static int Disconnects,InputReceives;
        internal static int Idas3MultiplayerAuthorityPacket(byte[] bytes,uint count){Array.Clear(bytes,0,bytes.Length);return 1064;}
        internal static int Idas3MultiplayerAuthorityReceive(byte[] bytes,uint count){++InputReceives;return 1;}
        internal static int Idas3MultiplayerSetRemoteHeadlights(ulong sequence,uint enabled)=>1;
        internal static int Idas3MultiplayerAuthorityStatus(ref Idas3AuthorityStatus status){status=Sample;return 1;}
        internal static int Idas3MultiplayerGetRemoteSnapshot(ref Idas3CarSnapshot snapshot)=>1;
#else
        internal static int Idas3MultiplayerAuthorityPacket(byte[] bytes,uint count)=>throw Unexpected();
        internal static int Idas3MultiplayerAuthorityReceive(byte[] bytes,uint count)=>throw Unexpected();
        internal static int Idas3MultiplayerSetRemoteHeadlights(ulong sequence,uint enabled)=>throw Unexpected();
        internal static int Idas3MultiplayerAuthorityStatus(ref Idas3AuthorityStatus status)=>throw Unexpected();
        internal static int Idas3MultiplayerGetRemoteSnapshot(ref Idas3CarSnapshot snapshot)=>throw Unexpected();
#endif
#if IDAS3_RACE_LOADING_TEST
        internal static Action StartAction;
        internal static int Idas3MultiplayerStartSaved(ref Idas3MultiplayerConfig config,int selection,uint[] local,uint[] remote,uint count){++Starts;StartAction?.Invoke();return 1;}
        internal static int Idas3MultiplayerSetBattlePresentation(ref Idas3BattleRecord local,ref Idas3BattleRecord remote,ulong localAura,ulong remoteAura)=>1;
        internal static int Idas3MultiplayerSetGo(int released){Releases+=released;return 1;}
#else
        internal static int Idas3MultiplayerStartSaved(ref Idas3MultiplayerConfig config,int selection,uint[] local,uint[] remote,uint count)=>throw Unexpected();
        internal static int Idas3MultiplayerSetBattlePresentation(ref Idas3BattleRecord local,ref Idas3BattleRecord remote,ulong localAura,ulong remoteAura)=>throw Unexpected();
        internal static int Idas3MultiplayerSetGo(int released)=>throw Unexpected();
#endif
#if IDAS3_RESULT_SETTLEMENT_TEST
        internal static int ResultCalls,PointsCalls,RecordCalls,NativeAwards,PointsToAward,PresentedPoints;
        internal static uint PresentedLevel;
        internal static bool FailNativeResult,FailPresentation;
        internal static int Idas3MultiplayerPrepareResult(int winner,out int selection,out uint points,uint[] before,uint[] after,uint count){
            selection=13;points=(uint)PointsToAward;before[4]=after[4]=8;before[18]=321;after[18]=321+points;return 1;
        }
        internal static int Idas3MultiplayerSetResult(int winner){++ResultCalls;if(FailNativeResult)return 0;++NativeAwards;return 1;}
        internal static int Idas3MultiplayerPointsEarned(){++PointsCalls;return PointsToAward;}
        internal static int Idas3MultiplayerResultRecord(int points,uint level){++RecordCalls;if(FailPresentation)return 0;PresentedPoints=points;PresentedLevel=level;return 1;}
#else
        internal static int Idas3MultiplayerPrepareResult(int winner,out int selection,out uint points,uint[] before,uint[] after,uint count)=>throw Unexpected();
        internal static int Idas3MultiplayerSetResult(int winner)=>throw Unexpected();
        internal static int Idas3MultiplayerPointsEarned()=>throw Unexpected();
        internal static int Idas3MultiplayerResultRecord(int points,uint level)=>throw Unexpected();
#endif
        internal static int Idas3MultiplayerRecoverReward(byte[] root,int selection,uint points,uint[] before,uint[] after,uint count)=>throw Unexpected();
        internal static int Idas3MultiplayerRecoverRewardForSeason(byte[] root,int selection,uint points,uint[] before,uint[] after,uint count,uint recordSeason)=>throw Unexpected();
#if IDAS3_RACE_PROGRESS_TEST
        internal static int Idas3MultiplayerDisconnect(){++Disconnects;return 1;}
        internal static int Idas3MultiplayerGetLocalSnapshot(ref Idas3CarSnapshot snapshot){snapshot.sequence=1;return 1;}
#elif IDAS3_RECORD_STORAGE_INTEGRATION
        internal static int Disconnects,NativeLeaves;
        internal static Action OnDisconnect,OnNativeLeave;
        internal static int Idas3MultiplayerDisconnect(){++Disconnects;OnDisconnect?.Invoke();return 1;}
        internal static int Idas3MultiplayerGetLocalSnapshot(ref Idas3CarSnapshot snapshot)=>1;
#else
        internal static int Idas3MultiplayerDisconnect()=>throw Unexpected();
        internal static int Idas3MultiplayerGetLocalSnapshot(ref Idas3CarSnapshot snapshot)=>throw Unexpected();
#endif
        internal static int Idas3MultiplayerApplyRemoteSnapshot(ref Idas3CarSnapshot snapshot)=>throw Unexpected();
#if IDAS3_RACE_LOADING_TEST
        internal static int Idas3MultiplayerLeave()=>1;
#elif IDAS3_RECORD_STORAGE_INTEGRATION
        internal static int Idas3MultiplayerLeave(){++NativeLeaves;OnNativeLeave?.Invoke();return 1;}
#else
        internal static int Idas3MultiplayerLeave()=>throw Unexpected();
#endif
    }
}
