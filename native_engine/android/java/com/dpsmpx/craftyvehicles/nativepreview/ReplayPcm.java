package com.dpsmpx.craftyvehicles.nativepreview;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.Arrays;

// Pure deterministic offline stereo PCM. Existing original game assets,
// exact recorded event timestamps, no SoundPool or wall-clock dependency.
final class ReplayPcm {
    static final int RATE=48000,CHANNELS=2,BITRATE=96000;
    private static final long FRESH=100000;
    private final long[] track;
    private final long start,end;
    private final short[][] waves=new short[AudioSamples.COUNT][];
    private final int[] cursor=new int[AudioSamples.COUNT];
    private final long[] lastCue=new long[AudioSamples.COUNT];
    private final float[] left=new float[AudioSamples.COUNT],right=new float[AudioSamples.COUNT];
    private int row;
    private long position,state,stamp=Long.MIN_VALUE;
    private double enginePhase,rollingPhase;
    ReplayPcm(long[] track,long start,long end){
        if(track==null||track.length%2!=0||track.length>4804||start<0||end<=start||end-start>120000000L)throw new IllegalArgumentException("Audio range");
        this.track=track.clone();this.start=start;this.end=end;
        long previous=-1;
        for(int i=0;i<track.length;i+=2){
            long time=track[i];
            if(time<=previous||time>=end||(i>0&&time<start)||track[i+1]<0||(track[i+1]>>>62)!=0)throw new IllegalArgumentException("Audio schedule");
            previous=time;
        }
        Arrays.fill(cursor,-1);Arrays.fill(lastCue,Long.MIN_VALUE);
        for(int i=0;i<waves.length;i++){
            byte[] wave=AudioSamples.wav(i);ByteBuffer input=ByteBuffer.wrap(wave).order(ByteOrder.LITTLE_ENDIAN);
            short[] pcm=new short[(wave.length-44)/2];
            for(int k=0;k<pcm.length;k++)pcm[k]=input.getShort(44+k*2);
            waves[i]=pcm;
        }
    }
    long frames(){return ((end-start)*RATE+999999)/1000000;}
    long position(){return position;}
    long pts(){return position*1000000L/RATE;}
    private void cue(int id,long time,float l,float r){
        if(lastCue[id]!=Long.MIN_VALUE&&time-lastCue[id]<180000)return;
        lastCue[id]=time;cursor[id]=0;left[id]=l;right[id]=r;
    }
    private void advance(long time){
        while(row<track.length&&track[row]<=time){
            stamp=track[row];state=track[row+1];row+=2;
            if(stamp<start)continue; // preceding state only, no historical cue
            int cues=AudioSamples.cues(state);if((cues&24)!=0)cues&=~4;
            for(int id=AudioSamples.PULSE;id<AudioSamples.COUNT;id++){
                if((cues&(1<<(id-1)))==0)continue;
                float gain=0.65f,l=gain,r=gain;
                if(id==AudioSamples.REMOTE_PULSE){
                    gain*=AudioSamples.remoteGain(state)/100f;
                    l=gain*AudioSamples.stereoLeft(AudioSamples.remotePan(state));
                    r=gain*AudioSamples.stereoRight(AudioSamples.remotePan(state));
                }
                cue(id,stamp,l,r);
            }
            int equipment=AudioSamples.remoteEquipment(state);
            if(equipment>=1&&equipment<=2&&AudioSamples.equipmentGain(state)>0&&(cues&24)==0){
                float gain=0.55f*AudioSamples.equipmentGain(state)/100f;
                cue(equipment==1?AudioSamples.COUPLING:AudioSamples.MECHANISM,stamp,
                    gain*AudioSamples.stereoLeft(AudioSamples.equipmentPan(state)),gain*AudioSamples.stereoRight(AudioSamples.equipmentPan(state)));
            }
        }
    }
    private static double wave(short[] source,double phase){
        int i=(int)phase;double fraction=phase-i;
        return source[i]+(source[(i+1)%source.length]-source[i])*fraction;
    }
    private static short pcm(double x){return (short)Math.round(Math.max(-32768,Math.min(32767,x)));}
    int write(ByteBuffer out,int requested){
        out.order(ByteOrder.LITTLE_ENDIAN);
        int n=(int)Math.min(Math.min(Math.max(0,requested),out.remaining()/4),frames()-position);
        for(int k=0;k<n;k++,position++){
            long time=start+position*1000000L/RATE;advance(time);
            double l=0,r=0;
            boolean fresh=stamp!=Long.MIN_VALUE&&time-stamp<=FRESH;
            int motor=fresh?AudioSamples.engine(state):0;
            if(motor>0){
                double v=wave(waves[0],enginePhase)*AudioSamples.gain(motor);l+=v;r+=v;
                enginePhase=(enginePhase+AudioSamples.pitch(motor)*AudioSamples.RATE/RATE)%waves[0].length;
            }else enginePhase=0;
            int rolling=fresh&&(AudioSamples.cues(state)&24)==0?AudioSamples.rolling(state):0;
            if(rolling>0&&AudioSamples.rollingGain(state)>0){
                double v=wave(waves[0],rollingPhase)*AudioSamples.gain(rolling)*AudioSamples.rollingGain(state)/100*0.55;
                l+=v*AudioSamples.stereoLeft(AudioSamples.rollingPan(state));r+=v*AudioSamples.stereoRight(AudioSamples.rollingPan(state));
                rollingPhase=(rollingPhase+AudioSamples.pitch(rolling)*AudioSamples.RATE/RATE)%waves[0].length;
            }else rollingPhase=0;
            for(int id=1;id<cursor.length;id++){
                if(cursor[id]<0)continue;
                double phase=(double)cursor[id]++*AudioSamples.RATE/RATE;
                if(phase>=waves[id].length){cursor[id]=-1;continue;}
                double v=wave(waves[id],phase);l+=v*left[id];r+=v*right[id];
            }
            out.putShort(pcm(l));out.putShort(pcm(r));
        }
        return n;
    }
}
