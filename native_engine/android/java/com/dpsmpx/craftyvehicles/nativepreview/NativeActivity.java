package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.SharedPreferences;
import java.io.FileOutputStream;
import java.nio.charset.StandardCharsets;
import android.os.Bundle;
import android.os.Build;
import android.graphics.Insets;
import android.graphics.Color;
import android.graphics.Typeface;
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
    private TextView status,fps;
    private FrameLayout hud;
    private ScrollView detailsScroll;
    private final ControlState controls=new ControlState();
    private final java.util.ArrayList<Button> driveButtons=new java.util.ArrayList<>();
    private boolean paused=true;
    private volatile boolean coil,extended=true,vsync;
    private volatile int fpsCap;
    private SharedPreferences prefs;
    private final boolean prerelease=true;
    private final Object cameraLock=new Object();
    private float yaw,pitch,zoom=1,lastX,lastY;
    private int cameraPointer=-1;
    private boolean reset=true;
    private int dp(float v){return Math.round(v*getResources().getDisplayMetrics().density);}
    private void update(String s){
        if(s==null)return;
        runOnUiThread(()->{
            if(isFinishing()||isDestroyed())return;
            int newline=s.indexOf('\n');
            if(s.startsWith("FPS ")){
                fps.setText(newline<0?s:s.substring(0,newline));
                status.setText(newline<0?"":s.substring(newline+1));
            }else{
                fps.setText("FPS --");status.setText(s);
            }
            detailsScroll.setVisibility(status.length()==0?View.GONE:View.VISIBLE);
        });
    }
    private void clearInput(){
        controls.clear();for(Button b:driveButtons)b.setPressed(false);
        cameraPointer=-1;
    }
    private Button hold(String text,int bit){
        Button b=new Button(this);b.setText(text);b.setMinWidth(dp(56));b.setMinimumHeight(dp(48));
        driveButtons.add(b);
        b.setOnTouchListener((v,e)->{
            int a=e.getActionMasked();
            if(a==MotionEvent.ACTION_DOWN||a==MotionEvent.ACTION_POINTER_DOWN)controls.down(bit,e.getPointerId(e.getActionIndex()));
            else if(a==MotionEvent.ACTION_POINTER_UP||a==MotionEvent.ACTION_UP)controls.up(bit,e.getPointerId(e.getActionIndex()));
            else if(a==MotionEvent.ACTION_CANCEL)controls.cancel(bit);
            b.setPressed(ControlState.held(controls.snapshot(),bit));
            return true;
        });return b;
    }
    private void applyInsets(WindowInsets insets){
        // A 20dp reserve protects older devices which do not report corners.
        HudInsets safe=new HudInsets(0,0,0,0);
        if(Build.VERSION.SDK_INT>=30){
            Insets i=insets.getInsetsIgnoringVisibility(WindowInsets.Type.systemBars()|WindowInsets.Type.displayCutout());
            safe=safe.merge(new HudInsets(i.left,i.top,i.right,i.bottom));
        }else{
            safe=safe.merge(new HudInsets(insets.getStableInsetLeft(),insets.getStableInsetTop(),insets.getStableInsetRight(),insets.getStableInsetBottom()));
        }
        if(Build.VERSION.SDK_INT>=28&&insets.getDisplayCutout()!=null){
            DisplayCutout c=insets.getDisplayCutout();
            safe=safe.merge(new HudInsets(c.getSafeInsetLeft(),c.getSafeInsetTop(),c.getSafeInsetRight(),c.getSafeInsetBottom()));
        }
        if(Build.VERSION.SDK_INT>=29){
            Insets i=insets.getMandatorySystemGestureInsets();
            safe=safe.merge(new HudInsets(i.left,i.top,i.right,i.bottom));
        }
        if(Build.VERSION.SDK_INT>=31){
            int[] radii=new int[4];
            for(int i=0;i<4;i++){RoundedCorner c=insets.getRoundedCorner(i);if(c!=null)radii[i]=c.getRadius();}
            safe=safe.merge(HudInsets.corners(radii[0],radii[1],radii[2],radii[3]));
        }
        HudInsets margin=safe.padded(dp(20));
        hud.setPadding(margin.left,margin.top,margin.right,margin.bottom);
    }
    private Button toggle(String text,Runnable action){
        Button b=new Button(this);b.setText(text);b.setTextSize(12);b.setMinWidth(dp(44));b.setMinimumWidth(dp(44));b.setMinHeight(dp(40));b.setMinimumHeight(dp(40));b.setOnClickListener(v->action.run());return b;
    }
    private void saveSettings(){
        prefs.edit().putBoolean("coil",coil).putBoolean("extended",extended).putBoolean("vsync",vsync).putInt("fpsCap",fpsCap).apply();
    }
    private void resetTiming(){synchronized(cameraLock){reset=true;}}
    private void settings(){
        clearInput();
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
        FrameLayout root=new FrameLayout(this);root.setMotionEventSplittingEnabled(true);
        hud=new FrameLayout(this);hud.setMotionEventSplittingEnabled(true);hud.setPadding(dp(20),dp(20),dp(20),dp(20));
        fps=new TextView(this);fps.setTextColor(Color.WHITE);fps.setTypeface(null,Typeface.BOLD);fps.setTextSize(24);
        fps.setBackgroundColor(0xcc101820);fps.setPadding(dp(8),dp(3),dp(8),dp(3));fps.setText("FPS --");fps.setSingleLine(true);
        status=new TextView(this);status.setTextColor(Color.WHITE);status.setBackgroundColor(0xa6101820);
        status.setPadding(dp(6),dp(2),dp(6),dp(2));status.setTextSize(11);status.setText("Initializing native scene");
        detailsScroll=new ScrollView(this);detailsScroll.setFillViewport(false);detailsScroll.addView(status,new ScrollView.LayoutParams(-1,-2));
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
                int input=controls.snapshot();
                String s=frame(handle,width,height,ControlState.throttle(input),ControlState.steer(input),ControlState.held(input,ControlState.BRAKE),y,p,z,coil,restart,extended,fpsCap,vsync);
                if(s!=null&&s.startsWith("ERROR:"))ready=false;
                update(s);
            }
        });
        view.setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);
        view.setOnTouchListener((v,e)->{
            int a=e.getActionMasked();
            if(a==MotionEvent.ACTION_DOWN){cameraPointer=e.getPointerId(0);lastX=e.getX();lastY=e.getY();return true;}
            if(a==MotionEvent.ACTION_MOVE&&cameraPointer>=0){
                int i=e.findPointerIndex(cameraPointer);
                if(i>=0){float x=e.getX(i),y=e.getY(i);
                    synchronized(cameraLock){yaw+=(lastX-x)*0.006f;pitch+=(y-lastY)*0.004f;}
                    lastX=x;lastY=y;
                }
            }
            if(a==MotionEvent.ACTION_CANCEL||a==MotionEvent.ACTION_UP)cameraPointer=-1;
            else if(a==MotionEvent.ACTION_POINTER_UP&&e.getPointerId(e.getActionIndex())==cameraPointer){
                int i=e.getActionIndex()==0?1:0;
                cameraPointer=e.getPointerId(i);lastX=e.getX(i);lastY=e.getY(i);
            }
            return true;
        });
        root.addView(view,new FrameLayout.LayoutParams(-1,-1));
        root.addView(hud,new FrameLayout.LayoutParams(-1,-1));
        root.setOnApplyWindowInsetsListener((v,insets)->{applyInsets(insets);return insets;});
        LinearLayout top=new LinearLayout(this);top.setOrientation(LinearLayout.VERTICAL);top.setMotionEventSplittingEnabled(true);
        LinearLayout header=new LinearLayout(this);header.setGravity(Gravity.CENTER_VERTICAL);header.setMotionEventSplittingEnabled(true);
        header.addView(fps,new LinearLayout.LayoutParams(0,-2,1));
        LinearLayout options=new LinearLayout(this);options.setMotionEventSplittingEnabled(true);
        options.addView(toggle("SPRING",()->{coil=!coil;saveSettings();resetTiming();}));
        options.addView(toggle("+",()->{synchronized(cameraLock){zoom*=0.85f;}}));
        options.addView(toggle("-",()->{synchronized(cameraLock){zoom*=1.18f;}}));
        options.addView(toggle("SET",()->settings()));
        options.addView(toggle("LOG",()->saveJournal(true)));
        header.addView(options,new LinearLayout.LayoutParams(-2,-2));top.addView(header,new LinearLayout.LayoutParams(-1,-2));
        // Bound diagnostic height so text can scroll without covering controls.
        top.addView(detailsScroll,new LinearLayout.LayoutParams(-1,dp(72)));
        hud.addView(top,new FrameLayout.LayoutParams(-1,-2,Gravity.TOP));
        LinearLayout drive=new LinearLayout(this);drive.setMotionEventSplittingEnabled(true);
        drive.addView(hold("LEFT",ControlState.LEFT));drive.addView(hold("RIGHT",ControlState.RIGHT));
        hud.addView(drive,new FrameLayout.LayoutParams(-2,-2,Gravity.BOTTOM|Gravity.START));
        LinearLayout pedals=new LinearLayout(this);pedals.setMotionEventSplittingEnabled(true);
        pedals.addView(hold("REV",ControlState.REVERSE));pedals.addView(hold("BRAKE",ControlState.BRAKE));pedals.addView(hold("DRIVE",ControlState.DRIVE));
        hud.addView(pedals,new FrameLayout.LayoutParams(-2,-2,Gravity.BOTTOM|Gravity.END));
        hud.addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob)->{
            int available=b-t-hud.getPaddingTop()-hud.getPaddingBottom()-header.getMeasuredHeight()-Math.max(drive.getMeasuredHeight(),pedals.getMeasuredHeight())-dp(8);
            int height=Math.max(0,Math.min(dp(84),available));
            if(detailsScroll.getLayoutParams().height!=height){detailsScroll.getLayoutParams().height=height;detailsScroll.requestLayout();}
        });
        setContentView(root);root.requestApplyInsets();
        if(handle==0)status.setText("ERROR: demo creation");
    }
    @Override protected void onResume(){
        super.onResume();synchronized(cameraLock){reset=true;}paused=false;view.onResume();
    }
    @Override protected void onPause(){
        clearInput();
        view.onPause();paused=true;saveJournal(false);super.onPause();
    }
    @Override public void onWindowFocusChanged(boolean focused){
        super.onWindowFocusChanged(focused);if(!focused)clearInput();
    }
    @Override protected void onDestroy(){
        if(!paused){view.onPause();paused=true;}
        long h=handle;handle=0;if(h!=0)destroy(h);
        super.onDestroy();
    }
}
