package com.dpsmpx.craftyvehicles.nativepreview;

import android.media.*;
import android.opengl.*;
import android.view.Surface;
import android.os.SystemClock;
import java.io.*;
import java.util.concurrent.atomic.AtomicBoolean;

// One foreground export at a time; codec surface owns its independent GLES3
// context. No screenshot or live App handle. Optional recorded HUD is composited before submit.
final class ReplayVideoExporter {
    private static native long open(byte[] archive);
    private static native boolean render(long owner,int width,int height,long time,boolean coil,boolean material,boolean texture,boolean models,boolean fxaa,int brightness,int msaa,double[] camera);
    private static native void close(long owner);
    private static native long[] context(long owner);
    private static native long[] audioTrack(long owner,long start,long end);
    static int muxFormat(ReplayVideoPlan plan){
        return plan.format==ReplayVideoPlan.WEBM?MediaMuxer.OutputFormat.MUXER_OUTPUT_WEBM:MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4;
    }
    private static int profile(ReplayVideoPlan plan){
        return plan.format==ReplayVideoPlan.HEVC?MediaCodecInfo.CodecProfileLevel.HEVCProfileMain:MediaCodecInfo.CodecProfileLevel.AVCProfileBaseline;
    }
    private static final AtomicBoolean BUSY=new AtomicBoolean();
    interface Progress {void update(int completed,int total);}
    static boolean acquire(){return BUSY.compareAndSet(false,true);}
    static void release(){BUSY.set(false);}
    static String encoder(ReplayVideoPlan plan){
        // HEVC Main requires explicit no-B-frame control for strict PTS ordering.
        if(!plan.supportedApi(android.os.Build.VERSION.SDK_INT))return null;
        for(MediaCodecInfo info:new MediaCodecList(MediaCodecList.REGULAR_CODECS).getCodecInfos()){
            if(!info.isEncoder())continue;
            try{
                MediaCodecInfo.CodecCapabilities caps=info.getCapabilitiesForType(plan.videoMime());
                boolean surface=false,profileSupported=plan.format==ReplayVideoPlan.WEBM;
                for(int format:caps.colorFormats)if(format==MediaCodecInfo.CodecCapabilities.COLOR_FormatSurface)surface=true;
                for(MediaCodecInfo.CodecProfileLevel profile:caps.profileLevels)
                    if(profile.profile==profile(plan))profileSupported=true;
                MediaCodecInfo.VideoCapabilities video=caps.getVideoCapabilities();
                if(surface&&profileSupported&&video!=null&&video.areSizeAndRateSupported(plan.width,plan.height,plan.fps)&&video.getBitrateRange().contains(plan.bitrate))return info.getName();
            }catch(RuntimeException ex){/* another encoder may support the requested tuple */}
        }
        return null;
    }
    static void checkCancel(AtomicBoolean cancel)throws IOException{if(cancel.get())throw new InterruptedIOException("Cancelled");}
    private static final class Egl implements AutoCloseable {
        EGLDisplay display=EGL14.EGL_NO_DISPLAY;
        EGLContext context=EGL14.EGL_NO_CONTEXT;
        EGLSurface surface=EGL14.EGL_NO_SURFACE;
        boolean initialized;
        void open(Surface input)throws IOException{
            display=EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY);
            if(display==EGL14.EGL_NO_DISPLAY||!EGL14.eglInitialize(display,new int[2],0,new int[2],0))throw new IOException("EGL initialize");
            initialized=true;
            EGLConfig[] configs=new EGLConfig[1];int[] count=new int[1];
            int[] attrs={EGL14.EGL_SURFACE_TYPE,EGL14.EGL_WINDOW_BIT,EGL14.EGL_RENDERABLE_TYPE,0x40,
                EGL14.EGL_RED_SIZE,8,EGL14.EGL_GREEN_SIZE,8,EGL14.EGL_BLUE_SIZE,8,EGL14.EGL_DEPTH_SIZE,16,
                0x3142,1,EGL14.EGL_NONE};
            if(!EGL14.eglChooseConfig(display,attrs,0,configs,0,1,count,0)||count[0]==0)throw new IOException("Recordable GLES3 config");
            context=EGL14.eglCreateContext(display,configs[0],EGL14.EGL_NO_CONTEXT,new int[]{EGL14.EGL_CONTEXT_CLIENT_VERSION,3,EGL14.EGL_NONE},0);
            if(context==EGL14.EGL_NO_CONTEXT)throw new IOException("EGL context");
            surface=EGL14.eglCreateWindowSurface(display,configs[0],input,new int[]{EGL14.EGL_NONE},0);
            if(surface==EGL14.EGL_NO_SURFACE||!EGL14.eglMakeCurrent(display,surface,surface,context))throw new IOException("Encoder surface");
        }
        void submit(long pts)throws IOException{
            if(!EGLExt.eglPresentationTimeANDROID(display,surface,pts*1000L)||!EGL14.eglSwapBuffers(display,surface))throw new IOException("Encoder frame");
        }
        @Override public void close(){
            if(initialized){
                EGL14.eglMakeCurrent(display,EGL14.EGL_NO_SURFACE,EGL14.EGL_NO_SURFACE,EGL14.EGL_NO_CONTEXT);
                if(surface!=EGL14.EGL_NO_SURFACE)EGL14.eglDestroySurface(display,surface);
                if(context!=EGL14.EGL_NO_CONTEXT)EGL14.eglDestroyContext(display,context);
                EGL14.eglTerminate(display);
            }
            EGL14.eglReleaseThread();
        }
    }
    private static final class Drain {
        final MediaCodec codec;final MediaMuxer mux;final File file;
        final MediaCodec.BufferInfo info=new MediaCodec.BufferInfo();
        int track=-1,samples;boolean started,eos;long lastPts=-1,bytes;
        Drain(MediaCodec codec,MediaMuxer mux,File file){this.codec=codec;this.mux=mux;this.file=file;}
        void read(boolean end,AtomicBoolean cancel)throws IOException{
            long deadline=SystemClock.elapsedRealtime()+15000;
            for(;;){
                checkCancel(cancel);
                if(SystemClock.elapsedRealtime()>deadline)throw new IOException("Encoder drain timeout");
                int index=codec.dequeueOutputBuffer(info,end?10000:0);
                if(index==MediaCodec.INFO_TRY_AGAIN_LATER){if(!end)return;continue;}
                if(index==MediaCodec.INFO_OUTPUT_FORMAT_CHANGED){
                    if(started)throw new IOException("Repeated encoder format");
                    track=mux.addTrack(codec.getOutputFormat());mux.start();started=true;continue;
                }
                if(index<0)continue;
                try{
                    if((info.flags&MediaCodec.BUFFER_FLAG_CODEC_CONFIG)==0&&info.size>0){
                        java.nio.ByteBuffer buffer=codec.getOutputBuffer(index);
                        if(buffer==null||!started||info.presentationTimeUs<=lastPts)throw new IOException("Invalid encoded timestamp");
                        bytes+=info.size;
                        if(bytes>ReplayVideoPlan.MAX_FILE||file.length()>ReplayVideoPlan.MAX_FILE)throw new IOException("Video quota");
                        buffer.position(info.offset);buffer.limit(info.offset+info.size);
                        mux.writeSampleData(track,buffer,info);lastPts=info.presentationTimeUs;samples++;
                    }
                    eos=(info.flags&MediaCodec.BUFFER_FLAG_END_OF_STREAM)!=0;
                }finally{codec.releaseOutputBuffer(index,false);}
                if(eos)return;
            }
        }
    }
    static void encode(byte[] archive,ReplayVideoPlan plan,File file,AtomicBoolean cancel,Progress progress)throws IOException{
        if(file.getParentFile().getUsableSpace()<plan.reservedBytes())throw new IOException("Not enough video storage");
        if(!plan.supportedApi(android.os.Build.VERSION.SDK_INT)||encoder(plan)==null||
            (plan.audio&&ReplayAudioExport.encoder(plan)==null))throw new IOException("Unsupported codec combination");
        if(!plan.audio){
            encodeVideo(archive,plan,file,cancel,(done,total)->progress.update(done*98/100,total));
            ReplayVideoValidation.check(file,plan,cancel);progress.update(plan.frames,plan.frames);return;
        }
        File silent=null,audio=null;
        try{
            silent=File.createTempFile("cv-video-only-",plan.extension(),file.getParentFile());
            audio=File.createTempFile("cv-audio-only-",plan.extension(),file.getParentFile());
            long[] track=encodeVideo(archive,plan,silent,cancel,
                (done,total)->progress.update(done*90/100,total));
            checkCancel(cancel);
            ReplayAudioExport.encode(track,plan,audio,cancel);
            progress.update(plan.frames*95/100,plan.frames);
            ReplayAudioExport.combine(silent,audio,file,plan,cancel);
            ReplayVideoValidation.check(file,plan,cancel);
            progress.update(plan.frames,plan.frames);
        }finally{if(silent!=null)silent.delete();if(audio!=null)audio.delete();}
    }
    private static long[] encodeVideo(byte[] archive,ReplayVideoPlan plan,File file,AtomicBoolean cancel,Progress progress)throws IOException{
        String name=encoder(plan);if(name==null)throw new IOException("Unsupported encoder");
        MediaCodec codec=null;MediaMuxer mux=null;Surface input=null;Egl egl=new Egl();
        long owner=0;boolean codecStarted=false,muxFinished=false;
        ReplayHudOverlay hud=null;
        try{
            checkCancel(cancel);
            codec=MediaCodec.createByCodecName(name);
            MediaFormat format=MediaFormat.createVideoFormat(plan.videoMime(),plan.width,plan.height);
            format.setInteger(MediaFormat.KEY_COLOR_FORMAT,MediaCodecInfo.CodecCapabilities.COLOR_FormatSurface);
            if(plan.format!=ReplayVideoPlan.WEBM)format.setInteger(MediaFormat.KEY_PROFILE,profile(plan));
            if(plan.format==ReplayVideoPlan.HEVC)format.setInteger(MediaFormat.KEY_MAX_B_FRAMES,0);
            format.setInteger(MediaFormat.KEY_BIT_RATE,plan.bitrate);format.setInteger(MediaFormat.KEY_FRAME_RATE,plan.fps);
            format.setInteger(MediaFormat.KEY_I_FRAME_INTERVAL,1);
            codec.configure(format,null,null,MediaCodec.CONFIGURE_FLAG_ENCODE);
            input=codec.createInputSurface();codec.start();codecStarted=true;
            mux=new MediaMuxer(file.getAbsolutePath(),muxFormat(plan));
            Drain drain=new Drain(codec,mux,file);
            egl.open(input);owner=open(archive);
            if(owner==0)throw new IOException("Replay renderer unavailable");
            if(plan.hud)hud=new ReplayHudOverlay(plan.width,plan.height);
            for(int i=0;i<plan.frames;i++){
                checkCancel(cancel);drain.read(false,cancel);
                if(drain.eos||!render(owner,plan.width,plan.height,plan.sceneTime(i),plan.coil,plan.material,plan.texture,plan.models,plan.fxaa,plan.brightness,plan.msaa,plan.cameraPath.at(plan.sceneTime(i))))
                    throw new IOException("Replay render failed");
                if(hud!=null){
                    long[] values=context(owner);if(values==null)throw new IOException("Recorded HUD unavailable");
                    hud.draw(ReplayContextText.format(values,plan.russian));
                }
                egl.submit(plan.pts(i));drain.read(false,cancel);
                if(i%Math.max(1,plan.fps/4)==0)progress.update(i+1,plan.frames);
            }
            codec.signalEndOfInputStream();drain.read(true,cancel);
            if(!drain.eos||!drain.started||drain.samples!=plan.frames)throw new IOException("Incomplete video");
            mux.stop();muxFinished=true;
            if(file.length()<=0||file.length()>ReplayVideoPlan.MAX_FILE)throw new IOException("Video size");
            try(RandomAccessFile saved=new RandomAccessFile(file,"rw")){saved.getFD().sync();}
            progress.update(plan.frames,plan.frames);
            long[] track=plan.audio?audioTrack(owner,plan.start,plan.end):null;
            if(plan.audio&&track==null)throw new IOException("Audio schedule unavailable");
            return track;
        }finally{
            if(hud!=null)hud.close();
            if(owner!=0)close(owner);
            egl.close();
            if(codec!=null){if(codecStarted)try{codec.stop();}catch(RuntimeException ignored){}try{codec.release();}catch(RuntimeException ignored){}}
            if(input!=null)input.release();
            if(mux!=null)try{mux.release();}catch(RuntimeException ignored){}
            if(!muxFinished)file.delete();
        }
    }
}
