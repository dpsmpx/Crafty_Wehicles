package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.SharedPreferences;
import java.io.FileOutputStream;
import java.nio.charset.StandardCharsets;
import android.os.Bundle;
import android.opengl.GLSurfaceView;
import android.view.*;
import android.widget.*;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

// Separate development app: does not replace the production Godot package.
public final class NativeActivity extends Activity {
    static { System.loadLibrary("cv_native"); }
    private static native long create(boolean prerelease);
    private static native void destroy(long handle);
    private static native String surface(long handle);
    private static native String frame(long handle,int w,int h,float throttle,float steer,boolean brake,
        float yaw,float pitch,float zoom,boolean coil,boolean reset,boolean extended,int fpsCap,boolean vsync);
    private static native String exportJournal(long handle);
    private long handle;
    private GLSurfaceView view;
    private TextView status;
    private boolean paused=true;
    private volatile boolean forward,reverse,left,right,braking,coil,extended=true,vsync;
    private volatile int fpsCap;
    private SharedPreferences prefs;
    private final boolean prerelease=true;
    private final Object cameraLock=new Object();
    private float yaw,pitch,zoom=1,lastX,lastY;
    private boolean reset=true;
    private void update(String s){
        if(s!=null)runOnUiThread(()->{if(!isFinishing())status.setText(s);});
    }
    private Button hold(String text,java.util.function.Consumer<Boolean> action){
        Button b=new Button(this);b.setText(text);
        b.setOnTouchListener((v,e)->{
            int a=e.getActionMasked();
            if(a==MotionEvent.ACTION_DOWN)action.accept(true);
            if(a==MotionEvent.ACTION_UP||a==MotionEvent.ACTION_CANCEL)action.accept(false);
            return true;
        });return b;
    }
    private Button toggle(String text,Runnable action){
        Button b=new Button(this);b.setText(text);b.setOnClickListener(v->action.run());return b;
    }
    private void saveSettings(){
        prefs.edit().putBoolean("coil",coil).putBoolean("extended",extended).putBoolean("vsync",vsync).putInt("fpsCap",fpsCap).apply();
    }
    private void resetTiming(){synchronized(cameraLock){reset=true;}}
    private void settings(){
        final String[] caps={"Unlimited","30","60","90","120","144"};
        final int[] values={0,30,60,90,120,144};
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);
        TextView label=new TextView(this);label.setText("FPS limit");form.addView(label);
        Spinner spinner=new Spinner(this);
        spinner.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,caps));
        int selected=0;for(int i=0;i<values.length;i++)if(values[i]==fpsCap)selected=i;
        spinner.setSelection(selected);form.addView(spinner);
        CheckBox sync=new CheckBox(this);sync.setText("Request VSync");sync.setChecked(vsync);form.addView(sync);
        CheckBox detail=new CheckBox(this);detail.setText("Extended diagnostics");detail.setChecked(extended);form.addView(detail);
        CheckBox spiral=new CheckBox(this);spiral.setText("Detailed coil springs");spiral.setChecked(coil);form.addView(spiral);
        new AlertDialog.Builder(this).setTitle("Graphics and diagnostics").setView(form)
            .setPositiveButton("Apply",(d,w)->{
                fpsCap=values[spinner.getSelectedItemPosition()];vsync=sync.isChecked();extended=detail.isChecked();coil=spiral.isChecked();
                saveSettings();resetTiming();
            }).setNegativeButton("Cancel",null).setNeutralButton("Defaults",(d,w)->{
                fpsCap=prerelease?0:120;vsync=!prerelease;extended=prerelease;coil=false;saveSettings();resetTiming();
            }).show();
    }
    private void saveJournal(boolean copy){
        if(handle==0)return;
        String report=exportJournal(handle);
        // Bounded private file, rewritten rather than unbounded append.
        try(FileOutputStream file=openFileOutput("native-diagnostics.txt",MODE_PRIVATE)){
            file.write(report.getBytes(StandardCharsets.UTF_8));
            if(copy){
                ClipboardManager cm=(ClipboardManager)getSystemService(CLIPBOARD_SERVICE);
                cm.setPrimaryClip(ClipData.newPlainText("Crafty Vehicles diagnostics",report));
                Toast.makeText(this,"Report copied and saved",Toast.LENGTH_SHORT).show();
            }
        }catch(java.io.IOException e){
            android.util.Log.e("CVNative","Journal save failed",e);
            if(copy)Toast.makeText(this,"Report save failed",Toast.LENGTH_SHORT).show();
        }
    }
    @Override public void onCreate(Bundle state){
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().getDecorView().setSystemUiVisibility(5894|1024|512);
        // Current shell is a development preview. Release uses an explicit
        // distribution channel, not the Java or CMake debug flag.
        prefs=getSharedPreferences("native_settings",MODE_PRIVATE);
        coil=prefs.getBoolean("coil",false);extended=prefs.getBoolean("extended",prerelease);
        vsync=prefs.getBoolean("vsync",!prerelease);fpsCap=prefs.getInt("fpsCap",prerelease?0:120);
        handle=create(prerelease);
        FrameLayout root=new FrameLayout(this);
        status=new TextView(this);status.setTextColor(0xffffffff);status.setBackgroundColor(0x99000000);
        status.setTextSize(13);status.setText("Initializing native scene");
        view=new GLSurfaceView(this);
        view.setEGLContextClientVersion(3);
        view.setEGLConfigChooser(8,8,8,0,24,0);
        view.setPreserveEGLContextOnPause(false);
        view.setRenderer(new GLSurfaceView.Renderer(){
            private int width,height;
            private boolean ready;
            @Override public void onSurfaceCreated(GL10 unused,EGLConfig config){
                String s=surface(handle);ready=s.startsWith("OK ");update(s);
            }
            @Override public void onSurfaceChanged(GL10 unused,int w,int h){width=w;height=h;}
            @Override public void onDrawFrame(GL10 unused){
                if(!ready||width<=0||height<=0)return;
                float y,p,z;boolean restart;
                synchronized(cameraLock){y=yaw;p=pitch;z=zoom;yaw=pitch=0;zoom=1;restart=reset;reset=false;}
                String s=frame(handle,width,height,(forward?1:0)-(reverse?1:0),(right?1:0)-(left?1:0),braking,y,p,z,coil,restart,extended,fpsCap,vsync);
                if(s!=null&&s.startsWith("ERROR:"))ready=false;
                update(s);
            }
        });
        view.setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);
        view.setOnTouchListener((v,e)->{
            int a=e.getActionMasked();
            if(a==MotionEvent.ACTION_DOWN){lastX=e.getX();lastY=e.getY();return true;}
            if(a==MotionEvent.ACTION_MOVE&&e.getPointerCount()==1){
                synchronized(cameraLock){yaw+=(lastX-e.getX())*0.006f;pitch+=(e.getY()-lastY)*0.004f;}
                lastX=e.getX();lastY=e.getY();
            }
            return true;
        });
        root.addView(view,new FrameLayout.LayoutParams(-1,-1));
        root.addView(status,new FrameLayout.LayoutParams(-2,-2,Gravity.TOP|Gravity.START));
        LinearLayout drive=new LinearLayout(this);
        drive.addView(hold("LEFT",b->left=b));drive.addView(hold("RIGHT",b->right=b));
        root.addView(drive,new FrameLayout.LayoutParams(-2,-2,Gravity.BOTTOM|Gravity.START));
        LinearLayout pedals=new LinearLayout(this);
        pedals.addView(hold("REVERSE",b->reverse=b));pedals.addView(hold("BRAKE",b->braking=b));pedals.addView(hold("DRIVE",b->forward=b));
        root.addView(pedals,new FrameLayout.LayoutParams(-2,-2,Gravity.BOTTOM|Gravity.END));
        LinearLayout options=new LinearLayout(this);
        options.addView(toggle("SPRING",()->{coil=!coil;saveSettings();resetTiming();}));options.addView(toggle("+",()->{synchronized(cameraLock){zoom*=0.85f;}}));
        options.addView(toggle("-",()->{synchronized(cameraLock){zoom*=1.18f;}}));
        options.addView(toggle("SETTINGS",()->settings()));
        options.addView(toggle("COPY LOG",()->saveJournal(true)));
        root.addView(options,new FrameLayout.LayoutParams(-2,-2,Gravity.TOP|Gravity.END));
        setContentView(root);
        if(handle==0)status.setText("ERROR: demo creation");
    }
    @Override protected void onResume(){
        super.onResume();synchronized(cameraLock){reset=true;}paused=false;view.onResume();
    }
    @Override protected void onPause(){
        forward=reverse=left=right=braking=false;
        view.onPause();paused=true;saveJournal(false);super.onPause();
    }
    @Override protected void onDestroy(){
        if(!paused){view.onPause();paused=true;}
        long h=handle;handle=0;if(h!=0)destroy(h);
        super.onDestroy();
    }
}
