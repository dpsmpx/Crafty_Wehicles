package com.dpsmpx.craftyvehicles.nativepreview;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.Arrays;
public final class AudioSamplesTest {
    private static void check(boolean v){if(!v)throw new AssertionError();}
    public static void main(String[] args){
        for(int id=0;id<AudioSamples.COUNT;id++){
            byte[] wave=AudioSamples.wav(id);
            ByteBuffer b=ByteBuffer.wrap(wave).order(ByteOrder.LITTLE_ENDIAN);
            check(b.getInt(0)==0x46464952&&b.getInt(4)==wave.length-8&&b.getInt(8)==0x45564157);
            check(b.getInt(24)==AudioSamples.RATE&&b.getShort(22)==1&&b.getShort(34)==16&&b.getInt(40)==wave.length-44);
            check(wave.length<=16044&&Arrays.equals(wave,AudioSamples.wav(id)));
            boolean audible=false;for(int p=44;p<wave.length;p+=2){int sample=b.getShort(p);check(Math.abs(sample)<=20000);audible|=sample!=0;}check(audible);
        }
        check(AudioSamples.cues((76<<8)|19)==19&&AudioSamples.engine((76<<8)|19)==76);
        int packed=128|32|(72<<8)|(90<<15)|(25<<22);
        check(AudioSamples.cues(packed)==160&&AudioSamples.engine(packed)==72);
        check(AudioSamples.remoteGain(packed)==90&&AudioSamples.remotePan(packed)==25);
        check(AudioSamples.stereoLeft(0)==1&&AudioSamples.stereoRight(0)==0);
        check(AudioSamples.stereoLeft(50)==1&&AudioSamples.stereoRight(50)==1);
        check(AudioSamples.stereoLeft(100)==0&&AudioSamples.stereoRight(100)==1);
        long motion=(65L<<29)|(80L<<36)|(95L<<43)|(2L<<50)|(31L<<52)|(15L<<57);
        check(AudioSamples.rolling(motion)==65&&AudioSamples.rollingGain(motion)==80&&AudioSamples.rollingPan(motion)==95);
        check(AudioSamples.remoteEquipment(motion)==2&&AudioSamples.equipmentGain(motion)==100&&AudioSamples.equipmentPan(motion)==48);
        check(AudioSamples.cues(motion)==0&&AudioSamples.engine(motion)==0);
        check(AudioSamples.engine(-1)==100&&AudioSamples.clamp(-2,0,100)==0);
        check(AudioSamples.pitch(0)<AudioSamples.pitch(100)&&AudioSamples.gain(0)<AudioSamples.gain(100));
        check(AudioSamples.playbackRate(1,0.5f)==0.5f&&AudioSamples.playbackRate(1.5f,2)==2&&AudioSamples.playbackRate(0.65f,0.5f)==0.5f);
        check(AudioSamples.eventsOnly(motion|packed)==((motion|packed)&~((127L<<8)|(((1L<<21)-1)<<29))));
        try{AudioSamples.wav(AudioSamples.COUNT);throw new AssertionError();}catch(IllegalArgumentException expected){}
    }
}
