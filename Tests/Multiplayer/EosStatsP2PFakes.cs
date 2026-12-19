using System;
using System.Collections.Generic;

namespace UnityEngine { public static class Debug { public static readonly List<string> Messages = new List<string>(); public static void Log(object value) { Messages.Add(value.ToString()); } } }
namespace UnityEngine { public static class Time { public static int frameCount=0; } }

// SDK/platform/owner test boundary. The actual P2P lifecycle and packet
// reassembly implementation compile unchanged into this executable.
namespace Epic.OnlineServices {
    public enum Result { Success, NoChange, NotFound, LimitExceeded, TooManyRequests, ServiceFailure, NoConnection, InvalidAuth, InvalidUser, InvalidParameters, AccessDenied }
    public sealed class ProductUserId {
        readonly string value;
        public ProductUserId(string value) { this.value = value; }
        public static ProductUserId FromString(string value) => new ProductUserId(value);
        public bool IsValid() => !string.IsNullOrEmpty(value);
        public override string ToString() => value;
    }
}
namespace Epic.OnlineServices.P2P {
    public enum RelayControl { ForceRelays, AllowRelays }
    public enum PacketReliability { ReliableOrdered, UnreliableUnordered }
    public enum NetworkConnectionType { DirectConnection, RelayedConnection }
    public enum ConnectionClosedReason { Unknown, ClosedByLocalUser, ClosedByPeer, TimedOut, TooManyConnections, InvalidMessage, InvalidData, ConnectionFailed, ConnectionClosed, NegotiationFailed, UnexpectedError, ConnectionIgnored }
    public struct SocketId { public string SocketName; }
    public struct SetRelayControlOptions { public RelayControl RelayControl; }
    public struct SetPacketQueueSizeOptions { public ulong IncomingPacketQueueMaxSizeBytes, OutgoingPacketQueueMaxSizeBytes; }
    public struct AddNotifyPeerConnectionRequestOptions { public ProductUserId LocalUserId; public SocketId SocketId; }
    public struct AddNotifyPeerConnectionClosedOptions { public ProductUserId LocalUserId; public SocketId SocketId; }
    public struct AddNotifyPeerConnectionEstablishedOptions { public ProductUserId LocalUserId; public SocketId SocketId; }
    public struct OnIncomingConnectionRequestInfo { public ProductUserId RemoteUserId; public SocketId? SocketId; }
    public struct OnRemoteConnectionClosedInfo { public ProductUserId RemoteUserId; public SocketId? SocketId; public ConnectionClosedReason Reason; }
    public struct OnPeerConnectionEstablishedInfo { public ProductUserId RemoteUserId; public SocketId? SocketId; public NetworkConnectionType NetworkType; }
    public struct AcceptConnectionOptions { public ProductUserId LocalUserId, RemoteUserId; public SocketId SocketId; }
    public struct CloseConnectionOptions { public ProductUserId LocalUserId, RemoteUserId; public SocketId SocketId; }
    public struct SendPacketOptions {
        public ProductUserId LocalUserId, RemoteUserId;
        public SocketId SocketId;
        public byte Channel;
        public ArraySegment<byte> Data;
        public PacketReliability Reliability;
        public bool AllowDelayedDelivery, DisableAutoAcceptConnection;
    }
    public struct ReceivePacketOptions { public ProductUserId LocalUserId; public uint MaxDataSizeBytes; public byte? RequestedChannel; }
    public delegate void RequestCallback(ref OnIncomingConnectionRequestInfo info);
    public delegate void ClosedCallback(ref OnRemoteConnectionClosedInfo info);
    public delegate void EstablishedCallback(ref OnPeerConnectionEstablishedInfo info);
    public sealed class P2PInterface {
        internal sealed class Packet {
            internal string User, Socket;
            internal byte Channel;
            internal byte[] Data;
        }
        readonly LinkedList<Packet> incoming = new LinkedList<Packet>();
        internal readonly List<Packet> Sent = new List<Packet>();
        internal string Socket;
        internal int Closed, Removed, Accepted;
        internal int QueuedPackets => incoming.Count;
        internal Result AcceptResult = Result.Success, SendResult = Result.Success;
        ClosedCallback closedCallback;
        EstablishedCallback establishedCallback;
        internal void NotifyEstablished(NetworkConnectionType type) {
            var info = new OnPeerConnectionEstablishedInfo { RemoteUserId = new ProductUserId("peer"), SocketId = new SocketId { SocketName = Socket }, NetworkType = type };
            establishedCallback(ref info);
        }
        internal void NotifyClosed(ConnectionClosedReason reason, string user = "peer", string socket = null) {
            var info = new OnRemoteConnectionClosedInfo { RemoteUserId = new ProductUserId(user), SocketId = new SocketId { SocketName = socket ?? Socket }, Reason = reason };
            closedCallback(ref info);
        }
        internal void Inject(byte[] data, byte channel, string user = "peer", string socket = null) {
            incoming.AddLast(new Packet { User = user, Socket = socket ?? Socket, Channel = channel, Data = data });
        }
        public Result SetRelayControl(ref SetRelayControlOptions options) => Result.Success;
        public Result SetPacketQueueSize(ref SetPacketQueueSizeOptions options) => Result.Success;
        RequestCallback requested;
        public ulong AddNotifyPeerConnectionRequest(ref AddNotifyPeerConnectionRequestOptions options, object ignored, RequestCallback callback) { requested=callback; return 1; }
        internal void Request(string user,string socket) {
            var info=new OnIncomingConnectionRequestInfo {RemoteUserId=new ProductUserId(user),SocketId=new SocketId{SocketName=socket}};
            requested?.Invoke(ref info);
        }
        public ulong AddNotifyPeerConnectionClosed(ref AddNotifyPeerConnectionClosedOptions options, object ignored, ClosedCallback callback) { closedCallback=callback; return 2; }
        public ulong AddNotifyPeerConnectionEstablished(ref AddNotifyPeerConnectionEstablishedOptions options, object ignored, EstablishedCallback callback) { establishedCallback=callback; return 3; }
        public void RemoveNotifyPeerConnectionRequest(ulong id) { ++Removed; requested=null; }
        public void RemoveNotifyPeerConnectionClosed(ulong id) { ++Removed; }
        public void RemoveNotifyPeerConnectionEstablished(ulong id) { ++Removed; }
        public Result AcceptConnection(ref AcceptConnectionOptions options) { ++Accepted; Socket = options.SocketId.SocketName; return AcceptResult; }
        public Result CloseConnection(ref CloseConnectionOptions options) { ++Closed; return Result.Success; }
        public Result SendPacket(ref SendPacketOptions options) {
            var bytes = new byte[options.Data.Count];
            Array.Copy(options.Data.Array, options.Data.Offset, bytes, 0, bytes.Length);
            Sent.Add(new Packet { User = options.RemoteUserId.ToString(), Socket = options.SocketId.SocketName, Channel = options.Channel, Data = bytes });
            return SendResult;
        }
        public Result ReceivePacket(ref ReceivePacketOptions options, ref ProductUserId sender, ref SocketId socket, out byte channel, ArraySegment<byte> buffer, out uint length) {
            channel = 0; length = 0;
            var node=incoming.First;
            while(node!=null&&options.RequestedChannel.HasValue&&node.Value.Channel!=options.RequestedChannel.Value)node=node.Next;
            if(node==null)return Result.NotFound;
            var next=node.Value;incoming.Remove(node);
            sender = new ProductUserId(next.User); socket = new SocketId { SocketName = next.Socket }; channel = next.Channel;
            Array.Copy(next.Data, 0, buffer.Array, buffer.Offset, next.Data.Length); length = (uint)next.Data.Length;
            return Result.Success;
        }
    }
}
namespace Idas3.Multiplayer {
    internal sealed partial class Idas3EosTransport {
        internal readonly Dictionary<string, string> Stamps = new Dictionary<string, string> { { "local", "local-reset-1" }, { "peer", "peer-reset-1" } };
        internal readonly List<byte[]> Received = new List<byte[]>();
        internal int Admissions;
        internal bool AdmissionAllowed = true;
        internal string Failure;
        internal Action<Idas3EosP2P> OnAdmit=null;
        internal Action<Idas3EosP2P, byte[]> OnDeliver=null;
        internal string ResetStamp(Epic.OnlineServices.ProductUserId user) => Stamps[user.ToString()];
        internal static string Hash(string value) => "12345678901234567890123456789012";
        internal bool Admitted(Idas3EosP2P route) { return AdmissionAllowed; }
        internal void AnnounceAdmission(Idas3EosP2P route) { ++Admissions; OnAdmit?.Invoke(route); }
        internal void Deliver(Idas3EosP2P route, byte[] data) { Received.Add(data); OnDeliver?.Invoke(route,data); }
        internal void RouteFailed(Idas3EosP2P route, string detail) { Failure = detail; route.Dispose(); }
    }
    internal static class Idas3EosOnlineConfig { internal static bool ForceRelay => false; }
    internal sealed class P2PTestPlatform {
        internal readonly Epic.OnlineServices.P2P.P2PInterface P2P = new Epic.OnlineServices.P2P.P2PInterface();
        internal Epic.OnlineServices.P2P.P2PInterface GetP2PInterface() => P2P;
    }
    internal static partial class Idas3EosPlatform {
        internal static readonly Epic.OnlineServices.ProductUserId User = new Epic.OnlineServices.ProductUserId("local");
        internal static P2PTestPlatform Handle;
        internal static double Now;
        internal static void Check(Epic.OnlineServices.Result result, string message) { if (result != Epic.OnlineServices.Result.Success) throw new Exception(message); }
        internal static void Defer(Action action) { action(); }
    }
}
