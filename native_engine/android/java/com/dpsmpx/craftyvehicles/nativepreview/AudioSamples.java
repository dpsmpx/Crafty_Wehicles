package com.dpsmpx.craftyvehicles.nativepreview;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;

// Pure Java, deterministic original mono PCM assets. No external files or licenses.
final class AudioSamples {
    static final int RATE=16000, ENGINE=0, PULSE=1, IMPACT=2, GOAL=3, SUCCESS=4, FAILURE=5, COUNT=6;
    static int clamp(int value,int low,int high){return Math.max(low,Math.min(high,value));}
    static int engine(int sample){return clamp(sample>>>8,0,100);}
    static int cues(int sample){return sample&31;}
    static float pitch(int level){return 0.65f+0.009f*clamp(level,0,100);}
    static float gain(int level){return 0.12f+0.38f*clamp(level,0,100)/100f;}
    static byte[] wav(int id){
        if(id<0||id>=COUNT)throw new IllegalArgumentException("sound");
        int count=id==ENGINE?RATE/2:id==SUCCESS||id==FAILURE?RATE/2:RATE/5;
        ByteBuffer b=ByteBuffer.allocate(44+count*2).order(ByteOrder.LITTLE_ENDIAN);
        b.putInt(0x46464952).putInt(36+count*2).putInt(0x45564157);
        b.putInt(0x20746d66).putInt(16).putShort((short)1).putShort((short)1).putInt(RATE).putInt(RATE*2).putShort((short)2).putShort((short)16);
        b.putInt(0x61746164).putInt(count*2);
        int noise=0x5a17;
        for(int i=0;i<count;i++){
            double t=(double)i/RATE,u=(double)i/count;
            double env=Math.min(1,i/80.0)*Math.min(1,(count-1-i)/120.0)*(1-u);
            double wave;
            switch(id){
                case ENGINE: wave=0.45*Math.sin(2*Math.PI*72*t)+0.25*Math.sin(2*Math.PI*144*t)+0.12*Math.sin(2*Math.PI*216*t);env=1;break;
                case PULSE: wave=Math.sin(2*Math.PI*(730*t-1100*t*t));break;
                case IMPACT: noise=noise*1664525+1013904223;wave=0.65*((noise>>>16)/32767.5-1)+0.25*Math.sin(2*Math.PI*90*t);break;
                case GOAL: wave=Math.sin(2*Math.PI*(u<0.5?660:880)*t);break;
                case SUCCESS: wave=Math.sin(2*Math.PI*(u<0.33?523:u<0.66?659:784)*t);break;
                default: wave=Math.sin(2*Math.PI*(u<0.5?330:220)*t);break;
            }
            b.putShort((short)Math.round(Math.max(-1,Math.min(1,wave*env))*20000));
        }
        return b.array();
    }
}
