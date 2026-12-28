// The light the headlights throw on the ground. The arcade lays a sheet over the road and brightens what is behind
// it; ground that rises through the sheet, or drops away from it, cut the light off in a hard line. Here every
// surface near the sheet's height that faces up takes the same light itself, and the sheet is not drawn.
struct Pool { float4 u,v; float4 height[3],colour[3]; }; // u, v: xy the direction, zw the origin and (v.z) on or off.
cbuffer Pools : register(b3) { Pool _Pools[2]; };
Texture2D _PoolPicture : register(t7); SamplerState _PoolSampler : register(s7);
// Straight from the table: a copy of it for every pixel is slow.
float poolGrid(float3 a,float3 b,uint2 cell,float2 t){
 float v00=a[cell.x],v11=b[cell.x+1];
 return t.x>=t.y?v00*(1-t.x)+a[cell.x+1]*(t.x-t.y)+v11*t.y:v00*(1-t.y)+b[cell.x]*(t.y-t.x)+v11*t.x;
}
float3 poolLight(float3 world){
 float3 sum=0;
 [branch]if(_Pools[0].v.z+_Pools[1].v.z<=0)return sum;
 float3 face=cross(ddx(world),ddy(world));float up=abs(face.y)*rsqrt(max(dot(face,face),1e-20));
 for(uint i=0;i<2;++i){
  float4 u=_Pools[i].u,v=_Pools[i].v;float2 from=world.xz-u.zw,uv=float2(dot(from,u.xy),dot(from,v.xy));
  [branch]if(v.z>0&&up>.25&&all(uv>=0)&&all(uv<=1)){
   uint2 cell=min((uint2)(uv*2),1u);float2 t=uv*2-cell;
   float over=world.y-poolGrid(_Pools[i].height[cell.y].xyz,_Pools[i].height[cell.y+1].xyz,cell,t);
   float near_=over>0?1-smoothstep(.6,1.6,over):1-smoothstep(1.5,4,-over);
   near_*=smoothstep(0,.1,uv.y)*smoothstep(0,.06,min(uv.x,1-uv.x)); // The first two metres fade in: the picture starts in a hard line there.
   sum+=_PoolPicture.SampleLevel(_PoolSampler,uv,0).rgb*(poolGrid(_Pools[i].colour[cell.y].xyz,_Pools[i].colour[cell.y+1].xyz,cell,t)*near_*smoothstep(.25,.65,up));
  }
 }
 return sum;
}
float3 poolLit(float3 colour,float3 light,float fill){return saturate(colour)*(1+light)+light*fill;}
