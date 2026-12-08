package com.dpsmpx.craftyvehicles.nativepreview;

import java.math.BigDecimal;

// Fixed-rate offline timeline. No dependency on display or wall clock.
final class ReplayVideoPlan {
    static final int[] WIDTH={640,1280,1920},HEIGHT={360,720,1080},FPS={24,30,60},BITRATE={2000000,4000000,8000000};
    static final long MAX_DURATION=120000000L,MAX_FILE=192L*1024*1024;
    static final int AVC=0,HEVC=1,WEBM=2;
    final int width,height,fps,bitrate,frames,format,msaa,brightness;
    final boolean fxaa,material,texture,models,coil;
    final long start,end;
    final boolean audio,hud,russian;
    final ReplayCameraPath cameraPath;
    ReplayVideoPlan(int resolution,int rate,int quality,long start,long end,long duration){
        this(resolution,rate,quality,start,end,duration,false);
    }
    ReplayVideoPlan(int resolution,int rate,int quality,long start,long end,long duration,boolean audio){
        this(resolution,rate,quality,start,end,duration,audio,AVC,0,100,false,false,false,false,false);
    }
    ReplayVideoPlan(int resolution,int rate,int quality,long start,long end,long duration,boolean audio,int format,int msaa,int brightness,
                    boolean fxaa,boolean material,boolean texture,boolean models,boolean coil){
        this(resolution,rate,quality,start,end,duration,audio,format,msaa,brightness,fxaa,material,texture,models,coil,ReplayCameraPath.EMPTY);
    }
    ReplayVideoPlan(int resolution,int rate,int quality,long start,long end,long duration,boolean audio,int format,int msaa,int brightness,
                    boolean fxaa,boolean material,boolean texture,boolean models,boolean coil,ReplayCameraPath cameraPath){
        this(resolution,rate,quality,start,end,duration,audio,format,msaa,brightness,fxaa,material,texture,models,coil,cameraPath,false,false);
    }
    ReplayVideoPlan(int resolution,int rate,int quality,long start,long end,long duration,boolean audio,int format,int msaa,int brightness,
                    boolean fxaa,boolean material,boolean texture,boolean models,boolean coil,ReplayCameraPath cameraPath,boolean hud,boolean russian){
        if(cameraPath==null||(cameraPath.size()>0&&cameraPath.time(cameraPath.size()-1)>duration)||format<AVC||format>WEBM||(msaa!=0&&msaa!=2&&msaa!=4)||brightness<80||brightness>120||
            resolution<0||resolution>=WIDTH.length||rate<0||rate>=FPS.length||quality<0||quality>=BITRATE.length||
            start<0||end<=start||end>duration||end-start>MAX_DURATION||duration>1800000000L)throw new IllegalArgumentException("Video range");
        width=WIDTH[resolution];height=HEIGHT[resolution];fps=FPS[rate];bitrate=BITRATE[quality];
        this.start=start;this.end=end;this.audio=audio;this.format=format;this.msaa=msaa;this.brightness=brightness;
        this.fxaa=fxaa;this.material=material;this.texture=texture;this.models=models;this.coil=coil;this.cameraPath=cameraPath;this.hud=hud;this.russian=russian;
        frames=(int)(((end-start)*fps+999999)/1000000);
    }
    String videoMime(){return format==HEVC?"video/hevc":format==WEBM?"video/x-vnd.on2.vp8":"video/avc";}
    String audioMime(){return format==WEBM?"audio/opus":"audio/mp4a-latm";}
    boolean opus(){return format==WEBM&&audio;}
    boolean supportedApi(int api){return api>=24&&(format!=HEVC||api>=29)&&(!opus()||api>=29);}
    // WebM quantizes timestamps to its timecode scale; allow at most
    // two milliseconds per frame, not accumulating drift.
    boolean videoTimestamp(int index,long actual){
        return index>=0&&index<frames&&actual>=0&&Math.abs(actual-pts(index))<=2000;
    }
    boolean audioTimestampRange(long first,long last){
        long duration=end-start;
        return first>=0&&first<=100000&&last>=first&&last>=Math.max(0,duration-150000)&&last<=duration+150000;
    }
    String documentMime(){return format==WEBM?"video/webm":"video/mp4";}
    String extension(){return format==WEBM?".webm":".mp4";}
    static long parseSeconds(String text){
        if(text==null||!text.matches("[0-9]{1,4}(?:[.,][0-9]{1,6})?"))throw new IllegalArgumentException("Time");
        return new BigDecimal(text.replace(',','.')).movePointRight(6).longValueExact();
    }
    static String seconds(long us){return BigDecimal.valueOf(us,6).stripTrailingZeros().toPlainString();}
    long pts(int i){if(i<0||i>=frames)throw new IllegalArgumentException("Frame");return i*1000000L/fps;}
    long sceneTime(int i){return start+pts(i);}
    long reservedBytes(){
        long video=Math.min(MAX_FILE,(end-start)*bitrate/8000000L+16L*1024*1024);
        return audio?video*2+8L*1024*1024:video;
    }
}
