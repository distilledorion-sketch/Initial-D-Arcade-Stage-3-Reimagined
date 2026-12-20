using System;
using System.IO;
using UnityEngine;
using Object = UnityEngine.Object;

// One voice per local introduction. The source bank's sample rate, XACT gain,
// volume curve and wing pitch are already applied to the packed PCM.
internal sealed class Idas3Stage8AuraSound : IDisposable
{
    static readonly string[] Cues = {
        "race_start_aura", "race_start_aura_raikou", "race_start_aura_shakunetsu",
        "race_start_aura_senpuu", "race_start_aura_jaki", "race_start_aura_haou",
        "aura_wing_1", "aura_wing_1", "aura_wing_2", "aura_wing_3", "aura_wing", "aura_wing"
    };
    // Stage 8's captured mode 2 starts the actor at ticks 3, 6 or 11.
    // The one-shot fires strictly after a further 650 ms (wings 950 ms).
    internal static int CueTick(int id) => id>=6 ? 69 : id==4 ? 46 : 43;
    const int Rate=44100;
    readonly int first;
    AudioClip clip;
    AudioSource source;
    bool played;

    static void Validate(bool valid)
    {
        if(!valid)throw new InvalidDataException("Expected stereo 44.1 kHz PCM16 aura clip.");
    }

    static float[] Read(string path)
    {
        // The private importer writes canonical 44-byte WAV headers.
        using var r=new BinaryReader(File.OpenRead(path));
        long length=r.BaseStream.Length;
        Validate(length>44 && length<=44+Rate*4*10 && (length-44)%4==0);
        Validate(r.ReadUInt32()==0x46464952 && r.ReadUInt32()==length-8 && r.ReadUInt32()==0x45564157);
        Validate(r.ReadUInt32()==0x20746d66 && r.ReadUInt32()==16 && r.ReadUInt16()==1 && r.ReadUInt16()==2);
        Validate(r.ReadUInt32()==Rate && r.ReadUInt32()==Rate*4 && r.ReadUInt16()==4 && r.ReadUInt16()==16);
        Validate(r.ReadUInt32()==0x61746164 && r.ReadUInt32()==length-44);
        int count=(int)(length-44);
        var data=r.ReadBytes(count);
        Validate(data.Length==count);
        var samples=new float[count/2];
        int peak=0;
        for(int i=0;i<samples.Length;i++) {
            int v=unchecked((short)(data[i*2]|data[i*2+1]<<8));
            samples[i]=v*(1f/32768);
            peak=Math.Max(peak,Math.Abs(v));
        }
        Validate(peak>0);
        return samples;
    }

    internal Idas3Stage8AuraSound(GameObject owner,string folder,int id)
    {
        first=CueTick(id);
        try {
            string name=Cues[id];
            var samples=Read(Path.Combine(folder,"Sounds",name+".wav"));
            clip=AudioClip.Create(name,samples.Length/2,2,Rate,false);
            Validate(clip && clip.SetData(samples,0));
            // The main game's source filter replaces its buffer with the
            // native mix. This one-shot must live on a separate object.
            source=owner.AddComponent<AudioSource>();
            source.playOnAwake=false;
            source.loop=false;
            source.spatialBlend=0;
            source.dopplerLevel=0;
            source.clip=clip;
            source.mute=Idas3SceneGame.SilentTestOutput;
        } catch {
            Dispose();
            throw;
        }
    }

    internal void Stop()
    {
        if(source && played)source.Stop();
        played=false;
    }

    internal void Advance(int tick)
    {
        if(!source || tick<first || (played && !source.isPlaying))return;
        var mix=Idas3Native.ReadOptions();
        // Match the race effects bus (.45) and master headroom (.60).
        source.volume=Mathf.Clamp01(mix.masterGain*mix.effectsGain*.27f);
        if(played)return;
        played=true;
        int offset=Math.Max(0,tick-first)*(Rate/60);
        if(offset>=clip.samples)return;
        source.timeSamples=offset;
        source.Play();
        if(Idas3SceneGame.SilentTestOutput)
            Debug.Log("Stage8Aura sound "+clip.name+" tick="+tick+" start="+first+
                " samples="+clip.samples+" gain="+source.volume+" muted="+source.mute);
    }

    internal bool Tail()
    {
        if(!played || !source || !source.isPlaying)return false;
        Advance(first);
        return true;
    }

    public void Dispose()
    {
        Stop();
        if(source)Object.Destroy(source);
        if(clip)Object.Destroy(clip);
        source=null;
        clip=null;
    }
}