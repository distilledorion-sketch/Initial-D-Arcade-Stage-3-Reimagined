using System;
using System.Runtime.InteropServices;
using System.Text;
using UnityEngine;

namespace Idas3.Multiplayer
{
    // Little-endian IDL1 packets are independent snapshots. No retransmissions,
    // controller inputs, game saves, replay files, player IDs or video frames.
    internal sealed class Idas3LiveStream
    {
        [StructLayout(LayoutKind.Sequential,Pack=4)]
        internal struct Car
        {
            internal float x,y,z,yaw,speed,rpm,bodyY,pitch,roll,steering,spin,brake;
            internal uint gearLights;
            internal bool Valid => Mathf.Abs(x)<100000 && Mathf.Abs(y)<100000 && Mathf.Abs(z)<100000 &&
                Mathf.Abs(bodyY-y)<10 && Mathf.Abs(yaw)<10000 && Mathf.Abs(pitch)<4 && Mathf.Abs(roll)<4 &&
                Mathf.Abs(speed)<200 && Mathf.Abs(steering)<10 && Mathf.Abs(spin)<1000000 &&
                Mathf.Abs(rpm)<30000 && Mathf.Abs(brake)<=2 && gearLights<16 && (gearLights&7)<=6;
            static float Angle(float a,float b,float t) => a+Mathf.DeltaAngle(a*Mathf.Rad2Deg,b*Mathf.Rad2Deg)*Mathf.Deg2Rad*t;
            internal static Car Blend(Car a,Car b,float t)
            {
                a.x+=(b.x-a.x)*t; a.y+=(b.y-a.y)*t; a.z+=(b.z-a.z)*t; a.bodyY+=(b.bodyY-a.bodyY)*t;
                a.yaw=Angle(a.yaw,b.yaw,t); a.pitch+=(b.pitch-a.pitch)*t; a.roll+=(b.roll-a.roll)*t;
                a.steering+=(b.steering-a.steering)*t; a.spin=Angle(a.spin,b.spin,t);
                a.speed+=(b.speed-a.speed)*t; a.rpm+=(b.rpm-a.rpm)*t; a.brake+=(b.brake-a.brake)*t;
                if (t>=.5f) a.gearLights=b.gearLights;
                return a;
            }
        }
        [StructLayout(LayoutKind.Sequential,Pack=4)]
        internal struct Run
        {
            internal uint tick;
            internal byte condition,flags,car,paint,rival,enemy,reserved0,reserved1;
            internal Car driver,opponent;
            internal bool Valid => tick<108000 && condition<18 && flags<8 && car<35 && paint<93 &&
                reserved0==0 && reserved1==0 && driver.Valid && (rival==255 || rival<35 && enemy<100 && opponent.Valid);
            internal bool SameRace(Run other) => condition==other.condition && flags==other.flags && car==other.car &&
                paint==other.paint && rival==other.rival && enemy==other.enemy;
        }
        internal const int Size=116, Header=Size+10, Limit=Header+64;
        const uint Magic=0x314C4449;
        const double DelayTicks=18;
        static readonly Encoding Utf8=new UTF8Encoding(false,true);
        readonly Run[] history=new Run[24];
        readonly byte[] nameBytes=new byte[64];
        int head,count,nameSize;
        double lastSeen,playhead,lastSample;
        internal uint Session { get; private set; }
        internal string Name { get; private set; }
        internal int Level { get; private set; }
        internal void Clear() { count=head=nameSize=0; Session=0; playhead=-1; Name=null; }

        internal static unsafe int Begin(byte[] bytes,uint session,string name,uint level)
        {
            if (!BitConverter.IsLittleEndian || sizeof(Run)!=Size || session==0 || bytes.Length<Limit ||
                !Idas3OnlineUsername.TryNormalize(name,out var normalized,out _)) return 0;
            fixed(byte* p=bytes) { *(uint*)p=Magic; *(uint*)(p+4)=session; }
            bytes[8+Size]=(byte)(level>=1&&level<=99?level:1);
            int n=Utf8.GetBytes(normalized,0,normalized.Length,bytes,Header);
            bytes[9+Size]=(byte)n;
            return Header+n;
        }
        internal static unsafe void Write(byte[] bytes,Run run) { fixed(byte* p=bytes) *(Run*)(p+8)=run; }
        internal unsafe void Receive(byte[] bytes,int length,double now)
        {
            if (length<=Header || length>Limit || length>bytes.Length || !BitConverter.IsLittleEndian || sizeof(Run)!=Size) return;
            Run run; uint session;
            fixed(byte* p=bytes) {
                if (*(uint*)p!=Magic) return;
                session=*(uint*)(p+4); run=*(Run*)(p+8);
            }
            int level=bytes[8+Size], n=bytes[9+Size];
            if (!run.Valid || session==0 || level<1 || level>99 || length!=Header+n) return;
            if (count>0 && now-lastSeen>1) Clear();
            if (count==0) {
                string name;
                try { name=Utf8.GetString(bytes,Header,n); } catch (DecoderFallbackException) { return; }
                if (!Idas3OnlineUsername.TryNormalize(name,out name,out _)) return;
                Name=name; Level=level; nameSize=n; Session=session; playhead=-1;
                Array.Copy(bytes,Header,nameBytes,0,n);
            } else {
                var last=history[(head+count-1)%history.Length];
                if (Session!=session || !last.SameRace(run) || run.tick<=last.tick || Level!=level || nameSize!=n) return;
                for (int i=0;i<n;++i) if (bytes[Header+i]!=nameBytes[i]) return;
                if (run.tick-last.tick>45) { count=head=0; playhead=-1; }
            }
            lastSeen=now;
            if (count==history.Length) { head=(head+1)%history.Length; --count; }
            history[(head+count++)%history.Length]=run;
        }
        internal bool Sample(double now,out Run state,out double tick)
        {
            state=default; tick=0;
            if (count==0 || now-lastSeen>.9) { Clear(); return false; }
            var last=history[(head+count-1)%history.Length];
            double target=last.tick-DelayTicks;
            if (playhead<0) {
                if (target<history[head].tick || count<3) return false;
                playhead=target;
            } else {
                double dt=Math.Max(0,now-lastSample);
                double rate=60+Math.Max(-6,Math.Min(6,(target-playhead)*1.6));
                playhead=Math.Min(last.tick,Math.Max(playhead+dt*rate,target-8));
            }
            lastSample=now;
            while (count>1 && history[(head+1)%history.Length].tick<=playhead) { head=(head+1)%history.Length; --count; }
            state=history[head]; tick=Math.Max(playhead,state.tick);
            if (count>1) {
                var next=history[(head+1)%history.Length];
                float t=(float)((tick-state.tick)/(next.tick-state.tick));
                state.driver=Car.Blend(state.driver,next.driver,t);
                if (state.rival!=255) state.opponent=Car.Blend(state.opponent,next.opponent,t);
            }
            state.tick=(uint)tick;
            return true;
        }
    }
}
