// Sorts out which of the asked trees to draw. Phase 0: seen within the last few pictures. Phase 1: found just now.
cbuffer Sift : register(b0) { uint _Count,_Phase,_Stamp,_Offset,_Groups,_p0,_p1,_p2; };
StructuredBuffer<uint2> _Asked : register(t0);
StructuredBuffer<uint> _Seen : register(t1);
RWByteAddressBuffer _Args : register(u0);
RWByteAddressBuffer _Ids : register(u1);
RWStructuredBuffer<uint> _Drawn : register(u2);
[numthreads(64,1,1)] void siftCS(uint n:SV_DispatchThreadID){
 if(n>=_Count)return;
 uint2 a=_Asked[n];uint id=a.x+_Offset,seen=_Seen[id];
 bool draw;
 if(_Phase==0){draw=_Stamp-seen<=20;if(draw)_Drawn[id]=_Stamp;}
 else draw=seen==_Stamp&&_Drawn[id]!=_Stamp;
 if(!draw)return;
 uint at=a.y*20,first,place;
 if(_Phase!=0)at+=_Groups*20;
 _Args.InterlockedAdd(at+4,1,place);first=_Args.Load(at+16);
 _Ids.Store((first+place)*4,a.x);
}
