package com.dpsmpx.craftyvehicles.renderprobe;
import android.app.Activity;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.os.Bundle;
import android.opengl.GLSurfaceView;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.concurrent.Executors;
import java.util.concurrent.ScheduledExecutorService;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;
import javax.microedition.khronos.egl.*;
import javax.microedition.khronos.opengles.GL10;

public final class ProbeActivity extends Activity {
    static { System.loadLibrary("cv_renderer"); }
    private static native String initialize(byte[] fixture, byte[] replay, int samples);
    private static native void resize(int width, int height);
    private static native String validatePcf();
    private static native String draw(double elapsed, int phase, boolean report, boolean measure);
    private static native boolean beginLive(int generation);
    private static native boolean submitLive(byte[] packet);
    private static final int PACKET_BYTES=400, REPLAY_TICKS=480, POSE_HZ=120;
    private static final AtomicInteger NEXT_GENERATION=new AtomicInteger();
    private ScheduledExecutorService producer;
    private volatile boolean resumed;
    private byte[] livePackets;
    private synchronized boolean startProducer() {
        if(!resumed)return false;
        if(producer!=null)return true;
        final int generation=NEXT_GENERATION.incrementAndGet();
        if(generation<=0||!beginLive(generation)){log("Live mailbox generation rejected");return false;}
        final long epoch=System.nanoTime();
        final byte[] packet=new byte[PACKET_BYTES];
        final ByteBuffer header=ByteBuffer.wrap(packet).order(ByteOrder.LITTLE_ENDIAN);
        final long[] lastTick={-1};
        producer=Executors.newSingleThreadScheduledExecutor(r->{
            Thread t=new Thread(r,"CV-PoseProducer");
            t.setDaemon(true);
            return t;
        });
        producer.scheduleAtFixedRate(()->{
            long tick=(System.nanoTime()-epoch)*POSE_HZ/1_000_000_000L;
            if(tick<=lastTick[0]||tick>=Integer.MAX_VALUE)return;
            lastTick[0]=tick;
            int index=(int)(tick%REPLAY_TICKS);
            System.arraycopy(livePackets,index*PACKET_BYTES,packet,0,PACKET_BYTES);
            // Preserve the Godot matrix bytes; assign the current stream epoch
            // and monotonic sequence, even when the recorded drive loops.
            header.putInt(4,generation);
            header.putInt(8,(int)tick);
            if(!submitLive(packet)&&!Thread.currentThread().isInterrupted())
                android.util.Log.w("CVNative","Pose packet rejected: generation="+generation+" sequence="+tick);
        },0,1_000_000_000L/POSE_HZ,TimeUnit.NANOSECONDS);
        log("Live producer started: generation="+generation+" rate=120 Hz recorded Godot source");
        return true;
    }
    private synchronized void stopProducer(){
        if(producer!=null){producer.shutdownNow();producer=null;}
    }
    private GLSurfaceView view;
    private TextView status;
    private final StringBuilder journal=new StringBuilder("Crafty Vehicles native renderer probe alpha.16\nStarter geometry and recorded Godot physics at 120 Hz; separate Android producer and GLES consumer through CVL1/JNI. No interactive solver or game UI.\nPCF4 vs PCF4+conservative camera frustum culling ABBA: 4 blocks of 4s warmup + 18s measured; same orbit. Pixel comparison before timing. -1 GPU means unavailable.\n");
    private void log(String s) {
        synchronized(journal) { journal.append(s).append('\n'); }
        android.util.Log.i("CVNative",s);
        runOnUiThread(()->status.setText(s));
    }
    private static int attr(EGL10 egl,EGLDisplay d,EGLConfig c,int k) {
        int[] v=new int[1]; return egl.eglGetConfigAttrib(d,c,k,v)?v[0]:-1;
    }
    private int selectedSamples=0;
    private EGLConfig select(EGL10 egl,EGLDisplay display) {
        int[] spec={0x3040,0x40,EGL10.EGL_SURFACE_TYPE,EGL10.EGL_WINDOW_BIT,
            EGL10.EGL_RED_SIZE,8,EGL10.EGL_GREEN_SIZE,8,EGL10.EGL_BLUE_SIZE,8,EGL10.EGL_DEPTH_SIZE,24,
            EGL10.EGL_NONE};
        int[] n={0};
        if(!egl.eglChooseConfig(display,spec,null,0,n)||n[0]==0) throw new IllegalStateException("No ES3 config");
        EGLConfig[] configs=new EGLConfig[n[0]];
        egl.eglChooseConfig(display,spec,configs,configs.length,n);
        EGLConfig best=null; int score=Integer.MAX_VALUE;
        for(EGLConfig c:configs) {
            if((attr(egl,display,c,0x3040)&0x40)==0) continue;
            int samples=attr(egl,display,c,EGL10.EGL_SAMPLES);
            if(samples<2 || attr(egl,display,c,EGL10.EGL_SAMPLE_BUFFERS)<1) continue;
            int cost=(samples-2)*1000+Math.abs(attr(egl,display,c,EGL10.EGL_DEPTH_SIZE)-24);
            if(cost<score){score=cost;best=c;selectedSamples=samples;}
        }
        if(best==null) throw new IllegalStateException("No >=2x MSAA ES3 window config; benchmark unsupported");
        return best;
    }
    @Override public void onCreate(Bundle b) {
        super.onCreate(b);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().getDecorView().setSystemUiVisibility(5894|1024|512);
        android.view.Display d=getWindowManager().getDefaultDisplay();
        WindowManager.LayoutParams lp=getWindow().getAttributes();
        Display.Mode current=d.getMode(),best=current;
        for(Display.Mode m:d.getSupportedModes()) if(m.getPhysicalWidth()==current.getPhysicalWidth()&&m.getPhysicalHeight()==current.getPhysicalHeight()&&m.getRefreshRate()>best.getRefreshRate())best=m;
        lp.preferredDisplayModeId=best.getModeId();getWindow().setAttributes(lp);
        FrameLayout root=new FrameLayout(this);
        status=new TextView(this); status.setTextColor(0xffffffff); status.setBackgroundColor(0x99000000);status.setTextSize(15);
        view=new GLSurfaceView(this);
        view.setEGLContextClientVersion(3);
        view.setEGLConfigChooser((egl,display)->select(egl,display));
        byte[] fixture;
        try(InputStream in=getAssets().open("fixture.bin");ByteArrayOutputStream out=new ByteArrayOutputStream()){
            byte[] buf=new byte[16384];int n;while((n=in.read(buf))!=-1)out.write(buf,0,n);fixture=out.toByteArray();
        }catch(IOException e){throw new IllegalStateException(e);}
        final byte[] data=fixture;
        final byte[] poses;
        try(InputStream in=getAssets().open("replay.bin");ByteArrayOutputStream out=new ByteArrayOutputStream()){
            byte[] buf=new byte[16384];int n;while((n=in.read(buf))!=-1)out.write(buf,0,n);poses=out.toByteArray();
        }catch(IOException e){throw new IllegalStateException(e);}
        try(InputStream in=getAssets().open("live_frames.bin");ByteArrayOutputStream out=new ByteArrayOutputStream()){
            byte[] buf=new byte[16384];int n;while((n=in.read(buf))!=-1)out.write(buf,0,n);livePackets=out.toByteArray();
        }catch(IOException e){throw new IllegalStateException(e);}
        if(livePackets.length!=(REPLAY_TICKS+1)*PACKET_BYTES)throw new IllegalStateException("Invalid live frame asset size");
        view.setRenderer(new GLSurfaceView.Renderer(){
            long start,last,window;int frames,previousPhase=-1;double worst;double total;
            boolean measuring,done;
            boolean ready;
            public void onSurfaceCreated(GL10 unused,EGLConfig config){
                stopProducer();
                String result=initialize(data,poses,selectedSamples);
                ready=result.startsWith("OK ");
                log(result);
                start=last=window=System.nanoTime();frames=0;worst=total=0;previousPhase=-1;measuring=done=false;
            }
            public void onSurfaceChanged(GL10 unused,int w,int h){
                stopProducer();
                if(ready)resize(w,h);
                log("Surface "+w+"x"+h+" display_hz="+getWindowManager().getDefaultDisplay().getRefreshRate()+" requested_samples="+selectedSamples);
                if(ready){
                    log("Checking full-resolution pixel parity (outside benchmark)...");
                    log(validatePcf());
                    start=last=window=System.nanoTime();frames=0;worst=total=0;previousPhase=-1;measuring=done=false;
                }
            }
            public void onDrawFrame(GL10 unused){
                if(!ready)return;
                long now=System.nanoTime();
                double elapsed=(now-start)/1e9;
                if(elapsed>=88){
                    if(!done){
                        done=true;window=last=now;frames=0;worst=total=0;
                        log("A/B complete. Starting separate 120 Hz pose producer.");
                    }
                    if(!startProducer())return;
                    double ms=(now-last)/1e6;last=now;
                    if(ms>500){window=now;frames=0;worst=total=0;}
                    else if(ms>0){frames++;total+=ms;worst=Math.max(worst,ms);}
                    boolean report=now-window>=2_000_000_000L;
                    String result=draw(elapsed-88,8,report,true);
                    if("live_waiting_for_frame".equals(result)){draw(0,7,false,false);return;}
                    if(report){
                        log(String.format(java.util.Locale.US,"[CVNative] live_bridge fps=%.2f mean_interval_ms=%.3f worst_ms=%.3f %s",
                            frames*1e9/(now-window),total/Math.max(1,frames),worst,result));
                        window=now;frames=0;worst=total=0;
                    }
                    return;
                }
                int block=Math.min(3,(int)(elapsed/22));
                int phase=(block==0||block==3)?2:5;
                String name=phase==2?"pcf4":"pcf4_frustum";
                double local=elapsed-block*22;
                boolean measure=local>=4;
                if(block!=previousPhase||measure!=measuring){
                    window=last=now;frames=0;worst=total=0;
                    previousPhase=block;measuring=measure;
                    log("block="+(block+1)+" phase="+name+" "+(measure?"measurement":"warmup"));
                }
                double ms=(now-last)/1e6;last=now;
                if(ms>500){window=now;frames=0;worst=total=0;}
                else if(measure&&ms>0){frames++;total+=ms;worst=Math.max(worst,ms);}
                boolean report=measure&&now-window>=2_000_000_000L;
                // Repeat exactly the same elapsed-time orbit in each phase.
                String result=draw(measure?2*(local-4):0,phase,report,measure);
                if(report){
                    log(String.format(java.util.Locale.US,"[CVNative] block=%d phase=%s orbit=%.2fs fps=%.2f mean_interval_ms=%.3f worst_ms=%.3f %s",
                         block+1,name,2*(local-4),frames*1e9/(now-window),total/Math.max(1,frames),worst,result));
                    window=now;frames=0;worst=total=0;
                }
            }
        });
        root.addView(view,new FrameLayout.LayoutParams(-1,-1));
        FrameLayout.LayoutParams sp=new FrameLayout.LayoutParams(-1,-2,Gravity.TOP);root.addView(status,sp);
        Button copy=new Button(this);copy.setText("Copy full log / Копировать лог");
        FrameLayout.LayoutParams cp=new FrameLayout.LayoutParams(-2,-2,Gravity.BOTTOM|Gravity.RIGHT);root.addView(copy,cp);
        copy.setOnClickListener(v->{String s; synchronized(journal){s=journal.toString();}
            ((ClipboardManager)getSystemService(CLIPBOARD_SERVICE)).setPrimaryClip(ClipData.newPlainText("CV Native log",s));
            Toast.makeText(this,"Log copied",Toast.LENGTH_SHORT).show();});
        setContentView(root);
        view.getHolder().addCallback(new SurfaceHolder.Callback(){
            public void surfaceCreated(SurfaceHolder holder){if(android.os.Build.VERSION.SDK_INT>=30)holder.getSurface().setFrameRate(120f,Surface.FRAME_RATE_COMPATIBILITY_DEFAULT);}
            public void surfaceChanged(SurfaceHolder h,int f,int w,int z){}
            public void surfaceDestroyed(SurfaceHolder h){}
        });
    }
    @Override protected void onPause(){resumed=false;stopProducer();super.onPause();view.onPause();}
    @Override protected void onResume(){super.onResume();resumed=true;view.onResume();}
    @Override protected void onDestroy(){resumed=false;stopProducer();super.onDestroy();}
}
