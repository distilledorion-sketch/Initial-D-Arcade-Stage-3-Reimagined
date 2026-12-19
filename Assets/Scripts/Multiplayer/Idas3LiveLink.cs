using System;
using System.Collections.Generic;
using Epic.OnlineServices;
using Epic.OnlineServices.P2P;

namespace Idas3.Multiplayer
{
    // Spectator traffic never joins a match, consumes lobby capacity or touches
    // the race protocol. The server-side lobby owner, not a packet, supplies identity.
    internal interface IIdas3LiveLink : IDisposable
    {
        void Poll(bool driving, bool watching, double now, Action<byte[],int,double> receive);
        bool HasViewers { get; }
        void Broadcast(byte[] bytes, int length);
        void Stop();
    }

    internal sealed class Idas3LiveLink : IIdas3LiveLink
    {
        const byte Channel = 73;
        const int Capacity = 2;
        static readonly byte[] Watch = { 73, 68, 76, 1 };
        readonly Idas3EosTransport owner;
        readonly P2PInterface p2p;
        readonly ProductUserId local;
        readonly string watchTag, drivePrefix;
        readonly byte[] input = new byte[Idas3EosPackets.PacketLimit];
        sealed class Peer
        {
            internal ProductUserId User;
            internal string Id, Tag;
            internal double Expires, Refresh;
            internal bool Connected, Checking;
        }
        readonly List<Peer> peers = new List<Peer>(Capacity);
        SocketId socket;
        string socketName;
        readonly Random random = new Random();
        ulong listener;
        double nextRead, nextTry, nextHello, clock, nextWindow;
        int admissions;
        bool publishing, watching, disposed;
        public bool HasViewers { get; private set; }

        internal Idas3LiveLink(Idas3EosTransport owner)
        {
            this.owner = owner;
            local = Idas3EosPlatform.User;
            p2p = Idas3EosPlatform.Handle.GetP2PInterface();
            string version = "1" + owner.CompatibilityHash.Substring(0,16);
            watchTag = "W" + version; drivePrefix = "D" + version;
            owner.EndLive = Stop;
        }
        bool Eligible => !disposed && owner.CanSpectate && owner.ServiceConnected &&
            owner.Access.IsClearWithin(local, Idas3EosSanctions.GraceSeconds);
        bool Advertised(string id, string tag)
        {
            var activity = owner.Presence;
            return activity.Snapshot.Available && activity.LivePeers.TryGetValue(id,out var entry) &&
                entry.Live == tag && entry.State == (publishing ? "online" : "queuing");
        }
        void Listen()
        {
            socketName = "id3live" + Guid.NewGuid().ToString("N").Substring(0,16);
            socket = new SocketId { SocketName = socketName };
            var options = new AddNotifyPeerConnectionRequestOptions { LocalUserId = local, SocketId = socket };
            listener = p2p.AddNotifyPeerConnectionRequest(ref options,null,(ref OnIncomingConnectionRequestInfo info) => {
                var peer = info.RemoteUserId;
                var name = info.SocketId?.SocketName?.ToString();
                Idas3EosPlatform.Defer(() => {
                    try {
                        if (!publishing || socketName != name || peers.Count >= Capacity || !Eligible || !owner.IsMatching ||
                            peer == null || !peer.IsValid() || owner.Access.IsBlocked(peer)) return;
                        var id = peer.ToString();
                        if (id == owner.LocalId || Find(id) != null || !Advertised(id,watchTag)) return;
                        // Bound access checks while allowing two viewers to arrive together.
                        if (clock>=nextWindow) { admissions=0; nextWindow=clock+1; }
                        if (admissions>=Capacity) return;
                        ++admissions;
                        Add(peer,id,watchTag);
                    } catch (Exception) { Stop(); }
                });
            });
            if (listener == 0) throw new InvalidOperationException("Live spectator listener unavailable.");
            owner.Presence.AdvertiseLive(drivePrefix + socketName.Substring(7));
        }
        Peer Find(string id)
        {
            foreach (var peer in peers) if (peer.Id == id) return peer;
            return null;
        }
        void SelectDriver()
        {
            nextTry = clock + 3;
            if (!owner.Presence.Snapshot.Available) return;
            string id = null, tag = null;
            int candidates=0;
            foreach (var pair in owner.Presence.LivePeers) {
                var item = pair.Value;
                if (pair.Key == owner.LocalId || item.State != "queuing" || item.Live == null || item.Live.Length != drivePrefix.Length+16 ||
                    !item.Live.StartsWith(drivePrefix,StringComparison.Ordinal)) continue;
                var suffix = item.Live.Substring(drivePrefix.Length);
                if (!ulong.TryParse(suffix,System.Globalization.NumberStyles.AllowHexSpecifier,
                    System.Globalization.CultureInfo.InvariantCulture,out _)) continue;
                // Reservoir sampling gives every eligible owner the same chance,
                // independent of EOS result order. Never use the game's RNG.
                if (random.Next(++candidates)==0) { id=pair.Key; tag=item.Live; }
            }
            if (id == null) return;
            var user = ProductUserId.FromString(id);
            if (user == null || !user.IsValid()) return;
            socketName = "id3live" + tag.Substring(drivePrefix.Length);
            socket = new SocketId { SocketName = socketName };
            Add(user,id,tag);
        }
        void Add(ProductUserId user, string id, string tag)
        {
            nextTry = clock + 1;
            var peer = new Peer { User=user, Id=id, Tag=tag, Expires=clock+10 };
            peers.Add(peer);
            CheckAccess(peer);
        }
        async void CheckAccess(Peer peer)
        {
            peer.Checking = true;
            try {
                await owner.Access.RequireAllowed(peer.User,false,peer.Connected);
                if (!peers.Contains(peer)) return;
                if (!Eligible || !Advertised(peer.Id,peer.Tag)) { peer.Expires=0; return; }
                if (!peer.Connected) {
                    var accept = new AcceptConnectionOptions { LocalUserId=local, RemoteUserId=peer.User, SocketId=socket };
                    var result=p2p.AcceptConnection(ref accept);
                    if (result!=Result.Success && result!=Result.NoChange) { peer.Expires=0; return; }
                    peer.Connected = true; nextHello = 0;
                }
                peer.Refresh = clock + Idas3EosSanctions.FreshSeconds;
            } catch (Exception) { peer.Expires=0; }
            finally { peer.Checking=false; }
        }
        void Drop(int index)
        {
            var peer = peers[index]; peers.RemoveAt(index);
            var close = new CloseConnectionOptions { LocalUserId=local, RemoteUserId=peer.User, SocketId=socket };
            p2p.CloseConnection(ref close);
            nextTry = clock + (publishing ? .2 : 5);
        }
        void Send(Peer peer,byte[] data,int count,bool hello)
        {
            var options = new SendPacketOptions { LocalUserId=local, RemoteUserId=peer.User, SocketId=socket,
                Channel=Channel, Data=new ArraySegment<byte>(data,0,count), Reliability=PacketReliability.UnreliableUnordered,
                AllowDelayedDelivery=hello, DisableAutoAcceptConnection=true };
            p2p.SendPacket(ref options);
        }
        public void Broadcast(byte[] bytes,int length)
        {
            if (!publishing || !HasViewers) return;
            foreach (var peer in peers) if (peer.Connected && peer.Expires>clock) Send(peer,bytes,length,false);
        }
        public void Poll(bool driving,bool watch,double now,Action<byte[],int,double> receive)
        {
            if (disposed) return;
            clock = now;
            if (publishing != driving || watching != watch) {
                Stop();
                if ((!driving && !watch) || !Eligible) return;
                // No automatic direct connections to strangers. The battle route sets its
                // own policy only after EndLive closes these exact spectator sockets.
                var relay = new SetRelayControlOptions { RelayControl=RelayControl.ForceRelays };
                if (p2p.SetRelayControl(ref relay)!=Result.Success) return;
                publishing = driving; watching = watch;
                if (publishing) Listen(); else owner.Presence.AdvertiseLive(watchTag);
            }
            if ((!publishing && !watching) || now<nextRead) return;
            nextRead=now+1.0/40;
            if (!Eligible) { Stop(); return; }
            HasViewers=false;
            for (int i=peers.Count-1;i>=0;--i) {
                var peer=peers[i];
                if (now>=peer.Expires || owner.Access.IsBlocked(peer.User) || !Advertised(peer.Id,peer.Tag)) { Drop(i); continue; }
                if (!peer.Connected) continue;
                if (now>=peer.Refresh && !peer.Checking) CheckAccess(peer);
                if (publishing) HasViewers=true;
                else if (now>=nextHello) { nextHello=now+1; Send(peer,Watch,Watch.Length,true); }
            }
            if (watching && peers.Count==0 && now>=nextTry) SelectDriver();
            if (peers.Count==0) return;
            var options=new ReceivePacketOptions { LocalUserId=local, MaxDataSizeBytes=(uint)input.Length, RequestedChannel=Channel };
            ProductUserId sender=null; var source=new SocketId();
            for (int i=0;i<12;++i) {
                if (p2p.ReceivePacket(ref options,ref sender,ref source,out byte channel,new ArraySegment<byte>(input),out uint n)!=Result.Success) break;
                if (channel!=Channel || sender==null || source.SocketName?.ToString()!=socketName) continue;
                var peer=Find(sender.ToString());
                if (peer==null || !peer.Connected) continue;
                if (publishing) {
                    if (n==4 && input[0]==73 && input[1]==68 && input[2]==76 && input[3]==1) peer.Expires=now+5;
                } else if (n>=Idas3LiveStream.Header) { peer.Expires=now+4; receive(input,(int)n,now); }
            }
        }
        public void Stop()
        {
            if (!publishing && !watching && listener==0 && peers.Count==0) return;
            publishing=watching=HasViewers=false;
            if (disposed || Idas3EosPlatform.IsStopping) return;
            if (listener!=0) p2p.RemoveNotifyPeerConnectionRequest(listener);
            listener=0;
            while (peers.Count!=0) Drop(peers.Count-1);
            owner.Presence?.AdvertiseLive("");
            socketName=null; nextTry=0;
        }
        public void Dispose()
        {
            if (disposed) return;
            Stop(); disposed=true;
            if (owner.EndLive == Stop) owner.EndLive=null;
        }
    }
}
