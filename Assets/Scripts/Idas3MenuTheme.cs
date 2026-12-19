using UnityEngine;
using UnityEngine.Rendering;

// Shared presentation for the custom overlays. Never change GUI.skin or the
// native arcade screens. Owners retain their control IDs and input routing.
internal static class Idas3MenuTheme
{
    internal static readonly Color Black = new Color(0,0,0,.76f);
    internal static readonly Color Shade = new Color(0,0,0,.20f);
    internal static readonly Color Red = new Color32(237,42,52,255);
    internal static readonly Color Rule = new Color32(224,34,45,155);
    internal static readonly Color White = Color.white;
    internal static readonly Color Secondary = new Color(1,1,1,.80f);
    internal static readonly Color Disabled = new Color(1,1,1,.53f);
    internal static readonly Color Division = new Color(1,1,1,.16f);

    internal static void Fill(Rect rect,Color color)
    {
        if(Event.current.type!=EventType.Repaint||rect.width<=0||rect.height<=0)return;
        var old=GUI.color;
        GUI.color=color;
        GUI.DrawTexture(rect,Texture2D.whiteTexture);
        GUI.color=old;
    }
    internal static void Border(Rect r,Color color,float width=1)
    {
        if(Event.current.type!=EventType.Repaint)return;
        // Align both sides to physical pixels even at fractional UI scales.
        float sx=Mathf.Max(.01f,Mathf.Abs(GUI.matrix.m00));
        float t=Mathf.Max(1,Mathf.Round(width*sx))/sx;
        Fill(new Rect(r.x,r.y,r.width,t),color);
        Fill(new Rect(r.x,r.yMax-t,r.width,t),color);
        Fill(new Rect(r.x,r.y+t,t,r.height-2*t),color);
        Fill(new Rect(r.xMax-t,r.y+t,t,r.height-2*t),color);
    }
    internal static void Window(Rect r)
    {
        Fill(r,Black);
        Border(r,Red,1.5f);
    }
    // The backbuffer copy must be full-size on D3D. A smaller destination
    // crops the screen instead of scaling it. The subsequent passes use
    // pooled textures and bilinear filtering, with no CPU pixel readback.
    static CommandBuffer copy;
    static void DisposeCopy()
    {
        Application.quitting-=DisposeCopy;
        copy?.Dispose();
        copy=null;
    }
    static void CopyScreen(RenderTexture target)
    {
        if(copy==null){
            copy=new CommandBuffer{name="Custom menu background"};
            Application.quitting+=DisposeCopy;
        }
        copy.Blit(BuiltinRenderTextureType.CameraTarget,target);
        copy.SetRenderTarget(BuiltinRenderTextureType.CameraTarget);
        try{Graphics.ExecuteCommandBuffer(copy);}
        finally{copy.Clear();}
    }
    static RenderTexture Temporary(int width,int height)
    {
        var rt=RenderTexture.GetTemporary(Mathf.Max(1,width),Mathf.Max(1,height),0,RenderTextureFormat.ARGB32);
        rt.filterMode=FilterMode.Bilinear;
        rt.wrapMode=TextureWrapMode.Clamp;
        return rt;
    }
    static void Resize(ref RenderTexture current,int width,int height)
    {
        var next=Temporary(width,height);
        try{Graphics.Blit(current,next);}
        catch{RenderTexture.ReleaseTemporary(next);throw;}
        RenderTexture.ReleaseTemporary(current);
        current=next;
    }
    // Only full menus request blur, never the racing HUD or its small prompts.
    // Both replay control panels can share one copy of the scene.
    internal static void Glass(Rect r,Rect? second=null)
    {
        if(Event.current.type!=EventType.Repaint)return;
        var source=RenderTexture.active;
        int width=source?source.width:Screen.width,height=source?source.height:Screen.height;
        if(width<32||height<32||SystemInfo.graphicsDeviceType==GraphicsDeviceType.Null||
            !SystemInfo.SupportsRenderTextureFormat(RenderTextureFormat.ARGB32)){
            Window(r);
            if(second.HasValue)Window(second.Value);
            return;
        }
        RenderTexture blur=null;
        try{
            GL.PushMatrix();
            try{
                if(source){
                    blur=Temporary(width/2,height/2);
                    Graphics.Blit(source,blur);
                }else{
                    blur=Temporary(width,height);
                    CopyScreen(blur);
                    Resize(ref blur,width/2,height/2);
                }
                int steps=height>=1440?5:height>=640?4:3;
                for(int i=2;i<=steps;i++)Resize(ref blur,width>>i,height>>i);
                for(int i=steps-1;i>=steps-2;i--)Resize(ref blur,width>>i,height>>i);
            }finally{
                RenderTexture.active=source;
                GL.PopMatrix();
            }
            bool topDown=!source&&SystemInfo.graphicsUVStartsAtTop;
            DrawGlass(r,blur,width,height,topDown);
            if(second.HasValue)DrawGlass(second.Value,blur,width,height,topDown);
        }finally{
            if(blur!=null)RenderTexture.ReleaseTemporary(blur);
        }
    }
    static void DrawGlass(Rect r,RenderTexture image,int width,int height,bool topDown)
    {
        // GUI coordinates include each owner's translation and scale. Match the
        // pixels below the panel, even on ultrawide or off-center windows.
        var p=GUI.matrix.MultiplyPoint3x4(r.position);
        var size=GUI.matrix.MultiplyVector(r.size);
        float bottom=(p.y+size.y)/height;
        var uv=new Rect(p.x/width,topDown?bottom:1-bottom,size.x/width,(topDown?-size.y:size.y)/height);
        GUI.DrawTextureWithTexCoords(r,image,uv,false);
        Fill(r,new Color(0,0,0,.55f));
        Border(r,Red,1.5f);
    }
    internal static void Control(Rect r,bool selected=false,bool enabled=true,bool action=false,bool plain=false)
    {
        if(Event.current.type!=EventType.Repaint)return;
        bool hover=enabled&&GUI.enabled&&r.Contains(Event.current.mousePosition);
        if(selected){
            Fill(r,new Color(0,0,0,.34f));
            Border(r,Red,2);
        }else if(hover){
            Fill(r,new Color(1,1,1,.08f));
            Border(r,Red);
        }else if(!plain){
            Fill(r,Shade);
            Border(r,action&&enabled?Rule:Division);
        }
    }
    internal static GUIStyle Type(int size,FontStyle weight=FontStyle.Normal,TextAnchor alignment=TextAnchor.MiddleLeft)
    {
        var style=new GUIStyle(GUI.skin.label){
            fontSize=size,fontStyle=weight,alignment=alignment,clipping=TextClipping.Clip,
            wordWrap=false,richText=false,padding=new RectOffset()
        };
        style.normal.textColor=Color.white;
        return style;
    }
    internal static void Text(Rect r,string text,GUIStyle style,Color color,bool translate=true)
    {
        var before=GUI.contentColor;GUI.contentColor=color;
        try{Idas3MenuLocalization.Label(r,text,style,translate);}
        finally{GUI.contentColor=before;}
    }
    internal static bool Button(Rect r,string text,GUIStyle style,bool selected=false,bool action=false,bool plain=false,bool translate=true)
    {
        Control(r,selected,GUI.enabled,action,plain);
        Text(new Rect(r.x+3,r.y,r.width-6,r.height),text,style,GUI.enabled?White:Disabled,translate);
        return GUI.Button(r,GUIContent.none,GUIStyle.none);
    }
    static GUIStyle track,thumb;
    internal static float Slider(Rect r,float value,float min,float max)
    {
        if(track==null){
            track=new GUIStyle{margin=new RectOffset(),padding=new RectOffset()};
            thumb=new GUIStyle{fixedWidth=8,fixedHeight=14,margin=new RectOffset()};
        }
        float next=GUI.HorizontalSlider(r,value,min,max,track,thumb);
        float x=r.x+4,y=r.center.y,length=r.width-8;
        float fill=length*Mathf.InverseLerp(min,max,next);
        Fill(new Rect(x,y-1,length,2),new Color(1,1,1,.30f));
        Fill(new Rect(x,y-1,fill,2),Red);
        Fill(new Rect(x+fill-3,y-7,6,14),White);
        return next;
    }
}
