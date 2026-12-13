package com.dpsmpx.craftyvehicles.nativepreview;

import com.dpsmpx.craftyvehicles.net.LanInvitation;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import com.dpsmpx.craftyvehicles.ui.CvUiStyle;
import com.dpsmpx.craftyvehicles.nativepreview.UiNavigation.Page;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.SharedPreferences;
import java.io.FileOutputStream;
import java.io.File;
import android.util.AtomicFile;
import java.nio.charset.StandardCharsets;
import android.os.Bundle;
import android.os.Build;
import android.graphics.Insets;
import android.graphics.Color;
import android.graphics.Typeface;
import android.opengl.GLSurfaceView;
import android.view.*;
import android.hardware.input.InputManager;
import android.widget.*;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

// Separate development app: does not replace the production Godot package.
public final class NativeActivity extends Activity {
    static { System.loadLibrary("cv_native"); }
    private static native long create(boolean prerelease);
    private static native void destroy(long handle);
    private static native void suspendNetwork(long handle);
    private static native String surface(long handle);
    private static native String frame(long handle,int w,int h,float throttle,float steer,boolean brake,
        float yaw,float pitch,float zoom,boolean coil,boolean reset,boolean extended,int fpsCap,boolean vsync,float displayHz,int renderScale,boolean linearUpscale,boolean materialDetail,boolean fxaa,boolean textureDetail,int brightness,int msaa,boolean models,int vegetation,float inputAgeMs);
    private static native String exportJournal(long handle);
    private static native long benchmarkCreate(long live,int scene);
    private static native void benchmarkBegin(long handle);
    private static native String benchmarkResult(long handle);
    private static native void benchmarkClose(long handle,long live);
    private static native long audioSample(long handle);
    private static native String catalog();
    private static native String galleryCatalog();
    private static native boolean galleryFrame(long handle,int index,int width,int height,boolean detailed,boolean texture,int orientation,int health,int state,float yaw,float pitch,float zoom,boolean reset);
    private static native void galleryClose(long handle,boolean currentContext);
    private static native int[] galleryCapture(long handle,int index,int side,boolean texture,int orientation,int health,int state);
    private static native String orientationCatalog();
    private EditorUiState.Orientations orientationTable;
    private static native String discoverLan(String broadcastTargets,java.util.concurrent.atomic.AtomicBoolean cancelled);
    private static native String editorCommand(long handle,String command,String payload);
    private static native String editorTap(long handle,float x,float y,float aspect);
    private static native int editorUiState(long handle);
    private static native String mapHud(long handle);
    private static native byte[] exportBlueprint(long handle);
    private static native byte[] exportRecoveryDraft(long handle,boolean maps);
    private static native byte[] exportReplay(long handle,long serial);
    private static native byte[] checkpointReplay(long handle,long serial,int first);
    private static native String inspectReplayArchive(byte[] data);
    private static native boolean loadReplay(long handle,byte[] data,int count,long duration,long missed);
    private static native long stepReplay(long handle,long time,int direction);
    private static native long replayAudio(long handle,long from,long time);
    private static native void closeReplay(long handle);
    private static native boolean frameReplay(long handle,int w,int h,long time,boolean original,float yaw,float pitch,float zoom,float dx,float dz,boolean coil,int cap,int scale,boolean linear,boolean material,boolean fxaa,boolean texture,int brightness,int samples,boolean models,int vegetation,double[] camera);
    private static native double[] replayCameraPose(long handle);
    private static native long[] replayContext(long handle);
    private static native boolean importBlueprint(long handle,byte[] data);
    private static native boolean validateLibraryPayload(boolean maps,byte[] data);
    private static native byte[] exportSharedRoom(long handle);
    private static native long sharedRoomRevision(long handle);
    private static final int ROOM_CHECKPOINT_LIMIT=6+33*(4+256*1024+2);
    private boolean autoCheckpoint; // GL owner thread; UI reads only after pausing GL.
    private long autoCheckpointDue,autoCheckpointSaved;
    private final java.util.concurrent.atomic.AtomicBoolean autoCheckpointBusy=new java.util.concurrent.atomic.AtomicBoolean();
    private final java.util.concurrent.atomic.AtomicLong autoCheckpointGeneration=new java.util.concurrent.atomic.AtomicLong();
    private volatile long autoCheckpointCompletedGeneration=-1,autoCheckpointCompletedRevision;
    private final Object autoCheckpointLock=new Object();
    private static native boolean restoreSharedRoom(long handle,byte[] data,int port,String invitation);
    private long handle;
    private GLSurfaceView view;
    private TextView status,fps,editorHint;
    private Button modeButton;
    private android.view.ScaleGestureDetector cameraScale;
    private boolean pinchSeen;
    private boolean showFps=true;
    private String latestFps="FPS --";
    private LinearLayout editorPanel;
    private FrameLayout drivingHud,driveRow;
    private final java.util.LinkedHashMap<String,Button> controlButtons=new java.util.LinkedHashMap<>();
    private final java.util.Map<String,ControlPlacement.Position> controlDraft=new java.util.HashMap<>();
    private boolean layoutEditing,layoutReset;
    private Button layoutButton,layoutMinus,layoutPlus,layoutPageButton;
    private String selectedControl;
    private int controlOverflow;
    private HorizontalScrollView overflowRail;
    private LinearLayout overflowActions;
    private final java.util.List<Button> overflowSources=new java.util.ArrayList<>();
    private boolean partExpanded;
    private Button partExpandButton;
    private int layoutBaseSide;
    private EquipmentPanelModel liveEquipment;
    private int equipmentPage;
    private String liveEquipmentWire="";
    private HudState currentHud;
    private boolean liveReportHidden; // opt-in for this session; errors and editor reports remain visible
    private AlertDialog equipmentPanel;
    private volatile long runUiGeneration;
    private GameMetricStrip metricStrip;
    private HudDockRow metricsDock,reportDock;
    private int metricsAnchor,reportAnchor=100,originalMetricsAnchor,originalReportAnchor;
    private int renderedGameFlags=-1;
    private FrameLayout mainMenu;
    private LinearLayout editorToolbar;
    private HorizontalScrollView editorToolScroll;
    private FrameLayout editorFloating;
    private final java.util.LinkedHashMap<String,Button> editorFloatButtons=new java.util.LinkedHashMap<>();
    private final java.util.Map<String,Button> editorRailButtons=new java.util.HashMap<>();
    private int editorBaseSide;
    private boolean editorFloatActive;
    private EditorUiState.Action selectedEditorTool;
    private java.util.List<EditorUiState.Action> vehicleToolOrder=new java.util.ArrayList<>(),mapToolOrder=new java.util.ArrayList<>(),editorToolDraft=new java.util.ArrayList<>();
    private TextView mapStatus;
    private EditorUiState.MapHud mapStatusModel;
    private String lastMapHudOnGl=""; // GL thread only
    private LinearLayout hudTop,hudBottomInfo;
    private boolean metricsBottom,reportBottom,originalMetricsBottom,originalReportBottom;
    private View inspectorDock;
    private String partSearch="";
    private int partCategory,partSort;
    private boolean partFavoritesOnly,partPinned;
    private View partDock;
    private EditText partSearchField;
    private AlertDialog partFilterDialog;
    private AlertDialog partDialog;
    private PartCatalog cachedParts;
    private volatile int editorStateBits; // immutable bit snapshot, written on UI thread
    private int renderedEditorBits=-1;
    private final UiNavigation navigation=new UiNavigation();
    private TouchLayout touchLayout=TouchLayout.defaults();
    private SettingsDraft settingsDraft;
    private SettingsDraft.Category settingsCategory=SettingsDraft.Category.OVERVIEW;
    private Runnable captureSettings=()->{};
    private int lastTouchWidth=-1,lastTouchRaise=-1,lastTouchTop=-1;
    private boolean menuVisible(){return mainMenu!=null&&mainMenu.getVisibility()==View.VISIBLE;}
    private volatile boolean editing,modePending,mapEditing;
    private final String careerSession=java.util.UUID.randomUUID().toString().replace("-","");
    private final java.util.Set<String> failedCareerWrites=new java.util.HashSet<>();
    private final java.util.concurrent.atomic.AtomicBoolean careerPollQueued=new java.util.concurrent.atomic.AtomicBoolean();
    private float downX,downY;
    private boolean moved;
    private FrameLayout hud;
    private HudDetailScroll detailsScroll;
    private final ControlState controls=new ControlState();
    private boolean externalEnabled=true,stickThrottle=true,cameraStick=true;
    private int cameraAxes=AxisProfile.AUTO;
    private boolean invertCameraX=false,invertCameraY=false,signedTriggers=false;
    private volatile int cameraSensitivity=100;
    private int inputDeadzone=15,steeringCurve=AxisProfile.LINEAR,throttleCurve=AxisProfile.LINEAR;
    private boolean invertSteering;
    private InputManager inputManager;
    private final InputManager.InputDeviceListener inputListener=new InputManager.InputDeviceListener(){
        public void onInputDeviceAdded(int id){}
        public void onInputDeviceChanged(int id){controls.removeDevice(id);}
        public void onInputDeviceRemoved(int id){controls.removeDevice(id);}
    };
    private static final String[] ACTION_NAMES={"Turn left","Turn right","Forward","Reverse","Brake","Fire pulse","Reload pulse","Shift up","Shift down","Equipment menu","Pulse group menu","Zoom in","Zoom out"};
    private static final int[] KEY_CHOICES={
        KeyEvent.KEYCODE_A,KeyEvent.KEYCODE_B,KeyEvent.KEYCODE_C,KeyEvent.KEYCODE_D,KeyEvent.KEYCODE_E,KeyEvent.KEYCODE_F,KeyEvent.KEYCODE_G,KeyEvent.KEYCODE_H,KeyEvent.KEYCODE_I,KeyEvent.KEYCODE_J,KeyEvent.KEYCODE_K,KeyEvent.KEYCODE_L,KeyEvent.KEYCODE_M,KeyEvent.KEYCODE_N,KeyEvent.KEYCODE_O,KeyEvent.KEYCODE_P,KeyEvent.KEYCODE_Q,KeyEvent.KEYCODE_R,KeyEvent.KEYCODE_S,KeyEvent.KEYCODE_T,KeyEvent.KEYCODE_U,KeyEvent.KEYCODE_V,KeyEvent.KEYCODE_W,KeyEvent.KEYCODE_X,KeyEvent.KEYCODE_Y,KeyEvent.KEYCODE_Z,
        KeyEvent.KEYCODE_DPAD_LEFT,KeyEvent.KEYCODE_DPAD_RIGHT,KeyEvent.KEYCODE_DPAD_UP,KeyEvent.KEYCODE_DPAD_DOWN,KeyEvent.KEYCODE_SPACE,KeyEvent.KEYCODE_PLUS,KeyEvent.KEYCODE_MINUS,KeyEvent.KEYCODE_PAGE_UP,KeyEvent.KEYCODE_PAGE_DOWN};
    private static final int[] PAD_CHOICES={KeyEvent.KEYCODE_BUTTON_A,KeyEvent.KEYCODE_BUTTON_B,KeyEvent.KEYCODE_BUTTON_X,KeyEvent.KEYCODE_BUTTON_Y,KeyEvent.KEYCODE_BUTTON_L1,KeyEvent.KEYCODE_BUTTON_R1,KeyEvent.KEYCODE_BUTTON_L2,KeyEvent.KEYCODE_BUTTON_R2,KeyEvent.KEYCODE_BUTTON_THUMBL,KeyEvent.KEYCODE_BUTTON_THUMBR,KeyEvent.KEYCODE_BUTTON_START,KeyEvent.KEYCODE_BUTTON_SELECT,KeyEvent.KEYCODE_DPAD_LEFT,KeyEvent.KEYCODE_DPAD_RIGHT,KeyEvent.KEYCODE_DPAD_UP,KeyEvent.KEYCODE_DPAD_DOWN};
    private final KeyBindings keyboard=new KeyBindings(new int[]{KeyEvent.KEYCODE_A,KeyEvent.KEYCODE_D,KeyEvent.KEYCODE_W,KeyEvent.KEYCODE_S,KeyEvent.KEYCODE_SPACE,KeyEvent.KEYCODE_F,KeyEvent.KEYCODE_R,KeyEvent.KEYCODE_E,KeyEvent.KEYCODE_Q,KeyEvent.KEYCODE_T,KeyEvent.KEYCODE_G,KeyEvent.KEYCODE_PLUS,KeyEvent.KEYCODE_MINUS},KEY_CHOICES);
    private final KeyBindings gamepad=new KeyBindings(new int[]{KeyEvent.KEYCODE_DPAD_LEFT,KeyEvent.KEYCODE_DPAD_RIGHT,KeyEvent.KEYCODE_DPAD_UP,KeyEvent.KEYCODE_DPAD_DOWN,KeyEvent.KEYCODE_BUTTON_A,KeyEvent.KEYCODE_BUTTON_X,KeyEvent.KEYCODE_BUTTON_Y,KeyEvent.KEYCODE_BUTTON_R1,KeyEvent.KEYCODE_BUTTON_L1,KeyEvent.KEYCODE_BUTTON_B,KeyEvent.KEYCODE_BUTTON_SELECT,KeyEvent.KEYCODE_BUTTON_THUMBR,KeyEvent.KEYCODE_BUTTON_THUMBL},PAD_CHOICES);
    private boolean acceptsKeys(){return !layoutEditing&&externalEnabled&&!paused&&!modePending&&!menuVisible()&&handle!=0&&hasWindowFocus()&&(partSearchField==null||!partSearchField.hasFocus());}
    private boolean acceptsExternal(){return acceptsKeys()&&!editing;}
    private static boolean padKey(KeyEvent event){return (event.getSource()&InputDevice.SOURCE_GAMEPAD)==InputDevice.SOURCE_GAMEPAD||(event.getSource()&InputDevice.SOURCE_JOYSTICK)==InputDevice.SOURCE_JOYSTICK;}
    private static int drivingAction(int action){
        switch(action){
            case KeyBindings.LEFT:return ControlState.LEFT;case KeyBindings.RIGHT:return ControlState.RIGHT;
            case KeyBindings.FORWARD:return ControlState.DRIVE;case KeyBindings.REVERSE:return ControlState.REVERSE;
            case KeyBindings.BRAKE:return ControlState.BRAKE;default:return 0;
        }
    }
    private void zoomStep(boolean in){synchronized(cameraLock){zoom*=in?0.85f:1.18f;}}
    private void inputAction(int action){
        switch(action){
            case KeyBindings.FIRE:editCommand("weapon_selected","");break;
            case KeyBindings.RELOAD:editCommand("weapon_reload_selected","");break;
            case KeyBindings.UP:editCommand("shift_up","");break;
            case KeyBindings.DOWN:editCommand("shift_down","");break;
            case KeyBindings.EQUIPMENT:equipmentMenu();break;
            case KeyBindings.GROUP:gameActionsMenu();break;
            case KeyBindings.ZOOM_IN:zoomStep(true);break;
            case KeyBindings.ZOOM_OUT:zoomStep(false);break;
            default:break;
        }
    }
    private String editorShortcut(KeyEvent event){
        int key=event.getKeyCode();
        if(event.isCtrlPressed())return key==KeyEvent.KEYCODE_Z?(event.isShiftPressed()?"redo":"undo"):key==KeyEvent.KEYCODE_Y?"redo":null;
        if(!event.hasNoModifiers())return null;
        switch(key){
            case KeyEvent.KEYCODE_R:return "rotate";case KeyEvent.KEYCODE_G:return "grid";
            case KeyEvent.KEYCODE_PAGE_UP:return "layer_up";case KeyEvent.KEYCODE_PAGE_DOWN:return "layer_down";
            case KeyEvent.KEYCODE_FORWARD_DEL:return "erase";default:return null;
        }
    }
    @Override public boolean dispatchKeyEvent(KeyEvent event){
        boolean down=event.getAction()==KeyEvent.ACTION_DOWN,up=event.getAction()==KeyEvent.ACTION_UP;
        if(acceptsKeys()&&(down||up)){
            if(editing&&!padKey(event)){
                String command=editorShortcut(event);
                if(command!=null){if(down&&!event.isCanceled()&&event.getRepeatCount()==0)editCommand(command,"");return true;}
            }else if(!editing){
                int code=event.getKeyCode();boolean pad=padKey(event);
                int action=(pad?gamepad:keyboard).action(code);
                if(action<0&&!pad){
                    // Arrow aliases are used only if not explicitly rebound.
                    switch(code){
                        case KeyEvent.KEYCODE_DPAD_LEFT:action=KeyBindings.LEFT;break;
                        case KeyEvent.KEYCODE_DPAD_RIGHT:action=KeyBindings.RIGHT;break;
                        case KeyEvent.KEYCODE_DPAD_UP:action=KeyBindings.FORWARD;break;
                        case KeyEvent.KEYCODE_DPAD_DOWN:action=KeyBindings.REVERSE;break;
                        default:break;
                    }
                }
                if(action>=0){
                    int bit=drivingAction(action);
                    if(bit!=0)controls.externalKey(event.getDeviceId(),code,bit,down&&!event.isCanceled(),event.getRepeatCount()!=0);
                    else if(down&&!event.isCanceled()&&event.getRepeatCount()==0)inputAction(action);
                    return true;
                }
            }
        }
        return super.dispatchKeyEvent(event);
    }
    private void settingsBindings(LinearLayout form,SettingsDraft transaction,boolean pad){
        KeyBindings draft=pad?transaction.gamepad:transaction.keyboard;
        int[] choices=pad?PAD_CHOICES:KEY_CHOICES;
        String[] values=new String[choices.length+1];values[0]=tr("Unbound");
        for(int i=0;i<choices.length;i++)values[i+1]=KeyEvent.keyCodeToString(choices[i]).replace("KEYCODE_","");
        TextView note=new TextView(this);note.setText(tr("Assign buttons to actions. A conflicting key swaps assignments. Keyboard arrows remain fallback movement keys."));form.addView(note);
        Spinner[] rows=new Spinner[KeyBindings.COUNT];
        final boolean[] syncing={false};
        Runnable refresh=()->{
            syncing[0]=true;
            for(int i=0;i<rows.length;i++){
                int pos=0;for(int j=0;j<choices.length;j++)if(choices[j]==draft.get(i))pos=j+1;
                if(rows[i].getSelectedItemPosition()!=pos)rows[i].setSelection(pos);
            }
            syncing[0]=false;
        };
        for(int i=0;i<rows.length;i++){
            TextView label=new TextView(this);label.setText(tr(ACTION_NAMES[i]));form.addView(label);
            rows[i]=new Spinner(this);rows[i].setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,values));form.addView(rows[i]);
        }
        refresh.run();
        for(int i=0;i<rows.length;i++){
            final int action=i;
            rows[i].setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){
                public void onItemSelected(AdapterView<?> parent,View view,int position,long id){
                    if(settingsDraft!=transaction||settingsCategory!=(pad?SettingsDraft.Category.GAMEPAD:SettingsDraft.Category.KEYBOARD)||!rows[action].isAttachedToWindow()||syncing[0]||position!=rows[action].getSelectedItemPosition())return;
                    int code=position==0?0:choices[position-1];
                    if(code!=draft.get(action)){draft.bind(action,code);refresh.run();}
                }
                public void onNothingSelected(AdapterView<?> parent){}
            });
        }
        captureSettings=()->{};
    }
    private static InputDevice.MotionRange axisRange(MotionEvent event,int axis){
        InputDevice device=event.getDevice();
        return device==null?null:device.getMotionRange(axis,event.getSource());
    }
    private static boolean centeredAxis(MotionEvent event,int axis){
        InputDevice.MotionRange range=axisRange(event,axis);
        return range!=null&&AxisProfile.centered(range.getMin(),range.getMax());
    }
    private static float axis(MotionEvent event,int axis,boolean pedal,boolean signed){
        InputDevice.MotionRange range=axisRange(event,axis);
        return range==null?0:AxisProfile.normalize(event.getAxisValue(axis),range.getMin(),range.getMax(),range.getFlat(),pedal,signed);
    }
    private static float axis(MotionEvent event,int axis){return axis(event,axis,false,false);}
    @Override public boolean dispatchGenericMotionEvent(MotionEvent event){
        if(acceptsKeys()&&event.getActionMasked()==MotionEvent.ACTION_MOVE&&
            (event.getSource()&InputDevice.SOURCE_JOYSTICK)==InputDevice.SOURCE_JOYSTICK){
            int pair=cameraStick?AxisProfile.select(cameraAxes,
                centeredAxis(event,MotionEvent.AXIS_Z)&&centeredAxis(event,MotionEvent.AXIS_RZ),
                centeredAxis(event,MotionEvent.AXIS_RX)&&centeredAxis(event,MotionEvent.AXIS_RY)):0;
            float cx=pair==0?0:AxisProfile.invert(axis(event,pair==AxisProfile.Z_RZ?MotionEvent.AXIS_Z:MotionEvent.AXIS_RX),invertCameraX);
            float cy=pair==0?0:AxisProfile.invert(axis(event,pair==AxisProfile.Z_RZ?MotionEvent.AXIS_RZ:MotionEvent.AXIS_RY),invertCameraY);
            // The editor never forwards driving axes to the native simulation.
            if(editing){controls.externalAxes(event.getDeviceId(),0,0,0,0,0,0,cx,cy);return true;}
            controls.externalAxes(event.getDeviceId(),axis(event,MotionEvent.AXIS_X),axis(event,MotionEvent.AXIS_Y),
                Math.max(axis(event,MotionEvent.AXIS_RTRIGGER,true,signedTriggers),axis(event,MotionEvent.AXIS_GAS,true,signedTriggers)),
                Math.max(axis(event,MotionEvent.AXIS_LTRIGGER,true,signedTriggers),axis(event,MotionEvent.AXIS_BRAKE,true,signedTriggers)),
                axis(event,MotionEvent.AXIS_HAT_X),axis(event,MotionEvent.AXIS_HAT_Y),cx,cy);
            return true;
        }
        return super.dispatchGenericMotionEvent(event);
    }
    private final java.util.ArrayList<Button> driveButtons=new java.util.ArrayList<>();
    private final java.util.Map<Button,Integer> driveBits=new java.util.HashMap<>();
    private final java.util.ArrayList<Button> hiddenDirectActions=new java.util.ArrayList<>();
    private volatile boolean paused=true;
    private boolean discovering;
    private static final RoomDirectory.Scan roomScan=new RoomDirectory.Scan();
    private RoomDirectory.Filter roomFilter=RoomDirectory.Filter.ALL;
    private int discoveryGeneration;
    private AlertDialog roomBrowser;
    private AlertDialog activeRoomPanel;
    private RoomDirectory.Endpoint pendingRoom;
    private java.util.List<RoomDirectory.Found> discoveredRooms=java.util.Collections.emptyList();
    private boolean roomScanDone;
    private String roomScanStatus="";
    private volatile int joinGeneration;
    private boolean joinActive;
    private AlertDialog joinProgress;
    private volatile GraphicsSettings graphics=GraphicsSettings.defaults();
    private volatile boolean galleryViewing,galleryClosing,galleryDetailed=true,galleryTexture=true,galleryReset;
    private volatile int galleryIndex,galleryOrientation,galleryHealth=100,galleryState=-1;
    private LinearLayout galleryOverlay;
    private TextView galleryLabel;
    private Button galleryModeButton,galleryTextureButton,galleryOrientationButton,galleryHealthButton,galleryStateButton;
    private PartCatalog galleryCatalog;
    private ModelReview galleryReview;
    private volatile boolean recognitionViewing;
    private volatile int recognitionRendered=-1;
    private ModelRecognition recognition;
    private LinearLayout recognitionOverlay;
    private TextView recognitionLabel;
    private void startRecognition(){
        if(paused||modePending||benchmarkRunning||handle==0)return;
        String[] modes={tr("Detailed models"),tr("Legacy models")};
        new AlertDialog.Builder(this).setTitle(tr("Model recognition test")).setItems(modes,(d,mode)->
            new AlertDialog.Builder(this).setTitle(tr("Have you played vehicle construction games before?"))
                .setPositiveButton(tr("Yes"),(x,w)->openRecognition(mode==0,true))
                .setNegativeButton(tr("No"),(x,w)->openRecognition(mode==0,false))
                .setNeutralButton(tr("Cancel"),null).show()).setNegativeButton(tr("Cancel"),null).show();
    }
    private void openRecognition(boolean detailed,boolean experienced){
        if(paused||modePending||benchmarkRunning||replayViewing||handle==0)return;
        galleryCatalog=PartCatalog.parse(galleryCatalog());
        if(galleryCatalog.parts.isEmpty())return;
        recognition=new ModelRecognition(galleryCatalog,new java.util.Random().nextLong(),detailed,experienced,this::tr);
        galleryBuild=buildStamp();
        clearInput();modePending=true;galleryClosing=false;recognitionRendered=-1;
        galleryDetailed=detailed;galleryTexture=true;galleryOrientation=0;galleryHealth=100;galleryState=-1;
        galleryIndex=recognition.current().target;galleryReset=true;
        synchronized(cameraLock){yaw=pitch=0;zoom=1;}
        mainMenu.setVisibility(View.GONE);hud.setVisibility(View.INVISIBLE);galleryOverlay.setVisibility(View.GONE);
        recognitionOverlay.setVisibility(View.VISIBLE);updateRecognitionLabel();
        ++audioGeneration;if(audio!=null)audio.accept(0);
        recognitionViewing=true;galleryViewing=true;
    }
    private void updateRecognitionLabel(){
        recognitionLabel.setText(tr("Identify the part")+" "+(recognition.answered()+1)+"/"+recognition.total());
    }
    private void answerRecognition(){
        if(!recognitionViewing||galleryClosing||recognition==null||recognition.complete()||recognitionRendered!=galleryIndex)return;
        final ModelRecognition run=recognition;final int question=run.answered();
        final ModelRecognition.Question q=run.current();
        String[] choices=new String[q.options.size()+1];
        for(int i=0;i<q.options.size();i++)choices[i]=tr(galleryCatalog.parts.get(q.options.get(i)).name);
        choices[choices.length-1]=tr("I don't know");
        new AlertDialog.Builder(this).setTitle(tr("Identify the part")).setItems(choices,(d,i)->{
            if(!recognitionViewing||galleryClosing||recognition!=run||recognitionRendered!=galleryIndex)return;
            if(!run.answer(question,i==q.options.size()?ModelRecognition.UNKNOWN:q.options.get(i)))return;
            if(run.complete()){exitGallery();return;}
            recognitionRendered=-1;galleryIndex=run.current().target;galleryReset=true;updateRecognitionLabel();
        }).setNegativeButton(tr("Cancel"),null).show();
    }
    private AtomicFile recognitionFile(boolean detailed){
        return new AtomicFile(new File(getFilesDir(),detailed?"native-recognition-detailed.txt":"native-recognition-legacy.txt"));
    }
    private void saveRecognition(String reason){
        ModelRecognition run=recognition;if(run==null)return;
        String report=run.report(galleryBuild,reason,russian?"ru":"en");
        AtomicFile target=recognitionFile(run.detailed);FileOutputStream stream=null;
        try{
            stream=target.startWrite();stream.write(report.getBytes(StandardCharsets.UTF_8));target.finishWrite(stream);stream=null;
            Toast.makeText(this,tr("Recognition report saved"),Toast.LENGTH_SHORT).show();
        }catch(java.io.IOException e){if(stream!=null)target.failWrite(stream);Toast.makeText(this,tr("Report save failed"),Toast.LENGTH_SHORT).show();}
        recognition=null;
    }
    private void exportRecognition(){
        StringBuilder report=new StringBuilder();
        for(boolean detailed:new boolean[]{false,true}){
            try(java.io.BufferedReader reader=new java.io.BufferedReader(new java.io.InputStreamReader(recognitionFile(detailed).openRead(),StandardCharsets.UTF_8))){
                String line;while((line=reader.readLine())!=null&&report.length()<131072)report.append(line).append('\n');
                report.append('\n');
            }catch(java.io.IOException ignored){}
        }
        if(report.length()==0){Toast.makeText(this,tr("No recognition report"),Toast.LENGTH_SHORT).show();return;}
        getSystemService(ClipboardManager.class).setPrimaryClip(ClipData.newPlainText("Crafty Vehicles recognition",report.toString()));
        Toast.makeText(this,tr("Report copied and saved"),Toast.LENGTH_SHORT).show();
    }
    private static final int MODEL_IMAGE_EXPORT=189;
    private static final class GalleryShot {
        final int index,orientation,health,state;
        final boolean texture;
        final String id,build;
        GalleryShot(int index,int orientation,int health,int state,boolean texture,String id,String build){
            this.index=index;this.orientation=orientation;this.health=health;this.state=state;this.texture=texture;this.id=id;this.build=build;
        }
    }
    private final java.util.concurrent.atomic.AtomicReference<GalleryShot> galleryShot=new java.util.concurrent.atomic.AtomicReference<>();
    private final java.util.concurrent.atomic.AtomicBoolean galleryShotBusy=new java.util.concurrent.atomic.AtomicBoolean();
    private AtomicFile modelImageFile(){return new AtomicFile(new File(getFilesDir(),"native-model-comparison.png"));}
    private void requestGalleryShot(){
        if(!galleryViewing||galleryClosing||!galleryShotBusy.compareAndSet(false,true))return;
        galleryShot.set(new GalleryShot(galleryIndex,galleryOrientation,galleryHealth,galleryState,galleryTexture,
            galleryCatalog.parts.get(galleryIndex).id,galleryBuild));
    }
    private void cancelQueuedGalleryShot(){
        if(galleryShot.getAndSet(null)!=null)galleryShotBusy.set(false);
    }
    private void captureGalleryShot(int width,int height){
        GalleryShot shot=galleryShot.getAndSet(null);if(shot==null)return;
        final int side=Math.min(512,Math.min(width,height));
        final int[] pixels=galleryCapture(handle,shot.index,side,shot.texture,shot.orientation,shot.health,shot.state);
        if(pixels==null||pixels.length!=2*side*side){
            galleryShotBusy.set(false);runOnUiThread(()->{if(!isDestroyed())Toast.makeText(this,tr("Model comparison capture failed"),Toast.LENGTH_SHORT).show();});return;
        }
        new Thread(()->{
            boolean saved=false;
            AtomicFile file=modelImageFile();FileOutputStream stream=null;
            android.graphics.Bitmap sheet=null;
            try{
                // Stacked square views preserve every pixel, including at
                // the maximum 512x512. Plain labels identify both modes.
                final int header=76,label=30;
                sheet=android.graphics.Bitmap.createBitmap(side,2*side+header+2*label,android.graphics.Bitmap.Config.ARGB_8888);
                sheet.eraseColor(0xff202a36);
                sheet.setPixels(pixels,0,side,0,header+label,side,side);
                sheet.setPixels(pixels,side*side,side,0,header+2*label+side,side,side);
                android.graphics.Canvas canvas=new android.graphics.Canvas(sheet);
                android.graphics.Paint paint=new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG);
                paint.setColor(Color.WHITE);paint.setTextSize(13);
                canvas.drawText(shot.id,8,17,paint);
                canvas.drawText("Orientation="+(shot.orientation+1)+" health="+shot.health+"% state="+shot.state,8,34,paint);
                canvas.drawText("Texture="+shot.texture+" | "+side+"x"+side+" | fixed camera",8,51,paint);
                paint.setTextSize(10);
                String stamp=ModelReview.clean(shot.build,256);
                int fits=paint.breakText(stamp,true,Math.max(1,side-16),null);
                canvas.drawText(stamp.substring(0,fits),8,67,paint);
                paint.setTextSize(18);
                canvas.drawText("Legacy",8,header+22,paint);
                canvas.drawText("Detailed",8,header+label+side+22,paint);
                stream=file.startWrite();
                if(!sheet.compress(android.graphics.Bitmap.CompressFormat.PNG,100,stream))throw new java.io.IOException();
                file.finishWrite(stream);stream=null;saved=true;
            }catch(java.io.IOException|RuntimeException ex){if(stream!=null)file.failWrite(stream);}
            finally{if(sheet!=null)sheet.recycle();galleryShotBusy.set(false);}
            final boolean ok=saved;
            runOnUiThread(()->{if(!isDestroyed()&&!isFinishing())Toast.makeText(this,tr(ok?"Model comparison saved":"Model comparison capture failed"),Toast.LENGTH_SHORT).show();});
        },"CV-model-capture").start();
    }
    private void exportModelImage(){
        if(galleryShotBusy.get()||!modelImageFile().getBaseFile().isFile()){
            Toast.makeText(this,tr("No model comparison image"),Toast.LENGTH_SHORT).show();return;
        }
        android.content.Intent intent=new android.content.Intent(android.content.Intent.ACTION_CREATE_DOCUMENT)
            .addCategory(android.content.Intent.CATEGORY_OPENABLE).setType("image/png")
            .putExtra(android.content.Intent.EXTRA_TITLE,"crafty-model-comparison.png");
        try{startActivityForResult(intent,MODEL_IMAGE_EXPORT);}catch(RuntimeException ex){Toast.makeText(this,tr("Report save failed"),Toast.LENGTH_SHORT).show();}
    }
    private void exportModelImageTo(android.net.Uri uri){
        new Thread(()->{
            boolean saved=false;
            try(java.io.InputStream input=modelImageFile().openRead();
                java.io.OutputStream output=getContentResolver().openOutputStream(uri,"wt")){
                if(output==null)throw new java.io.IOException();
                byte[] buffer=new byte[16384];int n;long total=0;
                while((n=input.read(buffer))!=-1){total+=n;if(total>8*1024*1024)throw new java.io.IOException();output.write(buffer,0,n);}
                output.flush();saved=true;
            }catch(java.io.IOException|RuntimeException ex){}
            final boolean ok=saved;
            runOnUiThread(()->{if(!isDestroyed()&&!isFinishing())Toast.makeText(this,tr(ok?"Model comparison exported":"Export failed. Destination may contain an incomplete file."),Toast.LENGTH_SHORT).show();});
        },"CV-model-image-export").start();
    }
    private String galleryBuild;
    private SharedPreferences reviewPrefs(){return getSharedPreferences("native_model_review",MODE_PRIVATE);}
    private void loadGalleryReview(){
        galleryBuild=buildStamp();
        galleryReview=ModelReview.parse(reviewPrefs().getString("journal",""));
    }
    private boolean persistGalleryReview(ModelReview candidate){
        if(!reviewPrefs().edit().putString("journal",candidate.encode()).commit()){
            Toast.makeText(this,tr("Report save failed"),Toast.LENGTH_SHORT).show();return false;
        }
        galleryReview=candidate;return true;
    }
    private void reviewGalleryPart(){
        if(!galleryViewing||galleryClosing)return;
        final PartCatalog.Part part=galleryCatalog.parts.get(galleryIndex);
        final String build=galleryBuild;
        final boolean detailed=galleryDetailed,texture=galleryTexture;
        final int orientation=galleryOrientation,health=galleryHealth,state=galleryState;
        ModelReview.Entry old=galleryReview.get(part.id);
        EditText note=new EditText(this);note.setHint(tr("Model review notes"));
        note.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(ModelReview.NOTE_LIMIT)});
        if(old!=null)note.setText(old.note);
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(16),dp(8),dp(16),0);
        TextView context=new TextView(this);
        context.setText(tr(part.name)+" · "+tr(detailed?"Detailed models":"Legacy models")+" · "+tr("Orientation")+" "+(orientation+1)+" · "+tr("Model health")+" "+health+"%\n"+tr("One observation, not full model acceptance."));
        form.addView(context);form.addView(note);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Review model")).setView(form)
            .setPositiveButton(tr("Looks correct"),null).setNeutralButton(tr("Needs improvement"),null)
            .setNegativeButton(tr("Cancel"),null).create();
        dialog.setOnShowListener(v->{
            for(int button:new int[]{AlertDialog.BUTTON_POSITIVE,AlertDialog.BUTTON_NEUTRAL}){
                dialog.getButton(button).setOnClickListener(clicked->{
                    if(!galleryViewing||galleryClosing){dialog.dismiss();return;}
                    int status=button==AlertDialog.BUTTON_POSITIVE?1:2;
                    String text=note.getText().toString();
                    if(status==2&&ModelReview.clean(text,ModelReview.NOTE_LIMIT).isEmpty()){note.setError(tr("Describe the issue"));return;}
                    ModelReview candidate=ModelReview.parse(galleryReview.encode());
                    if(candidate.put(new ModelReview.Entry(part.id,build,detailed,texture,orientation,health,state,status,text))&&persistGalleryReview(candidate)){
                        updateGalleryLabel();dialog.dismiss();
                    }
                });
            }
        });
        dialog.show();
    }
    private void exportModelReview(){
        PartCatalog catalog=PartCatalog.parse(galleryCatalog());
        if(catalog.parts.isEmpty())return;
        ModelReview journal=ModelReview.parse(reviewPrefs().getString("journal",""));
        String report=journal.report(catalog,buildStamp());
        AtomicFile target=new AtomicFile(new File(getFilesDir(),"native-model-review.txt"));FileOutputStream stream=null;
        try{
            stream=target.startWrite();stream.write(report.getBytes(StandardCharsets.UTF_8));target.finishWrite(stream);stream=null;
            getSystemService(ClipboardManager.class).setPrimaryClip(ClipData.newPlainText("Crafty Vehicles model review",report));
            Toast.makeText(this,tr("Report copied and saved"),Toast.LENGTH_SHORT).show();
        }catch(java.io.IOException e){if(stream!=null)target.failWrite(stream);Toast.makeText(this,tr("Report save failed"),Toast.LENGTH_SHORT).show();}
    }
    private void startGallery(){
        if(paused||modePending||benchmarkRunning||replayViewing||handle==0)return;
        recognitionViewing=false;recognition=null;
        galleryCatalog=PartCatalog.parse(galleryCatalog());
        if(galleryCatalog.parts.isEmpty())return;
        loadGalleryReview();
        clearInput();modePending=true;galleryClosing=false;galleryIndex=0;
        galleryDetailed=graphics.models;galleryTexture=true;galleryReset=true;
        galleryOrientation=0;galleryHealth=100;galleryState=-1;
        synchronized(cameraLock){yaw=pitch=0;zoom=1;}
        mainMenu.setVisibility(View.GONE);hud.setVisibility(View.INVISIBLE);
        galleryOverlay.setVisibility(View.VISIBLE);updateGalleryLabel();
        ++audioGeneration;if(audio!=null)audio.accept(0);
        galleryViewing=true;
    }
    private void updateGalleryLabel(){
        PartCatalog.Part p=galleryCatalog.parts.get(galleryIndex);
        ModelReview.Entry reviewed=galleryReview.get(p.id);
        int[] counts=galleryReview.counts(galleryCatalog,galleryBuild);
        String result=reviewed==null?tr("Not reviewed"):!reviewed.current(galleryBuild)||!reviewed.detailed?tr("Previous or legacy review"):tr(reviewed.status==1?"Looks correct":"Needs improvement");
        galleryLabel.setText((galleryIndex+1)+"/"+galleryCatalog.parts.size()+" · "+tr(p.name)+" · "+p.id+" · "+p.dimensions+" · "+result+
            "\n"+tr("Reviewed (current detailed build)")+" "+(counts[0]+counts[1])+"/"+galleryCatalog.parts.size()+" · "+tr("Needs improvement")+" "+counts[1]);
        galleryModeButton.setText(tr(galleryDetailed?"Detailed models":"Legacy models"));
        galleryTextureButton.setText(tr(galleryTexture?"Textures on":"Textures off"));
        galleryOrientationButton.setText(tr("Orientation")+" "+(galleryOrientation+1)+"/24");
        galleryHealthButton.setText(tr("Model health")+" "+galleryHealth+"%");
        galleryStateButton.setText(tr("Preview state")+" "+(galleryState<0?tr("Default"):galleryState+"%"));
    }
    private void galleryStep(int delta){
        if(!galleryViewing||galleryClosing)return;
        galleryIndex=(galleryIndex+delta+galleryCatalog.parts.size())%galleryCatalog.parts.size();galleryReset=true;updateGalleryLabel();
    }
    private void chooseGalleryPart(){
        if(!galleryViewing||galleryClosing)return;
        String[] names=new String[galleryCatalog.parts.size()];
        for(int i=0;i<names.length;i++){PartCatalog.Part p=galleryCatalog.parts.get(i);names[i]=tr(p.name)+" · "+p.id;}
        new AlertDialog.Builder(this).setTitle(tr("Model gallery")).setItems(names,(d,i)->{
            if(galleryViewing&&!galleryClosing){galleryIndex=i;galleryReset=true;updateGalleryLabel();}
        }).setNegativeButton(tr("Cancel"),null).show();
    }
    private void finishGalleryUi(){
        cancelQueuedGalleryShot();
        if(recognitionViewing)saveRecognition(paused?"interrupted":"cancelled_or_render_error");
        recognitionViewing=false;recognitionRendered=-1;
        galleryViewing=false;galleryClosing=false;modePending=false;
        recognitionOverlay.setVisibility(View.GONE);galleryOverlay.setVisibility(View.GONE);resetTiming();
        if(!isDestroyed()){navigation.reset(Page.DIAGNOSTICS);hud.setVisibility(View.INVISIBLE);mainMenu.setVisibility(View.VISIBLE);buildMainMenu();}
    }
    private void exitGallery(){
        if(galleryViewing)galleryClosing=true;
    }
    private void drawGallery(int width,int height,float y,float p,float z){
        boolean resetGallery=galleryReset;galleryReset=false;
        if(!galleryClosing&&!recognitionViewing)captureGalleryShot(width,height);
        final int index=galleryIndex;
        if(galleryClosing||!galleryFrame(handle,index,width,height,galleryDetailed,galleryTexture,galleryOrientation,galleryHealth,galleryState,y,p,z,resetGallery)){
            galleryClose(handle,true);galleryViewing=false;galleryClosing=true;
            runOnUiThread(()->finishGalleryUi());
        }else if(recognitionViewing)recognitionRendered=index;
    }
    private volatile boolean benchmarkRunning,benchmarkStop;
    private volatile String benchmarkReport="";
    private java.util.List<BenchmarkPlan.Case> benchmarkCases;
    private int benchmarkIndex,benchmarkWindow,benchmarkSuite; // GL owner while active
    private long benchmarkHandle,benchmarkStart,benchmarkLast,benchmarkWindowStart,benchmarkThermalPoll;
    private int benchmarkWidth,benchmarkHeight;
    private float benchmarkRefresh;
    private boolean benchmarkMeasuring;
    private LinearLayout benchmarkOverlay;
    private TextView benchmarkProgress;
    private void startBenchmark(){
        if(paused||modePending||benchmarkRunning||handle==0)return;
        new AlertDialog.Builder(this).setTitle(tr("Automatic benchmark"))
            .setItems(new String[]{
                tr("Model comparison (ABBA) — 12 cases, about 2.5 minutes"),
                tr("Full graphics benchmark — 72 cases, about 15 minutes"),
                tr("Sustained models ABBA — 4 phases, about 12 minutes")
            },(d,which)->confirmBenchmark(which))
            .setNegativeButton(tr("Cancel"),null).show();
    }
    private void confirmBenchmark(int suite){
        if(paused||modePending||benchmarkRunning||handle==0)return;
        new AlertDialog.Builder(this).setTitle(tr(suite==BenchmarkPlan.SUITE_SUSTAINED?"Sustained models ABBA":suite==BenchmarkPlan.SUITE_MODELS?"Model comparison (ABBA)":"Automatic benchmark"))
            .setMessage(tr("Your settings and saved vehicles are not changed. Exit multiplayer first. Allow extra time for setup.")+
                (suite==BenchmarkPlan.SUITE_SUSTAINED?"\n\n"+tr("Continuous stress test. Stop if the device gets too hot. Android critical thermal status stops the test when available."):""))
            .setNegativeButton(tr("Cancel"),null).setPositiveButton(tr("Start"),(d,w)->{
                if(paused||modePending||benchmarkRunning||handle==0)return;
                clearInput();modePending=true;benchmarkStop=false;
                benchmarkSuite=suite;benchmarkCases=BenchmarkPlan.suite(suite);
                benchmarkIndex=benchmarkWindow=0;benchmarkHandle=benchmarkStart=benchmarkLast=benchmarkWindowStart=benchmarkThermalPoll=0;benchmarkMeasuring=false;
                benchmarkWidth=benchmarkHeight=0;benchmarkRefresh=0;
                benchmarkReport=buildStamp()+"\nCVNative benchmark v1 | suite="+BenchmarkPlan.suiteName(suite)+" device="+android.os.Build.MODEL+" android="+android.os.Build.VERSION.SDK_INT+" cases="+benchmarkCases.size()+" warm_ms="+BenchmarkPlan.WARM_MS+" measure_ms="+BenchmarkPlan.windowMs(suite)+" windows_per_case="+BenchmarkPlan.windows(suite)+" nominal_ms="+BenchmarkPlan.nominalDurationMs(benchmarkCases,suite)+"\n";
                mainMenu.setVisibility(View.GONE);hud.setVisibility(View.INVISIBLE);
                benchmarkProgress.setText(tr("Automatic benchmark"));benchmarkOverlay.setVisibility(View.VISIBLE);
                ++audioGeneration;if(audio!=null)audio.accept(0);
                benchmarkRunning=true;
            }).show();
    }
    private int benchmarkThermalStatus(){
        if(Build.VERSION.SDK_INT>=29){
            android.os.PowerManager pm=(android.os.PowerManager)getSystemService(POWER_SERVICE);
            if(pm!=null)return pm.getCurrentThermalStatus();
        }
        return -1;
    }
    private String benchmarkEnvironment(){
        int thermal=benchmarkThermalStatus();
        android.content.Intent battery=registerReceiver(null,new android.content.IntentFilter(android.content.Intent.ACTION_BATTERY_CHANGED));
        int temp=battery==null?Integer.MIN_VALUE:battery.getIntExtra(android.os.BatteryManager.EXTRA_TEMPERATURE,Integer.MIN_VALUE);
        return " thermal_status="+(thermal<0?"N/A":Integer.toString(thermal))+" battery_temp_c="+(temp==Integer.MIN_VALUE?"N/A":Float.toString(temp/10f));
    }
    private void saveBenchmark(boolean copy){
        if(benchmarkReport.isEmpty()){
            try(java.io.BufferedReader reader=new java.io.BufferedReader(new java.io.InputStreamReader(openFileInput("native-benchmark.txt"),StandardCharsets.UTF_8))){
                StringBuilder b=new StringBuilder();String line;while((line=reader.readLine())!=null&&b.length()<262144)b.append(line).append('\n');benchmarkReport=b.toString();
            }catch(java.io.IOException e){Toast.makeText(this,tr("No benchmark report"),Toast.LENGTH_SHORT).show();return;}
        }
        AtomicFile target=new AtomicFile(new File(getFilesDir(),"native-benchmark.txt"));
        FileOutputStream file=null;
        try{
            file=target.startWrite();file.write(benchmarkReport.getBytes(StandardCharsets.UTF_8));target.finishWrite(file);file=null;
            if(copy){
                ClipboardManager cm=(ClipboardManager)getSystemService(CLIPBOARD_SERVICE);
                cm.setPrimaryClip(ClipData.newPlainText("Crafty Vehicles benchmark",benchmarkReport));
                Toast.makeText(this,tr("Report copied and saved"),Toast.LENGTH_SHORT).show();
            }
        }catch(java.io.IOException e){if(file!=null)target.failWrite(file);if(copy)Toast.makeText(this,tr("Report save failed"),Toast.LENGTH_SHORT).show();}
    }
    private void finishBenchmarkUi(){
        modePending=false;benchmarkOverlay.setVisibility(View.GONE);resetTiming();
        if(!isDestroyed()){navigation.reset(Page.DIAGNOSTICS);hud.setVisibility(View.INVISIBLE);mainMenu.setVisibility(View.VISIBLE);buildMainMenu();saveBenchmark(!paused);}
    }
    private void finishBenchmarkGl(String reason){
        if(benchmarkHandle!=0){benchmarkClose(benchmarkHandle,handle);benchmarkHandle=0;}
        benchmarkReport+=benchmarkSuite==BenchmarkPlan.SUITE_SUSTAINED?BenchmarkPlan.sustainedSummary(benchmarkReport):BenchmarkPlan.modelSummary(benchmarkReport);
        benchmarkReport+="END "+reason+" completed="+benchmarkIndex+"/"+benchmarkCases.size()+"\n";
        benchmarkRunning=false;runOnUiThread(()->finishBenchmarkUi());
    }
    private void benchmarkFrame(int width,int height,float refresh){
        if(benchmarkStop){finishBenchmarkGl("cancelled");return;}
        if(benchmarkWidth==0){benchmarkWidth=width;benchmarkHeight=height;benchmarkRefresh=refresh;}
        if(benchmarkWidth!=width||benchmarkHeight!=height||Math.abs(benchmarkRefresh-refresh)>0.25f){
            finishBenchmarkGl("viewport or refresh changed");return;
        }
        if(benchmarkIndex>=benchmarkCases.size()){finishBenchmarkGl("complete");return;}
        BenchmarkPlan.Case c=benchmarkCases.get(benchmarkIndex);
        if(benchmarkHandle==0){
            benchmarkHandle=benchmarkCreate(handle,c.scene);
            if(benchmarkHandle==0){finishBenchmarkGl("fixture unavailable or multiplayer active");return;}
            String setup=surface(benchmarkHandle);
            if(!setup.startsWith("OK ")){finishBenchmarkGl(setup);return;}
            benchmarkReport+="BEGIN "+(benchmarkIndex+1)+" "+c.name+" scene="+BenchmarkPlan.sceneName(c.scene)+" "+setup+benchmarkEnvironment()+"\n";
            benchmarkStart=benchmarkLast=android.os.SystemClock.elapsedRealtime();benchmarkWindowStart=benchmarkThermalPoll=0;
            benchmarkWindow=0;benchmarkMeasuring=false;
            final String label=(benchmarkIndex+1)+"/"+benchmarkCases.size()+" · "+c.name+" / "+BenchmarkPlan.sceneName(c.scene);
            runOnUiThread(()->benchmarkProgress.setText(label));
        }
        long now=android.os.SystemClock.elapsedRealtime(),elapsed=now-benchmarkStart;
        final boolean sustained=benchmarkSuite==BenchmarkPlan.SUITE_SUSTAINED;
        if(sustained&&(benchmarkThermalPoll==0||now-benchmarkThermalPoll>=2000)){
            benchmarkThermalPoll=now;
            if(BenchmarkPlan.thermalStop(benchmarkThermalStatus())){
                benchmarkReport+="THERMAL_STOP phase="+c.name+" elapsed_ms="+elapsed+benchmarkEnvironment()+"\n";
                finishBenchmarkGl("critical thermal status");return;
            }
        }
        if(!benchmarkMeasuring&&elapsed>=BenchmarkPlan.WARM_MS){
            benchmarkBegin(benchmarkHandle);benchmarkMeasuring=true;benchmarkWindowStart=now;
        }
        if(benchmarkMeasuring&&now-benchmarkWindowStart>=BenchmarkPlan.windowMs(benchmarkSuite)){
            GraphicsSettings q=c.quality;
            String measured=benchmarkResult(benchmarkHandle);
            ++benchmarkWindow;
            benchmarkReport+=(sustained?"WINDOW "+benchmarkWindow+" ":"RESULT ")+c.name+" scene="+BenchmarkPlan.sceneName(c.scene)+" scale="+q.scale+" linear="+q.linear+" material="+q.material+" coil="+q.coil+" fxaa="+q.fxaa+" texture="+q.texture+" brightness="+q.brightness+" msaa="+q.msaa+" models="+q.models+" cap="+c.cap+" vsync="+c.vsync+" extended="+c.details+" "+measured+benchmarkEnvironment()+"\n";
            if(measured.startsWith("ERROR:")){finishBenchmarkGl("measurement failed");return;}
            runOnUiThread(()->saveBenchmark(false));
            if(benchmarkWindow>=BenchmarkPlan.windows(benchmarkSuite)){
                benchmarkClose(benchmarkHandle,handle);benchmarkHandle=0;++benchmarkIndex;return;
            }
            // Only counters restart. The scene and simulation continue.
            benchmarkBegin(benchmarkHandle);benchmarkWindowStart=now;
            final String label=(benchmarkIndex+1)+"/"+benchmarkCases.size()+" · "+c.name+" · "+(benchmarkWindow+1)+"/"+BenchmarkPlan.windows(benchmarkSuite);
            runOnUiThread(()->benchmarkProgress.setText(label));
        }
        GraphicsSettings q=c.quality;
        float dt=Math.min(50,Math.max(0,now-benchmarkLast))/1000f;benchmarkLast=now;
        boolean drive=c.scene!=BenchmarkPlan.EDITOR;
        long script=BenchmarkPlan.scriptTime(elapsed,benchmarkSuite);
        String result=frame(benchmarkHandle,width,height,drive?BenchmarkPlan.throttle(script):0,drive?BenchmarkPlan.steer(script):0,drive&&BenchmarkPlan.brake(script),drive?0:dt*0.25f,0,1,q.coil,false,c.details,c.cap,c.vsync,refresh,q.scale,q.linear,q.material,q.fxaa,q.texture,q.brightness,q.msaa,q.models,q.vegetation,-1);
        if(result!=null&&result.startsWith("ERROR:"))finishBenchmarkGl(result);
    }
    private volatile boolean extended=true,vsync;
    private volatile int fpsCap;
    private SharedPreferences prefs;
    private boolean replayAuto,replayLanAuto;
    private volatile int replayLimit=ReplayStore.DEFAULT_LIMIT;
    private volatile ReplayStatus replayStatus;
    private final java.util.concurrent.atomic.AtomicBoolean replaySaving=new java.util.concurrent.atomic.AtomicBoolean();
    private final java.util.concurrent.atomic.AtomicLong replayAcknowledged=new java.util.concurrent.atomic.AtomicLong();
    private volatile long replayRetryAfter;
    private volatile String replaySaveError="";
    private ReplayStore replayStore;
    private ReplayJournal replayJournal;
    private volatile long checkpointSerial,checkpointNextAt;
    private volatile int checkpointFrames;
    private volatile String checkpointError="";
    private static final int REPLAY_IMPORT=190,REPLAY_EXPORT=191,REPLAY_VIDEO=192;
    private ReplayVideoPlan videoPlan;
    private String videoEntry;
    private java.util.concurrent.atomic.AtomicBoolean videoCancel;
    private AlertDialog videoDialog;
    private int replayPicker;
    private String replayExportId;
    private static boolean replayRequest(int request){return request==REPLAY_IMPORT||request==REPLAY_EXPORT;}
    private final ReplayClock playbackClock=new ReplayClock();
    private volatile boolean replayViewing,replayOriginal=true;
    private volatile long replayLoadGeneration;
    private LinearLayout replayOverlay;
    private TextView replayNotice,replayContextLabel;
    private TextView replayClockLabel;
    private SeekBar replaySeek;
    private Button replayPlay,replayCamera;
    private boolean replayDragging,replayLoading;
    private long lastReplayUi,lastReplayAudio; // GL owner; independent of live renderer cadence
    private long replayPresentedTime=-1; // GL owner; last successfully rendered frame
    private volatile ReplayCameraPath directorPath=ReplayCameraPath.EMPTY;
    private String directorReplayId;
    private boolean directorSaving; // UI owner, one edit in flight
    private volatile boolean directorPreview;
    private Button directorButton;
    private float replayPanX,replayPanZ; // cameraLock
    private String language="system";
    private boolean russian;
    private final java.util.Set<Button> localizedButtons=java.util.Collections.newSetFromMap(new java.util.WeakHashMap<Button,Boolean>());
    private String tr(String value){return UiLanguage.text(value,russian);}
    private String[] tr(String[] values){return UiLanguage.labels(values,russian);}
    private void applyButtonLabel(Button b,String key){
        if(b instanceof HudIconButton)((HudIconButton)b).label(key,tr(key));
        else{b.setTag(key);b.setText(tr(key));}
    }
    private void labelButton(Button b,String key){applyButtonLabel(b,key);localizedButtons.add(b);}
    private void refreshLanguage(){
        russian=UiLanguage.russian(language,java.util.Locale.getDefault());
        for(Button b:localizedButtons)if(b.getTag() instanceof String)applyButtonLabel(b,(String)b.getTag());
        refreshHudChrome();
        if(editorHint!=null)editorHint.setText(tr(mapEditing?"Map editor — choose tool":"Select or choose a tool"));
        renderMapStatus();closePartBrowser();closeInspector();refreshEditorToolbar(true);refreshQuickActions(true);
        if(currentHud!=null)renderGameHud(currentHud);
        if(menuVisible())buildMainMenu();
    }
    private GameAudio audio;
    private boolean soundEnabled=true;
    private int soundVolume=60;
    private final java.util.concurrent.atomic.AtomicBoolean audioQueued=new java.util.concurrent.atomic.AtomicBoolean();
    private volatile int audioGeneration;
    private final boolean prerelease=true;
    private final Object cameraLock=new Object();
    private float yaw,pitch,zoom=1,lastX,lastY;
    private int cameraPointer=-1;
    private boolean reset=true;
    private int dp(float v){return Math.round(v*getResources().getDisplayMetrics().density);}
    private final java.util.concurrent.atomic.AtomicReference<String> pendingHud=new java.util.concurrent.atomic.AtomicReference<>();
    private final java.util.concurrent.atomic.AtomicBoolean hudQueued=new java.util.concurrent.atomic.AtomicBoolean();
    private void update(String s){
        if(s==null)return;
        pendingHud.set(s);
        scheduleHud();
    }
    private void scheduleHud(){
        if(!hudQueued.compareAndSet(false,true))return;
        runOnUiThread(()->{
            try{
            String s=pendingHud.getAndSet(null);
            if(s==null)return;
            if(isFinishing()||isDestroyed())return;
            HudState parsed=HudState.parse(s);
            if(parsed!=null){
                // Ignore a queued report from the previous editor/drive mode.
                if(HudState.has(parsed.flags,HudState.DRIVING)==editing)return;
                currentHud=parsed;renderGameHud(parsed);refreshQuickActions(false);
            }else{
                currentHud=null;if(metricStrip!=null)metricStrip.clear();latestFps="FPS --";refreshHudChrome();status.setText(tr(s));
                detailsScroll.setCompact(false);detailsScroll.setDocked(false);detailsScroll.setVisibility(View.VISIBLE);refreshQuickActions(false);
            }
            }finally{hudQueued.set(false);if(pendingHud.get()!=null)scheduleHud();}
        });
    }
    private void refreshHudChrome(){
        if(fps==null)return;
        int flags=currentHud==null?0:currentHud.flags;
        ReplayStatus recording=replayStatus;
        String rec=recording!=null&&recording.active()?ReplayStatus.clock(recording.duration):"";
        String label=HudState.header(tr(HudState.workspace(editing,mapEditing,flags)),latestFps,showFps,rec);
        if(editing){
            int kind=mapEditing?1:0;
            label+="\n"+tr(draftStatus[kind]);
            if(draftBackedUp[kind])label+=" · "+tr("Recovery current");
        }
        if(!label.contentEquals(fps.getText()))fps.setText(label);
        if(modeButton!=null){
            String key=HudState.modeAction(editing,mapEditing);
            if(!key.equals(modeButton.getTag()))applyButtonLabel(modeButton,key);
        }
    }
    private void renderGameHud(HudState state){
        latestFps=state.fps;refreshHudChrome();
        if(metricStrip!=null)metricStrip.render(editing?null:state.metrics,this::tr);
        detailsScroll.setCompact(!editing);
        detailsScroll.setDocked(true);
        String game=UiLanguage.hud(state.gameplay(),russian);
        if(!game.contentEquals(status.getText()))status.setText(game);
        int visibility=game.isEmpty()||(!editing&&liveReportHidden)?View.GONE:View.VISIBLE;
        if(detailsScroll.getVisibility()!=visibility)detailsScroll.setVisibility(visibility);
    }
    private void showHudDetails(){
        if(paused||modePending)return;
        clearInput();
        HudState snapshot=currentHud;
        if(snapshot==null){
            String report=status.getText().toString();
            new AlertDialog.Builder(this).setMessage(report.isEmpty()?tr("Waiting for game status"):report).setPositiveButton(tr("OK"),null).show();return;
        }
        boolean overflowAvailable=!editing&&!hiddenDirectActions.isEmpty();
        String[] detailItems=overflowAvailable?new String[]{"Game information","Diagnostics","Additional direct controls"}:new String[]{"Game information","Diagnostics"};
        AlertDialog.Builder detailMenu=new AlertDialog.Builder(this).setTitle(tr("Details"))
            .setItems(tr(detailItems),(d,i)->{
                if(paused||isDestroyed())return;
                if(i==2){showHiddenDirectActions();return;}
                String value=i==0?snapshot.gameplay():snapshot.diagnostics;
                if(value.isEmpty())value=tr(i==0?"No game information":"Enable extended diagnostics in Settings for more metrics");
                String report=UiLanguage.hud(value,russian);
                ScrollView scroll=new ScrollView(this);TextView text=new TextView(this);
                text.setText(report);text.setTextColor(CvPalette.TEXT);text.setTextSize(14);text.setTextIsSelectable(true);
                text.setPadding(dp(16),dp(8),dp(16),dp(8));scroll.addView(text);
                new AlertDialog.Builder(this).setTitle(tr(i==0?"Game information":"Diagnostics")).setView(scroll)
                    .setPositiveButton(tr("Close"),null).setNeutralButton(tr("Copy"),(x,w)->{
                        getSystemService(ClipboardManager.class).setPrimaryClip(ClipData.newPlainText("Crafty Vehicles HUD",report));
                    }).show();
            }).setNegativeButton(tr("Cancel"),null);
        if(!editing)detailMenu.setNeutralButton(tr(liveReportHidden?"Show live report":"Hide live report"),(d,w)->{
            if(editing||paused||modePending||isDestroyed()||currentHud==null)return;
            liveReportHidden=!liveReportHidden;renderGameHud(currentHud);hud.requestLayout();
        });
        detailMenu.show();
    }
    private void showHiddenDirectActions(){
        if(!equipmentContext(runUiGeneration)||hiddenDirectActions.isEmpty())return;
        final long generation=runUiGeneration;
        java.util.ArrayList<Button> available=new java.util.ArrayList<>(hiddenDirectActions);
        String[] names=new String[available.size()];for(int i=0;i<names.length;i++)names[i]=available.get(i).getContentDescription().toString();
        new AlertDialog.Builder(this).setTitle(tr("Additional direct controls")).setItems(names,(d,i)->{
            if(!equipmentContext(generation)||layoutEditing||i<0||i>=available.size())return;
            Button source=available.get(i);if(controlButtons.containsValue(source))source.performClick();
        }).setNegativeButton(tr("Cancel"),null).show();
    }
    private void refreshQuickActions(boolean force){refreshQuickActions(force,false);}
    private void refreshQuickActions(boolean force,boolean editingPageChange){
        if(driveRow==null||layoutEditing&&!editingPageChange)return;
        if(editingPageChange&&(!layoutEditing||editing||dragButton!=null))return;
        int flags=editing?0:currentHud==null?HudState.DRIVING:currentHud.flags;
        if(!force&&flags==renderedGameFlags)return;
        renderedGameFlags=flags;
        // The five drive views remain attached: a capability update must not cancel held pedals.
        for(String id:new java.util.ArrayList<>(controlButtons.keySet()))if(!id.startsWith("drive:")){
            driveRow.removeView(controlButtons.remove(id));
        }
        if(HudState.has(flags,HudState.DRIVING)){
            // Keep the full equipment and action routes available for unusually dense vehicles.
            // Keep at least one route to every secondary function even on crowded screens.
            if(HudState.has(flags,HudState.PULSE))addControl("fire","Fire pulse","",()->{
                if(currentHud!=null&&HudState.has(currentHud.flags,HudState.PULSE))editCommand("weapon_selected","");
            });
            for(HudState.Action action:HudState.direct(flags)){
                addControl("game:"+action.command+":"+action.payload,action.label,action.payload,()->{
                    if(currentHud==null)return;
                    for(HudState.Action available:HudState.direct(currentHud.flags))
                        if(available.command.equals(action.command)&&available.payload.equals(action.payload)){
                            editCommand(action.command,action.payload);return;
                        }
                });
            }
            if(!HudState.has(flags,HudState.AUTO_TRIAL))addControl("menu:equipment","Equipment","",()->equipmentMenu());
            if(HudState.has(flags,HudState.FLEET))addControl("menu:fleet","Fleet","",()->fleetMenu());
            addControl("menu:actions","Game actions","",()->gameActionsMenu());
            if(liveEquipment!=null&&!HudState.has(flags,HudState.AUTO_TRIAL)){
                EquipmentPanelModel model=liveEquipment;
                equipmentPage=model.clampPage(equipmentPage);
                if(model.pageCount()>1){
                    String page=(equipmentPage+1)+"/"+model.pageCount();
                    addControl("equipment_page:previous","Previous equipment page",page,()->changeEquipmentPage(model,-1));
                    addControl("equipment_page:next","Next equipment page",page,()->changeEquipmentPage(model,1));
                    for(String id:new String[]{"equipment_page:previous","equipment_page:next"})controlButtons.get(id).setOnLongClickListener(b->{if(layoutEditing)return false;showEquipmentPages();return true;});
                }
                for(EquipmentPanelModel.Action action:model.directPage(equipmentPage)){
                    String key="equipment:"+model.context+":"+action.command+":"+action.id;
                    addControl(key,action.label,action.id,()->{
                        if(liveEquipment!=model)return;
                        editCommand("equipment_ui_apply",model.payload(action));
                    });
                }
            }
        }
        applyTouchLayout();updateLayoutPageButton();
    }
    private void changeEquipmentPage(EquipmentPanelModel model,int direction){
        if(layoutEditing||liveEquipment!=model||!equipmentContext(runUiGeneration))return;
        selectEquipmentPage(model,model.stepPage(equipmentPage,direction));
    }
    private void selectEquipmentPage(EquipmentPanelModel model,int page){
        if(liveEquipment!=model||!equipmentContext(runUiGeneration)||dragButton!=null)return;
        int next=model.clampPage(page);if(next==equipmentPage)return;
        equipmentPage=next;selectedControl=null;refreshQuickActions(true,layoutEditing);
    }
    private void updateLayoutPageButton(){
        if(layoutPageButton==null)return;
        boolean visible=layoutEditing&&!editing&&liveEquipment!=null&&liveEquipment.pageCount()>1;
        layoutPageButton.setVisibility(visible?View.VISIBLE:View.GONE);
        if(visible){String page=(equipmentPage+1)+"/"+liveEquipment.pageCount();((HudIconButton)layoutPageButton).setBadge(page);layoutPageButton.setContentDescription(tr("Equipment pages")+" · "+page);}
    }
    private void showEquipmentPages(){
        if(editing||paused||modePending||dragButton!=null||liveEquipment==null||liveEquipment.pageCount()<2)return;
        final EquipmentPanelModel model=liveEquipment;final long generation=runUiGeneration;
        String[] pages=new String[model.pageCount()];
        for(int i=0;i<pages.length;i++){String ids=model.pageModules(i);pages[i]=(i+1)+"/"+pages.length+(ids.isEmpty()?"":" · #"+ids);}
        if(!layoutEditing)clearInput();
        new AlertDialog.Builder(this).setTitle(tr("Equipment pages")).setSingleChoiceItems(pages,equipmentPage,(d,i)->{
            d.dismiss();if(equipmentContext(generation)&&liveEquipment==model)selectEquipmentPage(model,i);
        }).setNegativeButton(tr("Cancel"),null).show();
    }
    private void addControl(String id,String label,String detail,Runnable action){
        HudIconButton button=new HudIconButton(this);
        button.label(label,tr(label));button.setTag(null);
        if(HudGlyph.forKey(label)==null){button.setText(tr(label));button.setMaxLines(2);button.setTextSize(10);}
        button.setBadge(detail);
        button.setContentDescription(tr(label)+(detail.isEmpty()?"":id.startsWith("equipment_page:")?" · "+detail:" #"+detail));
        if(Build.VERSION.SDK_INT>=26)button.setTooltipText(button.getContentDescription());
        final long generation=runUiGeneration;
        button.setOnClickListener(v->{if(!layoutEditing&&equipmentContext(generation)&&controlButtons.get(id)==button)action.run();});
        button.setOnTouchListener((v,e)->layoutEditing&&dragControl(id,button,e));
        controlButtons.put(id,button);driveRow.addView(button);
    }
    private void addDriveControl(String key,int bit){
        Button b=hold(key,bit);controlButtons.put("drive:"+key,b);driveRow.addView(b);
    }
    private void acceptEquipment(String wire,long generation){
        if(!equipmentContext(generation)||wire.equals(liveEquipmentWire))return;
        EquipmentPanelModel previous=liveEquipment;
        liveEquipmentWire=wire;liveEquipment=EquipmentPanelModel.parse(wire);
        equipmentPage=liveEquipment==null?0:liveEquipment.preservePage(previous,equipmentPage);
        if(layoutEditing&&!editing&&dragButton==null)refreshQuickActions(true,true);else refreshQuickActions(true);
        updateLayoutPageButton();
    }
    private void clearInput(){
        controls.clear();for(Button b:driveButtons)b.setPressed(false);
        cameraPointer=-1;
        synchronized(cameraLock){yaw=pitch=0;zoom=1;}
    }
    private Button hold(String text,int bit){
        Button b=new HudIconButton(this);labelButton(b,text);b.setMinWidth(dp(56));b.setMinimumHeight(dp(48));
        driveButtons.add(b);driveBits.put(b,bit);
        CvUiStyle.button(b,dp(8),dp(1),touchLayout.alpha(),false,bit==ControlState.BRAKE);
        b.setOnTouchListener((v,e)->{
            if(layoutEditing)return dragControl("drive:"+text,b,e);
            if(paused||editing||modePending||menuVisible()){controls.cancel(bit);b.setPressed(false);return true;}
            int a=e.getActionMasked();
            if(a==MotionEvent.ACTION_DOWN||a==MotionEvent.ACTION_POINTER_DOWN)controls.down(bit,e.getPointerId(e.getActionIndex()));
            else if(a==MotionEvent.ACTION_POINTER_UP||a==MotionEvent.ACTION_UP)controls.up(bit,e.getPointerId(e.getActionIndex()));
            else if(a==MotionEvent.ACTION_CANCEL)controls.cancel(bit);
            b.setPressed(ControlState.held(controls.snapshot(),bit));
            return true;
        });return b;
    }
    private void applyInsets(WindowInsets insets){
        // Use actual system/cutout/gesture/corner insets, plus a small visual gap.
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
        HudInsets margin=safe.padded(dp(4));
        hud.setPadding(margin.left,margin.top,margin.right,margin.bottom);
    }
    private Button toggle(String text,Runnable action){
        Button b=new Button(this);labelButton(b,text);b.setTextSize(12);b.setMinWidth(dp(44));b.setMinimumWidth(dp(44));b.setMinHeight(dp(40));b.setMinimumHeight(dp(40));b.setPadding(dp(7),dp(4),dp(7),dp(4));CvUiStyle.button(b,dp(6),dp(1),230,false,false);b.setOnClickListener(v->action.run());return b;
    }
    private void applyTouchLayout(){
        lastTouchWidth=-1;lastTouchRaise=-1;lastTouchTop=-1;fitTouchButtons();
    }
    private ControlPlacement.Position savedControl(String id){
        if(layoutEditing&&controlDraft.containsKey(id))return controlDraft.get(id);
        if(layoutEditing&&layoutReset)return null;
        return ControlPlacement.Position.parse(prefs.getString("hud_control:"+id,""));
    }
    private void fitTouchButtons(){
        if(hud==null||driveRow==null)return;
        int width=hud.getWidth()-hud.getPaddingLeft()-hud.getPaddingRight();
        int safeHeight=hud.getHeight()-hud.getPaddingTop()-hud.getPaddingBottom();
        int top=Math.max(0,hudTop.getMeasuredHeight());
        int bottom=editing||hudBottomInfo==null||hudBottomInfo.getVisibility()!=View.VISIBLE?0:hudBottomInfo.getMeasuredHeight();
        int height=HudMetrics.controlHeight(safeHeight,top,bottom);
        if(width<=0)return;
        if(width==lastTouchWidth&&height==lastTouchRaise&&top==lastTouchTop)return;
        lastTouchWidth=width;lastTouchRaise=height;lastTouchTop=top;
        hiddenDirectActions.clear();
        if(height<=0){
            clearInput();drivingHud.setVisibility(View.GONE);renderOverflow(java.util.Collections.emptyList());
            for(Button b:controlButtons.values())if(!driveBits.containsKey(b))hiddenDirectActions.add(b);
            return;
        }
        drivingHud.setVisibility(editing?View.GONE:View.VISIBLE);
        FrameLayout.LayoutParams host=(FrameLayout.LayoutParams)drivingHud.getLayoutParams();
        if(host.topMargin!=top||host.height!=height){host.topMargin=top;host.height=height;drivingHud.setLayoutParams(host);}
        int minimum=dp(48),gap=dp(3),railHeight=dp(52);
        int preferred=Math.max(minimum,Math.min(dp(84),touchLayout.preferredWidth(dp(56))));
        java.util.ArrayList<ControlPlacement.Position> savedPositions=new java.util.ArrayList<>();
        for(String id:controlButtons.keySet())savedPositions.add(savedControl(id));
        ControlPlacement.Plan plan=ControlPlacement.plan(savedPositions,width,height,preferred,minimum,dp(120),gap,railHeight,touchLayout.mirrored);
        layoutBaseSide=plan.base;controlOverflow=plan.overflow;
        FrameLayout.LayoutParams area=(FrameLayout.LayoutParams)driveRow.getLayoutParams();
        if(area.height!=plan.height){area.height=plan.height;driveRow.setLayoutParams(area);}
        java.util.ArrayList<Button> missing=new java.util.ArrayList<>();
        int index=0;
        for(java.util.Map.Entry<String,Button> entry:controlButtons.entrySet()){
            Button b=entry.getValue();
            ControlPlacement.Box box=plan.boxes.get(index++);
            if(box==null){
                Integer bit=driveBits.get(b);if(bit!=null){controls.cancel(bit);b.setPressed(false);}else missing.add(b);
                b.setVisibility(View.GONE);continue;
            }
            int side=box.side;b.setVisibility(View.VISIBLE);
            FrameLayout.LayoutParams lp=(FrameLayout.LayoutParams)b.getLayoutParams();
            if(lp.width!=side||lp.height!=side||lp.leftMargin!=box.x||lp.topMargin!=box.y||lp.gravity!=(Gravity.TOP|Gravity.LEFT)){
                lp=new FrameLayout.LayoutParams(side,side,Gravity.TOP|Gravity.LEFT);lp.leftMargin=box.x;lp.topMargin=box.y;b.setLayoutParams(lp);
            }
            b.setMinWidth(0);b.setMinimumWidth(0);b.setMinHeight(0);b.setMinimumHeight(0);b.setPadding(dp(2),0,dp(2),0);
            CvUiStyle.button(b,side/2,dp(1),touchLayout.alpha(),layoutEditing&&entry.getKey().equals(selectedControl),"BRAKE".equals(b.getTag()));
        }
        if(!plan.rail)hiddenDirectActions.addAll(missing);
        renderOverflow(plan.rail?missing:java.util.Collections.emptyList());
        updateLayoutSizeButtons();
    }
    private void renderOverflow(java.util.List<Button> missing){
        if(overflowRail==null)return;
        overflowRail.setVisibility(missing.isEmpty()?View.GONE:View.VISIBLE);
        if(overflowSources.equals(missing))return;
        overflowSources.clear();overflowSources.addAll(missing);overflowActions.removeAllViews();
        for(Button original:missing){
            HudIconButton copy=new HudIconButton(this);((HudIconButton)original).copyPresentation(copy);
            copy.setMinimumWidth(dp(48));copy.setMinWidth(0);copy.setMinimumHeight(dp(48));copy.setTextSize(11);copy.setMaxLines(2);copy.setPadding(dp(2),0,dp(2),0);
            CvUiStyle.button(copy,dp(24),dp(1),touchLayout.alpha(),false,false);
            copy.setOnClickListener(v->{if(!layoutEditing&&equipmentContext(runUiGeneration)&&controlButtons.containsValue(original))original.performClick();});
            if(original.isLongClickable())copy.setOnLongClickListener(v->!layoutEditing&&controlButtons.containsValue(original)&&original.performLongClick());
            LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(dp(64),dp(48));lp.setMargins(dp(2),dp(2),dp(2),dp(2));overflowActions.addView(copy,lp);
        }
        overflowRail.setContentDescription(tr("Additional direct controls")+" · "+missing.size());
    }
    private FrameLayout controlSurface(){return editing?editorFloating:driveRow;}
    private java.util.Map<String,Button> activeControlButtons(){return editing?editorFloatButtons:controlButtons;}
    private void refitActiveControls(){if(editing)fitEditorControls();else applyTouchLayout();}
    private int dragPointer=-1,dragX,dragY;
    private float dragStartX,dragStartY;
    private Button dragButton;
    private boolean dragControl(String id,Button b,MotionEvent e){
        int action=e.getActionMasked();
        if(action==MotionEvent.ACTION_DOWN){
            if(dragButton!=null)return true;
            selectedControl=id;selectedEditorTool=null;
            if(editing){applyButtonLabel(layoutMinus,"Decrease selected control size");applyButtonLabel(layoutPlus,"Increase selected control size");}
            updateLayoutSizeButtons();
            dragButton=b;dragPointer=e.getPointerId(0);dragStartX=e.getRawX();dragStartY=e.getRawY();
            FrameLayout.LayoutParams lp=(FrameLayout.LayoutParams)b.getLayoutParams();dragX=lp.leftMargin;dragY=lp.topMargin;b.setPressed(true);return true;
        }
        if(dragButton!=b)return true;
        if(action==MotionEvent.ACTION_MOVE&&e.findPointerIndex(dragPointer)==0){
            int x=ControlPlacement.clamp(dragX+Math.round(e.getRawX()-dragStartX),0,Math.max(0,controlSurface().getWidth()-b.getWidth()));
            int y=ControlPlacement.clamp(dragY+Math.round(e.getRawY()-dragStartY),0,Math.max(0,controlSurface().getHeight()-b.getHeight()));
            b.setTranslationX(x-dragX);b.setTranslationY(y-dragY);return true;
        }
        if(action==MotionEvent.ACTION_POINTER_UP&&e.getPointerId(e.getActionIndex())!=dragPointer)return true;
        if(action==MotionEvent.ACTION_UP||action==MotionEvent.ACTION_CANCEL||action==MotionEvent.ACTION_POINTER_UP){
            int x=dragX+Math.round(b.getTranslationX()),y=dragY+Math.round(b.getTranslationY());
            int endedPointer=dragPointer;
            b.setTranslationX(0);b.setTranslationY(0);b.setPressed(false);dragButton=null;dragPointer=-1;
            if(action!=MotionEvent.ACTION_CANCEL&&e.getPointerId(e.getActionIndex())==endedPointer){
                ControlPlacement.Box target=new ControlPlacement.Box(x,y,b.getWidth());
                boolean free=true;
                for(Button other:activeControlButtons().values())if(other!=b&&other.getVisibility()==View.VISIBLE){
                    FrameLayout.LayoutParams lp=(FrameLayout.LayoutParams)other.getLayoutParams();
                    if(target.overlaps(new ControlPlacement.Box(lp.leftMargin,lp.topMargin,other.getWidth()))){free=false;break;}
                }
                if(free){ControlPlacement.Position previous=savedControl(id);
                    ControlPlacement.Position moved=ControlPlacement.Position.from(x,y,controlSurface().getWidth(),controlSurface().getHeight(),b.getWidth(),touchLayout.mirrored);
                    controlDraft.put(id,previous==null?moved:moved.withScale(previous.scale));refitActiveControls();}
                else Toast.makeText(this,tr("Control overlaps another button"),Toast.LENGTH_SHORT).show();
            }
            if(editing&&editorStateBits!=renderedEditorBits)refreshEditorToolbar(false);
            else if(!editing&&layoutEditing&&liveEquipment!=null)updateLayoutPageButton();
        }
        return true;
    }
    private void updateLayoutSizeButtons(){
        if(layoutMinus==null||layoutPlus==null)return;
        if(editing&&layoutEditing&&selectedControl==null){
            java.util.ArrayList<EditorUiState.Action> active=new java.util.ArrayList<>(EditorUiState.orderedToolbar(renderedEditorBits,editorToolDraft));active.removeIf(a->!EditorUiState.movable(a));
            int selected=active.indexOf(selectedEditorTool);
            layoutMinus.setEnabled(selected>0);layoutPlus.setEnabled(selected>=0&&selected<active.size()-1);return;
        }
        Button selected=selectedControl==null?null:activeControlButtons().get(selectedControl);
        boolean enabled=layoutEditing&&selected!=null&&selected.getVisibility()==View.VISIBLE;
        layoutMinus.setEnabled(enabled);layoutPlus.setEnabled(enabled);
        if(enabled){ControlPlacement.Position p=savedControl(selectedControl);int scale=p==null?100:p.scale;
            layoutMinus.setEnabled(scale>75);layoutPlus.setEnabled(scale<150);
            layoutMinus.setContentDescription(tr("Decrease selected control size")+" · "+scale+"%");
            layoutPlus.setContentDescription(tr("Increase selected control size")+" · "+scale+"%");
        }
    }
    private void resizeSelectedControl(int delta){
        if(!layoutEditing)return;
        if(editing&&selectedControl==null){
            if(selectedEditorTool!=null){editorToolDraft=EditorUiState.moveTool(renderedEditorBits,editorToolDraft,selectedEditorTool,delta);refreshEditorToolbar(true);}
            return;
        }
        if(selectedControl==null||dragButton!=null)return;
        Button b=activeControlButtons().get(selectedControl);if(b==null||b.getVisibility()!=View.VISIBLE)return;
        FrameLayout.LayoutParams lp=(FrameLayout.LayoutParams)b.getLayoutParams();
        ControlPlacement.Position previous=savedControl(selectedControl);
        int scale=previous==null?100:previous.scale;
        int next=ControlPlacement.clamp(scale+delta,75,150);
        int side=ControlPlacement.clamp(Math.round((editing?editorBaseSide:layoutBaseSide)*next/100f),dp(48),dp(editing?78:120));
        int w=controlSurface().getWidth(),h=controlSurface().getHeight();if(side>w||side>h)return;
        int x=ControlPlacement.clamp(lp.leftMargin+(b.getWidth()-side)/2,0,w-side),y=ControlPlacement.clamp(lp.topMargin+(b.getHeight()-side)/2,0,h-side);
        ControlPlacement.Box proposed=new ControlPlacement.Box(x,y,side);
        for(Button other:activeControlButtons().values())if(other!=b&&other.getVisibility()==View.VISIBLE){FrameLayout.LayoutParams q=(FrameLayout.LayoutParams)other.getLayoutParams();
            if(proposed.overlaps(new ControlPlacement.Box(q.leftMargin,q.topMargin,other.getWidth()))){Toast.makeText(this,tr("Control overlaps another button"),Toast.LENGTH_SHORT).show();return;}}
        controlDraft.put(selectedControl,ControlPlacement.Position.from(x,y,w,h,side,touchLayout.mirrored).withScale(next));refitActiveControls();
    }
    private void applyPanelAnchors(){
        if(metricsDock!=null)metricsDock.setAnchor(metricsAnchor);
        if(reportDock!=null)reportDock.setAnchor(reportAnchor);
        if(hudBottomInfo==null||hudTop==null||metricsDock==null||reportDock==null)return;
        boolean m=!editing&&metricsBottom, r=!editing&&reportBottom;
        moveInfoDock(metricsDock,m?hudBottomInfo:hudTop,true);
        moveInfoDock(reportDock,r?hudBottomInfo:hudTop,false);
        hudBottomInfo.setVisibility(m||r?View.VISIBLE:View.GONE);
        metricsDock.setDock(m,value->{if(layoutEditing&&!editing){metricsBottom=value;applyPanelAnchors();applyTouchLayout();}});
        reportDock.setDock(r,value->{if(layoutEditing&&!editing){reportBottom=value;applyPanelAnchors();applyTouchLayout();}});
        hud.requestLayout();
    }
    private void moveInfoDock(HudDockRow row,LinearLayout target,boolean first){
        if(row.getParent()==target)return;
        if(row.getParent() instanceof android.view.ViewGroup)((android.view.ViewGroup)row.getParent()).removeView(row);
        int index=first?(target==hudTop?1:0):target.getChildCount();
        target.addView(row,Math.min(index,target.getChildCount()),new LinearLayout.LayoutParams(-1,-2));
    }
    private void toggleControlLayout(){
        if(paused||modePending||menuVisible())return;
        if(layoutEditing){finishControlLayout(true);return;}
        clearInput();layoutEditing=true;layoutReset=false;controlDraft.clear();selectedControl=null;
        originalMetricsAnchor=metricsAnchor;originalReportAnchor=reportAnchor;originalMetricsBottom=metricsBottom;originalReportBottom=reportBottom;
        if(editing){
            closePartBrowser();closeInspector();selectedEditorTool=null;
            editorToolDraft=new java.util.ArrayList<>(mapEditing?mapToolOrder:vehicleToolOrder);
            applyButtonLabel(layoutMinus,"Move tool left");applyButtonLabel(layoutPlus,"Move tool right");refreshEditorToolbar(true);
        }else{metricsDock.setEditing(true);reportDock.setEditing(true);}
        layoutMinus.setVisibility(View.VISIBLE);layoutPlus.setVisibility(View.VISIBLE);updateLayoutSizeButtons();updateLayoutPageButton();hud.requestLayout();
        applyButtonLabel(layoutButton,"Apply control layout");
        Toast.makeText(this,tr(editing?"Drag floating tools or select a toolbar tool to reorder. Apply saves; Back cancels. Hold Apply to reset.":"Drag buttons or information panels. Drag a panel up or down to switch edge. Apply saves; Back cancels."),Toast.LENGTH_LONG).show();
    }
    private void finishControlLayout(boolean save){
        if(!layoutEditing)return;
        if(dragButton!=null){dragButton.setTranslationX(0);dragButton.setTranslationY(0);dragButton.setPressed(false);dragButton=null;}
        dragPointer=-1;
        if(save&&editing){
            if(mapEditing)mapToolOrder=new java.util.ArrayList<>(editorToolDraft);else vehicleToolOrder=new java.util.ArrayList<>(editorToolDraft);
            SharedPreferences.Editor change=prefs.edit().putString(mapEditing?"hud_map_tools":"hud_vehicle_tools",EditorUiState.encodeOrder(editorToolDraft));
            if(layoutReset)for(String key:prefs.getAll().keySet())if(key.startsWith("hud_control:"+editorPrefix()))change.remove(key);
            for(java.util.Map.Entry<String,ControlPlacement.Position> entry:controlDraft.entrySet())if(entry.getKey().startsWith(editorPrefix()))change.putString("hud_control:"+entry.getKey(),entry.getValue().encode());
            change.apply();
        }else if(save){
            SharedPreferences.Editor change=prefs.edit();
            if(layoutReset)for(String key:prefs.getAll().keySet())if(key.startsWith("hud_control:")&&!key.startsWith("hud_control:editor:"))change.remove(key);
            for(java.util.Map.Entry<String,ControlPlacement.Position> entry:controlDraft.entrySet())change.putString("hud_control:"+entry.getKey(),entry.getValue().encode());
            change.putInt("hud_metrics_anchor",metricsAnchor).putInt("hud_report_anchor",reportAnchor)
                .putBoolean("hud_metrics_bottom",metricsBottom).putBoolean("hud_report_bottom",reportBottom).apply();
        }else{metricsAnchor=originalMetricsAnchor;reportAnchor=originalReportAnchor;metricsBottom=originalMetricsBottom;reportBottom=originalReportBottom;}
        metricsDock.setEditing(false);reportDock.setEditing(false);applyPanelAnchors();
        layoutEditing=false;layoutReset=false;controlDraft.clear();selectedControl=null;clearInput();
        layoutMinus.setVisibility(View.GONE);layoutPlus.setVisibility(View.GONE);updateLayoutPageButton();hud.requestLayout();
        applyButtonLabel(layoutButton,"Edit control layout");
        applyButtonLabel(layoutMinus,"Decrease selected control size");applyButtonLabel(layoutPlus,"Increase selected control size");
        selectedEditorTool=null;editorToolDraft.clear();refreshEditorToolbar(true);refreshQuickActions(true);
    }
    private void settingsTouch(LinearLayout form,SettingsDraft transaction){
        TouchLayout[] draft={transaction.touch};
        TextView sizeLabel=new TextView(this),opacityLabel=new TextView(this);sizeLabel.setTextColor(CvPalette.MUTED);opacityLabel.setTextColor(CvPalette.MUTED);
        SeekBar size=new SeekBar(this);size.setMax(65);size.setProgress(draft[0].size-85);size.setMinimumHeight(dp(48));
        SeekBar opacity=new SeekBar(this);opacity.setMax(65);opacity.setProgress(draft[0].opacity-35);opacity.setMinimumHeight(dp(48));
        form.addView(sizeLabel);form.addView(size);form.addView(opacityLabel);form.addView(opacity);
        CheckBox mirror=settingsCheck(form,"Swap steering and pedals",draft[0].mirrored);
        menuNote(form,"Edit control layout in the game to move individual buttons.");
        Runnable refresh=()->{
            draft[0]=new TouchLayout(size.getProgress()+85,opacity.getProgress()+35,mirror.isChecked());transaction.touch=draft[0];
            sizeLabel.setText(tr("Control size")+": "+draft[0].size+"%");opacityLabel.setText(tr("Control opacity")+": "+draft[0].opacity+"%");
        };
        size.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onProgressChanged(SeekBar bar,int v,boolean user){refresh.run();size.setContentDescription(tr("Control size")+" "+(v+85)+"%");}
            public void onStartTrackingTouch(SeekBar bar){}public void onStopTrackingTouch(SeekBar bar){}
        });
        opacity.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onProgressChanged(SeekBar bar,int v,boolean user){refresh.run();opacity.setContentDescription(tr("Control opacity")+" "+(v+35)+"%");}
            public void onStartTrackingTouch(SeekBar bar){}public void onStopTrackingTouch(SeekBar bar){}
        });
        mirror.setOnCheckedChangeListener((b,v)->refresh.run());refresh.run();captureSettings=refresh;
    }
    private Button menuButton(String key,Runnable action,boolean primary){
        Button b=new Button(this);b.setText(tr(key));b.setTextSize(16);b.setMinimumHeight(dp(CvPalette.PRIMARY_DP));b.setPadding(dp(12),dp(8),dp(12),dp(8));
        CvUiStyle.button(b,dp(10),dp(1),255,primary,false);b.setOnClickListener(v->{if(!paused&&!modePending)action.run();});return b;
    }
    private void menuRow(LinearLayout body,String left,Runnable first,String right,Runnable second){
        LinearLayout row=new LinearLayout(this);
        for(int i=0;i<2;i++){
            Button b=menuButton(i==0?left:right,i==0?first:second,"Continue".equals(i==0?left:right));
            LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(0,-2,1);p.setMargins(dp(4),dp(4),dp(4),dp(4));row.addView(b,p);
        }
        body.addView(row,new LinearLayout.LayoutParams(-1,-2));
    }
    private void menuAction(LinearLayout body,String key,Runnable action,boolean primary){
        Button b=menuButton(key,action,primary);
        LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(-1,-2);p.setMargins(dp(4),dp(4),dp(4),dp(4));body.addView(b,p);
    }
    private void menuNote(LinearLayout body,String key){
        TextView note=new TextView(this);note.setText(tr(key));note.setTextColor(CvPalette.MUTED);
        note.setTextSize(14);note.setPadding(dp(4),dp(6),dp(4),dp(6));body.addView(note);
    }
    private String pageTitle(Page page){
        switch(page){
            case PLAY:return "Play";
            case SANDBOX:return "Sandbox and proving grounds";
            case RACE:return "Racing";
            case COMBAT:return "Combat";
            case ENGINEERING:return "Engineering missions";
            case CONVOY:return "Convoy";
            case MAP_STUDIO:return "Map studio";
            case MULTIPLAYER:return "Multiplayer";
            case HOST:return "Create room";
            case CAREER:return "Career and lessons";
            case CAREER_BRANCH:return careerBranch.name();
            case SETTINGS:return "Settings";
            case DIAGNOSTICS:return "Diagnostics";
            default:return "CRAFTY VEHICLES";
        }
    }
    private void openPage(Page page){
        if(!menuVisible()||paused||modePending)return;
        navigation.push(page);buildMainMenu();
    }
    private void showMenuRoot(Page page){
        if(mainMenu==null||paused||modePending)return;
        finishControlLayout(false);
        clearSettingsDraft();closePartBrowser();closeInspector();closeEquipmentPanel();closeActiveRoomPanel();clearInput();navigation.reset(page);hud.setVisibility(View.INVISIBLE);
        mainMenu.setVisibility(View.VISIBLE);buildMainMenu();mainMenu.requestFocus();
    }
    private void menuBack(){
        if(navigation.current()==Page.SETTINGS){settingsBack();return;}
        if(navigation.back())buildMainMenu();else closeMainMenu();
    }
    private void catalogRows(LinearLayout body,UiActionCatalog.Group group){
        for(UiActionCatalog.Action action:UiActionCatalog.in(group))
            if(action.available(mapEditing))menuAction(body,action.label,()->runCatalogAction(action),false);
    }
    private void buildMainMenu(){
        if(mainMenu==null)return;
        mainMenu.removeAllViews();
        Page page=navigation.current();
        if(page==Page.SETTINGS){buildSettingsPage();return;}
        LinearLayout shell=new LinearLayout(this);shell.setOrientation(LinearLayout.VERTICAL);
        shell.setPadding(dp(12),dp(8),dp(12),dp(8));
        LinearLayout header=new LinearLayout(this);header.setGravity(Gravity.CENTER_VERTICAL);
        if(page!=Page.HOME){
            Button back=menuButton("Back",()->menuBack(),false);
            header.addView(back,new LinearLayout.LayoutParams(-2,-2));
        }
        TextView title=new TextView(this);title.setText(tr(pageTitle(page)));title.setTextColor(CvPalette.TEXT);
        title.setTypeface(null,Typeface.BOLD);title.setTextSize(page==Page.HOME?28:22);
        title.setPadding(dp(8),0,dp(8),0);header.addView(title,new LinearLayout.LayoutParams(0,-2,1));
        if(page==Page.HOME){
            header.addView(menuButton("Settings",()->openPage(Page.SETTINGS),false));
            header.addView(menuButton("Exit game",()->new AlertDialog.Builder(this).setMessage(tr("Exit Crafty Vehicles?"))
                .setPositiveButton(tr("Exit game"),(d,w)->finish()).setNegativeButton(tr("Cancel"),null).show(),false));
        }
        shell.addView(header,new LinearLayout.LayoutParams(-1,-2));
        ScrollView scroll=new ScrollView(this);scroll.setFillViewport(true);
        LinearLayout body=new LinearLayout(this);body.setOrientation(LinearLayout.VERTICAL);
        switch(page){
            case HOME:
                menuNote(body,"Build • Test • Compete");
                menuAction(body,"Continue",()->closeMainMenu(),true);
                menuRow(body,"Garage",()->menuGarage(()->{}),"Play",()->openPage(Page.PLAY));
                menuRow(body,"Multiplayer",()->openPage(Page.MULTIPLAYER),"Career and lessons",()->openPage(Page.CAREER));
                menuNote(body,"Menu blocks driving input, not the live simulation. Returning to the garage ends the current run or connection.");
                break;
            case PLAY:
                menuRow(body,"Sandbox and proving grounds",()->openPage(Page.SANDBOX),"Racing",()->openPage(Page.RACE));
                menuRow(body,"Combat",()->openPage(Page.COMBAT),"Engineering missions",()->openPage(Page.ENGINEERING));
                menuRow(body,"Convoy",()->openPage(Page.CONVOY),"Map studio",()->openPage(Page.MAP_STUDIO));
                break;
            case SANDBOX:catalogRows(body,UiActionCatalog.Group.SANDBOX);break;
            case RACE:
                catalogRows(body,UiActionCatalog.Group.RACE);
                menuAction(body,"AI race records",()->showRaceRecords(),false);
                break;
            case COMBAT:catalogRows(body,UiActionCatalog.Group.COMBAT);break;
            case ENGINEERING:catalogRows(body,UiActionCatalog.Group.ENGINEERING);break;
            case CONVOY:catalogRows(body,UiActionCatalog.Group.CONVOY);break;
            case MAP_STUDIO:
                menuAction(body,"Quick save map",()->{
                    if(editing){closeMainMenu();quickSave(true);}
                    else menuGarage(()->quickSave(true));
                },true);
                catalogRows(body,UiActionCatalog.Group.MAP_STUDIO);break;
            case MULTIPLAYER:
                menuNote(body,"Trusted local network only. Do not expose the port to the Internet.");
                menuAction(body,"Current room / workspace",()->editCommand("active_room_ui",""),false);
                menuAction(body,"Join room",()->showRoomBrowser(false),true);
                menuAction(body,"Create room",()->openPage(Page.HOST),false);
                menuAction(body,"Wi-Fi Direct (experimental)",()->openWifiDirect(),false);
                menuAction(body,"Shared editor workspace",()->menuGarage(()->sharedEditorMenu()),false);
                break;
            case HOST:
                menuNote(body,"Choose a game mode or a shared construction room.");
                catalogRows(body,UiActionCatalog.Group.HOST);
                menuAction(body,"Host shared editor",()->menuGarage(()->sharedEditorDialog(true)),false);
                break;
            case CAREER:careerOverview(body);break;
            case CAREER_BRANCH:careerBranchDetails(body);break;
            case SETTINGS:break; // rendered by the settings transaction page
            case DIAGNOSTICS:
                menuAction(body,"Diagnostics",()->saveJournal(true),false);
                menuAction(body,"Automatic benchmark",()->startBenchmark(),true);
                menuAction(body,"Model gallery",()->startGallery(),false);
                menuAction(body,"Model recognition test",()->startRecognition(),false);
                menuAction(body,"Recognition report",()->exportRecognition(),false);
                menuAction(body,"Model review report",()->exportModelReview(),false);
                menuAction(body,"Export model comparison image",()->exportModelImage(),false);
                menuAction(body,"Benchmark report",()->saveBenchmark(true),false);
                break;
        }
        scroll.addView(body,new ScrollView.LayoutParams(-1,-2));shell.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));
        mainMenu.addView(shell,new FrameLayout.LayoutParams(-1,-1));
    }
    private void openMainMenu(){showMenuRoot(Page.HOME);}
    private void closeMainMenu(){
        if(mainMenu==null)return;
        clearSettingsDraft();clearInput();navigation.reset(Page.HOME);mainMenu.setVisibility(View.GONE);hud.setVisibility(View.VISIBLE);hud.requestLayout();
    }
    private void runCatalogAction(UiActionCatalog.Action action){
        if(paused||modePending||handle==0||!action.available(mapEditing))return;
        Runnable execute=()->{
            switch(action.kind){
                case COMMAND:
                    if(action.command.equals("match_free")){chooseFreeMatchDuration();break;}
                    if(action.startsRun()){clearInput();modePending=true;}
                    if(action.selectsMap())selectCatalogMap(action);
                    else editCommand(action.command,action.payload);
                    break;
                case PASTE:pasteJson(action.command);break;
                case SAVE_MAP:saveNamedDialog(true);break;
                case LOAD_MAP:mapLibrary();break;
                case JOIN:showRoomBrowser(false);break;
                case DISCOVER:findLanRooms();break;
                case HOST:lanDialog(true,action.hostMode==-1,Math.max(0,action.hostMode));break;
            }
        };
        // Map Studio actions deliberately keep the active map editor open.
        // Game starts and network admission use the existing confirmed garage path.
        if(action.kind==UiActionCatalog.Kind.JOIN||action.kind==UiActionCatalog.Kind.DISCOVER)execute.run();
        else if(action.group==UiActionCatalog.Group.MAP_STUDIO&&editing){closeMainMenu();execute.run();}
        else menuGarage(execute);
    }
    private void chooseFreeMatchDuration(){
        if(paused||modePending||handle==0||!editing||mapEditing)return;
        final int[] seconds={60,180,300};
        String[] options={tr("1 minute"),tr("3 minutes"),tr("5 minutes")};
        final long owner=handle;
        new AlertDialog.Builder(this).setTitle(tr("Free for all"))
            .setSingleChoiceItems(options,1,null)
            .setNegativeButton(tr("Cancel"),null)
            .setPositiveButton(tr("Start run"),(dialog,which)->{
                if(paused||modePending||handle!=owner||!editing||mapEditing)return;
                int selected=((AlertDialog)dialog).getListView().getCheckedItemPosition();
                if(selected<0||selected>=seconds.length)return;
                clearInput();modePending=true;editCommand("match_free",Integer.toString(seconds[selected]));
            }).show();
    }
    private void selectCatalogMap(UiActionCatalog.Action action){
        if(!editing||mapEditing||modePending||paused||handle==0)return;
        if(action.command.equals("map_demo"))selectCatalogMapConfirmed(action);
        else guardDraftReplacement(true,false,action.label,()->selectCatalogMapConfirmed(action));
    }
    private void selectCatalogMapConfirmed(UiActionCatalog.Action action){
        if(!editing||mapEditing||modePending||paused||handle==0)return;
        clearInput();modePending=true;final long owner=handle;
        view.queueEvent(()->{
            String result=editorCommand(owner,action.command,action.payload);
            // Only a confirmed selection can open the briefing. Native still
            // validates the selected map and draft again on explicit start.
            boolean selected=HudState.mapSelectionSucceeded(action.command,result);
            String briefing=selected&&!action.command.equals("map_demo")?editorCommand(owner,"map_briefing",""):null;
            int bits=editorUiState(owner);
            runOnUiThread(()->{
                if(owner!=handle||paused||isDestroyed())return;
                modePending=false;
                if(selected)clearActiveDraft(true);
                editorMessage(result);applyEditorState(bits);
                if(selected&&briefing!=null)editorMessage(briefing);
                else if(selected)Toast.makeText(this,tr("Sandbox selected. Check your vehicle and start the run."),Toast.LENGTH_LONG).show();
                else Toast.makeText(this,tr(result),Toast.LENGTH_LONG).show();
            });
        });
    }
    private void menuGarage(Runnable next){
        if(paused||modePending||handle==0)return;
        if(editing&&!mapEditing){closeMainMenu();next.run();return;}
        Runnable enter=()->{
            if(paused||modePending||handle==0)return;
            clearInput();modePending=true;long h=handle;
            String command=editing?"map_exit":"edit";
            view.queueEvent(()->{
                String beforeTrial=command.equals("edit")?editorCommand(h,"draft_trial_result",""):null;
                boolean wasTrial=beforeTrial!=null&&beforeTrial.startsWith("DRAFT TRIAL1\n");
                String result=editorCommand(h,command,"");
                final String archived=wasTrial&&result.equals("OK EDIT")?editorCommand(h,"draft_trial_archive",""):null;
                final byte[] tested=archived!=null&&archived.startsWith("DRAFT ARCHIVE1\n")?exportBlueprint(h):null;
                pollCareerOnGl(h);pollReplayOnGl(h);
                int state=editorUiState(h);
                runOnUiThread(()->{
                    if(isFinishing()||isDestroyed()||h!=handle)return;
                    editorMessage(result);applyEditorState(state);
                    if("OK EDIT".equals(result)&&!paused){
                        if(tested!=null)persistTrial(archived,tested);
                        closeMainMenu();next.run();
                    }
                    else modePending=false;
                });
            });
        };
        if(editing)enter.run();
        else new AlertDialog.Builder(this).setMessage(tr("Return to garage? The current run or network connection will end.")).setPositiveButton(tr("Garage"),(d,w)->enter.run()).setNegativeButton(tr("Cancel"),null).show();
    }
    @Override public void onBackPressed(){
        if(layoutEditing){finishControlLayout(false);return;}
        if(benchmarkRunning){benchmarkStop=true;return;}
        if(galleryViewing||galleryClosing){exitGallery();return;}
        if(replayViewing||replayLoading){exitReplayViewer();return;}
        if(modePending)return;
        if(partDock!=null){closePartBrowser();return;}
        if(inspectorDock!=null){closeInspector();return;}
        if(menuVisible())menuBack();else openMainMenu();
    }
    private void editorMessage(String message){
        if(message==null||isFinishing()||isDestroyed())return;
        if(message.startsWith("REPLAY1\t")){replayStatus=ReplayStatus.parse(message);refreshHudChrome();return;}
        if(message.startsWith("INSPECTOR1\n")){if(inspectorContext())showSelectionInspector(message);return;}
        if(message.startsWith("CONVOY COMPONENTS\n")){if(!editing&&!paused)convoyComponentList(message.substring("CONVOY COMPONENTS\n".length()));return;}
        if(message.startsWith("CONVOY WORKSHOP\n")){if(!editing&&!paused)convoyWorkshopQuote(message.substring("CONVOY WORKSHOP\n".length()));return;}
        if(message.startsWith("CONVOY SERVICE\n")){if(!editing)convoyServiceQuote(message.substring("CONVOY SERVICE\n".length()));return;}
        if(message.startsWith("CONVOY STATUS\n")){if(!editing)convoyStatus(message.substring("CONVOY STATUS\n".length()));return;}
        if(message.startsWith("MAP LINK SELECTED1\n")){
            if(editing&&mapEditing&&!modePending&&!paused){
                EditorUiState.MapLinkSelection selected=EditorUiState.MapLinkSelection.parse(message);
                if(selected!=null)mapLinksDialog(selected.snapshot,selected.index);else editorMessage("Invalid map links");
            }return;
        }
        if(message.startsWith("MAP LINKS1\n")){if(editing&&mapEditing&&!modePending&&!paused)mapLinksDialog(message,0);return;}
        if(message.startsWith("MAP TRANSFORM1\t")){if(editing&&mapEditing&&!modePending&&!paused)mapTransformDialog(message);return;}
        if(message.startsWith("MAP OP1\t")){if(editing&&mapEditing&&!modePending&&!paused)mapOperationDialog(message);return;}
        if(message.startsWith("MAP SELECTED1\n")){if(editing&&mapEditing&&!modePending&&!paused)mapSelectedProperties(message);return;}
        if(message.startsWith("MAP GOALS\n")){if(editing&&mapEditing)mapGoalsDialog(message.substring("MAP GOALS\n".length()),0);return;}
        if(message.startsWith("MAP BRIEFING\n")){if(editing)mapBriefing(message.substring("MAP BRIEFING\n".length()));return;}
        if(message.startsWith("MAP RULES1\n")){if(editing&&mapEditing)mapRulesDialog(message.substring("MAP RULES1\n".length()));return;}
        if(message.startsWith("MAP BRIDGES1\n")){if(editing&&mapEditing&&!modePending&&!paused)mapBridgesDialog(message,0);return;}
        if(message.startsWith("MAP OBJECTS1\n")){if(editing&&mapEditing&&!modePending&&!paused)mapObjectsDialog(message,0);return;}
        if(message.startsWith("MAP PLANTS1\n")){if(editing&&mapEditing&&!modePending&&!paused)clearVegetationDialog(message.substring("MAP PLANTS1\n".length()));return;}
        if(message.startsWith("MAP WATER1\n")){if(editing&&mapEditing&&!modePending&&!paused)waterRegionDialog(message.substring("MAP WATER1\n".length()));return;}
        if(message.startsWith("MAP REFINE1\n")){if(editing&&mapEditing&&!modePending&&!paused)terrainRefinementDialog(message.substring("MAP REFINE1\n".length()));return;}
        if(message.startsWith("MAP HEIGHT1\n")){if(editing&&mapEditing)heightBrush(message.substring("MAP HEIGHT1\n".length()));return;}
        if(message.startsWith("MAP BRUSH1\n")){if(editing&&mapEditing)surfaceBrush(message.substring("MAP BRUSH1\n".length()));return;}
        if(message.startsWith("LAN_ROOM1\n")){if(!editing&&!paused&&!modePending)showActiveGameRoom(message);return;}
        if(message.startsWith("SHARED_UI1\n")){if(editing&&!mapEditing&&!paused&&!modePending)showSharedWorkspace(message);return;}
        if(message.startsWith("SHARED EDITOR\n")){
            new AlertDialog.Builder(this).setTitle(tr("Shared editor")).setMessage(message.substring("SHARED EDITOR\n".length())).setPositiveButton(tr("OK"),null).show();return;
        }
        if(message.startsWith("SHARED INVITATION\n")){
            if(editing&&!mapEditing&&!modePending&&!paused)showSharedInvitation(message);
            return;
        }
        if(message.startsWith("LAN INVITATION\n")){
            if(!editing&&!paused)showLanInvitation(message);
            return;
        }
        if(message.startsWith("LAN ADMIN\n")){
            if(editing||paused)return;
            clearInput();
            final String details=message.substring("LAN ADMIN\n".length());
            new AlertDialog.Builder(this).setTitle(tr("Local room administration")).setMessage(details)
                .setPositiveButton(tr("Lock admission"),(dialog,which)->editCommand("lan_lock",""))
                .setNegativeButton(tr("Unlock admission"),(dialog,which)->editCommand("lan_unlock",""))
                .setNeutralButton(tr("Remove player"),(dialog,which)->lanKickDialog()).show();
            return;
        }
        if(message.startsWith("LAN RESULTS\n")){
            String result=message.substring("LAN RESULTS\n".length());
            new AlertDialog.Builder(this).setTitle(tr("Server scoreboard")).setMessage(result).setPositiveButton(tr("OK"),null)
                .setNeutralButton(tr("Copy"),(d,w)->{ClipboardManager cm=(ClipboardManager)getSystemService(CLIPBOARD_SERVICE);cm.setPrimaryClip(ClipData.newPlainText("LAN scoreboard",result));}).show();return;
        }
        if(message.startsWith("RUN_RESULT1\n")){
            RunResult result=RunResult.single(message);
            if(result!=null)recordRunResult(result,true);
            else Toast.makeText(this,tr("Invalid result event"),Toast.LENGTH_SHORT).show();
            return;
        }
        if(message.startsWith("PAINT UI1\t")){if(inspectorContext())paintDialog(message);return;}
        if(message.startsWith("GROUP ERASE1\t")){if(inspectorContext())erasePreviewDialog(message);return;}
        if(message.startsWith("GROUP SCOPE1\t")){if(inspectorContext())groupScopeDialog(message);return;}
        if(message.startsWith("ELEMENT GROUP1\n")){if(inspectorContext())elementGroupDialog(message);return;}
        if(message.startsWith("ELEMENT LIST\n")){if(editing&&!mapEditing&&!paused)elementListDialog(message.substring("ELEMENT LIST\n".length()));return;}
        if(message.startsWith("ELEMENT POSITION\n")){if(editing&&!mapEditing&&!paused)elementPositionDialog(message.substring("ELEMENT POSITION\n".length()));return;}
        if(message.startsWith("WHEEL DETAILS\n")){if(!editing&&!paused)wheelDetails(message.substring("WHEEL DETAILS\n".length()));return;}
        if(message.startsWith("WHEEL DIAGNOSTICS\n")){if(!editing&&!paused)wheelDiagnostics(message.substring("WHEEL DIAGNOSTICS\n".length()));return;}
        if(message.startsWith("PLACEMENT_UI1\n")){if(inspectorContext())placementDialog(message.substring("PLACEMENT_UI1\n".length()));return;}
        if(message.startsWith("TUNING\n")){if(editing&&!mapEditing)tuningDialog(message);return;}
        if(message.startsWith("DRAFT TRIAL1\n")){
            if(!paused&&!modePending&&!mapEditing)new AlertDialog.Builder(this).setTitle(tr("Draft test result"))
                .setMessage(localizedDesignReport(message.substring("DRAFT TRIAL1\n".length())))
                .setPositiveButton(tr("OK"),null).show();
            return;
        }
        if(message.startsWith("DESIGN STATS\n")){
            if(inspectorContext())new AlertDialog.Builder(this).setTitle(tr("Construction diagnostics"))
                .setMessage(localizedDesignReport(message.substring("DESIGN STATS\n".length()))+"\n\n"+tr("Diagram above vehicle: yellow cross = projected center of mass; cyan outline = support; red outline = center outside support; side bars = estimated axle load (1 m = total mass). Hidden during edit previews."))
                .setPositiveButton(tr("OK"),null).setNeutralButton(tr("Toggle engineering overlay"),(d,w)->{
                    if(inspectorContext())editCommand("engineering_overlay","");
                }).show();
            return;
        }
        if(message.startsWith("TEMPLATE STATS\n")){if(libraryAllowed(false))templatePreview(message.substring("TEMPLATE STATS\n".length()));return;}
        if(message.equals("LOGIC GRAPH1")||message.startsWith("LOGIC GRAPH1\n")){if(inspectorContext())logicGraphDialog(message);return;}
        if(message.startsWith("LOGIC CONFIG\n")){if(editing&&!mapEditing)logicConfigDialog(message);return;}
        if(message.startsWith("LOGIC CHANNELS\n")){if(!editing)logicChannelsDialog(message);return;}
        if(message.startsWith("EQUIPMENT_UI1\n")){if(!editing&&!paused&&!modePending&&!menuVisible())equipmentDialog(message);return;}
        if(message.startsWith("MAP JSON\n")||message.startsWith("BLUEPRINT JSON\n")){
            ClipboardManager cm=(ClipboardManager)getSystemService(CLIPBOARD_SERVICE);
            cm.setPrimaryClip(ClipData.newPlainText("Crafty Vehicles JSON",message.substring(message.indexOf('\n')+1)));
            editorHint.setText(tr("JSON copied"));return;
        }
        if(message.equals("OK EDIT")||message.equals("OK PLAY")||message.equals("OK MAP")){
            finishControlLayout(false);liveEquipment=null;liveEquipmentWire="";equipmentPage=0;
            ++runUiGeneration;closeBluetoothInvitation();closeInvitationQr();closeEquipmentPanel();closeActiveRoomPanel();
            closePartBrowser();closeInspector();editing=!message.equals("OK PLAY");mapEditing=message.equals("OK MAP");modePending=false;
            currentHud=null;if(metricStrip!=null)metricStrip.clear();status.setText("");detailsScroll.setCompact(false);detailsScroll.setVisibility(View.GONE);refreshQuickActions(false);
            latestFps="FPS --";refreshHudChrome();
            drivingHud.setVisibility(editing?View.GONE:View.VISIBLE);applyPanelAnchors();applyTouchLayout();
            layoutButton.setVisibility(View.VISIBLE);
            editorPanel.setVisibility(editing?View.VISIBLE:View.GONE);
            mapStatusModel=null;renderMapStatus();
            refreshEditorToolbar(false);
            editorHint.setText(tr(mapEditing?"Map editor — choose tool":"Select or choose a tool"));
            hud.requestLayout();
        }else{
            if(modePending){modePending=false;Toast.makeText(this,tr(message),Toast.LENGTH_LONG).show();}
            if(!editing)Toast.makeText(this,tr(message),Toast.LENGTH_SHORT).show();
            editorHint.setText(tr(message));
        }
    }
    // A modal progress UI owns the request generation. Each native step only polls
    // nonblocking I/O; no 1-second connect wait runs on the GL thread.
    private boolean sharedJoin;
    private void startLanJoin(String payload,boolean shared){
        if(joinActive)return;
        if(handle==0||paused||!editing){modePending=false;return;}
        pendingRoom=null;
        try{
            org.json.JSONArray fields=new org.json.JSONArray(payload);
            if(fields.length()==3)pendingRoom=RoomDirectory.Endpoint.create(fields.getString(0),fields.getInt(1),shared,!fields.getString(2).isEmpty());
        }catch(org.json.JSONException ignored){}
        sharedJoin=shared;joinActive=true;modePending=true;
        final int generation=++joinGeneration;
        final long h=handle;
        joinProgress=new AlertDialog.Builder(this).setTitle(tr(shared?"Shared editor":"Join LAN session"))
            .setMessage(tr("Connecting TCP…"))
            .setNegativeButton(tr("Cancel"),(d,w)->cancelLanJoin()).create();
        joinProgress.setOnCancelListener(d->cancelLanJoin());
        joinProgress.show();
        joinStep(h,generation,shared?"shared_join":"lan_join_begin",payload);
    }
    private void joinStep(long h,int generation,String command,String payload){
        if(!joinActive||generation!=joinGeneration||paused||handle!=h)return;
        view.queueEvent(()->{
            // A cancelled or paused request must not execute a stale native command.
            if(generation!=joinGeneration)return;
            String result=editorCommand(h,command,payload);
            runOnUiThread(()->{
                if(!joinActive||generation!=joinGeneration||paused||handle!=h||isFinishing()||isDestroyed())return;
                if("LAN JOIN READY".equals(result)){
                    // No cancellation after the commit is queued; onPause rolls it back if needed.
                    dismissJoinProgress();
                    joinStep(h,generation,"lan_join_commit","");
                    return;
                }
                String stage="LAN JOIN TCP".equals(result)?"Connecting TCP…":"LAN JOIN TLS".equals(result)?"Negotiating TLS…":
                    "LAN JOIN GAME".equals(result)?"Waiting for room admission…":"LAN JOIN SNAPSHOT".equals(result)?(sharedJoin?"Waiting for first shared draft…":"Waiting for first world snapshot…"):null;
                if(stage!=null){
                    if(joinProgress!=null)joinProgress.setMessage(tr(stage));
                    view.postDelayed(()->joinStep(h,generation,"lan_join_poll",""),25);
                    return;
                }
                joinActive=false;dismissJoinProgress();
                boolean admitted=sharedJoin?"Shared editor opened. Latest draft loaded.".equals(result):"OK PLAY".equals(result);
                if(admitted&&pendingRoom!=null){
                    RoomDirectory directory=readRoomDirectory();directory.record(pendingRoom,System.currentTimeMillis());saveRoomDirectory(directory);
                }
                pendingRoom=null;
                if(sharedJoin&&result!=null&&result.startsWith("Shared editor opened"))modePending=false;editorMessage(result==null?"LAN join failed: internal error":result);
            });
        });
    }
    private void dismissJoinProgress(){
        if(joinProgress!=null){joinProgress.dismiss();joinProgress=null;}
    }
    private void cancelLanJoin(){
        if(!joinActive)return;
        pendingRoom=null;joinActive=false;++joinGeneration;dismissJoinProgress();modePending=false;
        long h=handle;
        final String cancel=sharedJoin?"shared_join_cancel":"lan_join_cancel";
        if(h!=0&&!paused)view.queueEvent(()->editorCommand(h,cancel,""));
        editorMessage("LAN join cancelled");
    }
    private void editCommand(String command,String payload){
        if(handle==0||paused)return;
        if(NamedLibrary.replacesVehicle(command)||NamedLibrary.replacesMap(command)&&!command.equals("map_demo")){
            boolean maps=NamedLibrary.replacesMap(command);
            String title=maps?"Replace current map":"Replace current vehicle";
            guardDraftReplacement(maps,NamedLibrary.replacesVehicle(command)||command.equals("map_new")||command.equals("map_import"),title,
                ()->editCommandConfirmed(command,payload));return;
        }
        editCommandConfirmed(command,payload);
    }
    private void editCommandConfirmed(String command,String payload){
        if(handle==0||paused)return;
        // Clear bindings only for an attempted whole-workspace command after confirmation.
        if(NamedLibrary.replacesVehicle(command)||command.startsWith("shared_"))clearActiveDraft(false);
        if(NamedLibrary.replacesMap(command))clearActiveDraft(true);
        if(!command.equals("part"))closePartBrowser();
        if(!command.equals("editor_inspect"))closeInspector();
        if(command.equals("shared_host")||command.equals("shared_join")||command.equals("shared_leave")||command.equals("shared_keep"))++sharedInvitationGeneration;
        if(command.equals("lan_join")||command.equals("shared_join")){startLanJoin(payload,command.equals("shared_join"));return;}
        long h=handle;
        view.queueEvent(()->{
            if(command.equals("shared_leave")||command.equals("shared_keep")){
                pollAutoCheckpoint(h,true);
                stopAutoCheckpoint();
            }
            String message=editorCommand(h,command,payload);
            pollCareerOnGl(h);pollReplayOnGl(h);
            int state=editorUiState(h);
            String mapSnapshot=mapHud(h);lastMapHudOnGl=mapSnapshot;
            runOnUiThread(()->{if(h==handle&&!isDestroyed()){editorMessage(message);applyEditorState(state);applyMapStatus(mapSnapshot);}});
        });
    }
    private int logicGraphChannel;
    private String logicGraphSearch="";
    private void logicGraphDialog(String message){
        SelectionInspector.LogicGraph graph=SelectionInspector.LogicGraph.parse(message);
        if(graph==null){editorMessage("Invalid logic overview");return;}
        if(!inspectorContext())return;
        closePartBrowser();closeInspector();clearInput();
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        String[] channels=new String[18];channels[0]=tr("All logic components");
        for(int i=1;i<=16;i++)channels[i]=tr("Channel")+" "+i;
        channels[17]=tr("Not configured");
        Spinner filter=new Spinner(this);filter.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,channels));
        filter.setSelection(Math.max(0,Math.min(17,logicGraphChannel)));filter.setContentDescription(tr("Channel filter"));
        EditText search=new EditText(this);search.setSingleLine(true);search.setHint(tr("Search logic components"));search.setText(logicGraphSearch);
        search.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(128)});
        search.setImeOptions(android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI);
        LinearLayout filters=new LinearLayout(this);filters.addView(filter,new LinearLayout.LayoutParams(0,-2,1));filters.addView(search,new LinearLayout.LayoutParams(0,-2,1));form.addView(filters);
        TextView summary=new TextView(this);summary.setTextColor(CvPalette.TEXT);form.addView(summary);
        TextView note=new TextView(this);note.setTextColor(CvPalette.MUTED);note.setText(tr("Configured signals only. Power, damage and live values are not evaluated."));form.addView(note);
        ListView list=new ListView(this);form.addView(list,new LinearLayout.LayoutParams(-1,0,1));
        java.util.ArrayList<SelectionInspector.LogicGraph.Node> visible=new java.util.ArrayList<>();
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Logic connections")).setView(form).setNegativeButton(tr("Close"),null)
            .setNeutralButton(tr("Refresh"),(d,w)->{if(inspectorContext())editCommand("logic_graph","");}).create();
        android.widget.BaseAdapter adapter=new android.widget.BaseAdapter(){
            public int getCount(){return visible.size();}
            public Object getItem(int i){return visible.get(i);}
            public long getItemId(int i){return visible.get(i).id;}
            public View getView(int i,View old,android.view.ViewGroup parent){
                TextView text=old instanceof TextView?(TextView)old:new TextView(NativeActivity.this);
                SelectionInspector.LogicGraph.Node n=visible.get(i);
                StringBuilder details=new StringBuilder(tr(n.name)+" #"+n.id);
                if(!n.configured)details.append(" · ").append(tr("Not configured"));
                else{
                    if(n.has(SelectionInspector.LogicGraph.INPUT_A))details.append("\n").append(tr("Input A")).append(" ← ").append(n.a==0?tr("None"):tr("Channel")+" "+n.a);
                    if(n.has(SelectionInspector.LogicGraph.INPUT_B))details.append(" · ").append(tr("Input B")).append(" ← ").append(n.b==0?tr("None"):tr("Channel")+" "+n.b);
                    if(n.has(SelectionInspector.LogicGraph.OUTPUT))details.append("\n").append(tr("Output")).append(" → ").append(n.out==0?tr("None"):tr("Channel")+" "+n.out);
                    if(n.has(SelectionInspector.LogicGraph.MANUAL))details.append("\n").append(tr("Manual input slot")).append(": ").append(n.a==0?tr("None"):n.a);
                    if(n.has(SelectionInspector.LogicGraph.POSITION_BINDING))details.append("\n").append(tr("Position sensor binding")).append(": ").append(n.a==0?tr("None"):n.a);
                }
                text.setText(details);text.setTextColor(CvPalette.TEXT);text.setTextSize(15);text.setPadding(dp(8),dp(6),dp(8),dp(6));text.setMinHeight(dp(48));return text;
            }
        };
        list.setAdapter(adapter);
        Runnable refresh=()->{
            logicGraphChannel=Math.max(0,filter.getSelectedItemPosition());logicGraphSearch=search.getText().toString();
            visible.clear();visible.addAll(graph.filter(logicGraphChannel,logicGraphSearch,this::tr));adapter.notifyDataSetChanged();
            String heading=tr("Configured components")+": "+graph.configured()+"/"+graph.nodes.size()+" · "+tr("Shown")+": "+visible.size();
            if(logicGraphChannel>0&&logicGraphChannel<=16){
                int[] c=graph.counts(logicGraphChannel);
                heading+="\n"+tr("Signal sources")+": "+c[0]+" → "+tr("Channel")+" "+logicGraphChannel+" → "+tr("Signal consumers")+": "+c[1]+
                    "\n"+tr("Manual input slot")+": "+c[2]+" · "+tr("Position sensor binding")+": "+c[3];
                if(c[0]==0&&c[1]>0)heading+="\n"+tr("No configured signal source");
            }
            summary.setText(heading);
        };
        filter.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){
            public void onItemSelected(android.widget.AdapterView<?> p,View v,int i,long id){refresh.run();}
            public void onNothingSelected(android.widget.AdapterView<?> p){}
        });
        search.addTextChangedListener(new android.text.TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){refresh.run();}
            public void afterTextChanged(android.text.Editable e){}
        });
        list.setOnItemClickListener((parent,v,i,id)->{
            if(!inspectorContext()||i>=visible.size())return;
            int part=visible.get(i).id;dialog.dismiss();editCommand("logic_graph_edit",Integer.toString(part));
        });
        refresh.run();dialog.show();
        if(dialog.getWindow()!=null){
            dialog.getWindow().setLayout(Math.min(hud.getWidth(),dp(640)),Math.max(dp(180),hud.getHeight()-dp(24)));
            dialog.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN|WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
        }
    }
    private void logicConfigDialog(String message){
        if(!inspectorContext())return;
        SelectionInspector.Logic state=SelectionInspector.Logic.parse(message.substring("LOGIC CONFIG\n".length()));
        if(state==null){editorMessage("Invalid logic settings");return;}
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(12),dp(8),dp(12),dp(8));
        String[] choices=new String[17];choices[0]=tr("None");for(int i=1;i<=16;i++)choices[i]=tr("Channel")+" "+i;
        Spinner[] channels=new Spinner[3];String[] captions={"Input A","Input B","Output"};int[] values={state.a,state.b,state.out};
        for(int i=0;i<3;i++){
            TextView label=new TextView(this);label.setText(tr(captions[i]));form.addView(label);
            Spinner spin=new Spinner(this);spin.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,choices));
            spin.setSelection(values[i]);spin.setContentDescription(tr(captions[i]));form.addView(spin);channels[i]=spin;
        }
        TextView label=new TextView(this);label.setText(tr("Threshold (0–1)"));form.addView(label);
        EditText threshold=new EditText(this);threshold.setSingleLine(true);threshold.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL);
        threshold.setText(java.math.BigDecimal.valueOf(state.threshold).stripTrailingZeros().toPlainString());form.addView(threshold);
        TextView note=new TextView(this);note.setTextColor(CvPalette.MUTED);note.setText(tr("Channel 0 means no connection. Matching channel numbers share signals."));form.addView(note);
        ScrollView scroll=new ScrollView(this);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Logic settings")+" #"+state.id).setView(scroll).setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null)
            .setNeutralButton(tr("Logic connections"),(d,w)->{if(inspectorContext())editCommand("logic_graph","");}).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!inspectorContext()){dialog.dismiss();return;}
            try{
                double t=Double.parseDouble(threshold.getText().toString().trim().replace(',','.'));
                if(!SelectionInspector.Logic.validThreshold(t))throw new NumberFormatException();
                String payload=state.payload(channels[0].getSelectedItemPosition(),channels[1].getSelectedItemPosition(),channels[2].getSelectedItemPosition(),t);
                dialog.dismiss();editCommand("logic_set_checked",payload);
            }catch(NumberFormatException ex){threshold.setError(tr("Threshold must be 0–1"));}
        });
    }
    private void logicChannelsDialog(String message){
        java.util.ArrayList<String> labels=new java.util.ArrayList<>(),ids=new java.util.ArrayList<>();
        for(String row:message.substring("LOGIC CHANNELS\n".length()).split("\n")){
            String[] fields=row.split("\t");if(fields.length!=3)continue;
            ids.add(fields[0]);labels.add("CH "+fields[0]+"  input "+fields[1]+"  output "+fields[2]);
        }
        labels.add("Enable automatic driving");labels.add("Disable automatic driving");
        new AlertDialog.Builder(this).setTitle(tr("Logic signals")).setItems(tr(labels.toArray(new String[0])),(d,n)->{
            if(n>=ids.size()){editCommand("logic_drive",n==ids.size()?"true":"false");return;}
            String[] levels={"0 (off)","0.5","1 (on)"},values={"0","0.5","1"};
            new AlertDialog.Builder(this).setTitle("Manual CH "+ids.get(n)).setItems(tr(levels),(dialog,i)->editCommand("logic_manual","["+ids.get(n)+","+values[i]+"]")).show();
        }).show();
    }
    // Group commands now share the structured selection inspector.
    private void elementListDialog(String raw){
        if(!inspectorContext())return;
        SelectionInspector.ElementList model=SelectionInspector.ElementList.parse(raw);
        if(model==null){editorMessage("Invalid element list");return;}
        clearInput();
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        EditText search=new EditText(this);search.setSingleLine(true);search.setHint(tr("Search elements by name or #ID"));
        search.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(128)});
        search.setImeOptions(android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI);form.addView(search);
        Spinner filter=new Spinner(this);filter.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,tr(SelectionInspector.ElementList.CATEGORIES)));
        filter.setContentDescription(tr("Element category"));form.addView(filter);
        CheckBox focus=new CheckBox(this);focus.setText(tr("Focus camera on selection"));focus.setChecked(true);form.addView(focus);
        TextView count=new TextView(this);count.setTextColor(CvPalette.MUTED);form.addView(count);
        ListView list=new ListView(this);form.addView(list,new LinearLayout.LayoutParams(-1,0,1));
        java.util.ArrayList<SelectionInspector.ElementList.Item> visible=new java.util.ArrayList<>();
        ArrayAdapter<String> rows=new ArrayAdapter<>(this,android.R.layout.simple_list_item_1);list.setAdapter(rows);
        Runnable refresh=()->{
            visible.clear();visible.addAll(model.filter(filter.getSelectedItemPosition(),search.getText().toString(),this::tr));
            rows.setNotifyOnChange(false);rows.clear();
            for(SelectionInspector.ElementList.Item item:visible)rows.add(item.label(this::tr));
            rows.notifyDataSetChanged();
            count.setText(visible.isEmpty()?tr("No matching elements"):visible.size()+" / "+model.items.size());
        };
        search.addTextChangedListener(new android.text.TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){refresh.run();}
            public void afterTextChanged(android.text.Editable e){}
        });
        filter.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener(){
            public void onItemSelected(AdapterView<?> parent,View child,int position,long id){refresh.run();}
            public void onNothingSelected(AdapterView<?> parent){}
        });
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Construction elements")).setView(form).setNeutralButton(tr("Refresh"),(d,w)->{
            if(inspectorContext())editCommand("element_list","");
        }).setNegativeButton(tr("Close"),null).create();
        list.setOnItemClickListener((parent,view,position,id)->{
            if(!inspectorContext()||position<0||position>=visible.size())return;
            String payload=visible.get(position).payload();dialog.dismiss();
            editCommand(focus.isChecked()?"element_locate":"element_select",payload);
        });
        form.setFocusableInTouchMode(true);form.requestFocus();
        refresh.run();dialog.show();
        if(dialog.getWindow()!=null){dialog.getWindow().setSoftInputMode(android.view.WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN);dialog.getWindow().setLayout(Math.min(hud.getWidth(),dp(520)),Math.max(dp(180),hud.getHeight()-dp(32)));}
    }
    private void elementGroupDialog(String raw){
        if(!inspectorContext())return;
        SelectionInspector.ElementGroup group=SelectionInspector.ElementGroup.parse(raw);
        if(group==null){editorMessage("Invalid element list");return;}
        clearInput();
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        EditText search=new EditText(this);search.setSingleLine(true);search.setHint(tr("Search elements by name or #ID"));
        search.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(128)});
        search.setImeOptions(android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI);form.addView(search);
        Spinner filter=new Spinner(this);filter.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,tr(SelectionInspector.ElementList.CATEGORIES)));
        filter.setContentDescription(tr("Element category"));form.addView(filter);
        TextView count=new TextView(this);count.setTextColor(CvPalette.MUTED);form.addView(count);
        CheckBox selectedOnly=new CheckBox(this);selectedOnly.setText(tr("Selected elements only"));form.addView(selectedOnly);
        ListView list=new ListView(this);list.setChoiceMode(ListView.CHOICE_MODE_MULTIPLE);form.addView(list,new LinearLayout.LayoutParams(-1,0,1));
        java.util.ArrayList<SelectionInspector.ElementList.Item> visible=new java.util.ArrayList<>();
        ArrayAdapter<String> rows=new ArrayAdapter<>(this,android.R.layout.simple_list_item_multiple_choice);list.setAdapter(rows);
        Runnable refresh=()->{
            visible.clear();visible.addAll(group.list.filter(filter.getSelectedItemPosition(),search.getText().toString(),this::tr));
            if(selectedOnly.isChecked())visible.removeIf(item->!group.contains(item));
            rows.setNotifyOnChange(false);rows.clear();list.clearChoices();
            for(SelectionInspector.ElementList.Item item:visible)rows.add(item.label(this::tr));
            rows.notifyDataSetChanged();
            for(int i=0;i<visible.size();i++)list.setItemChecked(i,group.contains(visible.get(i)));
            count.setText(tr("Selected elements")+": "+group.count()+" / "+group.list.items.size()+" · "+tr("Matching elements")+": "+visible.size());
        };
        LinearLayout actions=new LinearLayout(this);
        Button add=menuButton("Select matching",()->{group.setVisible(visible,true);refresh.run();},false);
        Button remove=menuButton("Deselect matching",()->{group.setVisible(visible,false);refresh.run();},false);
        Button clear=menuButton("Clear selection",()->{group.clear();refresh.run();},false);
        for(Button b:new Button[]{add,remove,clear}){b.setTextSize(12);actions.addView(b,new LinearLayout.LayoutParams(0,-2,1));}
        form.addView(actions);
        search.addTextChangedListener(new android.text.TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){refresh.run();}
            public void afterTextChanged(android.text.Editable e){}
        });
        filter.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener(){
            public void onItemSelected(AdapterView<?> parent,View child,int position,long id){refresh.run();}
            public void onNothingSelected(AdapterView<?> parent){}
        });
        selectedOnly.setOnCheckedChangeListener((b,checked)->refresh.run());
        list.setOnItemClickListener((parent,view,position,id)->{
            if(position<0||position>=visible.size())return;
            group.toggle(visible.get(position));refresh.run();
        });
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Edit group selection")).setView(form).setPositiveButton(tr("Apply"),(d,w)->{
            if(inspectorContext())editCommand("group_set",group.payload());
        }).setNegativeButton(tr("Cancel"),null).create();
        form.setFocusableInTouchMode(true);form.requestFocus();refresh.run();dialog.show();
        if(dialog.getWindow()!=null){dialog.getWindow().setSoftInputMode(android.view.WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN);dialog.getWindow().setLayout(Math.min(hud.getWidth(),dp(560)),Math.max(dp(180),hud.getHeight()-dp(32)));}
    }
    private void elementPositionDialog(String raw){
        String[] p=raw.split("\t",-1);if(p.length!=6)return;
        int[] old=new int[6];try{for(int i=0;i<6;i++)old[i]=Integer.parseInt(p[i]);}catch(NumberFormatException e){return;}
        if(old[0]<0||old[0]>1||old[1]<1||old[5]<0||old[5]>23)return;
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);
        TextView units=new TextView(this);units.setText(tr(old[0]==1?"Quarter-grid units":"Grid coordinates"));form.addView(units);
        EditText[] fields=new EditText[3];
        for(int i=0;i<3;i++){EditText field=new EditText(this);field.setSingleLine(true);field.setHint(new String[]{"X","Y","Z"}[i]);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);field.setText(Integer.toString(old[i+2]));form.addView(field);fields[i]=field;}
        OrientationControl yaw=new OrientationControl(old[5]);
        if(old[0]==0)form.addView(yaw);
        ScrollView scroll=new ScrollView(this);scroll.addView(form);
        new AlertDialog.Builder(this).setTitle(tr("Edit selected position")+" #"+old[1]).setView(scroll).setPositiveButton(tr("Apply"),(d,w)->{
            if(!editing||mapEditing||paused||modePending)return;
            try{
                int x=Integer.parseInt(fields[0].getText().toString()),y=Integer.parseInt(fields[1].getText().toString()),z=Integer.parseInt(fields[2].getText().toString());
                editCommand("element_move","["+old[0]+","+old[1]+","+old[2]+","+old[3]+","+old[4]+","+old[5]+","+x+","+y+","+z+","+(old[0]==0?yaw.getValue():0)+"]");
            }catch(NumberFormatException e){editorMessage("Invalid element position");}
        }).setNegativeButton(tr("Cancel"),null).show();
    }
    private void paintDialog(String raw){
        SelectionInspector.Paint paint=SelectionInspector.Paint.parse(raw);
        if(paint==null){editorMessage("Invalid paint selection");return;}
        clearInput();
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        menuNote(form,tr("Affected parts")+": "+paint.count+" · "+tr(paint.common<0?"Mixed paint colors":SelectionInspector.Paint.NAMES[paint.common]));
        menuNote(form,"Only explicitly selected parts are painted.");
        RadioGroup choices=new RadioGroup(this);choices.setOrientation(RadioGroup.VERTICAL);
        for(int i=0;i<SelectionInspector.Paint.NAMES.length;i++){
            RadioButton radio=new RadioButton(this);radio.setId(100+i);radio.setText(tr(SelectionInspector.Paint.NAMES[i]));radio.setTextColor(CvPalette.TEXT);
            if(i>0){android.graphics.drawable.GradientDrawable swatch=new android.graphics.drawable.GradientDrawable();swatch.setColor(SelectionInspector.Paint.COLORS[i]);swatch.setSize(dp(26),dp(26));swatch.setCornerRadius(dp(4));radio.setCompoundDrawablesWithIntrinsicBounds(null,null,swatch,null);}
            choices.addView(radio);
        }
        if(paint.common>=0)choices.check(100+paint.common);
        form.addView(choices);
        ScrollView scroll=new ScrollView(this);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Paint parts")).setView(scroll).setPositiveButton(tr("Apply"),(d,w)->{
            String payload=paint.payload(choices.getCheckedRadioButtonId()-100);if(payload!=null&&inspectorContext())editCommand("paint_checked",payload);
        }).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setEnabled(paint.common>=0);
        choices.setOnCheckedChangeListener((g,id)->dialog.getButton(AlertDialog.BUTTON_POSITIVE).setEnabled(id>=100&&id<109));
    }
    private void erasePreviewDialog(String raw){
        SelectionInspector.ErasePreview preview=SelectionInspector.ErasePreview.parse(raw);
        if(preview==null){editCommand("placement_cancel","");editorMessage("Invalid group selection");return;}
        clearInput();
        String summary=tr("Affected parts")+": "+preview.parts+"\n"+tr("Affected nodes and ports")+": "+preview.nodes+"\n"+
            tr("Rigid connections")+": "+preview.beams+"\n"+tr("Flexible connections")+": "+preview.flex+"\n\n"+
            (preview.cab?tr("The cab will also be deleted. A cab is required for driving.")+"\n\n":"")+
            tr("Red elements will be deleted only after confirmation in the toolbar.");
        new AlertDialog.Builder(this).setTitle(tr("Deletion preview")).setMessage(summary)
            .setPositiveButton(tr("View preview"),null).setNegativeButton(tr("Cancel"),(d,w)->{
                if(inspectorContext())editCommand("placement_cancel","");
            }).setOnCancelListener(d->{if(inspectorContext())editCommand("placement_cancel","");}).show();
    }
    private void groupScopeDialog(String raw){
        if(!inspectorContext())return;
        SelectionInspector.GroupScope scope=SelectionInspector.GroupScope.parse(raw);
        if(scope==null){editorMessage("Invalid group selection");return;}
        clearInput();
        String summary=tr("Selected elements")+": "+scope.selected+"\n"+tr("Affected parts")+": "+scope.parts+"\n"+
            tr("Affected nodes and ports")+": "+scope.nodes+"\n"+tr("Internal rigid connections")+": "+scope.beams+"\n"+
            tr("Internal flexible connections")+": "+scope.flex+"\n"+tr("Boundary rigid connections")+": "+scope.boundaryBeams+"\n"+
            tr("Boundary flexible connections")+": "+scope.boundaryFlex+"\n\n"+
            tr(scope.canMove()?"No boundary connection blocks movement or rotation.":"Movement and rotation require all boundary connections to be included.")+"\n"+
            tr(scope.canCopy()?"Copy includes internal connections only.":"Copy is unavailable because the selection includes a cab.")+"\n"+
            tr("Geometry and budget are checked separately in the preview.");
        AlertDialog.Builder dialog=new AlertDialog.Builder(this).setTitle(tr("Selection dependencies")).setMessage(summary)
            .setNegativeButton(tr("Close"),null).setPositiveButton(tr("Transform selection"),(d,w)->{if(inspectorContext())transformSelection();});
        if(!scope.canMove())dialog.setNeutralButton(tr("Include connected elements"),(d,w)->{
            if(inspectorContext())new AlertDialog.Builder(this).setMessage(tr("Expand selection across all connected frame links? This may select more of the vehicle."))
                .setPositiveButton(tr("Apply"),(a,b)->{if(inspectorContext())editCommand("group_expand","");}).setNegativeButton(tr("Cancel"),null).show();
        });
        dialog.show();
    }
    private void transformSelection(){
        if(!inspectorContext())return;
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(12),dp(8),dp(12),dp(8));
        Spinner mode=new Spinner(this);mode.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,tr(new String[]{"Move selection","Copy selection","Rotate selection"})));
        mode.setContentDescription(tr("Transform selection"));form.addView(mode);
        LinearLayout rotate=new LinearLayout(this);rotate.setOrientation(LinearLayout.VERTICAL);
        TextView axisLabel=new TextView(this);axisLabel.setText(tr("Rotation axis"));rotate.addView(axisLabel);
        Spinner axis=new Spinner(this);axis.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,new String[]{"X","Y","Z"}));axis.setSelection(1);rotate.addView(axis);
        TextView turnLabel=new TextView(this);turnLabel.setText(tr("Rotation angle"));rotate.addView(turnLabel);
        Spinner angle=new Spinner(this);angle.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,new String[]{"90°","180°","270°"}));rotate.addView(angle);
        form.addView(rotate);
        TextView coords=new TextView(this);form.addView(coords);
        LinearLayout row=new LinearLayout(this);EditText[] fields=new EditText[3];String[] axes={"X","Y","Z"};
        for(int i=0;i<3;i++){
            EditText field=new EditText(this);field.setSingleLine(true);field.setHint(axes[i]);field.setContentDescription(axes[i]);
            field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
            field.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(4)});
            field.setText(i==0?"3":"0");fields[i]=field;row.addView(field,new LinearLayout.LayoutParams(0,-2,1));
        }
        form.addView(row);
        int[] prior={-1};
        mode.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){
            public void onItemSelected(android.widget.AdapterView<?> parent,View view,int position,long id){
                rotate.setVisibility(position==2?View.VISIBLE:View.GONE);
                coords.setText(tr(position==2?"Pivot (grid coordinates)":"Translation (grid cells)"));
                if(prior[0]!=position){for(int i=0;i<3;i++){fields[i].setText(position!=2&&i==0?"3":"0");fields[i].setError(null);}prior[0]=position;}
            }
            public void onNothingSelected(android.widget.AdapterView<?> parent){}
        });
        ScrollView scroll=new ScrollView(this);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Transform selection")).setView(scroll).setPositiveButton(tr("Preview"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!inspectorContext()){dialog.dismiss();return;}
            int kind=mode.getSelectedItemPosition();
            int[] at=new int[3];boolean valid=true;
            for(int i=0;i<3;i++)try{at[i]=Integer.parseInt(fields[i].getText().toString().trim());}
                catch(NumberFormatException ex){fields[i].setError(tr("Invalid offset"));valid=false;}
            if(!valid)return;
            if(!EditorUiState.transformCoordinates(kind,at[0],at[1],at[2])){
                coords.setText(tr("Coordinates outside allowed range"));return;
            }
            String xyz=at[0]+","+at[1]+","+at[2];
            dialog.dismiss();
            if(kind==2)editCommand("group_rotate_preview","["+axis.getSelectedItemPosition()+","+(angle.getSelectedItemPosition()+1)+","+xyz+"]");
            else editCommand(kind==1?"group_copy_preview":"group_move_preview","["+xyz+"]");
        });
    }
    private void tuningDialog(String message){
        if(!inspectorContext())return;
        String[] rows=message.substring("TUNING\n".length()).split("\n",-1);
        String[] header=rows[0].split("\t",-1);if((header.length!=2&&header.length!=3)||rows.length<2||rows.length>12)return;
        final int id,partner;
        try{id=Integer.parseInt(header[0]);partner=header.length==3?Integer.parseInt(header[2]):0;
            if(id<1||id>100000000||partner<0||partner>100000000||partner==id||(header.length==3&&(partner==0||!"wheel_config".equals(header[1]))))return;
        }catch(NumberFormatException ex){return;}
        final String kind=header[1];
        ScrollView scroll=new ScrollView(this);LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(12),dp(8),dp(12),dp(8));scroll.addView(form);
        java.util.ArrayList<String> keys=new java.util.ArrayList<>();
        java.util.ArrayList<View> inputs=new java.util.ArrayList<>();
        org.json.JSONObject original=new org.json.JSONObject();
        for(int i=1;i<rows.length;i++){
            String[] pair=rows[i].split("\t",-1);if(pair.length!=2||keys.contains(pair[0])||!SelectionInspector.tuningValue(kind,pair[0],pair[1])){editorMessage("Invalid tuning");return;}
            String key=pair[0],value=pair[1];keys.add(key);
            TextView label=new TextView(this);int[] range=SelectionInspector.tuningBounds(kind,key);
            label.setText(tr("tuning_"+key)+(range==null?"":" ("+range[0]+"…"+range[1]+")"));form.addView(label);
            String[] choices=SelectionInspector.tuningChoices(kind,key);
            try{
                if(choices!=null){
                    Spinner spin=new Spinner(this);spin.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,tr(choices)));
                    spin.setSelection(java.util.Arrays.asList(choices).indexOf(value));spin.setContentDescription(tr("tuning_"+key));
                    form.addView(spin);inputs.add(spin);original.put(key,value);
                }else if(SelectionInspector.tuningBoolean(kind,key)){
                    CheckBox box=new CheckBox(this);box.setChecked(Boolean.parseBoolean(value));box.setContentDescription(tr("tuning_"+key));
                    form.addView(box);inputs.add(box);original.put(key,Boolean.parseBoolean(value));
                }else{
                    EditText field=new EditText(this);field.setSingleLine(true);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
                    int n=(int)Double.parseDouble(value);field.setText(Integer.toString(n));form.addView(field);inputs.add(field);original.put(key,n);
                }
            }catch(org.json.JSONException ex){editorMessage("Invalid tuning");return;}
        }
        final CheckBox pair=new CheckBox(this);
        if(partner!=0){pair.setText(tr("Apply suspension settings to axle pair")+" #"+partner);form.addView(pair);}
        TextView note=new TextView(this);note.setTextColor(CvPalette.MUTED);note.setText(tr("tuning_note_"+kind));form.addView(note);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("tuning_"+kind)+" #"+id).setView(scroll).setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!inspectorContext()){dialog.dismiss();return;}
            try{
                org.json.JSONObject obj=new org.json.JSONObject();
                for(int i=0;i<keys.size();i++){
                    String key=keys.get(i);View input=inputs.get(i);Object value;
                    if(input instanceof Spinner)value=SelectionInspector.tuningChoices(kind,key)[((Spinner)input).getSelectedItemPosition()];
                    else if(input instanceof CheckBox)value=((CheckBox)input).isChecked();
                    else{
                        EditText field=(EditText)input;String raw=field.getText().toString().trim();
                        if(!SelectionInspector.tuningValue(kind,key,raw)){field.setError(tr("Invalid tuning"));return;}
                        value=(int)Double.parseDouble(raw);
                    }
                    obj.put(key,value);
                }
                dialog.dismiss();editCommand("tune_set_checked","["+id+","+org.json.JSONObject.quote(kind)+","+original.toString()+","+obj.toString()+(partner!=0&&pair.isChecked()?","+partner:"")+"]");
            }catch(org.json.JSONException|NumberFormatException ex){note.setText(tr("Invalid tuning"));}
        });
    }
    private void showRunResult(String title,String outcome,int color,String[] labels,String[] values,String saveStatus,boolean saved,int done,int total){
        if(editing||paused||modePending||isFinishing()||isDestroyed()||labels.length!=values.length)return;
        clearInput();
        LinearLayout body=new LinearLayout(this);body.setOrientation(LinearLayout.VERTICAL);body.setPadding(dp(16),dp(8),dp(16),dp(12));
        TextView heading=new TextView(this);heading.setText(tr(outcome));heading.setTextSize(26);heading.setTextColor(color);heading.setTypeface(null,Typeface.BOLD);body.addView(heading);
        if(total>0){
            android.widget.ProgressBar bar=new android.widget.ProgressBar(this,null,android.R.attr.progressBarStyleHorizontal);
            bar.setMax(total);bar.setProgress(done);bar.setProgressTintList(android.content.res.ColorStateList.valueOf(CvPalette.ACCENT));
            body.addView(bar,new LinearLayout.LayoutParams(-1,dp(8)));
        }
        StringBuilder report=new StringBuilder(tr(title)).append("\n").append(tr(outcome));
        for(int i=0;i<labels.length;i++){
            LinearLayout row=new LinearLayout(this);row.setGravity(Gravity.CENTER_VERTICAL);row.setPadding(0,dp(6),0,dp(6));
            TextView label=new TextView(this);label.setText(tr(labels[i]));label.setTextColor(CvPalette.MUTED);label.setTextSize(14);
            TextView value=new TextView(this);value.setText(values[i]);value.setTextColor(CvPalette.TEXT);value.setTextSize(16);value.setTypeface(null,Typeface.BOLD);
            row.addView(label,new LinearLayout.LayoutParams(0,-2,1));row.addView(value);body.addView(row);
            report.append("\n").append(tr(labels[i])).append(": ").append(values[i]);
        }
        TextView savedText=new TextView(this);savedText.setText(saveStatus);savedText.setTextColor(saved?CvPalette.SUCCESS:CvPalette.WARNING);savedText.setPadding(0,dp(8),0,0);body.addView(savedText);
        report.append("\n").append(saveStatus);
        ScrollView scroll=new ScrollView(this);scroll.addView(body);
        new AlertDialog.Builder(this).setTitle(tr(title)).setView(scroll).setPositiveButton(tr("Continue"),null)
            .setNegativeButton(tr("Garage"),(d,w)->menuGarage(()->{}))
            .setNeutralButton(tr("Copy"),(d,w)->getSystemService(ClipboardManager.class).setPrimaryClip(ClipData.newPlainText("Crafty Vehicles result",report.toString()))).show();
    }
    private void showMatchResult(MatchRecord record,String status,boolean saved){
        String outcome=record.outcome.equals("WIN")?"Victory":record.outcome.equals("LOSS")?"Defeat":"Draw";
        if(record.racing()){
            if(record.circuit()){
                showRunResult("Race result",outcome,record.outcome.equals("WIN")?CvPalette.SUCCESS:record.outcome.equals("LOSS")?CvPalette.ERROR:CvPalette.WARNING,
                    new String[]{"Mode","Time","Your laps","Rival laps","Your checkpoints","Rival checkpoints","Your finish time","Rival finish time"},
                    new String[]{tr(MatchRecord.raceLabel(record.race)),CareerProgress.time(record.ticks),record.laps()+" / 3",record.rivalLaps()+" / 3",
                        record.checkpoints+" / "+record.gates,record.rivalCheckpoints+" / "+record.gates,
                        CareerProgress.time(record.finish),CareerProgress.time(record.rivalFinish)},status,saved,record.checkpoints,record.gates);
                return;
            }
            showRunResult("Race result",outcome,record.outcome.equals("WIN")?CvPalette.SUCCESS:record.outcome.equals("LOSS")?CvPalette.ERROR:CvPalette.WARNING,
                new String[]{"Mode","Time","Your checkpoints","Rival checkpoints","Your finish time","Rival finish time"},
                new String[]{tr(MatchRecord.raceLabel(record.race)),CareerProgress.time(record.ticks),
                    record.checkpoints+" / "+record.gates,record.rivalCheckpoints+" / "+record.gates,
                    CareerProgress.time(record.finish),CareerProgress.time(record.rivalFinish)},status,saved,record.checkpoints,record.gates);
            return;
        }
        showRunResult("Match result",outcome,record.outcome.equals("WIN")?CvPalette.SUCCESS:record.outcome.equals("LOSS")?CvPalette.ERROR:CvPalette.WARNING,
            new String[]{"Time","Activations","Contacts","Service actions"},
            new String[]{CareerProgress.time(record.ticks),Long.toString(record.activations),Long.toString(record.contacts),Long.toString(record.services)},status,saved,0,0);
    }
    private String resultReceipt(RunResult result){return careerSession+":"+result.id;}
    private int existingReceipt(SharedPreferences prefs,String receipt){
        if(!CareerReceipts.contains(prefs.getString(CareerReceipts.KEY,""),receipt))return 0;
        if(!failedCareerWrites.contains(receipt))return 1;
        // A failed SharedPreferences.commit may already have changed the
        // in-memory map. Flush that exact map, never increment again.
        boolean ok=prefs.edit().putString("career_retry_nonce",java.util.UUID.randomUUID().toString()).commit();
        if(ok)failedCareerWrites.remove(receipt);
        return ok?1:-1;
    }
    private boolean commitResult(SharedPreferences prefs,SharedPreferences.Editor edit,String receipt){
        edit.putString(CareerReceipts.KEY,CareerReceipts.append(prefs.getString(CareerReceipts.KEY,""),receipt));
        boolean ok=edit.commit();
        if(ok)failedCareerWrites.remove(receipt);
        else if(failedCareerWrites.add(receipt)&&!paused)Toast.makeText(this,tr("Result save failed; retry pending"),Toast.LENGTH_LONG).show();
        return ok;
    }
    private boolean recordRunResult(RunResult result,boolean show){
        String receipt=resultReceipt(result);
        if(result.kind.equals("MATCH"))return recordMatch(result.row,receipt,show);
        if(result.kind.equals("OBJECTIVE"))return recordObjective(result.row,receipt,show);
        return recordLesson(result.row,receipt,show);
    }
    private long recordCareerBatch(String batch){
        long acknowledged=0;
        for(RunResult event:RunResult.batch(batch)){
            if(!recordRunResult(event,false))break;
            acknowledged=event.id;
        }
        return acknowledged;
    }
    private void pollCareerOnGl(long owner){
        if(owner==0||!careerPollQueued.compareAndSet(false,true))return;
        String batch=editorCommand(owner,"career_pending","");
        if(batch==null||batch.isEmpty()){careerPollQueued.set(false);return;}
        runOnUiThread(()->{
            try{
                if(owner!=handle||isDestroyed()||paused)return;
                long ack=recordCareerBatch(batch);
                if(ack>0)view.queueEvent(()->{if(owner==handle)editorCommand(owner,"career_ack",Long.toString(ack));});
            }finally{careerPollQueued.set(false);}
        });
    }
    private void drainCareerWhilePaused(long owner){
        if(owner==0)return;
        long ack=recordCareerBatch(editorCommand(owner,"career_pending",""));
        if(ack>0)editorCommand(owner,"career_ack",Long.toString(ack));
    }
    private boolean recordMatch(String row,String receipt,boolean show){
        MatchRecord record=MatchRecord.parse(row);
        if(record==null)return false;
        SharedPreferences career=getSharedPreferences("native_career",MODE_PRIVATE);
        int existing=existingReceipt(career,receipt);
        if(existing!=0){
            if(show)showMatchResult(record,tr(existing>0?"Match already recorded":"Could not save result"),existing>0);
            return existing>0;
        }
        if(record.racing()){
            String prefix=record.racePrefix(),key=prefix+record.outcome;
            SharedPreferences.Editor edit=career.edit().putLong(key,CareerRecord.add(career.getLong(key,0),1))
                .putLong(prefix+"ticks",CareerRecord.add(career.getLong(prefix+"ticks",0),record.ticks))
                .putLong(prefix+"best_ticks",CareerProgress.bestTime(career.getLong(prefix+"best_ticks",0),record.finish,record.finish>0))
                .putLong(prefix+"completed",CareerRecord.add(career.getLong(prefix+"completed",0),record.finish>0?1:0));
            boolean ok=commitResult(career,edit,receipt);
            if(show)showMatchResult(record,tr(ok?"Result recorded":"Could not save result"),ok);
            else if(ok&&!paused)Toast.makeText(this,tr("Result saved automatically"),Toast.LENGTH_SHORT).show();
            return ok;
        }
        String key="result_"+record.outcome;
        long winsBefore=career.getLong("result_WIN",0);
        boolean win=record.outcome.equals("WIN");
        SharedPreferences.Editor edit=career.edit().putLong(key,CareerRecord.add(career.getLong(key,0),1))
            .putLong("combat_best_ticks",CareerProgress.bestTime(career.getLong("combat_best_ticks",0),record.ticks,win))
            .putLong("ticks",CareerRecord.add(career.getLong("ticks",0),record.ticks))
            .putLong("activations",CareerRecord.add(career.getLong("activations",0),record.activations))
            .putLong("contacts",CareerRecord.add(career.getLong("contacts",0),record.contacts))
            .putLong("services",CareerRecord.add(career.getLong("services",0),record.services));
        boolean ok=commitResult(career,edit,receipt);
        if(ok){
            long after=career.getLong("result_WIN",0);
            String rank=CareerProgress.level(after)>CareerProgress.level(winsBefore)?" | "+tr(CareerProgress.rank(after)):"";
            if(show)showMatchResult(record,tr("Result recorded")+rank,true);
            else if(!paused)Toast.makeText(this,tr("Result saved automatically")+rank,Toast.LENGTH_SHORT).show();
        }else if(show)showMatchResult(record,tr("Could not save result"),false);
        return ok;
    }
    private void showObjectiveResult(CareerRecord record,String status,boolean saved){
        boolean success=record.outcome.equals("SUCCESS"),training=record.category.equals("TRAINING");
        String outcome=success?"Complete":record.outcome.equals("TIMEOUT")?"Timeout":"Failed";
        String[] medals={"None","Bronze","Silver","Gold"};
        showRunResult("Objective result",outcome,success?CvPalette.SUCCESS:record.outcome.equals("TIMEOUT")?CvPalette.WARNING:CvPalette.ERROR,
            new String[]{"Mode","Time","Objectives",training?"Score":"Medal"},
            new String[]{tr(record.category),CareerProgress.time(record.ticks),record.done+" / "+record.total,training?Long.toString(record.score):tr(medals[record.medal])},
            status,saved,record.done,record.total);
    }
    private boolean recordObjective(String row,String receipt,boolean show){
        CareerRecord record=CareerRecord.parse(row);
        if(record==null)return false;
        boolean training=record.category.equals("TRAINING");
        SharedPreferences c=getSharedPreferences("native_career",MODE_PRIVATE);
        int existing=existingReceipt(c,receipt);
        if(existing!=0){if(show)showObjectiveResult(record,tr(existing>0?"Objective already recorded":"Could not save objective"),existing>0);return existing>0;}
        String prefix="objective_"+record.category+"_";
        SharedPreferences.Editor e=c.edit();
        String resultKey=prefix+record.outcome;
        e.putLong(resultKey,CareerRecord.add(c.getLong(resultKey,0),1));
        e.putLong(prefix+"ticks",CareerRecord.add(c.getLong(prefix+"ticks",0),record.ticks));
        e.putLong(prefix+"score",CareerRecord.add(c.getLong(prefix+"score",0),record.score));
        boolean success=record.outcome.equals("SUCCESS");
        e.putLong(prefix+"best_ticks",CareerProgress.bestTime(c.getLong(prefix+"best_ticks",0),record.ticks,success));
        if(training)e.putLong(prefix+"best_score",CareerProgress.bestScore(c.getLong(prefix+"best_score",0),record.score,success));
        if(record.medal>0){String key=prefix+"medal_"+record.medal;e.putLong(key,CareerRecord.add(c.getLong(key,0),1));}
        boolean mapStored=true;
        if(!record.mapId.isEmpty()){
            java.util.List<String> index=CareerMapIndex.parse(c.getString(CareerMapIndex.KEY,""));
            String entry=CareerMapIndex.entry(record);
            mapStored=CareerMapIndex.admit(index,entry);
            if(mapStored){
                String mp=CareerMapIndex.prefix(entry);
                e.putString(CareerMapIndex.KEY,CareerMapIndex.encode(index));
                String outcome=mp+record.outcome;
                e.putLong(outcome,CareerRecord.add(c.getLong(outcome,0),1));
                e.putLong(mp+"best_ticks",CareerProgress.bestTime(c.getLong(mp+"best_ticks",0),record.ticks,success));
                if(training)e.putLong(mp+"best_score",CareerProgress.bestScore(c.getLong(mp+"best_score",0),record.score,success));
                if(record.medal>0)e.putLong(mp+"medal_"+record.medal,CareerRecord.add(c.getLong(mp+"medal_"+record.medal,0),1));
            }
        }
        long before=c.getLong(prefix+"SUCCESS",0);
        boolean ok=commitResult(c,e,receipt);
        if(ok){
            long after=c.getLong(prefix+"SUCCESS",0);
            String notice=CareerProgress.level(after)>CareerProgress.level(before)?" | "+tr(CareerProgress.rank(after)):"";
            if(!record.category.equals("CONVOY")&&!record.category.equals("COMBINED")&&!CareerProgress.challengeUnlocked(before)&&CareerProgress.challengeUnlocked(after))notice+=" | "+tr("Challenge unlocked");
            if(!mapStored)notice+=" | "+tr("Map record library full; branch result saved");
            if(show)showObjectiveResult(record,tr("Local objective recorded")+notice,true);
            else if(!paused)Toast.makeText(this,tr("Result saved automatically")+notice,Toast.LENGTH_LONG).show();
        }else if(show)showObjectiveResult(record,tr("Could not save objective"),false);
        return ok;
    }
    private boolean recordLesson(String key,String receipt,boolean show){
        CareerProgress.Lesson spec=CareerProgress.Lesson.byKey(key);if(spec==null)return false;
        SharedPreferences lessons=getSharedPreferences("native_lessons",MODE_PRIVATE);
        int existing=existingReceipt(lessons,receipt);
        boolean already=lessons.getBoolean(key,false);
        boolean ok=existing!=0?existing>0:commitResult(lessons,lessons.edit().putBoolean(key,true),receipt);
        String lesson=spec.label;
        if(show)showRunResult("Lesson result","Complete",CvPalette.SUCCESS,new String[]{"Lesson"},new String[]{tr(lesson)},
            tr(!ok?"Could not save lesson completion":already?"Lesson already completed":"Lesson completed and saved"),ok,1,1);
        else if(ok&&!already&&!paused)Toast.makeText(this,tr("Lesson completed and saved"),Toast.LENGTH_SHORT).show();
        return ok;
    }
    private void lessonMenu(){
        if(!editing||mapEditing||modePending||paused){Toast.makeText(this,tr("Open vehicle editor first"),Toast.LENGTH_SHORT).show();return;}
        SharedPreferences lessons=getSharedPreferences("native_lessons",MODE_PRIVATE);
        CareerProgress.Lesson[] specs=CareerProgress.Lesson.values();
        String[] labels=new String[specs.length];
        for(int i=0;i<specs.length;i++)labels[i]=tr(specs[i].label)+tr(lessons.getBoolean(specs[i].key,false)?" — completed":" — not completed");
        new AlertDialog.Builder(this).setTitle(tr("Interactive lessons")).setItems(labels,(d,i)->lessonBriefing(specs[i]))
            .setNegativeButton(tr("Close"),null).show();
    }
    private void lessonBriefing(CareerProgress.Lesson spec){
        if(!editing||mapEditing||modePending||paused)return;
        new AlertDialog.Builder(this).setTitle(tr(spec.label)).setMessage(tr(spec.instructions)+"\n\n"+tr("A temporary training vehicle is supplied. Your draft and selected map are kept. Successful lessons are recorded automatically."))
            .setPositiveButton(tr("Start"),(a,b)->{
                if(!editing||mapEditing||modePending||paused)return;
                clearInput();modePending=true;editCommand("lesson_start",spec.key);
            }).setNegativeButton(tr("Cancel"),null).show();
    }
    private String careerProgress(long completed,boolean challenge){
        int level=CareerProgress.level(completed);
        String rank=level==3?tr("Max rank"):Math.max(0,completed)+"/"+(level==2?10:level==1?3:1)+" "+tr("to next rank");
        return challenge?rank+" | "+tr(CareerProgress.challengeUnlocked(completed)?"Challenge available":"Challenge unlock: 3"):rank;
    }
    private String careerCount(String label,long count){return tr(label)+": "+Math.max(0,count);}
    private String careerTime(String label,long ticks){return tr(label)+": "+CareerProgress.time(ticks);}
    private CareerBranch.Kind careerBranch=CareerBranch.Kind.COMBAT;
    private CareerBranch careerSnapshot(CareerBranch.Kind kind){
        SharedPreferences c=getSharedPreferences("native_career",MODE_PRIVATE);
        return new CareerBranch(kind,key->c.getLong(key,0));
    }
    private void careerMetric(LinearLayout body,String key,String value){
        LinearLayout row=new LinearLayout(this);row.setGravity(Gravity.CENTER_VERTICAL);row.setPadding(dp(6),dp(6),dp(6),dp(6));
        TextView label=new TextView(this);label.setText(tr(key));label.setTextColor(CvPalette.MUTED);label.setTextSize(15);
        TextView number=new TextView(this);number.setText(value);number.setTextColor(CvPalette.TEXT);number.setTextSize(16);number.setTypeface(null,Typeface.BOLD);
        row.addView(label,new LinearLayout.LayoutParams(0,-2,1));row.addView(number);body.addView(row);
    }
    private void careerRankBar(LinearLayout body,CareerBranch branch){
        menuNote(body,tr(CareerProgress.rank(branch.success))+" · "+careerProgress(branch.success,branch.challenge()));
        android.widget.ProgressBar bar=new android.widget.ProgressBar(this,null,android.R.attr.progressBarStyleHorizontal);
        bar.setMax(branch.target());bar.setProgress(branch.progress());bar.setProgressTintList(android.content.res.ColorStateList.valueOf(CvPalette.ACCENT));
        body.addView(bar,new LinearLayout.LayoutParams(-1,dp(8)));
    }
    private void pollReplayOnGl(long owner){
        if(owner==0)return;
        long ack=replayAcknowledged.getAndSet(0);
        if(ack>0)editorCommand(owner,"replay_ack",Long.toString(ack));
        ReplayStatus status=ReplayStatus.parse(editorCommand(owner,"replay_status",""));
        if(status==null)return;replayStatus=status;
        if(status.active()){
            checkpointRecording(owner,status);return;
        }
        if(!status.pending()||replaySaving.get()||android.os.SystemClock.elapsedRealtime()<replayRetryAfter)return;
        if(!replaySaving.compareAndSet(false,true))return;
        byte[] bytes=exportReplay(owner,status.serial);
        if(bytes==null){replaySaveError="Could not save replay";replayRetryAfter=android.os.SystemClock.elapsedRealtime()+10000;replaySaving.set(false);return;}
        ReplayStore store=replayStore;String id=careerSession;int limit=replayLimit;
        new Thread(()->{
            String error;
            try{error=store.save(id,status,bytes,limit);}
            catch(RuntimeException ex){error="Could not save replay";}
            final String result=error;
            if(result==null){
                replayJournal.discard(id,status.serial,status.automatic);
                replaySaveError="";checkpointError="";replayAcknowledged.set(status.serial);
            }
            else{replaySaveError=result;replayRetryAfter=android.os.SystemClock.elapsedRealtime()+10000;}
            replaySaving.set(false);
            runOnUiThread(()->{
                if(!isDestroyed()&&!isFinishing()&&!paused)Toast.makeText(this,tr(result==null?"Replay saved":result),Toast.LENGTH_SHORT).show();
            });
        },"CV-Replay-save").start();
    }
    private void checkpointRecording(long owner,ReplayStatus status){
        if(replaySaving.get()||replayJournal==null)return;
        if(checkpointSerial!=status.serial){
            checkpointSerial=status.serial;checkpointFrames=0;checkpointNextAt=0;checkpointError="";
        }
        long now=android.os.SystemClock.elapsedRealtime();
        if(status.count<=checkpointFrames||now<checkpointNextAt)return;
        if(!replaySaving.compareAndSet(false,true))return;
        final int first=checkpointFrames;
        final byte[] chunk=checkpointReplay(owner,status.serial,first);
        if(chunk==null){checkpointError="Replay checkpoint failed";checkpointNextAt=now+10000;replaySaving.set(false);return;}
        final ReplayJournal journal=replayJournal;final String id=careerSession;
        new Thread(()->{
            try{
                checkpointFrames=journal.append(id,status.serial,status.automatic,first,chunk);
                checkpointError="";
                checkpointNextAt=android.os.SystemClock.elapsedRealtime()+(checkpointFrames<status.count?0:5000);
            }catch(java.io.IOException|RuntimeException ex){
                checkpointError="Replay checkpoint failed";checkpointNextAt=android.os.SystemClock.elapsedRealtime()+10000;
            }finally{replaySaving.set(false);}
        },"CV-Replay-checkpoint").start();
    }
    private void replayMenu(){
        if(editing||paused||modePending||handle==0)return;
        ReplayStatus s=replayStatus;
        String message=s==null?tr("Waiting for game status"):s.active()?"REC "+ReplayStatus.clock(s.duration)+" · "+s.count+" "+tr("Scene samples"):s.pending()?tr("Replay awaiting save"):tr("Recording stopped");
        if(!replaySaveError.isEmpty())message+="\n"+tr(replaySaveError);
        if(s!=null&&s.active())message+="\n"+tr("Checkpoint samples")+": "+checkpointFrames+" / "+s.count;
        if(!checkpointError.isEmpty())message+="\n"+tr(checkpointError);
        AlertDialog.Builder dialog=new AlertDialog.Builder(this).setTitle(tr("Replay recording")).setMessage(message).setNegativeButton(tr("Close"),null);
        if(s!=null&&s.active())dialog.setPositiveButton(tr("Stop recording"),(d,w)->editCommand("replay_stop",""));
        else if(s!=null&&s.pending())dialog.setPositiveButton(tr("Retry save"),(d,w)->{replayRetryAfter=0;long owner=handle;view.queueEvent(()->{if(owner==handle)pollReplayOnGl(owner);});});
        else dialog.setPositiveButton(tr("Start fragment recording"),(d,w)->editCommand("replay_start",""));
        dialog.show();
    }
    private String replaySize(long bytes){
        if(bytes<1024)return bytes+" B";
        return String.format(java.util.Locale.ROOT,"%.1f %s",bytes>=1048576?bytes/1048576.0:bytes/1024.0,bytes>=1048576?"MiB":"KiB");
    }
    private void showReplayLibrary(){
        if(paused||isDestroyed()||replayStore==null)return;
        java.util.List<ReplayStore.Entry> rows=replayStore.entries();
        LinearLayout body=new LinearLayout(this);body.setOrientation(LinearLayout.VERTICAL);body.setPadding(dp(8),dp(8),dp(8),dp(8));
        menuNote(body,tr("Replay library")+" · "+rows.size()+" · "+replaySize(ReplayStore.total(rows)));
        menuNote(body,"Recorded scenes, terrain, synthesized sound and available objective state. Older recordings may lack terrain or objectives.");
        if(rows.isEmpty())menuNote(body,"No saved replays");
        AlertDialog[] holder={null};
        menuRow(body,"Import replay file",()->{holder[0].dismiss();chooseReplayDocument(null);},
            "Recover completed replays",()->{holder[0].dismiss();recoverReplayFiles();});
        for(boolean favorite:new boolean[]{true,false}){
            boolean heading=false;
            for(ReplayStore.Entry e:rows){
                if(e.favorite!=favorite)continue;
                if(!heading){menuNote(body,favorite?"Favorites":"Recent replays");heading=true;}
                menuNote(body,new java.text.SimpleDateFormat("yyyy-MM-dd HH:mm",java.util.Locale.getDefault()).format(new java.util.Date(e.modified))+" · "+ReplayStatus.clock(e.duration)+" · "+replaySize(e.bytes));
                menuNote(body,tr(e.automatic?"Automatic run":"Manual fragment")+" · "+e.count+" "+tr("Scene samples")+" · "+tr("Missed sample intervals")+": "+e.missed);
                menuRow(body,"Watch replay",()->{holder[0].dismiss();openReplayViewer(e);},
                    "Export replay file",()->{holder[0].dismiss();chooseReplayDocument(e.id);});
                menuRow(body,"Share replay file",()->{holder[0].dismiss();shareReplayFile(e.id);},
                    "Export replay video",()->{holder[0].dismiss();configureReplayVideo(e);});
                menuRow(body,e.favorite?"Remove from favorites":"Add to favorites",()->{
                    boolean ok=replayStore.favorite(e.id,!e.favorite);if(!ok)Toast.makeText(this,tr("Could not save replay"),Toast.LENGTH_SHORT).show();
                    holder[0].dismiss();showReplayLibrary();
                },"Delete",()->new AlertDialog.Builder(this).setMessage(tr(e.favorite?"Delete this favorite replay permanently?":"Delete this replay permanently?"))
                    .setPositiveButton(tr("Delete"),(d,w)->{if(!replayStore.remove(e.id))Toast.makeText(this,tr("Could not delete replay"),Toast.LENGTH_SHORT).show();holder[0].dismiss();showReplayLibrary();})
                    .setNegativeButton(tr("Cancel"),null).show());
            }
        }
        ScrollView scroll=new ScrollView(this);scroll.addView(body);
        holder[0]=new AlertDialog.Builder(this).setTitle(tr("Replay library")).setView(scroll).setPositiveButton(tr("Close"),null).create();
        holder[0].show();
    }
    private void recoverReplayFiles(){
        if(!libraryAllowed(false)||replayStore==null)return;
        final ReplayStore store=replayStore;final int limit=replayLimit;
        libraryBusy=true;
        new Thread(()->{
            final ReplayStore.Recovery result=store.recoverCompleted(limit,bytes->ReplayStatus.parse(inspectReplayArchive(bytes)));
            final ReplayStore.Recovery journals=replayJournal.recover(store,limit,bytes->ReplayStatus.parse(inspectReplayArchive(bytes)));
            result.restored+=journals.restored;result.retained+=journals.retained;result.duplicates+=journals.duplicates;
            runOnUiThread(()->{
                libraryBusy=false;
                if(isDestroyed()||isFinishing())return;
                Toast.makeText(this,tr("Recovered")+": "+result.restored+" · "+tr("Duplicates removed")+": "+result.duplicates+
                    " · "+tr("Temporary files retained")+": "+result.retained,Toast.LENGTH_LONG).show();
                if(libraryAllowed(false))showReplayLibrary();
            });
        },"CV-Replay-recover").start();
    }
    private void shareReplayFile(String id){
        if(!libraryAllowed(false)||replayStore==null)return;
        final ReplayStore store=replayStore;final File directory=ReplayShareProvider.directory(this);
        libraryBusy=true;clearInput();
        new Thread(()->{
            String token=null;
            try{
                byte[] bytes=store.read(id);
                token=ReplayStore.stageShare(directory,bytes,System.currentTimeMillis());
            }catch(java.io.IOException|RuntimeException ex){/* no library mutation */}
            final String shareToken=token;
            runOnUiThread(()->{
                libraryBusy=false;
                if(isDestroyed()||isFinishing()||paused)return;
                if(shareToken==null){Toast.makeText(this,tr("Could not prepare replay share. Try again later."),Toast.LENGTH_LONG).show();return;}
                android.net.Uri uri=ReplayShareProvider.uri(shareToken);
                android.content.Intent send=new android.content.Intent(android.content.Intent.ACTION_SEND).setType("application/octet-stream")
                    .putExtra(android.content.Intent.EXTRA_STREAM,uri).addFlags(android.content.Intent.FLAG_GRANT_READ_URI_PERMISSION);
                send.setClipData(android.content.ClipData.newRawUri("Crafty Vehicles replay",uri));
                try{startActivity(android.content.Intent.createChooser(send,tr("Share replay file")));}
                catch(RuntimeException ex){Toast.makeText(this,tr("Could not prepare replay share. Try again later."),Toast.LENGTH_LONG).show();}
            });
        },"CV-Replay-share").start();
    }
    private Spinner videoChoice(LinearLayout body,String label,String[] values,int selected){
        menuNote(body,label);Spinner choice=new Spinner(this);
        ArrayAdapter<String> adapter=new ArrayAdapter<>(this,android.R.layout.simple_spinner_item,values);
        adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        choice.setAdapter(adapter);choice.setSelection(selected);body.addView(choice);return choice;
    }
    private CheckBox videoFlag(LinearLayout body,String label,boolean checked){
        CheckBox flag=new CheckBox(this);flag.setText(tr(label));flag.setChecked(checked);body.addView(flag);return flag;
    }
    private void configureReplayVideo(ReplayStore.Entry entry){
        if(!libraryAllowed(false)||entry.duration<=0)return;
        LinearLayout body=new LinearLayout(this);body.setOrientation(LinearLayout.VERTICAL);body.setPadding(dp(12),dp(8),dp(12),dp(8));
        menuNote(body,"Maximum clip: 120 seconds. Optional recorded objective HUD.");
        CheckBox includeHud=videoFlag(body,"Include recorded objective HUD",false);
        if(directorSaving){Toast.makeText(this,tr("Camera path save in progress"),Toast.LENGTH_SHORT).show();return;}
        ReplayCameraPath loaded;
        try{loaded=replayStore.readCamera(entry.id);}
        catch(java.io.IOException|RuntimeException ex){
            loaded=ReplayCameraPath.EMPTY;
            Toast.makeText(this,tr("Saved camera path unavailable. Original camera will be used."),Toast.LENGTH_LONG).show();
        }
        final ReplayCameraPath cameraDraft=loaded;
        CheckBox useDirector=videoFlag(body,tr("Director camera path")+" ("+cameraDraft.size()+")",false);
        useDirector.setEnabled(cameraDraft.size()>0);
        Spinner container=videoChoice(body,"Video format",new String[]{"MP4 / H.264","MP4 / HEVC","WebM / VP8"},0);
        CheckBox includeAudio=videoFlag(body,"Include recorded sound (AAC / Opus)",true);
        menuNote(body,"HEVC and WebM with Opus require Android 10 or later.");
        container.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){
            @Override public void onItemSelected(android.widget.AdapterView<?> parent,View view,int position,long id){
                boolean unsupported=position==ReplayVideoPlan.WEBM&&android.os.Build.VERSION.SDK_INT<29;
                if(unsupported)includeAudio.setChecked(false);
                includeAudio.setEnabled(!unsupported);
                includeAudio.setText(tr(position==ReplayVideoPlan.WEBM?"Include recorded sound (Opus)":"Include recorded sound (AAC)"));
            }
            @Override public void onNothingSelected(android.widget.AdapterView<?> parent){}
        });
        Spinner resolution=videoChoice(body,"Resolution",new String[]{"640 × 360","1280 × 720","1920 × 1080"},1);
        Spinner rate=videoChoice(body,"Video FPS",new String[]{"24","30","60"},1);
        Spinner quality=videoChoice(body,"Video bitrate",new String[]{"2 Mbps","4 Mbps","8 Mbps"},1);
        GraphicsSettings current=graphics;
        menuNote(body,"Export graphics — independent of game settings");
        CheckBox models=videoFlag(body,"Detailed export models",current.models);
        CheckBox material=videoFlag(body,"Export material detail",current.material);
        CheckBox texture=videoFlag(body,"Export textures",current.texture);
        CheckBox coil=videoFlag(body,"Export coil springs",current.coil);
        CheckBox fxaa=videoFlag(body,"FXAA anti-aliasing",current.fxaa);
        Spinner msaa=videoChoice(body,"Export MSAA",new String[]{"Off","2×","4×"},current.msaa==4?2:current.msaa==2?1:0);
        menuNote(body,"Export brightness (80–120%)");
        SeekBar brightness=new SeekBar(this);brightness.setMax(40);brightness.setProgress(current.brightness-80);body.addView(brightness);
        menuNote(body,"Start time (seconds)");EditText start=new EditText(this);
        start.setSingleLine(true);start.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL);start.setText("0");body.addView(start);
        menuNote(body,"End time (seconds)");EditText end=new EditText(this);
        end.setSingleLine(true);end.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL);
        end.setText(ReplayVideoPlan.seconds(Math.min(entry.duration,ReplayVideoPlan.MAX_DURATION)));body.addView(end);
        ScrollView scroll=new ScrollView(this);scroll.addView(body);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Export replay video")).setView(scroll).setNegativeButton(tr("Cancel"),null).setPositiveButton(tr("Export"),null).create();
        dialog.setOnShowListener(d->dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            ReplayVideoPlan plan;
            try{plan=new ReplayVideoPlan(resolution.getSelectedItemPosition(),rate.getSelectedItemPosition(),quality.getSelectedItemPosition(),
                ReplayVideoPlan.parseSeconds(start.getText().toString()),ReplayVideoPlan.parseSeconds(end.getText().toString()),entry.duration,includeAudio.isChecked(),
                container.getSelectedItemPosition(),new int[]{0,2,4}[msaa.getSelectedItemPosition()],80+brightness.getProgress(),
                fxaa.isChecked(),material.isChecked(),texture.isChecked(),models.isChecked(),coil.isChecked(),useDirector.isChecked()?cameraDraft:ReplayCameraPath.EMPTY,includeHud.isChecked(),russian);}
            catch(RuntimeException ex){Toast.makeText(this,tr("Invalid video range or settings"),Toast.LENGTH_LONG).show();return;}
            if(!libraryAllowed(false))return;
            if(ReplayVideoExporter.encoder(plan)==null){
                Toast.makeText(this,tr("Selected video codec or settings are unavailable"),Toast.LENGTH_LONG).show();return;
            }
            if(plan.audio&&ReplayAudioExport.encoder(plan)==null){
                Toast.makeText(this,tr("Selected audio codec unavailable. Disable sound or change format."),Toast.LENGTH_LONG).show();return;
            }
            videoPlan=plan;videoEntry=entry.id;libraryBusy=true;dialog.dismiss();
            android.content.Intent intent=new android.content.Intent(android.content.Intent.ACTION_CREATE_DOCUMENT)
                .addCategory(android.content.Intent.CATEGORY_OPENABLE).setType(plan.documentMime()).putExtra(android.content.Intent.EXTRA_TITLE,"crafty-vehicles-replay"+plan.extension());
            try{startActivityForResult(intent,REPLAY_VIDEO);}
            catch(RuntimeException ex){videoPlan=null;videoEntry=null;libraryBusy=false;libraryFailure();}
        }));
        dialog.show();
    }
    private void replayVideoResult(int result,android.content.Intent data){
        final ReplayVideoPlan plan=videoPlan;final String id=videoEntry;
        videoPlan=null;videoEntry=null;
        if(plan==null||id==null||result!=RESULT_OK||data==null||data.getData()==null){libraryBusy=false;return;}
        if(!ReplayVideoExporter.acquire()){libraryBusy=false;Toast.makeText(this,tr("Video export already active"),Toast.LENGTH_LONG).show();return;}
        final android.net.Uri uri=data.getData();final ReplayStore store=replayStore;
        final java.util.concurrent.atomic.AtomicBoolean cancel=new java.util.concurrent.atomic.AtomicBoolean();
        videoCancel=cancel;
        ProgressBar progress=new ProgressBar(this,null,android.R.attr.progressBarStyleHorizontal);
        progress.setMax(plan.frames);progress.setPadding(dp(12),dp(12),dp(12),dp(12));
        videoDialog=new AlertDialog.Builder(this).setTitle(tr("Rendering replay video")).setView(progress)
            .setNegativeButton(tr("Cancel"),(d,w)->cancel.set(true)).setCancelable(false).create();
        videoDialog.show();
        new Thread(()->{
            File temp=null;String message="Video export failed";
            try{
                byte[] archive=store.read(id);if(archive==null)throw new java.io.IOException();
                temp=File.createTempFile("cv-video-",plan.extension(),getCacheDir());
                ReplayVideoExporter.encode(archive,plan,temp,cancel,(done,total)->runOnUiThread(()->{
                    if(videoCancel==cancel&&!isDestroyed())progress.setProgress(done);
                }));
                ReplayVideoExporter.checkCancel(cancel);
                // Only a finalized private video is copied to the provider.
                message="Export failed. Destination may contain an incomplete file.";
                try(java.io.InputStream in=new java.io.BufferedInputStream(new java.io.FileInputStream(temp));
                    java.io.OutputStream out=getContentResolver().openOutputStream(uri,"wt")){
                    if(out==null)throw new java.io.IOException();
                    byte[] block=new byte[65536];int n;
                    while((n=in.read(block))!=-1){ReplayVideoExporter.checkCancel(cancel);out.write(block,0,n);}out.flush();
                }
                message="Replay video exported";
            }catch(java.io.IOException|RuntimeException ex){
                if(cancel.get()&&!message.startsWith("Export failed."))message="Video export cancelled";
            }finally{
                if(temp!=null)temp.delete();ReplayVideoExporter.release();
            }
            final String feedback=message;
            runOnUiThread(()->{
                if(videoCancel==cancel){videoCancel=null;if(videoDialog!=null){videoDialog.dismiss();videoDialog=null;}libraryBusy=false;}
                if(!isDestroyed()&&!isFinishing())Toast.makeText(this,tr(feedback),Toast.LENGTH_LONG).show();
            });
        },"CV-Replay-video").start();
    }
    private void chooseReplayDocument(String id){
        if(!libraryAllowed(false)||replayLoading||replayViewing||replayStore==null){
            Toast.makeText(this,tr("Open replays from the private garage"),Toast.LENGTH_LONG).show();return;
        }
        final int request=id==null?REPLAY_IMPORT:REPLAY_EXPORT;
        android.content.Intent intent=new android.content.Intent(id==null?android.content.Intent.ACTION_OPEN_DOCUMENT:android.content.Intent.ACTION_CREATE_DOCUMENT)
            .addCategory(android.content.Intent.CATEGORY_OPENABLE).setType(id==null?"*/*":"application/octet-stream");
        if(id!=null)intent.putExtra(android.content.Intent.EXTRA_TITLE,"crafty-vehicles-"+id+".crp");
        replayPicker=request;replayExportId=id;libraryBusy=true;clearInput();
        try{startActivityForResult(intent,request);}
        catch(RuntimeException ex){replayPicker=0;replayExportId=null;libraryBusy=false;libraryFailure();}
    }
    private void replayDocumentResult(int request,int result,android.content.Intent data){
        if(request!=replayPicker)return;
        final String id=replayExportId;
        replayPicker=0;replayExportId=null;
        if(result!=RESULT_OK||data==null||data.getData()==null){libraryBusy=false;return;}
        final android.net.Uri uri=data.getData();
        final ReplayStore store=replayStore;
        final int limit=replayLimit;
        new Thread(()->{
            String error=null;
            if(request==REPLAY_IMPORT){
                try{
                    byte[] bytes;
                    try(java.io.InputStream in=getContentResolver().openInputStream(uri)){
                        if(in==null)throw new java.io.IOException();
                        bytes=ReplayStore.readDocument(in);
                    }
                    ReplayStatus metadata=ReplayStatus.parse(inspectReplayArchive(bytes));
                    error=metadata==null?"Invalid replay archive":store.importValidated(metadata,bytes,limit);
                }catch(java.io.IOException|RuntimeException ex){error="Invalid or unreadable replay file";}
            }else{
                try{
                    byte[] bytes=store.read(id);
                    if(bytes==null)error="Could not open replay";
                    else{
                        try(java.io.OutputStream out=getContentResolver().openOutputStream(uri,"wt")){
                            if(out==null)throw new java.io.IOException();
                            out.write(bytes);out.flush();
                        }
                    }
                }catch(java.io.IOException|RuntimeException ex){error="Export failed. Destination may contain an incomplete file.";}
            }
            final String message=error==null?(request==REPLAY_IMPORT?"Replay imported. Current draft unchanged.":"Replay exported"):error;
            final boolean ok=error==null;
            runOnUiThread(()->{
                libraryBusy=false;
                if(isDestroyed()||isFinishing())return;
                Toast.makeText(this,tr(message),ok?Toast.LENGTH_SHORT:Toast.LENGTH_LONG).show();
                if(request==REPLAY_IMPORT&&ok&&libraryAllowed(false))showReplayLibrary();
            });
        },"CV-Replay-document").start();
    }
    private long replayNow(){return android.os.SystemClock.elapsedRealtime();}
    private void openReplayViewer(ReplayStore.Entry entry){
        if(paused||modePending||handle==0||!editing||mapEditing){
            Toast.makeText(this,tr("Open replays from the private garage"),Toast.LENGTH_LONG).show();return;
        }
        if(directorSaving){Toast.makeText(this,tr("Camera path save in progress"),Toast.LENGTH_SHORT).show();return;}
        directorReplayId=entry.id;directorPath=ReplayCameraPath.EMPTY;directorPreview=false;
        clearInput();resetReplayAudio();modePending=true;replayLoading=true;
        final long owner=handle,generation=++replayLoadGeneration;
        final ReplayStore store=replayStore;
        Toast.makeText(this,tr("Loading replay"),Toast.LENGTH_SHORT).show();
        new Thread(()->{
            byte[] data=store.read(entry.id);
            ReplayCameraPath loaded;boolean pathError=false;
            try{loaded=store.readCamera(entry.id);}
            catch(java.io.IOException|RuntimeException ex){loaded=ReplayCameraPath.EMPTY;pathError=true;}
            final ReplayCameraPath savedPath=loaded;final boolean badPath=pathError;
            if(generation!=replayLoadGeneration)return;
            view.queueEvent(()->{
                if(generation!=replayLoadGeneration||owner!=handle)return;
                boolean ok=data!=null&&loadReplay(owner,data,entry.count,entry.duration,entry.missed);
                final boolean recordedTerrain=ReplayStore.hasTerrain(data);
                if(ok){
                    playbackClock.open(entry.duration,replayNow());playbackClock.pause(replayNow());
                    replayOriginal=true;replayViewing=true;
                    synchronized(cameraLock){yaw=pitch=replayPanX=replayPanZ=0;zoom=1;}
                }
                lastReplayUi=0;lastReplayAudio=0;replayPresentedTime=-1;
                runOnUiThread(()->{
                    if(generation!=replayLoadGeneration||owner!=handle||paused||isDestroyed())return;
                    replayLoading=false;
                    if(!ok){modePending=false;Toast.makeText(this,tr("Could not open replay"),Toast.LENGTH_LONG).show();return;}
                    directorPath=savedPath;
                    if(badPath)Toast.makeText(this,tr("Saved camera path unavailable. Original camera will be used."),Toast.LENGTH_LONG).show();
                    replayDragging=false;mainMenu.setVisibility(View.GONE);hud.setVisibility(View.INVISIBLE);
                    replayContextLabel.setVisibility(View.GONE);replayContextLabel.setText("");
                    replayNotice.setText(tr(recordedTerrain?"Recorded terrain and synthesized sound.":"Scene only — original terrain unavailable; recorded synthesized sound."));
                    replaySeek.setMax((int)((entry.duration+999)/1000));replaySeek.setProgress(0);
                    replayClockLabel.setText(ReplayStatus.clock(0)+" / "+ReplayStatus.clock(entry.duration));
                    replayPlay.setText(tr("Play"));replayCamera.setText(tr("Original camera"));updateDirectorButton();replayOverlay.setVisibility(View.VISIBLE);
                });
            });
        },"CV-Replay-read").start();
    }
    private void updateDirectorButton(){
        if(directorButton!=null)directorButton.setText(tr("Director")+" ("+directorPath.size()+")"+(directorPreview?" ▶":""));
    }
    private void saveDirectorPath(ReplayCameraPath next,Runnable success){
        if(directorSaving||!replayViewing||directorReplayId==null||replayStore==null)return;
        final ReplayStore store=replayStore;final String id=directorReplayId;
        final long generation=replayLoadGeneration;
        directorSaving=true;
        new Thread(()->{
            final boolean ok=store.saveCamera(id,next);
            runOnUiThread(()->{
                directorSaving=false;
                if(generation!=replayLoadGeneration||!replayViewing||isDestroyed()||!id.equals(directorReplayId))return;
                if(!ok){Toast.makeText(this,tr("Could not save camera path"),Toast.LENGTH_LONG).show();return;}
                directorPath=next;if(next.size()==0)directorPreview=false;updateDirectorButton();
                if(success!=null)success.run();
            });
        },"CV-Replay-camera-save").start();
    }
    private void captureDirectorKey(){
        if(!replayViewing||directorPreview||directorSaving)return;
        playbackClock.pause(replayNow());resetReplayAudio();
        final long owner=handle,generation=replayLoadGeneration,duration=playbackClock.duration();
        view.queueEvent(()->{
            if(owner!=handle||generation!=replayLoadGeneration||!replayViewing||directorPreview)return;
            final long stamp=replayPresentedTime;
            final double[] pose=stamp<0?null:replayCameraPose(owner);
            runOnUiThread(()->{
                if(generation!=replayLoadGeneration||!replayViewing||directorPreview)return;
                try{saveDirectorPath(directorPath.put(stamp,pose,duration),()->{
                    Toast.makeText(this,tr("Camera key saved")+": "+ReplayStatus.clock(stamp),Toast.LENGTH_SHORT).show();});}
                catch(RuntimeException ex){Toast.makeText(this,tr("Camera key unavailable or path full"),Toast.LENGTH_LONG).show();}
            });
        });
    }
    private void directorMenu(){
        if(!replayViewing)return;
        if(directorSaving){Toast.makeText(this,tr("Camera path save in progress"),Toast.LENGTH_SHORT).show();return;}
        playbackClock.pause(replayNow());resetReplayAudio();
        final ReplayCameraPath snapshot=directorPath;
        LinearLayout body=new LinearLayout(this);body.setOrientation(LinearLayout.VERTICAL);body.setPadding(dp(8),dp(8),dp(8),dp(8));
        menuNote(body,"Set free camera, seek, then capture keys. Paths are saved automatically for this replay.");
        AlertDialog[] holder={null};
        if(!directorPreview)menuAction(body,"Capture camera key",()->{holder[0].dismiss();captureDirectorKey();},true);
        if(snapshot.size()>0){
            menuAction(body,directorPreview?"Stop director preview":"Preview director path",()->{
                directorPreview=!directorPreview;updateDirectorButton();holder[0].dismiss();
            },true);
            for(int i=0;i<snapshot.size();i++){
                final int key=i;final long time=snapshot.time(i);
                menuRow(body,ReplayStatus.clock(time),()->{playbackClock.seek(time,replayNow());resetReplayAudio();holder[0].dismiss();},
                    "Delete",()->{holder[0].dismiss();saveDirectorPath(snapshot.remove(key),()->directorMenu());});
            }
            menuAction(body,"Clear camera path",()->new AlertDialog.Builder(this).setMessage(tr("Clear camera path?"))
                .setPositiveButton(tr("Delete"),(d,w)->{holder[0].dismiss();saveDirectorPath(ReplayCameraPath.EMPTY,null);})
                .setNegativeButton(tr("Cancel"),null).show(),false);
        }
        ScrollView scroll=new ScrollView(this);scroll.addView(body);
        holder[0]=new AlertDialog.Builder(this).setTitle(tr("Director camera path")).setView(scroll).setPositiveButton(tr("Close"),null).create();
        holder[0].show();
    }
    private void resetReplayAudio(){
        ++audioGeneration;
        if(audio!=null)audio.silence();
    }
    private void replayStep(int direction){
        final long owner=handle,generation=replayLoadGeneration;
        if(!replayViewing||owner==0)return;
        playbackClock.pause(replayNow());resetReplayAudio();
        view.queueEvent(()->{
            if(generation!=replayLoadGeneration||owner!=handle||!replayViewing)return;
            long time=stepReplay(owner,playbackClock.position(replayNow()),direction);
            if(time>=0)playbackClock.seek(time,replayNow());
        });
    }
    private void exitReplayViewer(){
        final long generation=++replayLoadGeneration;replayLoading=false;clearInput();
        playbackClock.pause(replayNow());resetReplayAudio();replayOverlay.setVisibility(View.GONE);replayDragging=false;
        final long owner=handle;
        view.queueEvent(()->{
            if(owner!=handle)return;
            closeReplay(owner);replayViewing=false;
            runOnUiThread(()->{
                if(generation!=replayLoadGeneration||owner!=handle||paused||isDestroyed())return;
                modePending=false;resetTiming();showMenuRoot(Page.CAREER);
            });
        });
    }
    private String replayContextText(long[] v){return ReplayContextText.format(v,russian);}

    private void replayFrame(int width,int height,float y,float p,float z,long now){
        GraphicsSettings q=graphics;
        float dx,dz;synchronized(cameraLock){dx=replayPanX;dz=replayPanZ;replayPanX=replayPanZ=0;}
        long time=playbackClock.position(now);
        final double[] override=directorPreview?directorPath.at(time):null;
        boolean ok=frameReplay(handle,width,height,time,replayOriginal,y,p,z,dx,dz,q.coil,fpsCap,q.scale,q.linear,q.material,q.fxaa,q.texture,q.brightness,q.msaa,q.models,q.vegetation,override);
        if(ok)replayPresentedTime=time;
        if(now-lastReplayAudio>=50&&audioQueued.compareAndSet(false,true)){
            lastReplayAudio=now;
            final int audioVersion=audioGeneration;
            final long replayVersion=replayLoadGeneration;
            final ReplayClock.AudioWindow window=ok?playbackClock.audioWindow(now):null;
            final long raw=window==null?0:replayAudio(handle,window.from,window.time);
            final long sound=window!=null&&window.ended?AudioSamples.eventsOnly(raw):raw;
            runOnUiThread(()->{
                try{
                    if(audioVersion==audioGeneration&&replayVersion==replayLoadGeneration&&replayViewing&&!paused&&!isDestroyed()&&audio!=null&&
                        (window==null||window.epoch==playbackClock.audioEpoch()))
                        audio.accept(sound,window==null?1:window.speed);
                }finally{audioQueued.set(false);}
            });
        }
        if(now-lastReplayUi<100)return;
        lastReplayUi=now;final long generation=replayLoadGeneration;
        final long[] context=ok?replayContext(handle):null;
        runOnUiThread(()->{
            if(generation!=replayLoadGeneration||!replayViewing||paused||isDestroyed())return;
            if(!ok){Toast.makeText(this,tr("Could not open replay"),Toast.LENGTH_LONG).show();exitReplayViewer();return;}
            String info=replayContextText(context);replayContextLabel.setText(info.isEmpty()?tr("No recorded objective state at this time."):info);replayContextLabel.setVisibility(View.VISIBLE);
            if(!replayDragging){replaySeek.setProgress((int)(time/1000));replayClockLabel.setText(ReplayStatus.clock(time)+" / "+ReplayStatus.clock(playbackClock.duration()));}
            replayPlay.setText(tr(playbackClock.playing()?"Pause":"Play"));
        });
    }
    private void careerOverview(LinearLayout body){
        menuNote(body,"Personal results across maps; not a leaderboard. Best times and scores start with new recorded results.");
        SharedPreferences lessons=getSharedPreferences("native_lessons",MODE_PRIVATE);
        int completed=CareerProgress.Lesson.completed(key->lessons.getBoolean(key,false));
        menuAction(body,tr("Interactive lessons")+" · "+completed+"/"+CareerProgress.Lesson.values().length,()->menuGarage(()->lessonMenu()),true);
        CareerProgress.Lesson next=CareerProgress.Lesson.next(key->lessons.getBoolean(key,false));
        if(next!=null)menuAction(body,tr("Recommended lesson")+": "+tr(next.label),()->menuGarage(()->lessonBriefing(next)),false);
        else menuNote(body,"All interactive lessons completed");
        menuRow(body,"Challenges",()->menuGarage(()->careerChallenges()),"Map records",()->mapRecords());
        menuAction(body,"Replay library",()->showReplayLibrary(),false);
        CareerProgress.Milestones milestones=careerMilestones();
        menuAction(body,tr("Local achievements")+" · "+milestones.earned()+"/"+CareerProgress.Milestone.values().length,()->showCareerMilestones(),false);
        for(CareerBranch.Kind kind:CareerBranch.Kind.values()){
            CareerBranch branch=careerSnapshot(kind);
            LinearLayout panel=new LinearLayout(this);panel.setOrientation(LinearLayout.VERTICAL);panel.setPadding(dp(10),dp(6),dp(10),dp(8));
            panel.setBackgroundColor(CvPalette.PANEL);
            menuAction(panel,kind.name(),()->{careerBranch=kind;openPage(Page.CAREER_BRANCH);},false);
            careerRankBar(panel,branch);
            careerMetric(panel,kind==CareerBranch.Kind.COMBAT?"Wins":"Complete",branch.success+" / "+branch.attempts());
            careerMetric(panel,kind==CareerBranch.Kind.COMBAT?"Fastest win":"Fastest completion",CareerProgress.time(branch.bestTicks));
            LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);lp.setMargins(dp(4),dp(4),dp(4),dp(4));body.addView(panel,lp);
        }
    }
    private CareerProgress.Milestones careerMilestones(){
        SharedPreferences c=getSharedPreferences("native_career",MODE_PRIVATE),l=getSharedPreferences("native_lessons",MODE_PRIVATE);
        return new CareerProgress.Milestones(key->c.getLong(key,0),CareerMapIndex.parse(c.getString(CareerMapIndex.KEY,"")),
            CareerProgress.Lesson.completed(key->l.getBoolean(key,false)));
    }
    private void showCareerMilestones(){
        CareerProgress.Milestones snapshot=careerMilestones();
        StringBuilder text=new StringBuilder(tr("Recognition only. No gameplay or multiplayer advantage. Map achievements follow current saved map records."));
        for(CareerProgress.Milestone m:CareerProgress.Milestone.values()){
            int progress=snapshot.progress(m);
            text.append("\n\n").append(progress==m.target?"✓ ":"○ ").append(tr(m.label)).append(" · ").append(progress).append("/").append(m.target);
        }
        new AlertDialog.Builder(this).setTitle(tr("Local achievements")+" ("+snapshot.earned()+"/"+CareerProgress.Milestone.values().length+")")
            .setMessage(text.toString()).setPositiveButton(tr("Close"),null).show();
    }
    private void careerBranchDetails(LinearLayout body){
        CareerBranch b=careerSnapshot(careerBranch);
        careerRankBar(body,b);careerMetric(body,"Attempts",Long.toString(b.attempts()));
        boolean combat=b.kind==CareerBranch.Kind.COMBAT;
        careerMetric(body,combat?"Wins":"Complete",Long.toString(b.success));
        careerMetric(body,combat?"Losses":"Failed",Long.toString(b.failed));
        careerMetric(body,combat?"Draws":"Timeout",Long.toString(b.other));
        careerMetric(body,combat?"Fastest win":"Fastest completion",CareerProgress.time(b.bestTicks));
        careerMetric(body,combat?"Play time":"Time",CareerProgress.time(b.ticks));
        if(combat){
            careerMetric(body,"Activations",Long.toString(b.activations));careerMetric(body,"Contacts",Long.toString(b.contacts));careerMetric(body,"Service actions",Long.toString(b.services));
        }else if(b.kind==CareerBranch.Kind.TRAINING){
            careerMetric(body,"Score",Long.toString(b.score));careerMetric(body,"Best successful score",Long.toString(b.bestScore));
        }else{
            careerMetric(body,"Best medal",tr(new String[]{"—","Bronze","Silver","Gold"}[b.medal()]));
            careerMetric(body,"Gold",Long.toString(b.gold));careerMetric(body,"Silver",Long.toString(b.silver));careerMetric(body,"Bronze",Long.toString(b.bronze));
        }
        if(b.challenge())menuAction(body,"Challenges",()->menuGarage(()->careerChallenges()),false);
        if(!combat)menuAction(body,"Map records",()->mapRecords(),false);
        menuAction(body,"Refresh",()->buildMainMenu(),false);
    }
    private String mapRecordName(String entry){
        String key=CareerMapIndex.label(entry);
        String label;
        switch(key){
            case "bridge":label="Official bridge proving ground";break;
            case "delivery":label="Cargo delivery yard";break;
            case "crane":label="Crane loading yard";break;
            case "pulse":label="Pulse training yard";break;
            case "mixed_surface":label="Mixed-surface contract";break;
            case "parking":label="Precision parking contract";break;
            case "ridge_crossing":label="Uneven ridge crossing";break;
            case "switchback_yard":label="Switchback obstacle yard";break;
            case "two_cargo":label="Two-cargo delivery contract";break;
            case "hill_haul":label="Hill freight contract";break;
            case "recovery":label="Lowland cargo recovery";break;
            case "bridge_freight":label="Bridge freight contract";break;
            case "high_transfer":label="Elevated cargo transfer";break;
            case "combined_patrol":label="Combined patrol exercise";break;
            case "combined_freight":label="Combined freight exercise";break;
            case "combat_patrol":label="Combat patrol";break;
            case "combat_freight":label="Contested freight";break;
            case "challenge_engineering":label="Bridge precision";break;
            case "challenge_freight":label="Crane integrity";break;
            case "challenge_training":label="Target endurance";break;
            case "challenge_engineering_precision":label="Precision engineering";break;
            case "challenge_freight_precision":label="Mixed-grip freight";break;
            case "challenge_training_precision":label="Protected target course";break;
            case "race_sprint":label="Sprint time trial";break;
            case "race_slalom":label="Slalom time trial";break;
            case "race_endurance":label="Mixed-surface endurance trial";break;
            case "highland_basin":label="Highland basin — free exploration";break;
            case "forest_course":label="Forest course — free exploration";break;
            case "forest_range":label="Forest target range";break;
            case "forest_patrol":label="Forest patrol — combined mission";break;
            case "crossing_basin":label="Crossing basin — free exploration";break;
            case "crossing_trial":label="Bridge and ford expedition";break;
            case "quarry_terraces":label="Quarry terraces — free exploration";break;
            case "quarry_haul":label="Quarry uphill freight";break;
            case "desert_basin":label="Desert basin — free exploration";break;
            case "race_desert_circuit":label="Desert circuit — long course";break;
            case "alpine_pass":label="Alpine pass — free exploration";break;
            case "alpine_ascent":label="Alpine ascent challenge";break;
            case "river_valley":label="River valley — free exploration";break;
            case "river_valley_freight":label="River valley freight";break;
            case "ridge_expedition":label="Mountain ridge expedition";break;
            case "race_dune_rally":label="Dune rally — long course";break;
            case "ravine_freight":label="Ravine freight expedition";break;
            case "quarry_range":label="Quarry target range";break;
            case "combined_outpost":label="Outpost patrol — combined mission";break;
            case "convoy_peaceful":label="Peaceful convoy";break;
            case "convoy_route":label="Convoy freight and service route";break;
            case "convoy_supply":label="Convoy supply route";break;
            case "convoy_recovery":label="Disabled vehicle recovery";break;
            case "convoy_maintenance":label="Repair and freight convoy";break;
            case "convoy_overhaul":label="Workshop reconstruction convoy";break;
            case "convoy_funded_repair":label="Supply-funded repair convoy";break;
            case "convoy_funded_workshop":label="Supply-funded workshop convoy";break;
            case "convoy_relay":label="Two-vehicle cargo relay";break;
            default:label="Custom map";break;
        }
        return tr(label)+" ["+CareerMapIndex.fingerprint(entry)+"]";
    }
    private void showRaceRecords(){
        SharedPreferences c=getSharedPreferences("native_career",MODE_PRIVATE);
        StringBuilder report=new StringBuilder();
        for(String mode:new String[]{"sprint","slalom","mixed","circuit"}){
            String prefix="ai_race_"+mode+"_";
            if(report.length()>0)report.append("\n\n");
            long wins=c.getLong(prefix+"WIN",0),losses=c.getLong(prefix+"LOSS",0),draws=c.getLong(prefix+"DRAW",0);
            report.append(tr(MatchRecord.raceLabel(mode))).append("\n")
                .append(careerCount("Attempts",CareerProgress.attempts(wins,losses,draws))).append("\n")
                .append(careerCount("Victory",wins)).append(" | ").append(careerCount("Defeat",losses)).append(" | ").append(careerCount("Draw",draws)).append("\n")
                .append(careerCount("Complete",c.getLong(prefix+"completed",0))).append("\n")
                .append(careerTime("Fastest completion",c.getLong(prefix+"best_ticks",0)));
        }
        new AlertDialog.Builder(this).setTitle(tr("AI race records")).setMessage(report.toString()).setPositiveButton(tr("Close"),null).show();
    }
    private void mapRecords(){
        SharedPreferences c=getSharedPreferences("native_career",MODE_PRIVATE);
        java.util.List<String> index=CareerMapIndex.parse(c.getString(CareerMapIndex.KEY,""));
        String[] names=new String[index.size()];
        for(int i=0;i<names.length;i++)names[i]=mapRecordName(index.get(i));
        AlertDialog.Builder dialog=new AlertDialog.Builder(this).setTitle(tr("Map records")+" ("+index.size()+"/"+CareerMapIndex.LIMIT+")")
            .setNegativeButton(tr("Close"),null);
        if(index.isEmpty())dialog.setMessage(tr("No recorded maps yet"));
        else dialog.setItems(names,(d,i)->{
            String entry=index.get(i),mp=CareerMapIndex.prefix(entry);
            long wins=c.getLong(mp+"SUCCESS",0),failed=c.getLong(mp+"FAILED",0),timeout=c.getLong(mp+"TIMEOUT",0);
            String message=careerCount("Attempts",CareerProgress.attempts(wins,failed,timeout))+"\n"+careerCount("Complete",wins)+"\n"+careerCount("Failed",failed)+"\n"+careerCount("Timeout",timeout)
                +"\n"+careerTime("Fastest completion",c.getLong(mp+"best_ticks",0));
            if(entry.startsWith("TRAINING:"))message+="\n"+careerCount("Best successful score",c.getLong(mp+"best_score",0));
            else message+="\n"+careerCount("Gold",c.getLong(mp+"medal_3",0))+" | "+careerCount("Silver",c.getLong(mp+"medal_2",0))+" | "+careerCount("Bronze",c.getLong(mp+"medal_1",0));
            new AlertDialog.Builder(this).setTitle(mapRecordName(entry)).setMessage(message).setPositiveButton(tr("OK"),null)
                .setNeutralButton(tr("Delete map record"),(x,y)->new AlertDialog.Builder(this).setMessage(tr("Delete this map's personal record? Branch totals are retained."))
                    .setPositiveButton(tr("Delete"),(z,q)->{
                        java.util.List<String> fresh=CareerMapIndex.parse(c.getString(CareerMapIndex.KEY,""));
                        if(!fresh.remove(entry))return;
                        SharedPreferences.Editor edit=c.edit().putString(CareerMapIndex.KEY,CareerMapIndex.encode(fresh));
                        for(String key:new String[]{"SUCCESS","FAILED","TIMEOUT","best_ticks","best_score","medal_1","medal_2","medal_3"})edit.remove(mp+key);
                        if(!edit.commit())Toast.makeText(this,tr("Could not save result"),Toast.LENGTH_SHORT).show();
                    }).setNegativeButton(tr("Cancel"),null).show()).show();
        });
        dialog.show();
    }
    private void careerChallenges(){
        if(!editing||mapEditing||modePending||paused){Toast.makeText(this,tr("Open vehicle editor first"),Toast.LENGTH_SHORT).show();return;}
        SharedPreferences c=getSharedPreferences("native_career",MODE_PRIVATE);
        String[] categories={"ENGINEERING","ENGINEERING","FREIGHT","FREIGHT","TRAINING","TRAINING","RACING"};
        String[] keys={"engineering","engineering_precision","freight","freight_precision","training","training_precision","racing"};
        String[] names={"Bridge precision","Precision engineering","Crane integrity","Mixed-grip freight","Target endurance","Protected target course","Mixed-surface endurance trial"};
        String[] labels=new String[categories.length];
        for(int i=0;i<categories.length;i++){
            long completed=c.getLong("objective_"+categories[i]+"_SUCCESS",0);
            labels[i]=tr(names[i])+(CareerProgress.challengeUnlocked(completed)?tr(" — available"):" — "+Math.max(0,Math.min(completed,3))+"/3"+tr(" completions"));
        }
        new AlertDialog.Builder(this).setTitle(tr("Optional career challenges")).setItems(tr(labels),(d,i)->{
            long completed=c.getLong("objective_"+categories[i]+"_SUCCESS",0);
            if(!CareerProgress.challengeUnlocked(completed)){Toast.makeText(this,tr("Complete three local objectives in this branch"),Toast.LENGTH_SHORT).show();return;}
            new AlertDialog.Builder(this).setMessage(tr("Select challenge map? Your vehicle draft is kept. Ordinary maps and parts remain available.")).setPositiveButton(tr("Select"),(a,b)->editCommand("map_career_challenge",keys[i])).setNegativeButton(tr("Cancel"),null).show();
        }).setNegativeButton(tr("Close"),null).show();
    }
    private void lanKickDialog(){
        if(editing||paused||modePending)return;
        clearInput();
        EditText id=new EditText(this);id.setSingleLine(true);id.setInputType(android.text.InputType.TYPE_CLASS_NUMBER);
        id.setHint("Player ID (not the local host)");
        new AlertDialog.Builder(this).setTitle(tr("Remove player without reconnect reservation?")).setView(id)
            .setNegativeButton(tr("Cancel"),null).setPositiveButton(tr("Remove"),(dialog,which)->{
                try{
                    int player=Integer.parseInt(id.getText().toString());
                    if(player<1||player>1000000)throw new NumberFormatException();
                    editCommand("lan_kick",Integer.toString(player));
                }catch(NumberFormatException e){Toast.makeText(this,tr("Invalid player ID"),Toast.LENGTH_SHORT).show();}
            }).show();
    }
    private void sandboxObjectsMenu(){
        if(editing||paused||modePending||menuVisible()||currentHud==null||!HudState.has(currentHud.flags,HudState.SANDBOX))return;
        clearInput();
        String[] names={"Place crate","Place barrel","Place container","Place plank","Place fixed platform",
            "Place longitudinal platform","Place transverse platform","Place lift platform","Place short bridge (8 m)","Place long bridge (12 m)","Remove last temporary object","Clear unattached temporary objects","Save sandbox layout as map","Copy sandbox layout JSON"};
        String[] kinds={"crate","barrel","container","plank","platform","platform_slide","platform_cross","platform_lift","bridge_short","bridge_long"};
        new AlertDialog.Builder(this).setTitle(tr("Temporary world objects")).setItems(tr(names),(d,i)->{
            if(!sandboxActionsAvailable())return;
            clearInput();
            if(i<kinds.length){
                sandboxPlacementDialog(kinds[i]);
            }else if(i==kinds.length)editCommand("sandbox_remove","");
            else if(i==kinds.length+2)saveSandboxLayout();
            else if(i==kinds.length+3)captureSandboxLayout(null);
            else new AlertDialog.Builder(this).setTitle(tr("Clear unattached temporary objects"))
                .setMessage(tr("Original map objects and attached objects will remain."))
                .setNegativeButton(tr("Cancel"),null).setPositiveButton(tr("Clear"),(dialog,which)->{
                    if(!sandboxActionsAvailable())return;
                    clearInput();
                    editCommand("sandbox_clear","");
                }).show();
        }).setNegativeButton(tr("Cancel"),null).show();
    }
    private void saveSandboxLayout(){
        if(!sandboxActionsAvailable()||libraryBusy)return;
        final long generation=runUiGeneration;
        new AlertDialog.Builder(this).setTitle(tr("Save sandbox layout as map"))
            .setMessage(tr("Save original placements, not live physics. Custom maps are preserved; default demo props are excluded."))
            .setNegativeButton(tr("Cancel"),null).setPositiveButton(tr("Continue"),(dialog,which)->{
                if(generation!=runUiGeneration||!sandboxActionsAvailable())return;
                libraryName("Save map as","",name->{
                    if(generation==runUiGeneration)captureSandboxLayout(name);
                });
            }).show();
    }
    private void captureSandboxLayout(String name){captureRoomLayout(name,false);}
    private boolean lanMapCaptureAvailable(){
        return !editing&&!paused&&!modePending&&handle!=0&&!isFinishing()&&!isDestroyed();
    }
    private void saveLanRoomLayout(){saveLanRoomLayout(false);}
    private void saveLanRoomLayout(boolean live){
        if(!lanMapCaptureAvailable()||libraryBusy)return;
        final long generation=runUiGeneration;
        new AlertDialog.Builder(this).setTitle(tr(live?"Save constructed room layout":"Save room layout as map"))
            .setMessage(tr(live?"Save original map and current retained construction placements, not live physics or players.":"Save the original room layout only, without vehicles, live physics, players or invitations."))
            .setNegativeButton(tr("Cancel"),null).setPositiveButton(tr("Continue"),(dialog,which)->{
                if(generation!=runUiGeneration||!lanMapCaptureAvailable())return;
                libraryName("Save map as","",name->{
                    if(generation==runUiGeneration)captureRoomLayout(name,true,live);
                });
            }).show();
    }
    private void captureRoomLayout(String name,boolean lan){captureRoomLayout(name,lan,false);}
    private void captureRoomLayout(String name,boolean lan,boolean live){
        if(!(lan?lanMapCaptureAvailable():sandboxActionsAvailable())||libraryBusy||handle==0||isFinishing()||isDestroyed())return;
        clearInput();libraryBusy=true;
        final long owner=handle,generation=runUiGeneration;
        view.queueEvent(()->{
            final String result=editorCommand(owner,lan?(live?"lan_live_map_export":"lan_map_export"):"sandbox_export","");
            runOnUiThread(()->{
                libraryBusy=false;
                if(owner!=handle||generation!=runUiGeneration||isFinishing()||isDestroyed()||
                   !(lan?lanMapCaptureAvailable():sandboxActionsAvailable()))return;
                final String prefix="SANDBOX MAP JSON\n";
                if(result==null||!result.startsWith(prefix)){
                    Toast.makeText(this,tr(result==null?"Sandbox map export failed":result),Toast.LENGTH_LONG).show();return;
                }
                final String json=result.substring(prefix.length());
                if(name==null){
                    ClipboardManager cm=(ClipboardManager)getSystemService(CLIPBOARD_SERVICE);
                    cm.setPrimaryClip(ClipData.newPlainText("Crafty Vehicles JSON",json));
                    Toast.makeText(this,tr("JSON copied"),Toast.LENGTH_SHORT).show();return;
                }
                try{
                    LibraryStore store=libraryStore(true);
                    NamedLibrary changed=store.read().add(name,json.getBytes(StandardCharsets.UTF_8),System.currentTimeMillis());
                    store.write(changed);
                    Toast.makeText(this,tr("Map saved"),Toast.LENGTH_SHORT).show();
                }catch(java.io.IOException|IllegalArgumentException ex){libraryFailure();}
            });
        });
    }
    private void sandboxPlacementDialog(String kind){sandboxPlacementDialog(kind,false);}
    private void lanSandboxMenu(boolean host){
        if(!lanMapCaptureAvailable())return;
        final long generation=runUiGeneration;
        clearInput();
        String[] names={"Place crate","Place barrel","Place container","Place plank","Place fixed platform",
            "Place longitudinal platform","Place transverse platform","Place lift platform","Place short bridge (8 m)","Place long bridge (12 m)","Remove last temporary object","Clear unattached temporary objects"};
        String[] kinds={"crate","barrel","container","plank","platform","platform_slide","platform_cross","platform_lift","bridge_short","bridge_long"};
        if(!host)names=java.util.Arrays.copyOf(names,kinds.length);
        new AlertDialog.Builder(this).setTitle(tr(host?"Host world objects":"Guest world objects")).setItems(tr(names),(d,i)->{
            if(generation!=runUiGeneration||!lanMapCaptureAvailable())return;
            if(i<kinds.length)sandboxPlacementDialog(kinds[i],true);
            else if(i==kinds.length)editCommand("lan_sandbox_remove","");
            else new AlertDialog.Builder(this).setTitle(tr("Clear unattached temporary objects"))
                .setMessage(tr("Original map objects and attached objects will remain."))
                .setNegativeButton(tr("Cancel"),null).setPositiveButton(tr("Clear"),(a,b)->{
                    if(generation==runUiGeneration&&lanMapCaptureAvailable())editCommand("lan_sandbox_clear","");
                }).show();
        }).setNegativeButton(tr("Cancel"),null).show();
    }
    private void sandboxPlacementDialog(String kind,boolean lan){
        if(!(lan?lanMapCaptureAvailable():sandboxActionsAvailable()))return;
        final long generation=runUiGeneration;
        String[] directions={"front","back","left","right","front_left","front_right","back_left","back_right"};
        String[] labels={"Ahead of vehicle","Behind vehicle","Left of vehicle","Right of vehicle",
            "Front left","Front right","Back left","Back right"};
        String[] distances=new String[26],rotations=new String[24];
        for(int i=0;i<distances.length;i++)distances[i]=Integer.toString(i+5);
        for(int i=0;i<rotations.length;i++)rotations[i]=(i*15)+"°";
        String[] captions={"Placement direction","Placement distance (m)","Rotation relative to vehicle"};
        String[][] options={tr(labels),distances,rotations};
        int[] defaults={0,5,0};
        LinearLayout form=new LinearLayout(this);
        form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(12),dp(8),dp(12),dp(8));
        Spinner[] choices=new Spinner[3];
        for(int i=0;i<choices.length;i++){
            TextView label=new TextView(this);label.setText(tr(captions[i]));form.addView(label);
            Spinner spin=new Spinner(this);
            spin.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,options[i]));
            spin.setSelection(defaults[i]);spin.setContentDescription(tr(captions[i]));form.addView(spin);
            choices[i]=spin;
        }
        ScrollView scroll=new ScrollView(this);scroll.addView(form);
        new AlertDialog.Builder(this).setTitle(tr("Placement settings")).setView(scroll)
            .setNegativeButton(tr("Cancel"),null).setPositiveButton(tr("Apply"),(dialog,which)->{
                if(generation!=runUiGeneration||!(lan?lanMapCaptureAvailable():sandboxActionsAvailable()))return;
                int d=choices[0].getSelectedItemPosition(),r=choices[1].getSelectedItemPosition(),a=choices[2].getSelectedItemPosition();
                if(d<0||d>=directions.length||r<0||r>=distances.length||a<0||a>=rotations.length)return;
                clearInput();
                editCommand(lan?"lan_sandbox_spawn":"sandbox_spawn",kind+":"+directions[d]+":"+(r+5)+":"+(a*15));
            }).show();
    }
    private boolean sandboxActionsAvailable(){
        return !editing&&!paused&&!modePending&&!menuVisible()&&currentHud!=null&&HudState.has(currentHud.flags,HudState.SANDBOX);
    }
    private void gameActionsMenu(){
        if(editing||paused||modePending||menuVisible())return;
        clearInput();
        java.util.List<HudState.Action> actions=HudState.actions(currentHud==null?HudState.DRIVING:currentHud.flags);
        if(actions.isEmpty()){
            Toast.makeText(this,tr(currentHud==null?"Waiting for game status":"No contextual actions"),Toast.LENGTH_SHORT).show();return;
        }
        String[] names=new String[actions.size()];
        for(int i=0;i<names.length;i++)names[i]=tr(actions.get(i).label);
        new AlertDialog.Builder(this).setTitle(tr("Game actions")).setItems(names,(d,i)->{
            if(editing||paused||modePending||menuVisible()||currentHud==null)return;
            HudState.Action chosen=actions.get(i);
            for(HudState.Action available:HudState.actions(currentHud.flags)){
                if(available.command.equals(chosen.command)&&available.payload.equals(chosen.payload)){
                    if(chosen.command.equals("replay_menu"))replayMenu();else if(chosen.command.equals("sandbox_menu"))sandboxObjectsMenu();else editCommand(chosen.command,chosen.payload);return;
                }
            }
        }).setNegativeButton(tr("Cancel"),null).show();
    }
    private void fleetMenu(){
        if(editing||paused||modePending)return;
        clearInput();
        String[] names={"Custom vehicle","Tow truck","Support vehicle","Follow selected","Hold other vehicles","Individual follow order","Individual hold order","Convoy status","Service vehicle","Workshop overhaul","Send vehicle to service pad","Service quote","Repair dispatched vehicle","Send serviced vehicle to staging area","Rebuild dispatched tow truck","Reconstruct civilian vehicle","Tow disabled vehicle","Repair individual component","Send vehicle to waypoint"};
        String[] sections={"Choose vehicle","Movement orders","Maintenance and recovery"};
        int[][] groups={{0,1,2},{3,4,5,6,7,18},{8,9,10,11,12,13,14,15,16,17}};
        new AlertDialog.Builder(this).setTitle(tr("Convoy")).setItems(tr(sections),(d,category)->{
            if(editing||paused||modePending)return;
            int[] indices=groups[category];String[] labels=new String[indices.length];
            for(int n=0;n<indices.length;n++)labels[n]=names[indices[n]];
            new AlertDialog.Builder(this).setTitle(tr(sections[category])).setItems(tr(labels),(categoryDialog,choice)->{
            if(editing||paused||modePending)return;
            int i=indices[choice];
            clearInput();
            if(i<3)editCommand("convoy_select",Integer.toString(i+1));
            else if(i<5)editCommand(i==3?"convoy_follow":"convoy_hold","");
            else if(i<7)new AlertDialog.Builder(this).setTitle(tr(names[i])).setItems(tr(new String[]{"Custom vehicle","Tow truck","Support vehicle"}),(x,j)->editCommand(i==5?"convoy_follow_one":"convoy_hold_one",Integer.toString(j+1))).show();
            else if(i==9)new AlertDialog.Builder(this).setMessage(tr("Rebuild damaged tow truck for 80 credits? All its fragments will be replaced by the original vehicle.")).setPositiveButton(tr("OK"),(x,y)->editCommand("convoy_overhaul","")).setNegativeButton(tr("Cancel"),null).show();
            else if(i==10)new AlertDialog.Builder(this).setTitle(tr(names[i])).setItems(tr(new String[]{"Custom vehicle","Tow truck","Support vehicle"}),(x,j)->editCommand("convoy_service_order",Integer.toString(j+1))).show();
            else if(i==11)editCommand("convoy_service_quote","");
            else if(i==12)new AlertDialog.Builder(this).setMessage(tr("Repair the dispatched vehicle for up to 25 credits?")).setPositiveButton(tr("OK"),(x,y)->editCommand("convoy_remote_service","")).setNegativeButton(tr("Cancel"),null).show();
            else if(i==13)editCommand("convoy_stage_order","");
            else if(i==14)new AlertDialog.Builder(this).setMessage(tr("Rebuild damaged tow truck for 80 credits? All its fragments will be replaced by the original vehicle.")).setPositiveButton(tr("OK"),(x,y)->editCommand("convoy_remote_overhaul","")).setNegativeButton(tr("Cancel"),null).show();
            else if(i==15)new AlertDialog.Builder(this).setTitle(tr(names[i])).setItems(tr(new String[]{"Custom vehicle","Tow truck","Support vehicle"}),(x,j)->editCommand("convoy_workshop_quote",Integer.toString(j+1))).show();
            else if(i==16)new AlertDialog.Builder(this).setTitle(tr(names[i])).setItems(tr(new String[]{"Custom vehicle","Tow truck","Support vehicle"}),(x,j)->editCommand("convoy_recover_vehicle",Integer.toString(j+1))).show();
            else if(i==17)new AlertDialog.Builder(this).setTitle(tr(names[i])).setItems(tr(new String[]{"Custom vehicle","Tow truck","Support vehicle"}),(x,j)->editCommand("convoy_component_list",Integer.toString(j+1))).show();
            else if(i==18)convoyWaypointDialog();
            else editCommand(i==7?"convoy_status":"match_service","");
            }).setNegativeButton(tr("Back"),(x,y)->fleetMenu()).show();
        }).setNegativeButton(tr("Cancel"),null).show();
    }
    private void convoyWaypointDialog(){
        if(editing||paused||modePending)return;
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);
        Spinner vehicle=new Spinner(this);vehicle.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,tr(new String[]{"Custom vehicle","Tow truck","Support vehicle"})));form.addView(vehicle);
        EditText x=new EditText(this),z=new EditText(this);
        for(EditText field:new EditText[]{x,z}){
            field.setSingleLine(true);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);form.addView(field);
        }
        x.setHint("X (-28..28)");z.setHint("Z (-28..28)");
        new AlertDialog.Builder(this).setTitle(tr("Send vehicle to waypoint")).setView(form)
            .setPositiveButton(tr("OK"),(d,w)->{
                if(editing||paused||modePending)return;
                String payload;
                try{
                    int px=Integer.parseInt(x.getText().toString()),pz=Integer.parseInt(z.getText().toString());
                    if(px< -28||px>28||pz< -28||pz>28)throw new NumberFormatException();
                    payload="["+ (vehicle.getSelectedItemPosition()+1)+","+px+","+pz+"]";
                }catch(NumberFormatException e){payload="[]";}
                editCommand("convoy_waypoint",payload);
            }).setNegativeButton(tr("Cancel"),null).show();
    }
    private void equipmentMenu(){
        if(editing||modePending||paused)return;
        clearInput();editCommand("equipment_ui","");
    }
    private void closeEquipmentPanel(){
        if(equipmentPanel!=null){AlertDialog old=equipmentPanel;equipmentPanel=null;old.dismiss();}
    }
    private boolean equipmentContext(long generation){
        return generation==runUiGeneration&&!editing&&!paused&&!modePending&&!menuVisible()&&handle!=0&&!isDestroyed()&&!isFinishing();
    }
    private void equipmentDialog(String message){
        final EquipmentPanelModel data=EquipmentPanelModel.parse(message);
        final long generation=runUiGeneration;
        if(data==null||!equipmentContext(generation))return;
        closeEquipmentPanel();clearInput();
        LinearLayout shell=new LinearLayout(this);shell.setOrientation(LinearLayout.VERTICAL);shell.setPadding(dp(8),dp(6),dp(8),dp(6));
        shell.setBackgroundColor(CvPalette.BACKGROUND);
        LinearLayout header=new LinearLayout(this);header.setGravity(Gravity.CENTER_VERTICAL);
        TextView title=new TextView(this);title.setTextColor(CvPalette.TEXT);title.setTextSize(20);title.setTypeface(null,Typeface.BOLD);
        header.addView(title,new LinearLayout.LayoutParams(0,-2,1));
        ScrollView scroll=new ScrollView(this);LinearLayout body=new LinearLayout(this);body.setOrientation(LinearLayout.VERTICAL);scroll.addView(body);
        final Runnable[] overview=new Runnable[1];
        Button back=menuButton("Back",()->overview[0].run(),false);header.addView(back);shell.addView(header);
        shell.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));
        java.util.function.Consumer<EquipmentPanelModel.Action> execute=action->{
            if(!equipmentContext(generation))return;
            closeEquipmentPanel();editCommand("equipment_ui_apply",data.payload(action));
        };
        java.util.function.Consumer<EquipmentPanelModel.Module> openModule=module->{
            if(!equipmentContext(generation))return;
            body.removeAllViews();title.setText(tr(module.kind.label)+" #"+module.id);back.setVisibility(View.VISIBLE);
            for(EquipmentPanelModel.Action action:module.actions())menuAction(body,action.label,()->execute.accept(action),false);
            scroll.scrollTo(0,0);
        };
        overview[0]=()->{
            body.removeAllViews();title.setText(tr("Vehicle equipment"));back.setVisibility(View.GONE);
            if(data.modules.isEmpty())menuNote(body,"No installed controllable modules");
            String[] categories={"Cargo equipment","Mechanisms","Armament","Vehicle systems"};
            EquipmentPanelModel.Group[] groups=EquipmentPanelModel.Group.values();
            for(int i=0;i<3;i++){
                java.util.List<EquipmentPanelModel.Module> list=data.group(groups[i]);
                if(list.isEmpty())continue;
                menuNote(body,tr(categories[i])+" · "+list.size());
                for(EquipmentPanelModel.Module module:list)menuAction(body,tr(module.kind.label)+" #"+module.id,()->openModule.accept(module),false);
            }
            java.util.List<EquipmentPanelModel.Action> auxiliary=data.auxiliary();
            if(!auxiliary.isEmpty()){
                menuNote(body,categories[3]);
                for(EquipmentPanelModel.Action action:auxiliary)menuAction(body,action.label,()->execute.accept(action),false);
            }
            scroll.scrollTo(0,0);
        };
        AlertDialog dialog=new AlertDialog.Builder(this).setView(shell).setNegativeButton(tr("Close"),null).create();
        equipmentPanel=dialog;
        dialog.setOnDismissListener(d->{if(equipmentPanel==dialog)equipmentPanel=null;});
        overview[0].run();dialog.show();
        if(dialog.getWindow()!=null){
            int width=hud.getWidth()-hud.getPaddingLeft()-hud.getPaddingRight(),height=hud.getHeight()-hud.getPaddingTop()-hud.getPaddingBottom();
            dialog.getWindow().setLayout(width>=dp(720)?dp(420):-1,Math.max(dp(180),height));
        }
    }
    private void wheelDetails(String raw){
        java.text.DecimalFormat number=new java.text.DecimalFormat("0.##");
        StringBuilder out=new StringBuilder();
        String[] surfaces={"Asphalt","Grass","Gravel","Mud","Ice"};
        try{
            for(String line:raw.split("\n")){
                String[] p=line.split("\t",-1);if(p.length!=11&&p.length!=15)return;
                int surface=Integer.parseInt(p[10]);if(surface<0||surface>=surfaces.length)return;
                boolean contact=p[2].equals("1");if(!contact&&!p[2].equals("0"))return;
                double[] values=new double[7];
                for(int i=0;i<values.length;i++){values[i]=Double.parseDouble(p[i+3]);if(!Double.isFinite(values[i]))return;}
                long support=0;boolean sideContact=false;double sideDepth=0,sideLoad=0;
                if(p.length==15){
                    support=Long.parseLong(p[11]);if(support<0||support>0xffffffffL||(!contact&&support!=0))return;
                    sideContact=p[12].equals("1");if(!sideContact&&!p[12].equals("0"))return;
                    sideDepth=Double.parseDouble(p[13]);sideLoad=Double.parseDouble(p[14]);
                    if(!Double.isFinite(sideDepth)||!Double.isFinite(sideLoad)||sideDepth<0||sideLoad<0||
                            (!sideContact&&(sideDepth!=0||sideLoad!=0)))return;
                }
                out.append(tr("Wheel")).append(" #").append(p[0]).append(" · ").append(tr("Physical group")).append(" #").append(p[1]).append("\n");
                out.append(contact?tr(surfaces[surface]):tr("Airborne")).append(" · ").append(number.format(values[0])).append(" ").append(tr("rpm")).append("\n");
                out.append(tr("Requested drive")).append(": ").append(number.format(values[4])).append(" N\n");
                if(contact){
                    out.append(tr("Slip speed")).append(": ").append(number.format(values[1])).append(" m/s · ").append(number.format(values[2]*100)).append("%\n");
                    out.append(tr("Wheel load")).append(": ").append(number.format(values[3])).append(" N\n");
                    out.append(tr("Longitudinal contact force")).append(": ").append(number.format(values[5])).append(" N · ").append(tr("Grip utilization")).append(": ").append(number.format(values[6]*100)).append("%\n");
                }
                if(support!=0)out.append(tr("Dynamic support")).append(" #").append(support).append("\n");
                if(sideContact)out.append(tr("Side contact depth")).append(": ").append(number.format(sideDepth)).append(" m · ")
                        .append(tr("Side contact load")).append(": ").append(number.format(sideLoad)).append(" N\n");
                out.append("\n");
            }
        }catch(NumberFormatException e){return;}
        new AlertDialog.Builder(this).setTitle(tr("Individual wheels")).setMessage(out.toString()).setPositiveButton(tr("OK"),null).show();
    }
    private void wheelDiagnostics(String raw){
        StringBuilder out=new StringBuilder();java.text.DecimalFormat number=new java.text.DecimalFormat("0.##");
        try{
            for(String line:raw.split("\n")){
                String[] p=line.split("\t",-1);if(p.length!=10)return;
                out.append(tr("Physical group")).append(" #").append(p[0]).append(" · Z=").append(number.format(Double.parseDouble(p[1]))).append("\n");
                out.append(tr("Axle load")).append(": ").append(number.format(Double.parseDouble(p[2]))).append(" N\n");
                out.append(tr("Left / right / center")).append(": ").append(number.format(Double.parseDouble(p[3]))).append(" / ").append(number.format(Double.parseDouble(p[4]))).append(" / ").append(number.format(Double.parseDouble(p[5]))).append(" N\n");
                out.append(tr("Grounded wheels")).append(": ").append(p[6]).append("/").append(p[7]).append("\n");
                out.append(tr("At suspension limit")).append(": ").append(p[8]).append(" · ").append(tr("Grip limited")).append(": ").append(p[9]).append("\n\n");
            }
        }catch(NumberFormatException e){return;}
        new AlertDialog.Builder(this).setTitle(tr("Wheel diagnostics")).setMessage(out.toString()).setPositiveButton(tr("OK"),null).show();
    }
    private void switchMode(){
        if(modePending||handle==0||paused)return;
        if(!editing){menuGarage(()->{});return;}
        clearInput();modePending=true;
        editCommand(mapEditing?"map_exit":"play","");
    }
    private void cameraControls(){
        if(paused||modePending)return;
        clearInput();
        new AlertDialog.Builder(this).setTitle(tr("Camera"))
            .setMessage(tr("Drag to orbit and pinch to zoom. Buttons are available as an alternative."))
            .setPositiveButton(tr("Zoom in"),(d,w)->{synchronized(cameraLock){zoom*=0.85f;}})
            .setNeutralButton(tr("Zoom out"),(d,w)->{synchronized(cameraLock){zoom*=1.18f;}})
            .setNegativeButton(tr("Close"),null).show();
    }
    private Button compactHudButton(String key,Runnable action,boolean primary){
        HudIconButton b=new HudIconButton(this);labelButton(b,key);
        b.setTextSize(13);b.setMinWidth(0);b.setMinimumWidth(dp(HudGlyph.TARGET_DP));b.setMinHeight(0);b.setMinimumHeight(dp(HudGlyph.TARGET_DP));
        b.setPadding(dp(6),dp(4),dp(6),dp(4));
        CvUiStyle.button(b,dp(9),dp(1),230,primary,false);
        b.setOnClickListener(v->{if(!layoutEditing&&!paused&&!modePending)action.run();});return b;
    }
    private LinearLayout.LayoutParams compactHudParams(String key){
        LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(HudGlyph.forKey(key)==null?-2:dp(HudGlyph.TARGET_DP),-2);
        // Icon-only buttons have a guaranteed exact touch height. Text
        // fallbacks can grow with font scale and translation.
        if(HudGlyph.forKey(key)!=null)lp.height=dp(HudGlyph.TARGET_DP);
        lp.setMargins(dp(HudGlyph.GAP_DP),dp(HudGlyph.GAP_DP),dp(HudGlyph.GAP_DP),dp(HudGlyph.GAP_DP));return lp;
    }
    private HorizontalScrollView compactHudScroll(LinearLayout row){
        HorizontalScrollView scroll=new HorizontalScrollView(this);
        scroll.setHorizontalScrollBarEnabled(false);scroll.setFillViewport(false);
        scroll.addView(row,new HorizontalScrollView.LayoutParams(-2,-2));return scroll;
    }
    private Button hudAction(String key,Runnable action){return compactHudButton(key,action,false);}
    private void connectionProfile(SelectionInspector existing){
        if(!inspectorContext())return;
        final boolean edit=existing!=null;
        final boolean flexEdit=edit&&existing.has(SelectionInspector.FLEX_PROFILE);
        if(edit&&!flexEdit&&!existing.has(SelectionInspector.BEAM_PROFILE))return;
        String[] names={"Beam","Spring","Rope","Damper"},commands={"beam","spring","rope","damper"};
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(12),dp(8),dp(12),dp(8));
        Spinner type=new Spinner(this);type.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,tr(names)));
        type.setSelection(flexEdit?SelectionInspector.flexKind(existing.name)+1:0);type.setEnabled(!edit);
        type.setContentDescription(tr("Connection type"));form.addView(type);
        LinearLayout beam=new LinearLayout(this);beam.setOrientation(LinearLayout.VERTICAL);
        String[] materials={"Steel","Aluminium","Composite"},sections={"Light","Standard","Heavy"};
        Spinner mat=new Spinner(this),sec=new Spinner(this);
        mat.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,tr(materials)));
        sec.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,tr(sections)));
        if(edit&&!flexEdit){mat.setSelection(Integer.parseInt(existing.properties.get("Material")));sec.setSelection(Integer.parseInt(existing.properties.get("Section")));}else sec.setSelection(1);
        TextView ml=new TextView(this);ml.setText(tr("Material"));beam.addView(ml);beam.addView(mat);
        TextView sl=new TextView(this);sl.setText(tr("Section"));beam.addView(sl);beam.addView(sec);form.addView(beam);
        LinearLayout flex=new LinearLayout(this);flex.setOrientation(LinearLayout.VERTICAL);
        String[] labels={"Free length (m)","Stiffness (N/m)","Damping (N s/m)","Maximum force (N)","Break force (N)"};
        EditText[] fields=new EditText[5];
        for(int i=0;i<fields.length;i++){
            TextView label=new TextView(this);label.setText(tr(labels[i]));flex.addView(label);
            fields[i]=new EditText(this);fields[i].setSingleLine(true);fields[i].setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL);
            fields[i].setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(32)});flex.addView(fields[i]);
        }
        form.addView(flex);
        TextView note=new TextView(this);note.setTextColor(CvPalette.MUTED);note.setText(tr(edit?"Connection endpoints are preserved.":"Choose two nodes after applying the profile."));form.addView(note);
        int[] previous={-1};
        Runnable refresh=()->{
            int mode=type.getSelectedItemPosition();
            beam.setVisibility(mode==0?View.VISIBLE:View.GONE);flex.setVisibility(mode==0?View.GONE:View.VISIBLE);
            if(mode>0&&previous[0]!=mode){
                double[] values=flexEdit?existing.flexValues():new double[]{1,mode==1?800:0,mode==2?0:80,4000,8000};
                for(int i=0;i<5;i++){fields[i].setText(java.math.BigDecimal.valueOf(values[i]).stripTrailingZeros().toPlainString());fields[i].setError(null);}
                fields[1].setEnabled(mode==1);fields[2].setEnabled(mode!=2);
            }
            previous[0]=mode;
        };
        type.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){
            public void onItemSelected(android.widget.AdapterView<?> parent,View view,int position,long id){refresh.run();}
            public void onNothingSelected(android.widget.AdapterView<?> parent){}
        });
        refresh.run();ScrollView scroll=new ScrollView(this);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr(edit?"Connection profile":"New connection")).setView(scroll).setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!inspectorContext()){dialog.dismiss();return;}
            int mode=type.getSelectedItemPosition();String command,payload;
            if(mode==0){
                command=edit?"beam_profile_checked":"beam";
                payload="["+(edit?existing.id+",":"")+mat.getSelectedItemPosition()+","+sec.getSelectedItemPosition()+"]";
            }else{
                double[] values=new double[5];
                for(int i=0;i<5;i++)try{values[i]=Double.parseDouble(fields[i].getText().toString().trim().replace(',','.'));}
                catch(NumberFormatException ex){fields[i].setError(tr("Invalid number"));return;}
                if(!SelectionInspector.validFlex(mode-1,values)){note.setText(tr("Invalid link limits or parameters"));return;}
                command=edit?"flex_profile_checked":commands[mode];
                payload=edit?existing.flexPayload(values):"["+SelectionInspector.numbers(values)+"]";
            }
            dialog.dismiss();editCommand(command,payload);
        });
    }
    private void pasteJson(String command){
        ClipboardManager cm=(ClipboardManager)getSystemService(CLIPBOARD_SERVICE);
        ClipData data=cm.getPrimaryClip();
        if(data==null||data.getItemCount()==0){editorMessage("Clipboard is empty");return;}
        CharSequence value=data.getItemAt(0).getText();
        if(value==null||value.length()>256*1024){editorMessage("Missing or oversized JSON");return;}
        editCommand(command,value.toString());
    }
    private void mapLinksDialog(String raw,int selectedIndex){
        SelectionInspector.MapLinks model=SelectionInspector.MapLinks.parse(raw);
        if(model==null){editorMessage("Invalid map links");return;}
        clearInput();
        if(selectedIndex!=0){
            if(selectedIndex<=model.items.size())mapLinkSettings(model,model.items.get(selectedIndex-1));
            else editorMessage("Invalid map links");
            return;
        }
        String[] rows=new String[model.items.size()+1];rows[0]=tr("New map link");
        for(int i=0;i<model.items.size();i++){
            SelectionInspector.MapLinks.Item item=model.items.get(i);
            rows[i+1]="#"+item.index+" · "+tr(SelectionInspector.MapLinks.KINDS[item.kind])+" · #"+item.a+" ↔ "+(item.b==0?tr("World anchor"):"#"+item.b);
        }
        new AlertDialog.Builder(this).setTitle(tr("Map link inspector")).setItems(rows,(d,i)->{
            if(!editing||!mapEditing||modePending||paused)return;
            if(i==0&&model.bodies.isEmpty()){editorMessage("Add a dynamic map object first");return;}
            mapLinkSettings(model,i==0?null:model.items.get(i-1));
        }).setNegativeButton(tr("Close"),null).setNeutralButton(tr("Refresh"),(d,w)->editCommand("map_links_ui","")).show();
    }
    private void mapLinkSettings(SelectionInspector.MapLinks model,SelectionInspector.MapLinks.Item item){
        if(!editing||!mapEditing||modePending||paused||model.bodies.isEmpty())return;
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        TextView help=new TextView(this);help.setText(tr("Anchors are world coordinates. Only dynamic bodies and a fixed world anchor are supported."));form.addView(help);
        String[] aNames=new String[model.bodies.size()],bNames=new String[model.bodies.size()+1];bNames[0]=tr("World anchor");
        int aIndex=0,bIndex=model.bodies.size()>1?2:0;
        for(int i=0;i<model.bodies.size();i++){
            int id=model.bodies.get(i).id;aNames[i]="#"+id;bNames[i+1]="#"+id;
            if(item!=null&&item.a==id)aIndex=i;if(item!=null&&item.b==id)bIndex=i+1;
        }
        if(item!=null&&item.b==0)bIndex=0;
        TextView aLabel=new TextView(this);aLabel.setText(tr("Body A"));form.addView(aLabel);
        Spinner a=new Spinner(this);a.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,aNames));a.setSelection(aIndex);form.addView(a);
        TextView bLabel=new TextView(this);bLabel.setText(tr("Body B"));form.addView(bLabel);
        Spinner b=new Spinner(this);b.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,bNames));b.setSelection(bIndex);form.addView(b);
        Spinner kind=new Spinner(this);kind.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,tr(SelectionInspector.MapLinks.KINDS)));kind.setSelection(item==null?1:item.kind);form.addView(kind);
        String[] labels={"Anchor A X (m)","Anchor A Y (m)","Anchor A Z (m)","Anchor B X (m)","Anchor B Y (m)","Anchor B Z (m)",
            "Rest length (m)","Stiffness","Damping","Maximum force","Break force"};
        double[] initial=new double[11];
        if(item!=null){System.arraycopy(item.anchors,0,initial,0,6);System.arraycopy(item.profile,0,initial,6,5);}
        else{
            double[] p=model.bodies.get(aIndex).center,q=bIndex==0?new double[]{Math.max(-1000,Math.min(1000,p[0]+1)),p[1],p[2]}:model.bodies.get(bIndex-1).center;
            System.arraycopy(p,0,initial,0,3);System.arraycopy(q,0,initial,3,3);
            initial[6]=Math.max(0.05,Math.min(100,Math.hypot(Math.hypot(p[0]-q[0],p[1]-q[1]),p[2]-q[2])));initial[9]=4000;initial[10]=8000;
        }
        EditText[] fields=new EditText[11];
        Button centers=menuButton("Use body centers",()->{
            double[] p=model.bodies.get(a.getSelectedItemPosition()).center;
            for(int j=0;j<3;j++)fields[j].setText(java.math.BigDecimal.valueOf(p[j]).stripTrailingZeros().toPlainString());
            int at=b.getSelectedItemPosition();
            if(at>0){double[] q=model.bodies.get(at-1).center;for(int j=0;j<3;j++)fields[j+3].setText(java.math.BigDecimal.valueOf(q[j]).stripTrailingZeros().toPlainString());}
        },false);form.addView(centers);
        for(int i=0;i<fields.length;i++){
            TextView label=new TextView(this);label.setText(tr(labels[i]));form.addView(label);
            EditText field=new EditText(this);field.setSingleLine(true);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL|(i<6?android.text.InputType.TYPE_NUMBER_FLAG_SIGNED:0));
            field.setText(java.math.BigDecimal.valueOf(initial[i]).stripTrailingZeros().toPlainString());form.addView(field);fields[i]=field;
        }
        kind.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){
            public void onItemSelected(android.widget.AdapterView<?> parent,View view,int i,long id){fields[7].setEnabled(i==0);fields[8].setEnabled(i!=1);}
            public void onNothingSelected(android.widget.AdapterView<?> parent){}
        });
        TextView note=new TextView(this);form.addView(note);ScrollView scroll=new ScrollView(this);scroll.addView(form);
        AlertDialog.Builder builder=new AlertDialog.Builder(this).setTitle(tr(item==null?"New map link":"Map link inspector")).setView(scroll).setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null);
        if(item!=null)builder.setNeutralButton(tr("Delete"),null);
        AlertDialog dialog=builder.create();dialog.show();
        if(item!=null)dialog.getButton(AlertDialog.BUTTON_NEUTRAL).setOnClickListener(v->{
            new AlertDialog.Builder(this).setTitle(tr("Delete map link?")).setPositiveButton(tr("Delete"),(d,w)->{
                dialog.dismiss();if(editing&&mapEditing&&!modePending&&!paused)editCommand("map_link_delete",model.deletion(item));
            }).setNegativeButton(tr("Cancel"),null).show();
        });
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!editing||!mapEditing||modePending||paused){dialog.dismiss();return;}
            try{
                int type=kind.getSelectedItemPosition(),target=b.getSelectedItemPosition();
                double[] p=new double[6],f=new double[5];
                for(int i=0;i<6;i++)p[i]=Double.parseDouble(fields[i].getText().toString().trim());
                for(int i=0;i<5;i++)f[i]=i==1&&type!=0||i==2&&type==1?0:Double.parseDouble(fields[i+6].getText().toString().trim());
                String payload=model.payload(item==null?0:item.index,model.bodies.get(a.getSelectedItemPosition()).id,target==0?0:model.bodies.get(target-1).id,type,p,f);
                dialog.dismiss();editCommand("map_link_checked",payload);
            }catch(IllegalArgumentException ex){note.setText(tr("Invalid map links"));}
        });
    }
    private void mapOperationDialog(String raw){
        EditorUiState.MapOperation m=EditorUiState.MapOperation.parse(raw);
        if(m==null){editorMessage("Invalid map operation");return;}
        clearInput();
        String kind=tr(new String[]{"Object","Bridge","Checkpoint"}[m.kind])+" #"+m.id;
        String dependencies=tr("Dependent links")+": "+m.links+" · "+tr("Dependent checkpoints")+": "+m.goals+" · "+tr("Targets")+": "+m.targets;
        if(m.operation.equals("erase")){
            new AlertDialog.Builder(this).setTitle(tr("Delete selection")).setMessage(kind+"\n"+dependencies+"\n"+tr("Delete this element and its dependent references? Undo is available."))
                .setPositiveButton(tr("Delete"),(d,w)->{if(editing&&mapEditing&&!modePending&&!paused)editCommand("map_operation_checked",m.payload(0,0,0));})
                .setNegativeButton(tr("Cancel"),null).show();return;
        }
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        TextView help=new TextView(this);help.setText(kind+"\n"+dependencies+"\n"+tr("Copy preserves element properties. External links and dependent checkpoints are not copied. Checkpoint copies keep their cargo binding."));form.addView(help);
        EditText[] fields=new EditText[3];
        for(int i=0;i<3;i++){
            TextView label=new TextView(this);label.setText(tr(new String[]{"Offset X (m)","Offset Y (m)","Offset Z (m)"}[i]));form.addView(label);
            EditText field=new EditText(this);field.setSingleLine(true);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
            field.setText(i==0?"5":"0");form.addView(field);fields[i]=field;
        }
        TextView note=new TextView(this);form.addView(note);
        ScrollView scroll=new ScrollView(this);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Duplicate map element")).setView(scroll).setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!editing||!mapEditing||modePending||paused){dialog.dismiss();return;}
            try{
                double[] offset=new double[3];for(int i=0;i<3;i++)offset[i]=Double.parseDouble(fields[i].getText().toString().trim());
                String payload=m.payload(offset[0],offset[1],offset[2]);dialog.dismiss();editCommand("map_operation_checked",payload);
            }catch(IllegalArgumentException ex){note.setText(tr("Invalid map operation"));}
        });
    }
    private void mapSelectedProperties(String raw){
        EditorUiState.MapSelection s=EditorUiState.MapSelection.parse(raw);
        if(s==null){editorMessage("Invalid map selection");return;}
        if(s.kind.equals("object"))mapObjectsDialog(s.snapshot,s.id);
        else if(s.kind.equals("bridge"))mapBridgesDialog(s.snapshot,s.id);
        else mapGoalsDialog(s.snapshot.substring("MAP GOALS\n".length()),s.id);
    }
    private void mapGoalsDialog(String raw,int selectedId){
        String[] rows=raw.split("\\n",-1),header=rows[0].split("\\t",-1);
        if(header.length!=2)return;
        try{
            int count=Integer.parseInt(header[1]);if(count<0||count>64||rows.length!=count+2)return;
            String[] names=new String[count];String[][] values=new String[count][];
            for(int i=0;i<count;i++){
                values[i]=rows[i+1].split("\\t",-1);if(values[i].length!=9)return;
                String[] g=values[i];
                names[i]=(i+1)+" — "+("0".equals(g[0])?tr("Vehicle"):tr("Cargo / object")+" #"+g[0])+" ("+briefNumber(g[1])+", "+briefNumber(g[3])+")";
            }
            String[] cargo=rows[count+1].split("\\t",-1);
            if(cargo.length<1||cargo.length>129)return;
            if(selectedId!=0){
                if(selectedId<=count)goalSettings(header[0],count,selectedId-1,values[selectedId-1],cargo);
                else editorMessage("Invalid map selection");
                return;
            }
            AlertDialog.Builder list=new AlertDialog.Builder(this).setTitle(tr("Edit checkpoints")).setNegativeButton(tr("Close"),null);
            if(count==0)list.setMessage(tr("Add a checkpoint using the map tool first"));
            else list.setItems(names,(d,i)->goalSettings(header[0],count,i,values[i],cargo));
            list.show();
        }catch(NumberFormatException ignored){}
    }
    private void goalSettings(String revision,int count,int index,String[] g,String[] cargo){
        if(!editing||!mapEditing||modePending||paused)return;
        java.util.ArrayList<String> ids=new java.util.ArrayList<>(java.util.Arrays.asList(cargo));
        if(!ids.contains(g[0]))ids.add(g[0]); // preserve existing imported object/bridge goals
        String[] choices=new String[ids.size()];
        for(int i=0;i<choices.length;i++)choices[i]="0".equals(ids.get(i))?tr("Vehicle"):tr("Cargo / object")+" #"+ids.get(i);
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);
        TextView bodyLabel=new TextView(this);bodyLabel.setText(tr("Goal object"));form.addView(bodyLabel);
        Spinner body=new Spinner(this);body.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,choices));body.setSelection(ids.indexOf(g[0]));form.addView(body);
        TextView condLabel=new TextView(this);condLabel.setText(tr("Attachment condition"));form.addView(condLabel);
        Spinner condition=new Spinner(this);condition.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,tr(new String[]{"Any attachment state","Must be attached","Must be released"})));
        condition.setSelection(Math.max(0,Math.min(2,Integer.parseInt(g[8]))));form.addView(condition);
        String[] positions=new String[count];for(int i=0;i<count;i++)positions[i]=Integer.toString(i+1);
        TextView orderLabel=new TextView(this);orderLabel.setText(tr("Checkpoint order"));form.addView(orderLabel);
        Spinner order=new Spinner(this);order.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,positions));order.setSelection(index);form.addView(order);
        String[] labels={"X (m)","Y (m)","Z (m)","Goal radius","Vertical tolerance","Maximum goal speed","Hold duration"};
        EditText[] fields=new EditText[labels.length];
        for(int i=0;i<labels.length;i++){
            TextView label=new TextView(this);label.setText(tr(labels[i]));form.addView(label);
            EditText field=new EditText(this);field.setSingleLine(true);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
            field.setText(g[i+1]);form.addView(field);fields[i]=field;
        }
        ScrollView scroll=new ScrollView(this);scroll.addView(form);
        TextView note=new TextView(this);form.addView(note);
        double[] minimum={-1000,-100,-1000,0.1,0.1,0,0},maximum={1000,100,1000,100,100,100,60};
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Checkpoint settings")).setView(scroll)
            .setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!editing||!mapEditing||modePending||paused){dialog.dismiss();return;}
            try{
                long selectedId=Long.parseLong(ids.get(body.getSelectedItemPosition()));
                int cond=condition.getSelectedItemPosition();
                if(selectedId==0&&cond!=0)throw new NumberFormatException();
                org.json.JSONArray args=new org.json.JSONArray().put(revision).put(index+1).put(order.getSelectedItemPosition()+1).put(selectedId);
                for(int i=0;i<fields.length;i++){
                    double n=Double.parseDouble(fields[i].getText().toString().trim());
                    if(!Double.isFinite(n)||n<minimum[i]||n>maximum[i])throw new NumberFormatException();
                    args.put(n);
                }
                args.put(cond);dialog.dismiss();editCommand("map_goal_set",args.toString());
            }catch(org.json.JSONException|NumberFormatException ex){note.setText(tr("Invalid goal settings"));}
        });
    }
    private void heightBrush(String raw){
        if(!editing||!mapEditing||modePending||paused)return;
        EditorUiState.HeightBrush data=EditorUiState.HeightBrush.parse(raw);if(data==null)return;
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);
        Spinner mode=new Spinner(this);mode.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,tr(new String[]{"Raise terrain","Lower terrain","Level terrain"})));mode.setSelection(data.mode);form.addView(mode);
        Spinner radius=new Spinner(this);radius.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,new String[]{"1 × 1","3 × 3","5 × 5","7 × 7"}));radius.setSelection(data.radius);form.addView(radius);
        TextView stepLabel=new TextView(this);stepLabel.setText(tr("Height step (m)")+ " (0.1 … 2)");form.addView(stepLabel);
        EditText step=new EditText(this);step.setSingleLine(true);step.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL);step.setText(Double.toString(data.step));form.addView(step);
        TextView levelLabel=new TextView(this);levelLabel.setText(tr("Level height (m)")+" (−20 … 20)");form.addView(levelLabel);
        EditText level=new EditText(this);level.setSingleLine(true);level.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);level.setText(Double.toString(data.level));form.addView(level);
        TextView note=new TextView(this);form.addView(note);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Height brush settings")).setView(form).setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!editing||!mapEditing||modePending||paused){dialog.dismiss();return;}
            try{
                String payload=EditorUiState.HeightBrush.payload(mode.getSelectedItemPosition(),radius.getSelectedItemPosition(),
                    Double.parseDouble(step.getText().toString().trim()),Double.parseDouble(level.getText().toString().trim()));
                dialog.dismiss();editCommand("map_height_config",payload);
            }catch(IllegalArgumentException ex){note.setText(tr("Invalid height brush"));}
        });
    }
    private void surfaceBrush(String raw){
        if(!editing||!mapEditing||modePending||paused)return;
        String[] parts=raw.split("\\t",-1);if(parts.length!=2)return;
        final int material,brush;try{material=Integer.parseInt(parts[0]);brush=Integer.parseInt(parts[1]);}catch(NumberFormatException ex){return;}
        if(material<0||material>5||brush<0||brush>3)return;
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);
        Spinner surface=new Spinner(this);surface.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,tr(new String[]{"Asphalt","Grass","Gravel","Mud","Ice","Sand"})));surface.setSelection(material);form.addView(surface);
        Spinner radius=new Spinner(this);radius.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,new String[]{"1 × 1","3 × 3","5 × 5","7 × 7"}));radius.setSelection(brush);form.addView(radius);
        new AlertDialog.Builder(this).setTitle(tr("Surface brush")).setView(form).setPositiveButton(tr("Apply"),(d,w)->{
            if(editing&&mapEditing&&!modePending&&!paused)editCommand("map_paint_config",new org.json.JSONArray().put(surface.getSelectedItemPosition()).put(radius.getSelectedItemPosition()).toString());
        }).setNegativeButton(tr("Cancel"),null).show();
    }
    private void mapRulesDialog(String row){
        if(!editing||!mapEditing||modePending||paused)return;
        String[] snapshot=row.split("\\t",-1);if(snapshot.length!=8||!snapshot[0].matches("[0-9]{1,20}"))return;
        final int goals;try{goals=Integer.parseInt(snapshot[1]);}catch(NumberFormatException ex){return;}
        if(goals<0||goals>64)return;
        String[] labels={"Time limit (seconds; 0 unlimited)","Max blocks + beams (0 unlimited)","Max mass (kg; 0 unlimited)",
            "Minimum block integrity (0 to 1)","Gold time (0 disabled)","Silver time (0 disabled)"};
        String[] bounds={"0 … 3600","0 … 1024","0 … 100000","0 … 1","0 … 3600","0 … 3600"};
        double[] maximum={3600,1024,100000,1,3600,3600};
        ScrollView scroll=new ScrollView(this);LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);scroll.addView(form);
        EditText[] fields=new EditText[6];
        for(int i=0;i<6;i++){
            TextView label=new TextView(this);label.setText(tr(labels[i])+"  ("+bounds[i]+")");form.addView(label);
            EditText field=new EditText(this);field.setSingleLine(true);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|(i==1?0:android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL));
            field.setText(snapshot[i+2]);form.addView(field);fields[i]=field;
        }
        TextView note=new TextView(this);form.addView(note);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Contract rules")).setView(scroll)
            .setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!editing||!mapEditing||modePending||paused){dialog.dismiss();return;}
            try{
                double[] next=new double[6];boolean enabled=false;
                for(int i=0;i<next.length;i++){
                    next[i]=Double.parseDouble(fields[i].getText().toString().trim());
                    if(!Double.isFinite(next[i])||next[i]<0||next[i]>maximum[i])throw new NumberFormatException();
                    if(i>0&&next[i]!=0)enabled=true;
                }
                if(next[1]!=Math.floor(next[1])||(next[4]==0)!=(next[5]==0)||next[4]>next[5]||
                    next[0]>0&&next[5]>next[0]||goals==0&&enabled)throw new NumberFormatException();
                org.json.JSONArray a=new org.json.JSONArray().put(snapshot[0]);
                for(double n:next)a.put(n);
                dialog.dismiss();editCommand("map_rules_checked",a.toString());
            }catch(org.json.JSONException|NumberFormatException e){note.setText(tr("Invalid rules (objectives required, check bounds and medal times)"));}
        });
    }
    private void mapLibrary(){showLibrary(true);}
    private static String invitationKey(){
        byte[] bytes=new byte[32];new java.security.SecureRandom().nextBytes(bytes);
        StringBuilder text=new StringBuilder(64);
        for(byte b:bytes){int n=b&255;text.append("0123456789abcdef".charAt(n>>>4)).append("0123456789abcdef".charAt(n&15));}
        return text.toString();
    }
    private void copySensitive(String label,String value){
        ClipData clip=ClipData.newPlainText(label,value);
        if(Build.VERSION.SDK_INT>=24){
            android.os.PersistableBundle extras=new android.os.PersistableBundle();
            extras.putBoolean("android.content.extra.IS_SENSITIVE",true);
            clip.getDescription().setExtras(extras);
        }
        getSystemService(ClipboardManager.class).setPrimaryClip(clip);
    }
    private void secureDialog(AlertDialog dialog){
        dialog.show();
        if(dialog.getWindow()!=null)dialog.getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
    }
    private void joinInvitationDialog(){joinInvitationDialog(false);}
    private void joinInvitationDialog(boolean sharedOnly){joinInvitationDialog(sharedOnly,null);}
    private void joinInvitationDialog(boolean sharedOnly,LanInvitation received){
        if(modePending||paused||isDestroyed()||isFinishing())return;
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);
        TextView note=new TextView(this);note.setText(tr("Paste an invitation from a trusted host. Nothing connects until you confirm."));form.addView(note);
        EditText token=new EditText(this);token.setSingleLine(true);token.setSaveEnabled(false);
        token.setInputType(android.text.InputType.TYPE_CLASS_TEXT|android.text.InputType.TYPE_TEXT_VARIATION_PASSWORD);
        token.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(LanInvitation.MAX_LENGTH)});
        token.setHint(sharedOnly?"CVEDIT1|…":"CVLAN1 / CVEDIT1");form.addView(token);
        if(received!=null&&(!sharedOnly||received.sharedEditor))token.setText(received.encode());
        Button paste=new Button(this);paste.setText(tr("Paste invitation"));form.addView(paste);
        paste.setOnClickListener(v->{
            ClipData clip=getSystemService(ClipboardManager.class).getPrimaryClip();
            CharSequence raw=clip==null||clip.getItemCount()!=1?null:clip.getItemAt(0).getText();
            if(raw==null||raw.length()>LanInvitation.MAX_LENGTH||(sharedOnly?LanInvitation.parseShared(raw.toString()):LanInvitation.parseAny(raw.toString()))==null){
                token.setError(tr("Invalid or unsupported invitation"));return;
            }
            token.setText(raw);
        });
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Join from invitation")).setView(form)
            .setPositiveButton(tr("Review invitation"),null).setNegativeButton(tr("Cancel"),null).create();
        secureDialog(dialog);
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            LanInvitation invite=sharedOnly?LanInvitation.parseShared(token.getText().toString()):LanInvitation.parseAny(token.getText().toString());
            if(invite==null){token.setError(tr("Invalid or unsupported invitation"));return;}
            token.setText("");dialog.dismiss();
            String summary=tr(invite.sharedEditor?"Shared vehicle editor":"LAN driving session")+"\n"+invite.endpoint()+"\n"+tr(invite.protectedRoom()?"Private room (invitation key)":"Open room (not authenticated)")+
                "\n"+tr("Trusted local network only. Do not expose the port to the Internet.");
            AlertDialog confirm=new AlertDialog.Builder(this).setTitle(tr("Confirm LAN connection")).setMessage(summary)
                .setPositiveButton(tr("Join"),(d,w)->{
                    if(modePending||paused)return;
                    menuGarage(()->editCommand(invite.sharedEditor?"shared_join":"lan_join",new org.json.JSONArray().put(invite.address).put(invite.port).put(invite.code).toString()));
                }).setNegativeButton(tr("Cancel"),null).create();
            secureDialog(confirm);
        });
    }
    private void showLanInvitation(String message){
        String[] fields=message.split("\n",-1);
        if(fields.length!=3)return;
        final int actualPort;
        try{actualPort=Integer.parseInt(fields[1]);}catch(NumberFormatException e){return;}
        offerLanInvitation(actualPort,fields[2],true);
    }
    private int sharedInvitationGeneration;
    private void showSharedInvitation(String message){
        String[] fields=message.split("\n",-1);
        if(fields.length!=4)return;
        try{offerInvitation(Integer.parseInt(fields[1]),fields[2],true,true,message);}
        catch(NumberFormatException ignored){}
    }
    private void offerLanInvitation(int actualPort,String key,boolean active){offerInvitation(actualPort,key,active,false,null);}
    private boolean invitationUiAllowed(boolean active,boolean shared,int generation){
        return !paused&&!isFinishing()&&!isDestroyed()&&(!shared||generation==sharedInvitationGeneration)&&
            (shared?editing&&!mapEditing&&!modePending:editing!=active);
    }
    private void copySharedInvitation(LanInvitation invite,String proof,int generation){
        if(handle==0||!invitationUiAllowed(true,true,generation))return;
        final long h=handle;
        view.queueEvent(()->{
            String current=editorCommand(h,"shared_invitation","");
            runOnUiThread(()->{
                if(handle!=h||!invitationUiAllowed(true,true,generation))return;
                if(!proof.equals(current)){editorMessage("Shared invitation expired");return;}
                copySensitive("Crafty Vehicles editor invitation",invite.encode());
                Toast.makeText(this,tr("Invitation copied"),Toast.LENGTH_SHORT).show();
            });
        });
    }
    private AlertDialog invitationQrDialog;
    private void closeInvitationQr(){
        if(invitationQrDialog!=null){AlertDialog old=invitationQrDialog;invitationQrDialog=null;old.dismiss();}
    }
    private void showInvitationQr(LanInvitation invite,boolean active,boolean shared,String proof,int generation,long run){
        withCurrentInvitation(invite,active,shared,proof,generation,run,()->displayInvitationQr(invite));
    }
    private void withCurrentInvitation(LanInvitation invite,boolean active,boolean shared,String proof,int generation,long run,Runnable action){
        if(run!=runUiGeneration||!invitationUiAllowed(active,shared,generation))return;
        if(!active){action.run();return;}
        final long h=handle;if(h==0)return;
        final String expected=shared?proof:"LAN INVITATION\n"+invite.port+"\n"+invite.code;
        view.queueEvent(()->{
            String current=editorCommand(h,shared?"shared_invitation":"lan_invitation","");
            runOnUiThread(()->{
                if(h!=handle||run!=runUiGeneration||!invitationUiAllowed(active,shared,generation))return;
                if(expected==null||!expected.equals(current)){editorMessage("Invitation expired");return;}
                action.run();
            });
        });
    }
    private void displayInvitationQr(LanInvitation invite){
        closeInvitationQr();
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);
        menuNote(form,invite.endpoint());
        menuNote(form,"Scan with another device, copy the text, then review the invitation in Crafty Vehicles.");
        if(invite.protectedRoom())menuNote(form,"Invitation includes the private room key. Share only with intended players.");
        form.addView(new com.dpsmpx.craftyvehicles.ui.InvitationQrView(this,invite,tr("Invitation QR code")));
        ScrollView scroll=new ScrollView(this);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Invitation QR code")).setView(scroll).setPositiveButton(tr("Close"),null).create();
        if(dialog.getWindow()!=null)dialog.getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        invitationQrDialog=dialog;
        dialog.setOnDismissListener(d->{if(invitationQrDialog==dialog)invitationQrDialog=null;});
        dialog.show();
    }
    private void offerInvitation(int actualPort,String key,boolean active,boolean shared,String proof){
        final int generation=sharedInvitationGeneration;
        final long run=runUiGeneration;
        if(!invitationUiAllowed(active,shared,generation))return;
        final String[] choices=LanInvitation.localAddresses();
        if(choices.length==0){editorMessage("No usable local IPv4 address");return;}
        AlertDialog pick=new AlertDialog.Builder(this).setTitle(tr("Choose address reachable by your player"))
            .setItems(choices,(d,i)->{
                if(!invitationUiAllowed(active,shared,generation))return;
                LanInvitation invite=shared?LanInvitation.createShared(choices[i],actualPort,key):LanInvitation.create(choices[i],actualPort,key);
                if(invite==null){editorMessage("Invalid or unsupported invitation");return;}
                String detail=invite.endpoint()+"\n"+tr(invite.protectedRoom()?"Invitation includes the private room key. Share only with intended players.":"Open room (not authenticated)")+
                    "\n"+tr("Trusted local network only. Do not expose the port to the Internet.");
                // The listen host intentionally stops when the Activity backgrounds.
                // Offer sharing BEFORE starting it, or use the foreground-service server.
                AlertDialog.Builder export=new AlertDialog.Builder(this).setTitle(tr(shared?"Share shared editor invitation":"Share LAN invitation"))
                    .setMessage(detail+"\n"+tr(active?"Copy only while hosting. Leaving the game disconnects the room.":"Start hosting after sending the invitation."))
                    .setPositiveButton(tr("Copy"),(x,w)->{if(!invitationUiAllowed(active,shared,generation))return;if(active&&shared){copySharedInvitation(invite,proof,generation);return;}copySensitive("Crafty Vehicles invitation",invite.encode());Toast.makeText(this,tr("Invitation copied"),Toast.LENGTH_SHORT).show();})
                    .setNegativeButton(tr("Cancel"),null);
                if(!active)export.setNeutralButton(tr("Share"),(x,w)->{
                    if(!invitationUiAllowed(active,shared,generation))return;
                    android.content.Intent send=new android.content.Intent(android.content.Intent.ACTION_SEND).setType("text/plain");
                    send.putExtra(android.content.Intent.EXTRA_TEXT,invite.encode());
                    try{startActivity(android.content.Intent.createChooser(send,tr(shared?"Share shared editor invitation":"Share LAN invitation")));}
                    catch(android.content.ActivityNotFoundException ex){editorMessage("No sharing app available");}
                });
                LinearLayout options=new LinearLayout(this);options.setOrientation(LinearLayout.VERTICAL);
                Button qr=new Button(this);qr.setText(tr("Show invitation QR code"));options.addView(qr);
                Button bluetooth=new Button(this);bluetooth.setText(tr("Send Bluetooth invitation"));options.addView(bluetooth);
                AlertDialog exportDialog=export.setView(options).create();
                bluetooth.setOnClickListener(v->{
                    exportDialog.dismiss();
                    withCurrentInvitation(invite,active,shared,proof,generation,run,()->openBluetoothInvitation(invite));
                });
                qr.setOnClickListener(v->{
                    exportDialog.dismiss();showInvitationQr(invite,active,shared,proof,generation,run);
                });
                secureDialog(exportDialog);
            }).setNegativeButton(tr("Cancel"),null).create();
        secureDialog(pick);
    }
    private void lanDialog(boolean host,boolean cooperative,int competition){
        if(!host){directRoomDialog(false,"",27851,false);return;}
        final boolean match=competition!=0;
        if(!editing||mapEditing||modePending||paused)return;
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);
        TextView warning=new TextView(this);warning.setText("Trusted local network only. TLS 1.3. Open rooms are not authenticated; use a random invitation key for private rooms. Do not forward this port to the Internet. Returning to EDIT or leaving the app disconnects.");
        form.addView(warning);
        EditText address=new EditText(this);address.setSingleLine(true);address.setHint("Host IPv4 address");
        if(!host)form.addView(address);
        TextView label=new TextView(this);label.setText(tr("TCP port (1024–65535)"));form.addView(label);
        EditText port=new EditText(this);port.setInputType(android.text.InputType.TYPE_CLASS_NUMBER);port.setText("27851");form.addView(port);
        EditText capacity=new EditText(this);capacity.setInputType(android.text.InputType.TYPE_CLASS_NUMBER);capacity.setText((competition==2||competition==5)?"4":match?"2":"8");capacity.setEnabled(!match);
        final boolean highlandAvailable=!cooperative&&(competition==1||competition==2||competition==5);
        CheckBox selectedMap=new CheckBox(this);selectedMap.setText(tr(highlandAvailable?"Highland battlefield (256 × 256 m)":"Use selected / imported map"));selectedMap.setEnabled(!match||highlandAvailable);
        final Spinner cargoRoute=new Spinner(this);
        if(cooperative){
            cargoRoute.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,
                tr(new String[]{"Basic cargo delivery","Mixed-surface two-cargo route","Three-cargo logistics route","Two-player cargo relay (change carrier at exchange)","Use selected / imported map"})));
        }
        CheckBox advertise=new CheckBox(this);advertise.setText(tr("Advertise room on local network"));advertise.setChecked(true);
        EditText code=new EditText(this);code.setSingleLine(true);code.setHint("Optional invitation key (64 hex characters)");
        code.setInputType(android.text.InputType.TYPE_CLASS_TEXT|android.text.InputType.TYPE_TEXT_VARIATION_PASSWORD);code.setSaveEnabled(false);form.addView(code);
        if(host){Button generate=new Button(this);generate.setText(tr("Generate and copy private invitation key"));generate.setOnClickListener(v->{String key=invitationKey();code.setText(key);copySensitive("Room invitation",key);});form.addView(generate);}
        if(host){
            Button prepare=new Button(this);prepare.setText(tr("Prepare invitation before hosting"));form.addView(prepare);
            prepare.setOnClickListener(v->{
                try{
                    int selectedPort=Integer.parseInt(port.getText().toString());
                    String access=code.getText().toString();
                    if(selectedPort<1024||selectedPort>65535){port.setError(tr("Invalid port"));return;}
                    if(!access.isEmpty()&&!access.matches("[0-9a-fA-F]{64}")){code.setError(tr("Invalid room code"));return;}
                    offerLanInvitation(selectedPort,access,false);
                }catch(NumberFormatException ex){port.setError(tr("Invalid port"));}
            });
            TextView capacityLabel=new TextView(this);capacityLabel.setText(tr("Maximum players including host (1–8)"));
            form.addView(capacityLabel);form.addView(capacity);
            if(cooperative){
                TextView routeLabel=new TextView(this);routeLabel.setText(tr("Cooperative contract"));form.addView(routeLabel);form.addView(cargoRoute);
            }else form.addView(selectedMap);
            form.addView(advertise);
            TextView note=new TextView(this);note.setText(tr(cooperative?"Selected map must have cargo-only goals.":match?"All players confirm ready in Game actions > Current room. 180 second limit. Service duel has repair credits.":"Sandbox uses map physics, not mission scoring."));form.addView(note);
        }
        ScrollView hostScroll=new ScrollView(this);hostScroll.addView(form);
        secureDialog(new AlertDialog.Builder(this).setTitle(tr(host?(cooperative?"Host LAN cargo co-op":match?"Host LAN match":"Host LAN driving session"):"Join LAN session")).setView(hostScroll).setPositiveButton(tr(host?"Host":"Join"),(d,w)->{
            try{
                int p=Integer.parseInt(port.getText().toString());
                if(p<1024||p>65535){editorMessage("Invalid port");return;}
                int maxPlayers=host?Integer.parseInt(capacity.getText().toString()):8;
                if(maxPlayers<1||maxPlayers>8){editorMessage("Invalid player limit");return;}
                String access=code.getText().toString();
                if(!access.isEmpty()&&!access.matches("[0-9a-fA-F]{64}")){editorMessage("Invalid room code");return;}
                clearInput();modePending=true;
                int mapChoice=cooperative?new int[]{0,2,3,4,1}[cargoRoute.getSelectedItemPosition()]:selectedMap.isChecked()?(highlandAvailable?5:1):0;
                if(host)editCommand(cooperative?"lan_host_coop":competition==1?"lan_host_duel":competition==2?"lan_host_teams":competition==3?"lan_host_service":competition==4?"lan_host_race":competition==5?"lan_host_capture":competition==6?"lan_host_slalom":"lan_host",new org.json.JSONArray().put(p).put(maxPlayers).put(mapChoice).put(advertise.isChecked()?1:0).put(access).toString());
                else editCommand("lan_join",new org.json.JSONArray().put(address.getText().toString().trim()).put(p).put(access).toString());
            }catch(NumberFormatException e){editorMessage("Invalid room settings");}
        }).setNegativeButton(tr("Cancel"),null).create());
    }
    private RoomDirectory readRoomDirectory(){
        return RoomDirectory.parse(getSharedPreferences("native_room_directory",MODE_PRIVATE).getString("endpoints",""));
    }
    private void saveRoomDirectory(RoomDirectory directory){
        getSharedPreferences("native_room_directory",MODE_PRIVATE).edit().putString("endpoints",directory.encode()).apply();
    }
    private void cancelRoomScan(){roomScan.cancel();++discoveryGeneration;discovering=false;}
    private void closeRoomBrowser(){
        cancelRoomScan();
        if(roomBrowser!=null){AlertDialog old=roomBrowser;roomBrowser=null;old.dismiss();}
        discoveredRooms=java.util.Collections.emptyList();roomScanDone=false;roomScanStatus="";
    }
    private BluetoothInvitationPanel bluetoothInvitationPanel;
    private void closeBluetoothInvitation(){
        if(bluetoothInvitationPanel!=null){BluetoothInvitationPanel old=bluetoothInvitationPanel;bluetoothInvitationPanel=null;old.close();}
    }
    private void openBluetoothInvitation(LanInvitation outgoing){
        if(paused||modePending||isFinishing()||isDestroyed())return;
        if(!getPackageManager().hasSystemFeature(android.content.pm.PackageManager.FEATURE_BLUETOOTH)){
            Toast.makeText(this,tr("Bluetooth invitation unavailable."),Toast.LENGTH_LONG).show();return;
        }
        if(Build.VERSION.SDK_INT>=31&&checkSelfPermission(android.Manifest.permission.BLUETOOTH_CONNECT)!=android.content.pm.PackageManager.PERMISSION_GRANTED){
            new AlertDialog.Builder(this).setTitle(tr("Bluetooth invitation"))
                .setMessage(tr("Bluetooth invitation transfer needs access to paired devices. Grant permission, then reopen the invitation."))
                .setPositiveButton(tr("Allow"),(d,w)->{
                    if(!paused)requestPermissions(new String[]{android.Manifest.permission.BLUETOOTH_CONNECT},6135);
                }).setNegativeButton(tr("Cancel"),null).show();return;
        }
        closeRoomBrowser();closeWifiDirect();closeBluetoothInvitation();clearInput();
        final long run=runUiGeneration;
        bluetoothInvitationPanel=new BluetoothInvitationPanel(this,this::tr,invite->{
            if(!paused&&!modePending&&run==runUiGeneration)joinInvitationDialog(false,invite);
        });
        bluetoothInvitationPanel.show(outgoing);
    }
    private WifiDirectPanel wifiDirectPanel;
    private void closeWifiDirect(){
        if(wifiDirectPanel!=null){WifiDirectPanel old=wifiDirectPanel;wifiDirectPanel=null;old.close();}
    }
    private void openWifiDirect(){
        if(paused||modePending||isFinishing()||isDestroyed())return;
        if(!getPackageManager().hasSystemFeature(android.content.pm.PackageManager.FEATURE_WIFI_DIRECT)){
            Toast.makeText(this,tr("Wi-Fi Direct is unavailable on this device."),Toast.LENGTH_LONG).show();return;
        }
        String permission=Build.VERSION.SDK_INT>=33?android.Manifest.permission.NEARBY_WIFI_DEVICES:android.Manifest.permission.ACCESS_FINE_LOCATION;
        if(checkSelfPermission(permission)!=android.content.pm.PackageManager.PERMISSION_GRANTED){
            new AlertDialog.Builder(this).setTitle(tr("Wi-Fi Direct (experimental)"))
                .setMessage(tr("Wi-Fi Direct needs nearby-device permission, or precise location permission on older Android. Offline play and normal LAN do not need it."))
                .setPositiveButton(tr("Allow"),(d,w)->{
                    if(paused)return;
                    String[] permissions=Build.VERSION.SDK_INT>=33?new String[]{permission}:
                        new String[]{android.Manifest.permission.ACCESS_FINE_LOCATION,android.Manifest.permission.ACCESS_COARSE_LOCATION};
                    requestPermissions(permissions,6134);
                }).setNegativeButton(tr("Cancel"),null).show();return;
        }
        closeRoomBrowser();closeWifiDirect();clearInput();
        wifiDirectPanel=new WifiDirectPanel(this,this::tr,(ip,shared)->{
            closeWifiDirect();if(!paused&&!modePending)directRoomDialog(shared,ip,shared?27853:27851,false);
        },()->{
            closeWifiDirect();if(!paused&&!modePending)openPage(Page.HOST);
        });
        wifiDirectPanel.show();
    }
    @Override public void onRequestPermissionsResult(int requestCode,String[] permissions,int[] grantResults){
        super.onRequestPermissionsResult(requestCode,permissions,grantResults);
        if(requestCode==6135){
            Toast.makeText(this,tr("Reopen the Bluetooth invitation after granting permission. Normal LAN remains available."),Toast.LENGTH_LONG).show();return;
        }
        if(requestCode!=6134)return;
        String permission=Build.VERSION.SDK_INT>=33?android.Manifest.permission.NEARBY_WIFI_DEVICES:android.Manifest.permission.ACCESS_FINE_LOCATION;
        if(!paused&&checkSelfPermission(permission)==android.content.pm.PackageManager.PERMISSION_GRANTED)openWifiDirect();
        else Toast.makeText(this,tr("Open Wi-Fi Direct again after granting permission. Normal LAN remains available."),Toast.LENGTH_LONG).show();
    }
    private void findLanRooms(){showRoomBrowser(true);}
    private void showRoomBrowser(boolean scan){
        if(paused||modePending||isFinishing()||isDestroyed())return;
        closeRoomBrowser();clearInput();roomFilter=RoomDirectory.Filter.ALL;
        LinearLayout shell=new LinearLayout(this);shell.setOrientation(LinearLayout.VERTICAL);shell.setPadding(dp(8),dp(6),dp(8),dp(6));
        shell.setBackgroundColor(CvPalette.BACKGROUND);
        ScrollView scroll=new ScrollView(this);LinearLayout body=new LinearLayout(this);body.setOrientation(LinearLayout.VERTICAL);
        scroll.addView(body);shell.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Join room")).setView(shell).setNegativeButton(tr("Close"),null).create();
        roomBrowser=dialog;
        dialog.setOnDismissListener(d->{if(roomBrowser==dialog){roomBrowser=null;cancelRoomScan();discoveredRooms=java.util.Collections.emptyList();}});
        renderRoomBrowser(body,dialog);dialog.show();
        if(dialog.getWindow()!=null){
            int available=hud.getHeight()-hud.getPaddingTop()-hud.getPaddingBottom();
            dialog.getWindow().setLayout(-1,Math.max(dp(180),available));
        }
        if(scan)scanRoomBrowser(body,dialog);
    }
    private void renderRoomBrowser(LinearLayout body,AlertDialog owner){
        if(roomBrowser!=owner)return;
        body.removeAllViews();
        menuNote(body,"Trusted local network only. Do not expose the port to the Internet.");
        menuAction(body,"Join from invitation",()->{closeRoomBrowser();joinInvitationDialog();},true);
        menuAction(body,"Receive Bluetooth invitation",()->openBluetoothInvitation(null),false);
        menuAction(body,"Wi-Fi Direct (experimental)",()->openWifiDirect(),false);
        menuRow(body,"Direct game IP",()->{closeRoomBrowser();directRoomDialog(false,"",27851,false);},
            "Direct shared editor IP",()->{closeRoomBrowser();directRoomDialog(true,"",27853,false);});
        if(discovering){
            menuNote(body,"Searching local IPv4 network…");
            menuAction(body,"Cancel search",()->{cancelRoomScan();roomScanDone=false;renderRoomBrowser(body,owner);},false);
        }else menuAction(body,"Find LAN rooms",()->scanRoomBrowser(body,owner),false);
        menuRow(body,"All rooms",()->{roomFilter=RoomDirectory.Filter.ALL;renderRoomBrowser(body,owner);},
            "Game rooms",()->{roomFilter=RoomDirectory.Filter.GAME;renderRoomBrowser(body,owner);});
        menuAction(body,"Shared editor rooms",()->{roomFilter=RoomDirectory.Filter.EDITOR;renderRoomBrowser(body,owner);},false);
        if(roomScanDone){
            menuNote(body,"Discovered LAN rooms (unverified)");
            if(discoveredRooms.isEmpty())menuNote(body,roomScanStatus.isEmpty()?"No rooms found. Check local network or use direct IP.":roomScanStatus);
            java.util.List<RoomDirectory.Found> visible=RoomDirectory.filtered(discoveredRooms,roomFilter);
            if(!discoveredRooms.isEmpty()&&visible.isEmpty())menuNote(body,"No rooms match the filter");
            for(RoomDirectory.Found room:visible){
                RoomDirectory.Endpoint e=room.endpoint;
                menuNote(body,e.display()+" · "+tr(room.mode)+" · "+room.players+"/"+room.capacity+
                    (room.players==room.capacity?" · "+tr("Room reports full"):""));
                menuAction(body,tr("Join")+" · "+tr(e.protectedRoom?"Private room (invitation key)":"Open room (not authenticated)"),()->{
                    closeRoomBrowser();directRoomDialog(e.shared,e.ip,e.port,e.protectedRoom);
                },false);
            }
        }
        RoomDirectory directory=readRoomDirectory();
        menuNote(body,"Saved endpoints — last successful connection, not current availability");
        if(directory.entries.isEmpty())menuNote(body,"No successful connections recorded");
        for(boolean favorite:new boolean[]{true,false}){
            boolean heading=false;
            for(RoomDirectory.Recent item:directory.entries){
                if(item.favorite!=favorite)continue;
                if(!heading){menuNote(body,favorite?"Favorites":"Recent connections");heading=true;}
                RoomDirectory.Endpoint e=item.endpoint;
                menuNote(body,e.display()+" · "+tr(e.shared?"Shared vehicle editor":"LAN driving session"));
                menuNote(body,tr(e.protectedRoom?"Last connection was private":"Last connection was open"));
                LinearLayout row=new LinearLayout(this);
                Button join=menuButton("Join",()->{closeRoomBrowser();directRoomDialog(e.shared,e.ip,e.port,false);},false);
                row.addView(join,new LinearLayout.LayoutParams(0,-2,1));
                Button star=menuButton(item.favorite?"Remove from favorites":"Add to favorites",()->{
                    RoomDirectory latest=readRoomDirectory();latest.toggle(e.id());saveRoomDirectory(latest);renderRoomBrowser(body,owner);
                },false);row.addView(star,new LinearLayout.LayoutParams(0,-2,2));
                Button remove=menuButton("Remove",()->{
                    RoomDirectory latest=readRoomDirectory();latest.remove(e.id());saveRoomDirectory(latest);renderRoomBrowser(body,owner);
                },false);row.addView(remove,new LinearLayout.LayoutParams(0,-2,1));body.addView(row);
            }
        }
        if(!directory.entries.isEmpty())menuAction(body,"Clear non-favorite history",()->new AlertDialog.Builder(this)
            .setMessage(tr("Clear recent connections while keeping favorites?")).setPositiveButton(tr("Clear"),(d,w)->{
                RoomDirectory latest=readRoomDirectory();latest.clearRecent();saveRoomDirectory(latest);renderRoomBrowser(body,owner);
            }).setNegativeButton(tr("Cancel"),null).show(),false);
    }
    private void scanRoomBrowser(LinearLayout body,AlertDialog owner){
        if(roomBrowser!=owner||paused||discovering||modePending)return;
        discovering=true;roomScanDone=false;roomScanStatus="";discoveredRooms=java.util.Collections.emptyList();
        final int generation=++discoveryGeneration;renderRoomBrowser(body,owner);
        roomScan.start(token->discoverLan(RoomDirectory.broadcastTargets(),token),result->{
            java.util.List<RoomDirectory.Found> rows=RoomDirectory.discovery(result);
            runOnUiThread(()->{
                if(generation!=discoveryGeneration||roomBrowser!=owner||paused||isFinishing()||isDestroyed())return;
                discovering=false;roomScanDone=true;discoveredRooms=rows;
                if(result!=null&&result.startsWith("ERROR:"))roomScanStatus="LAN discovery unavailable";
                renderRoomBrowser(body,owner);
            });
        });
    }
    private void directRoomDialog(boolean shared,String initialAddress,int initialPort,boolean codeRequired){
        if(paused||modePending||isFinishing()||isDestroyed())return;
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(12),dp(8),dp(12),dp(8));
        menuNote(form,"Trusted local network only. Do not expose the port to the Internet.");
        menuNote(form,shared?"Shared vehicle editor":"LAN driving session");
        EditText address=new EditText(this);address.setSingleLine(true);address.setHint(tr("Host IPv4 address"));address.setText(initialAddress);
        address.setInputType(android.text.InputType.TYPE_CLASS_TEXT|android.text.InputType.TYPE_TEXT_VARIATION_URI);
        address.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(15)});form.addView(address);
        EditText port=new EditText(this);port.setSingleLine(true);port.setInputType(android.text.InputType.TYPE_CLASS_NUMBER);port.setText(Integer.toString(initialPort));
        port.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(5)});form.addView(port);
        EditText code=new EditText(this);code.setSingleLine(true);code.setSaveEnabled(false);code.setHint(tr("Optional invitation key (64 hex characters)"));
        code.setInputType(android.text.InputType.TYPE_CLASS_TEXT|android.text.InputType.TYPE_TEXT_VARIATION_PASSWORD);
        code.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(64)});form.addView(code);
        if(codeRequired)menuNote(form,"This discovered room reports that an invitation key is required.");
        menuNote(form,"Invitation keys are never saved in connection history.");
        ScrollView scroll=new ScrollView(this);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr(shared?"Join shared editor":"Join LAN session")).setView(scroll)
            .setPositiveButton(tr("Review connection"),null).setNegativeButton(tr("Cancel"),null).create();
        secureDialog(dialog);
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            String ip=address.getText().toString().trim(),access=code.getText().toString();
            if(!RoomDirectory.validAddress(ip)){address.setError(tr("Invalid IPv4 address"));return;}
            int p;try{p=Integer.parseInt(port.getText().toString());}catch(NumberFormatException ex){port.setError(tr("Invalid port"));return;}
            if(p<1024||p>65535){port.setError(tr("Invalid port"));return;}
            if((codeRequired&&access.isEmpty())||(!access.isEmpty()&&!access.matches("[0-9a-fA-F]{64}"))){code.setError(tr("Invalid room code"));return;}
            code.setText("");dialog.dismiss();
            String summary=tr(shared?"Shared vehicle editor":"LAN driving session")+"\n"+ip+":"+p+"\n"+
                tr(access.isEmpty()?"Open room (not authenticated)":"Private room (invitation key)")+"\n"+tr("Trusted local network only. Do not expose the port to the Internet.");
            secureDialog(new AlertDialog.Builder(this).setTitle(tr("Confirm LAN connection")).setMessage(summary).setPositiveButton(tr("Join"),(d,w)->{
                if(paused||modePending)return;
                menuGarage(()->editCommand(shared?"shared_join":"lan_join",new org.json.JSONArray().put(ip).put(p).put(access).toString()));
            }).setNegativeButton(tr("Cancel"),null).create());
        });
    }
    private void mapBriefing(String raw){
        String[] rows=raw.split("\\n",-1);
        String[] h=rows[0].split("\\t",-1);
        if(h.length!=8&&h.length!=10)return;
        final String suggested=h.length==10?h[8]:"";
        final int suggestedIndex=java.util.Arrays.asList(TEMPLATE_IDS).indexOf(suggested);
        try{
            int goals=Integer.parseInt(h[6]),targets=Integer.parseInt(h[7]);
            if(goals<0||goals>64||targets<0||targets>32||rows.length!=goals+2)return;
            StringBuilder details=new StringBuilder(tr("Time limit")).append(": ").append(briefNumber(h[0])).append(" s")
                .append("\n").append(tr("Component limit")).append(": ").append(h[1])
                .append("\n").append(tr("Mass limit")).append(": ").append(briefNumber(h[2])).append(" kg")
                .append("\n").append(tr("Minimum block integrity")).append(": ").append(briefNumber(h[3]))
                .append("\n").append(tr("Gold time")).append(": ").append(briefNumber(h[4])).append(" s | ").append(tr("Silver time")).append(": ").append(briefNumber(h[5])).append(" s")
                .append("\n").append(tr("Zero means no limit or no timed medal."))
                .append("\n").append(tr("Design contract limits")).append(": ").append(tr(rows[rows.length-1]))
                .append("\n").append(tr("Training targets")).append(": ").append(targets);
            if(suggestedIndex>=0){
                details.append("\n\n").append(tr("Recommended vehicle")).append(": ").append(tr(TEMPLATE_NAMES[suggestedIndex]));
                if(!h[9].isEmpty())details.append("\n").append(tr(h[9]));
                details.append("\n").append(tr("Your own vehicle is still allowed."));
            }
            for(int i=0;i<goals;i++){
                String[] g=rows[i+1].split("\\t",-1);if(g.length!=9)return;
                long body=Long.parseLong(g[0]);int condition=Integer.parseInt(g[8]);if(body<0||condition<0||condition>2)return;
                details.append("\n\n").append(i+1).append("/").append(goals).append(" — ").append(body==0?tr("Vehicle"):tr("Cargo / object")+" #"+body);
                if(condition!=0)details.append(" — ").append(tr(condition==1?"Must be attached":"Must be released"));
                details.append("\nXYZ: ").append(briefNumber(g[1])).append(", ").append(briefNumber(g[2])).append(", ").append(briefNumber(g[3]))
                    .append("\n").append(tr("Goal radius")).append(": ").append(briefNumber(g[4])).append(" m | ").append(tr("Vertical tolerance")).append(": ").append(briefNumber(g[5])).append(" m")
                    .append("\n").append(tr("Maximum goal speed")).append(": ").append(briefNumber(g[6])).append(" m/s | ").append(tr("Hold duration")).append(": ").append(briefNumber(g[7])).append(" s");
            }
            final boolean admitted=rows[rows.length-1].equals("OK");
            AlertDialog.Builder dialog=new AlertDialog.Builder(this).setTitle(tr("Mission briefing")).setMessage(details.toString())
                .setNegativeButton(tr("Close"),null);
            if(!mapEditing&&admitted)dialog.setPositiveButton(tr("Start run"),(d,w)->{
                if(editing&&!mapEditing&&!paused&&!modePending&&!menuVisible())switchMode();
            });
            if(!mapEditing&&suggestedIndex>=0)
                dialog.setNeutralButton(tr("Preview recommended vehicle"),(d,w)->{
                    if(editing&&!mapEditing&&!paused&&!modePending&&libraryAllowed(false))editCommand("preset_inspect",suggested);
                });
            else if(!mapEditing&&!admitted)dialog.setNeutralButton(tr("Check vehicle"),null);
            dialog.show();
        }catch(NumberFormatException ignored){}
    }
    private static String briefNumber(String number){
        double value=Double.parseDouble(number);
        if(Double.isNaN(value)||Double.isInfinite(value))throw new NumberFormatException();
        return String.format(java.util.Locale.US,"%.2f",value);
    }
    private void convoyWorkshopQuote(String raw){
        String[] parts=raw.split("\\t",-1);if(parts.length!=4)return;
        int id,count,cost;try{id=Integer.parseInt(parts[0]);count=Integer.parseInt(parts[1]);cost=Integer.parseInt(parts[2]);}catch(NumberFormatException e){return;}
        String[] roles={"Custom vehicle","Tow truck","Support vehicle"};if(id<1||id>roles.length||count<0||cost<0)return;
        String message=tr(roles[id-1])+"\n"+tr("Destroyed parts")+": "+count+"\n"+tr("Workshop overhaul cost")+": "+cost+"\n"+tr(parts[3]);
        AlertDialog.Builder dialog=new AlertDialog.Builder(this).setTitle(tr("Reconstruct civilian vehicle"));
        if(cost==80&&"Ready".equals(parts[3]))dialog.setMessage(message+"\n\n"+tr("Replace all fragments with the original blueprint?")).setPositiveButton(tr("OK"),(x,y)->editCommand("convoy_workshop_purchase",Integer.toString(id))).setNegativeButton(tr("Cancel"),null);
        else dialog.setMessage(message).setPositiveButton(tr("OK"),null);
        dialog.show();
    }
    private void convoyComponentList(String raw){
        String[] rows=raw.split("\\n",-1);if(rows.length<2||rows.length>513)return;
        int vehicle;try{vehicle=Integer.parseInt(rows[0]);}catch(NumberFormatException e){return;}
        if(vehicle<1||vehicle>3)return;
        java.util.ArrayList<String> labels=new java.util.ArrayList<>(),payloads=new java.util.ArrayList<>();
        for(int i=1;i<rows.length;i++){
            String[] p=rows[i].split("\\t",-1);if(p.length!=4)return;
            int id,damage,price;try{id=Integer.parseInt(p[0]);damage=Integer.parseInt(p[2]);price=Integer.parseInt(p[3]);}catch(NumberFormatException e){return;}
            if(id<1||damage<1||price<1||price>25)return;
            labels.add("#"+id+" "+tr(p[1])+" — "+tr("Repair points remaining")+": "+damage+", "+tr("Maximum repair charge")+": "+price);
            payloads.add("["+vehicle+","+id+","+price+"]");
        }
        new AlertDialog.Builder(this).setTitle(tr("Repair individual component")).setItems(labels.toArray(new String[0]),(d,i)->new AlertDialog.Builder(this).setMessage(labels.get(i)).setPositiveButton(tr("OK"),(x,y)->editCommand("convoy_component_purchase",payloads.get(i))).setNegativeButton(tr("Cancel"),null).show()).show();
    }
    private void convoyServiceQuote(String raw){
        String[] parts=raw.split("\\t",-1);if(parts.length!=4)return;
        int id;try{id=Integer.parseInt(parts[0]);}catch(NumberFormatException e){return;}
        String[] roles={"Custom vehicle","Tow truck","Support vehicle"};if(id<1||id>roles.length)return;
        String message=tr(roles[id-1])+"\n"+tr("Repair points remaining")+": "+parts[1]+"\n"+tr("Maximum repair charge")+": "+parts[2]+"\n"+tr(parts[3]);
        new AlertDialog.Builder(this).setTitle(tr("Service quote")).setMessage(message).setPositiveButton(tr("OK"),null).show();
    }
    private void convoyStatus(String raw){
        String[] rows=raw.split("\\n",-1);if(rows.length!=4)return;
        StringBuilder text=new StringBuilder();String[] roles={"Custom vehicle","Tow truck","Support vehicle"};
        for(int i=0;i<3;i++){
            String[] row=rows[i].split("\\t",-1);if((row.length!=2&&row.length!=4)||!row[0].equals(Integer.toString(i+1)))return;
            text.append(tr(roles[i])).append(": ").append(tr(row[1]));
            if(row.length==4)text.append(" (X ").append(row[2]).append(", Z ").append(row[3]).append(")");
            text.append("\n");
        }
        String[] stats=rows[3].split("\\t",-1);if(stats.length!=6&&stats.length!=7&&stats.length!=8&&stats.length!=9)return;
        text.append("\n").append(tr("Active cargo")).append(": ").append(stats[0])
            .append("\n").append(tr("Cargo owner")).append(": ").append("0".equals(stats[1])?tr("Free"):stats[1])
            .append("\n").append(tr("Service credits")).append(": ").append(stats[2])
            .append("\n").append(tr("Service actions")).append(": ").append(stats[3])
            .append("\n").append(tr("Supply delivery")).append(": ").append(tr(stats[4]))
            .append("\n").append(tr("Emergency cab switches")).append(": ").append(stats[5]);
        if(stats.length==7){int assigned;try{assigned=Integer.parseInt(stats[6]);}catch(NumberFormatException e){return;}if(assigned!=0&&assigned!=2&&assigned!=3)return;
            text.append("\n").append(tr("Assigned relay vehicle")).append(": ").append(assigned==0?tr("N/A"):tr(roles[assigned-1]));}
        if(stats.length>=8)text.append("\n").append(tr("Required repair")).append(": ").append(tr(stats[6])).append("\n").append(tr("Repair points remaining")).append(": ").append(stats[7]);
        if(stats.length==9)text.append("\n").append(tr("Workshop overhaul cost")).append(": ").append(stats[8]);
        new AlertDialog.Builder(this).setTitle(tr("Convoy status")).setMessage(text.toString()).setPositiveButton(tr("OK"),null).show();
    }
    private void openMapStudio(){
        if(!editing||modePending||paused)return;
        showMenuRoot(Page.MAP_STUDIO);
    }
    private void applyMapStatus(String raw){
        mapStatusModel=editing&&mapEditing?EditorUiState.MapHud.parse(raw):null;
        renderMapStatus();
    }
    private void renderMapStatus(){
        if(mapStatus==null)return;
        EditorUiState.MapHud m=mapStatusModel;
        if(!editing||!mapEditing||m==null){mapStatus.setVisibility(View.GONE);return;}
        StringBuilder label=new StringBuilder(tr("Active tool")).append(": ").append(tr(m.toolName()));
        if(m.tool.equals("paint")){
            label.append(" · ").append(tr(new String[]{"Asphalt","Grass","Gravel","Mud","Ice","Sand"}[m.material]));
        }
        if(m.tool.equals("paint")||m.tool.equals("raise")||m.tool.equals("lower")||m.tool.equals("level")){
            int diameter=m.radius*2+1;
            label.append(" · ").append(diameter).append("×").append(diameter);
            if(!m.tool.equals("paint"))label.append(" · ").append(briefNumber(Double.toString(m.tool.equals("level")?m.level:m.step))).append(" m");
        }
        label.append(" · ").append(tr(m.grid?"Grid on":"Grid off"));
        if(m.stage!=0){
            label.append("\n").append(tr(m.stage==3?"Placement ready":m.stage==1?(EditorUiState.MapHud.linkTool(m.tool)?"Tap second body or terrain anchor":EditorUiState.MapHud.transformTool(m.tool)?m.transformDestination():"Choose or adjust bridge endpoint"):"Invalid placement"));
        }else if(EditorUiState.MapHud.transformTool(m.tool)){
            label.append("\n").append(tr(m.transformSource()));
        }else if(m.id!=0){
            label.append("\n").append(tr(m.selectionName())).append(" #").append(m.id);
        }else{
            label.append("\n").append(tr("Objects")).append(": ").append(m.objects).append(" · ").append(tr("Bridges")).append(": ").append(m.bridges)
                .append(" · ").append(tr("Checkpoints")).append(": ").append(m.goals);
        }
        if(m.stage!=0||m.id!=0)label.append(" · X ").append(briefNumber(Double.toString(m.x)))
            .append(" / Y ").append(briefNumber(Double.toString(m.y))).append(" / Z ").append(briefNumber(Double.toString(m.z)));
        String text=label.toString();
        if(!text.contentEquals(mapStatus.getText()))mapStatus.setText(text);
        mapStatus.setTextColor(m.stage==2?0xffffa3a3:m.stage==3?0xffa4efbb:CvPalette.TEXT);
        mapStatus.setVisibility(View.VISIBLE);
    }
    private void applyEditorState(int bits){
        if(bits!=editorStateBits&&inspectorDock!=null)closeInspector();
        editorStateBits=bits;refreshEditorToolbar(false);
    }
    private void refreshEditorToolbar(boolean force){
        if(editorToolbar==null)return;
        // The UI's mode transition can arrive before its snapshot. Never show
        // controls belonging to a different workspace while that is pending.
        int bits=editorStateBits;
        if(!editing)bits=0;
        else if(!EditorUiState.has(bits,EditorUiState.EDIT)||EditorUiState.has(bits,EditorUiState.MAP)!=mapEditing)
            bits=EditorUiState.EDIT|(mapEditing?EditorUiState.MAP:0);
        if(!force&&renderedEditorBits==bits)return;
        if(dragButton!=null&&editing)return;
        renderedEditorBits=bits; // defer replacing a view under the active pointer
        editorToolbar.removeAllViews();editorFloating.removeAllViews();editorFloatButtons.clear();editorRailButtons.clear();
        java.util.List<EditorUiState.Action> order=layoutEditing?editorToolDraft:mapEditing?mapToolOrder:vehicleToolOrder;
        for(EditorUiState.Action action:EditorUiState.orderedToolbar(bits,order)){
            String key;Runnable run;
            switch(action){
                case PARTS:key="Parts";run=()->partBrowser();break;
                case TOOLS:key="Tools";run=()->vehicleTools();break;
                case SELECT:key="Select";run=()->editCommand("select","");break;
                case NODE:key="Node / face port";run=()->editCommand("node","");break;
                case CONNECTION:key="New connection";run=()->connectionProfile(null);break;
                case PLACEMENT:key="Placement settings";run=()->editCommand("placement_ui","");break;
                case ROTATE:key="Rotate placement";run=()->editCommand("rotate","");break;
                case GRID:key="Toggle construction grid";run=()->editCommand("grid","");break;
                case LAYER_UP:key="Construction layer up";run=()->editCommand("layer_up","");break;
                case LAYER_DOWN:key="Construction layer down";run=()->editCommand("layer_down","");break;
                case SELECTION:key=EditorUiState.has(bits,EditorUiState.SELECTION)?"Properties":"Selection";run=()->selectionPanel();break;
                case WORKSPACE:key="Workspace";run=()->workspaceMenu();break;
                case MAP_TOOLS:key="Map tools";run=()->mapToolMenu();break;
                case MAP_SELECT:key="Select";run=()->editCommand("map_tool","select");break;
                case MAP_RAISE:key="Raise terrain";run=()->editCommand("map_tool","raise");break;
                case MAP_LOWER:key="Lower terrain";run=()->editCommand("map_tool","lower");break;
                case MAP_LEVEL:key="Level terrain";run=()->editCommand("map_tool","level");break;
                case MAP_SURFACE:key="Surface brush";run=()->editCommand("map_paint_get","");break;
                case MAP_GRID:key="Toggle terrain grid";run=()->editCommand("map_view","grid");break;
                case MAP_FIT:key="Fit map";run=()->editCommand("map_view","fit");break;
                case MAP_SPAWN:key="Vehicle spawn";run=()->editCommand("map_tool","spawn");break;
                case MAP_CHECKPOINT:key="Checkpoint";run=()->editCommand("map_tool","goal");break;
                case MAP_STUDIO:key="Map studio";run=()->openMapStudio();break;
                case MAP_PROPERTIES:key="Properties";run=()->editCommand("map_selection_ui","");break;
                case MAP_TRANSFORM:key="Transform";run=()->editCommand("map_transform_ui","");break;
                case MAP_COORDINATES:key="Placement coordinates";run=()->mapPlacementCoordinates(false);break;
                case ERASE:key="Delete selection";run=()->{if(mapEditing)editCommand("map_operation_ui","erase");else editCommand("erase","");};break;
                case UNDO:key="Undo";run=()->editCommand("undo","");break;
                case REDO:key="Redo";run=()->editCommand("redo","");break;
                case CONFIRM:key=EditorUiState.has(bits,EditorUiState.ERASE_PREVIEW)?"Confirm deletion":EditorUiState.has(bits,EditorUiState.GROUP_PREVIEW)?"Confirm transform":"Confirm placement";run=()->editCommand("placement_confirm","");break;
                default:key=EditorUiState.has(bits,EditorUiState.ERASE_PREVIEW)?"Cancel deletion":EditorUiState.has(bits,EditorUiState.GROUP_PREVIEW)?"Cancel transform":"Cancel placement";run=()->editCommand("placement_cancel","");break;
            }
            Button b=compactHudButton(key,()->{if(editing&&!paused&&!modePending&&EditorUiState.enabled(editorStateBits,action))run.run();},action==EditorUiState.Action.CONFIRM);
            if(layoutEditing&&editing){
                b.setEnabled(EditorUiState.movable(action));
                b.setOnClickListener(v->{if(layoutEditing&&editing){selectedControl=null;selectedEditorTool=action;applyButtonLabel(layoutMinus,"Move tool left");applyButtonLabel(layoutPlus,"Move tool right");refreshEditorToolbar(true);}});
                if(action==selectedEditorTool){CvUiStyle.button(b,dp(9),dp(1),255,true,false);b.post(()->{if(layoutEditing&&editorToolScroll!=null&&b.getParent()==editorToolbar)editorToolScroll.smoothScrollTo(Math.max(0,b.getLeft()-dp(48)),0);});}
            }else b.setEnabled(EditorUiState.enabled(bits,action));
            editorToolbar.addView(b,compactHudParams(key));
            if(EditorUiState.movable(action)&&HudGlyph.forKey(key)!=null){
                String id=editorPrefix()+action.name();
                Button floating=compactHudButton(key,()->{if(editing&&!paused&&!modePending&&!menuVisible()&&EditorUiState.enabled(editorStateBits,action))run.run();},false);
                floating.setEnabled(layoutEditing||EditorUiState.enabled(bits,action));
                floating.setOnTouchListener((view,event)->layoutEditing&&dragControl(id,floating,event));
                editorFloatButtons.put(id,floating);editorRailButtons.put(id,b);editorFloating.addView(floating,new FrameLayout.LayoutParams(dp(48),dp(48),Gravity.TOP|Gravity.LEFT));
            }
        }
        fitEditorControls();
        if(layoutEditing&&editing)updateLayoutSizeButtons();
        hud.requestLayout();
    }
    private String editorPrefix(){return mapEditing?"editor:map:":"editor:vehicle:";}
    private void fitEditorControls(){
        if(editorFloating==null||editorToolScroll==null||editorPanel==null||hudTop==null)return;
        int w=hud.getWidth()-hud.getPaddingLeft()-hud.getPaddingRight(),top=hudTop.getMeasuredHeight();
        int safeHeight=hud.getHeight()-hud.getPaddingTop()-hud.getPaddingBottom();
        // Keep the bottom row reserved even if every tool floats, preventing
        // a measure/visibility feedback loop when a fallback tool appears.
        int h=Math.max(0,safeHeight-top-Math.max(dp(52),editorPanel.getMeasuredHeight()));
        boolean active=editing&&partDock==null&&inspectorDock==null&&partDialog==null&&w>=dp(320)&&h>=dp(100);
        editorFloatActive=active;
        editorFloating.setVisibility(active?View.VISIBLE:View.GONE);
        if(!active){for(Button b:editorRailButtons.values())b.setVisibility(View.VISIBLE);if(editing&&layoutEditing){selectedControl=null;updateLayoutSizeButtons();}return;}
        FrameLayout.LayoutParams host=(FrameLayout.LayoutParams)editorFloating.getLayoutParams();
        if(host.height!=h||host.topMargin!=top){host.height=h;host.topMargin=top;editorFloating.setLayoutParams(host);}
        java.util.ArrayList<ControlPlacement.Position> positions=new java.util.ArrayList<>();
        for(String id:editorFloatButtons.keySet())positions.add(savedControl(id));
        ControlPlacement.Plan plan=ControlPlacement.editorPlan(positions,w,h,dp(52),dp(48),dp(78),dp(3),touchLayout.mirrored);
        editorBaseSide=plan.base;
        int index=0;
        for(java.util.Map.Entry<String,Button> entry:editorFloatButtons.entrySet()){
            String id=entry.getKey();Button b=entry.getValue();ControlPlacement.Box box=plan.boxes.get(index++);
            editorRailButtons.get(id).setVisibility(box==null?View.VISIBLE:View.GONE);
            b.setVisibility(box==null?View.GONE:View.VISIBLE);
            if(box==null)continue;
            FrameLayout.LayoutParams lp=(FrameLayout.LayoutParams)b.getLayoutParams();
            if(lp.width!=box.side||lp.height!=box.side||lp.leftMargin!=box.x||lp.topMargin!=box.y){
                lp=new FrameLayout.LayoutParams(box.side,box.side,Gravity.TOP|Gravity.LEFT);lp.leftMargin=box.x;lp.topMargin=box.y;b.setLayoutParams(lp);
            }
            CvUiStyle.button(b,box.side/2,dp(1),touchLayout.alpha(),layoutEditing&&id.equals(selectedControl),false);
        }
    }
    private void editorChoices(String title,String[] names,Runnable[] actions,boolean map){
        if(!editing||mapEditing!=map||paused||modePending||names.length!=actions.length)return;
        closePartBrowser();closeInspector();clearInput();
        new AlertDialog.Builder(this).setTitle(tr(title)).setItems(tr(names),(d,i)->{
            if(editing&&mapEditing==map&&!paused&&!modePending)actions[i].run();
        }).setNegativeButton(tr("Cancel"),null).show();
    }
    private void vehicleTools(){
        editorChoices("Construction tool",new String[]{"Select","Connections","Placement settings"},
            new Runnable[]{()->editCommand("select",""),()->connectionTools(),()->editCommand("placement_ui","")},false);
    }
    private void connectionTools(){
        editorChoices("Connections",new String[]{"Node / face port","New connection"},
            new Runnable[]{()->editCommand("node",""),()->connectionProfile(null)},false);
    }
    private void closeInspector(){
        if(inspectorDock!=null&&hud!=null)hud.removeView(inspectorDock);
        inspectorDock=null;fitEditorControls();
    }
    private boolean inspectorContext(){return editing&&!mapEditing&&!paused&&!modePending&&!menuVisible()&&handle!=0;}
    private int inspectorWidth(){
        if(hud==null||hudTop==null||editorPanel==null)return 0;
        int width=hud.getWidth()-hud.getPaddingLeft()-hud.getPaddingRight();
        int height=SelectionInspector.dockHeight(hud.getHeight()-hud.getPaddingTop()-hud.getPaddingBottom(),hudTop.getMeasuredHeight(),editorPanel.getMeasuredHeight(),dp(4));
        float density=getResources().getDisplayMetrics().density;
        return SelectionInspector.dockWidth((int)(width/density),(int)(height/density));
    }
    private void layoutInspector(){
        if(inspectorDock==null)return;
        int width=inspectorWidth();if(width==0){closeInspector();return;}
        int top=hudTop.getMeasuredHeight()+dp(4);
        int height=SelectionInspector.dockHeight(hud.getHeight()-hud.getPaddingTop()-hud.getPaddingBottom(),hudTop.getMeasuredHeight(),editorPanel.getMeasuredHeight(),dp(4));
        if(height<=0){closeInspector();return;}
        FrameLayout.LayoutParams old=(FrameLayout.LayoutParams)inspectorDock.getLayoutParams();
        if(old.width!=dp(width)||old.height!=height||old.topMargin!=top){
            FrameLayout.LayoutParams p=new FrameLayout.LayoutParams(dp(width),height,Gravity.TOP|Gravity.RIGHT);p.topMargin=top;
            inspectorDock.setLayoutParams(p);
        }
    }
    private void selectionPanel(){
        if(!inspectorContext())return;
        if(inspectorDock!=null){closeInspector();return;}
        closePartBrowser();clearInput();editCommand("editor_inspect","");
    }
    private void inspectorAction(LinearLayout body,String key,Runnable action,boolean primary,Runnable dismiss){
        Button button=menuButton(key,()->{if(!inspectorContext())return;dismiss.run();action.run();},primary);
        button.setTextSize(14);button.setMinHeight(dp(48));button.setMinimumHeight(dp(48));button.setPadding(dp(6),dp(3),dp(6),dp(3));
        LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);lp.setMargins(dp(2),dp(1),dp(2),dp(1));body.addView(button,lp);
    }
    private String inspectorValue(String key,String value){
        try{
            if("Material".equals(key)){int i=Integer.parseInt(value);if(i>=0&&i<3)return tr(new String[]{"Steel","Aluminium","Composite"}[i]);}
            if("Section".equals(key)){int i=Integer.parseInt(value);if(i>=0&&i<3)return tr(new String[]{"Light","Standard","Heavy"}[i]);}
            if("Mass (kg)".equals(key)||"Free length (m)".equals(key)||"Stiffness".equals(key)||"Damping".equals(key)||"Force limit (N)".equals(key)||"Break force (N)".equals(key))
                return new java.text.DecimalFormat("0.##").format(Double.parseDouble(value));
        }catch(NumberFormatException ignored){}
        return value;
    }
    private void showSelectionInspector(String raw){
        SelectionInspector info=SelectionInspector.parse(raw);
        if(info==null||!inspectorContext())return;
        closeInspector();
        LinearLayout shell=new LinearLayout(this);shell.setOrientation(LinearLayout.VERTICAL);shell.setBackgroundColor(CvPalette.PANEL);shell.setPadding(dp(8),dp(6),dp(8),dp(6));shell.setClickable(true);
        boolean docked=inspectorWidth()>0;
        AlertDialog[] dialog=new AlertDialog[1];
        Runnable dismiss=()->{if(docked)closeInspector();else if(dialog[0]!=null)dialog[0].dismiss();};
        LinearLayout head=new LinearLayout(this);head.setGravity(Gravity.CENTER_VERTICAL);
        TextView title=new TextView(this);title.setText(tr("Properties"));title.setTextColor(CvPalette.TEXT);title.setTextSize(16);title.setTypeface(null,Typeface.BOLD);
        head.addView(title,new LinearLayout.LayoutParams(0,-2,1));
        Button close=menuButton("Close",dismiss,false);close.setTextSize(13);close.setMinimumHeight(dp(48));close.setMinHeight(dp(48));close.setPadding(dp(6),dp(2),dp(6),dp(2));head.addView(close);shell.addView(head);
        ScrollView scroll=new ScrollView(this);LinearLayout body=new LinearLayout(this);body.setOrientation(LinearLayout.VERTICAL);scroll.addView(body);
        shell.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));
        TextView name=new TextView(this);name.setText(tr(info.name)+(info.id>0?" #"+info.id:info.count>0?" · "+info.count:""));
        name.setTextColor(CvPalette.ACCENT);name.setTextSize(16);name.setPadding(dp(2),dp(2),dp(2),dp(3));body.addView(name);
        for(java.util.Map.Entry<String,String> field:info.properties.entrySet()){
            TextView detail=new TextView(this);detail.setText(tr(field.getKey())+": "+inspectorValue(field.getKey(),field.getValue()));
            detail.setTextColor(CvPalette.TEXT);detail.setTextSize(13);detail.setPadding(dp(2),dp(1),dp(2),dp(1));body.addView(detail);
        }
        if(info.kind!=SelectionInspector.Kind.NONE){
            if(info.has(SelectionInspector.POSITION))inspectorAction(body,"Edit selected position",()->editCommand("element_position",""),true,dismiss);
            if(info.has(SelectionInspector.BEAM_PROFILE)||info.has(SelectionInspector.FLEX_PROFILE))inspectorAction(body,"Connection profile",()->connectionProfile(info),true,dismiss);
            if(info.has(SelectionInspector.LOGIC))inspectorAction(body,"Logic settings",()->editCommand("logic_get",""),false,dismiss);
            if(info.has(SelectionInspector.TUNING))inspectorAction(body,"Part tuning",()->editCommand("tune_get",""),false,dismiss);
            if(info.kind==SelectionInspector.Kind.PART||info.kind==SelectionInspector.Kind.GROUP)inspectorAction(body,"Paint parts",()->editCommand("paint_ui",""),false,dismiss);
            inspectorAction(body,"Transform selection",()->editCommand("group_scope_ui",""),false,dismiss);
            inspectorAction(body,"Delete selection",()->editCommand("erase_preview",""),false,dismiss);
            inspectorAction(body,"Clear selection",()->editCommand("group_clear",""),false,dismiss);
        }
        inspectorAction(body,"Select",()->editCommand("select",""),false,dismiss);
        inspectorAction(body,"Toggle group selection",()->editCommand("group",""),false,dismiss);
        inspectorAction(body,"Select entire design",()->editCommand("group_select_all",""),false,dismiss);
        inspectorAction(body,"Construction elements",()->editCommand("element_list",""),false,dismiss);
        inspectorAction(body,"Edit group selection",()->editCommand("group_list",""),false,dismiss);
        inspectorAction(body,"Check construction",()->editCommand("design_stats",""),false,dismiss);
        inspectorAction(body,"Toggle engineering overlay",()->editCommand("engineering_overlay",""),false,dismiss);
        if(docked){
            inspectorDock=shell;hud.addView(shell,new FrameLayout.LayoutParams(dp(inspectorWidth()),dp(180),Gravity.TOP|Gravity.RIGHT));layoutInspector();fitEditorControls();
        }else{
            dialog[0]=new AlertDialog.Builder(this).setView(shell).create();dialog[0].show();
            if(dialog[0].getWindow()!=null)dialog[0].getWindow().setLayout(Math.min(hud.getWidth(),dp(480)),Math.max(dp(180),hud.getHeight()-dp(40)));
        }
    }
    private final String trialHistoryEpoch=java.util.UUID.randomUUID().toString().replace("-","").substring(0,24);
    private void persistTrial(String archive,byte[] blueprint){
        try{
            final String prefix="DRAFT ARCHIVE1\n";
            if(archive==null||!archive.startsWith(prefix)||blueprint==null)throw new IllegalArgumentException("Invalid trial");
            int end=archive.indexOf('\n',prefix.length());
            if(end<0)throw new IllegalArgumentException("Invalid trial");
            String serial=archive.substring(prefix.length(),end);
            if(!serial.matches("[0-9]{1,20}"))throw new IllegalArgumentException("Invalid trial");
            byte[] record=NamedLibrary.Trial.encode(blueprint,archive.substring(end+1));
            LibraryStore store=LibraryStore.trialHistory(getFilesDir());NamedLibrary old=store.read();
            NamedLibrary updated=old.addTrial(trialHistoryEpoch+"-"+serial,record,System.currentTimeMillis());
            if(updated!=old)store.write(updated);
            Toast.makeText(this,tr("Draft test archived"),Toast.LENGTH_SHORT).show();
        }catch(java.io.IOException|RuntimeException ex){Toast.makeText(this,tr("Test archive failed. Existing history retained."),Toast.LENGTH_LONG).show();}
    }
    private void archiveCompletedTrial(){
        if(!libraryAllowed(false))return;
        long h=handle;libraryBusy=true;
        view.queueEvent(()->{
            String archive=editorCommand(h,"draft_trial_archive","");
            byte[] bytes=archive!=null&&archive.startsWith("DRAFT ARCHIVE1\n")?exportBlueprint(h):null;
            runOnUiThread(()->{
                libraryBusy=false;
                if(h!=handle||!libraryAllowed(false))return;
                if(bytes==null){editorMessage("Draft test archive unavailable");return;}
                persistTrial(archive,bytes);
            });
        });
    }
    private void showTrialHistory(boolean currentOnly){
        if(!libraryAllowed(false))return;
        if(!currentOnly){trialHistoryDialog(null);return;}
        long h=handle;libraryBusy=true;
        view.queueEvent(()->{
            byte[] bytes=exportRecoveryDraft(h,false);
            runOnUiThread(()->{
                libraryBusy=false;if(h!=handle||!libraryAllowed(false))return;
                try{trialHistoryDialog(NamedLibrary.trialDigest(bytes));}catch(IllegalArgumentException ex){libraryFailure();}
            });
        });
    }
    private String trialLabel(NamedLibrary.Entry entry,NamedLibrary.Trial trial){
        return java.text.DateFormat.getDateTimeInstance().format(new java.util.Date(entry.modified))+" · "+trial.digest.substring(0,12)+"\n"+
            tr(trial.standard?"Standard test":"Free drive")+(trial.standard?" · "+tr(trial.surface):"")+" · "+tr("Peak longitudinal speed (km/h)")+": "+String.format(java.util.Locale.ROOT,"%.2f",trial.metrics[2]);
    }
    private void trialHistoryDialog(String digest){
        if(!libraryAllowed(false))return;
        try{
            NamedLibrary history=LibraryStore.trialHistory(getFilesDir()).read();
            java.util.ArrayList<NamedLibrary.Entry> entries=new java.util.ArrayList<>();
            java.util.ArrayList<String> labels=new java.util.ArrayList<>();
            for(NamedLibrary.Entry e:history.search("",false)){
                NamedLibrary.Trial trial=NamedLibrary.Trial.parse(e.bytes());
                if(trial==null)throw new java.io.IOException("Invalid trial history");
                if(digest==null||digest.equals(trial.digest)){entries.add(e);labels.add(trialLabel(e,trial));}
            }
            AlertDialog.Builder builder=new AlertDialog.Builder(this).setTitle(tr("Draft test history")+" ("+entries.size()+")")
                .setNegativeButton(tr("Close"),null).setNeutralButton(tr(digest==null?"Current construction only":"All test results"),(x,y)->showTrialHistory(digest==null));
            if(entries.isEmpty())builder.setMessage(tr("No matching test results"));
            else builder.setItems(labels.toArray(new String[0]),(x,i)->trialHistoryDetail(entries.get(i),digest));
            builder.show();
        }catch(java.io.IOException ex){libraryFailure();}
    }
    private void trialHistoryDetail(NamedLibrary.Entry entry,String digest){
        if(!libraryAllowed(false))return;
        NamedLibrary.Trial trial=NamedLibrary.Trial.parse(entry.bytes());
        if(trial==null){libraryFailure();return;}
        new AlertDialog.Builder(this).setTitle(tr("Draft test result"))
            .setMessage(trialLabel(entry,trial)+"\n\n"+localizedDesignReport(trial.report.substring("DRAFT TRIAL1\n".length())))
            .setPositiveButton(tr("Compare test results"),(x,y)->trialComparePicker(entry))
            .setNegativeButton(tr("Back"),(x,y)->trialHistoryDialog(digest))
            .setNeutralButton(tr("Delete"),(x,y)->new AlertDialog.Builder(this).setMessage(tr("Delete this test result?"))
                .setPositiveButton(tr("Delete"),(a,b)->{
                    if(!libraryAllowed(false))return;
                    try{
                        LibraryStore store=LibraryStore.trialHistory(getFilesDir());NamedLibrary latest=store.read();
                        if(!NamedLibrary.sameSavedPayload(latest.find(entry.id),entry.bytes()))throw new java.io.IOException("Changed result");
                        store.write(latest.remove(entry.id));trialHistoryDialog(digest);
                    }catch(java.io.IOException|IllegalArgumentException ex){libraryFailure();}
                }).setNegativeButton(tr("Cancel"),null).show()).show();
    }
    private void trialComparePicker(NamedLibrary.Entry reference){
        if(!libraryAllowed(false))return;
        try{
            NamedLibrary history=LibraryStore.trialHistory(getFilesDir()).read();
            NamedLibrary.Trial first=NamedLibrary.Trial.parse(reference.bytes());
            if(first==null)throw new java.io.IOException("Invalid result");
            java.util.ArrayList<NamedLibrary.Trial> trials=new java.util.ArrayList<>();
            java.util.ArrayList<String> labels=new java.util.ArrayList<>();
            for(NamedLibrary.Entry e:history.search("",false)){
                if(e.id==reference.id)continue;
                NamedLibrary.Trial other=NamedLibrary.Trial.parse(e.bytes());
                if(other==null)throw new java.io.IOException("Invalid result");
                if(!first.comparable(other))continue;
                trials.add(other);labels.add(trialLabel(e,other));
            }
            AlertDialog.Builder builder=new AlertDialog.Builder(this).setTitle(tr("Compare test results")).setNegativeButton(tr("Cancel"),null);
            if(trials.isEmpty())builder.setMessage(tr("No other test results"));
            else builder.setItems(labels.toArray(new String[0]),(x,i)->{
                NamedLibrary.Trial second=trials.get(i);
                new AlertDialog.Builder(this).setTitle(tr("Compare test results"))
                    .setMessage(tr(first.digest.equals(second.digest)?"Same construction":"Different constructions")+"\n"+
                        tr(first.standard?"Standard drive v1 complete":"Free-drive test, not a standardized performance benchmark")+"\n\n"+
                        trialLabel(reference,first)+"\n→ "+labels.get(i)+"\n\n"+localizedDesignReport(first.compare(second)))
                    .setPositiveButton(tr("OK"),null).show();
            });
            builder.show();
        }catch(java.io.IOException ex){libraryFailure();}
    }
    private void startDraftTrial(){
        if(!inspectorContext())return;
        clearInput();
        new AlertDialog.Builder(this).setTitle(tr("Test current draft"))
            .setMessage(tr("Drive a disposable copy on the test yard. Your construction and selected map stay unchanged. Return to Garage to view the result or save."))
            .setPositiveButton(tr("Start run"),(d,w)->{
                if(!inspectorContext())return;
                modePending=true;editCommand("draft_trial_start","");
            }).setNeutralButton(tr("Standard test"),(d,w)->{
                if(!inspectorContext())return;
                chooseStandardSurface();
            }).setNegativeButton(tr("Cancel"),null).show();
    }
    private void chooseStandardSurface(){
        if(!inspectorContext())return;
        String[] names={"Asphalt","Grass","Gravel","Mud","Ice"};
        String[] profiles={"standard_v1","standard_v1_grass","standard_v1_gravel","standard_v1_mud","standard_v1_ice"};
        new AlertDialog.Builder(this).setTitle(tr("Standard test surface"))
            .setItems(tr(names),(d,i)->{
                if(!inspectorContext())return;
                modePending=true;editCommand("draft_trial_start",profiles[i]);
            }).setNegativeButton(tr("Cancel"),null).show();
    }
    private void workspaceMenu(){
        editorChoices("Workspace",new String[]{"Vehicle library","Quick save","Save blueprint as","Test current draft","View draft test result","Draft test history","Archive completed test","Recover draft","Clear construction","Construction diagnostics","Logic connections","Mission briefing","Map studio","Interactive lessons","Shared editor"},
            new Runnable[]{()->libraryMenu(),()->quickSaveVehicle(),()->saveNamedDialog(false),()->startDraftTrial(),()->editCommand("draft_trial_result",""),()->showTrialHistory(false),()->archiveCompletedTrial(),()->recoveryMenu(),
                ()->editCommand("clear",""),
                ()->editCommand("design_stats",""),()->editCommand("logic_graph",""),()->editCommand("map_briefing",""),()->openMapStudio(),()->lessonMenu(),()->sharedEditorMenu()},false);
    }
    private void mapToolMenu(){
        if(!editing||!mapEditing||modePending||paused)return;
        closePartBrowser();closeInspector();clearInput();
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        LinearLayout filters=new LinearLayout(this);
        Spinner category=new Spinner(this);category.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,tr(EditorUiState.MapTool.CATEGORIES)));
        category.setContentDescription(tr("Map tool category"));filters.addView(category,new LinearLayout.LayoutParams(0,-2,1));
        EditText search=new EditText(this);search.setSingleLine(true);search.setHint(tr("Search map tools"));
        search.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(128)});
        search.setImeOptions(android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI);filters.addView(search,new LinearLayout.LayoutParams(0,-2,1));
        form.addView(filters);
        ListView list=new ListView(this);form.addView(list,new LinearLayout.LayoutParams(-1,0,1));
        java.util.ArrayList<EditorUiState.MapTool> visible=new java.util.ArrayList<>();
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Map tools")).setView(form).setNegativeButton(tr("Close"),null).create();
        android.widget.BaseAdapter adapter=new android.widget.BaseAdapter(){
            public int getCount(){return visible.size();}
            public Object getItem(int i){return visible.get(i);}
            public long getItemId(int i){return i;}
            public View getView(int i,View old,android.view.ViewGroup parent){
                TextView text=old instanceof TextView?(TextView)old:new TextView(NativeActivity.this);
                EditorUiState.MapTool tool=visible.get(i);
                boolean active=mapStatusModel!=null&&tool.active(mapStatusModel.tool);
                text.setText((active?"● ":"")+tr(tool.label)+"  ·  "+tr(EditorUiState.MapTool.CATEGORIES[tool.category]));
                text.setTextColor(active?0xffa4efbb:CvPalette.TEXT);text.setTextSize(15);text.setPadding(dp(8),dp(6),dp(8),dp(6));text.setMinHeight(dp(48));return text;
            }
        };
        list.setAdapter(adapter);
        Runnable refresh=()->{visible.clear();visible.addAll(EditorUiState.MapTool.filter(category.getSelectedItemPosition(),search.getText().toString(),this::tr));adapter.notifyDataSetChanged();};
        category.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){
            public void onItemSelected(android.widget.AdapterView<?> p,View v,int i,long id){refresh.run();}
            public void onNothingSelected(android.widget.AdapterView<?> p){}
        });
        search.addTextChangedListener(new android.text.TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){refresh.run();}
            public void afterTextChanged(android.text.Editable e){}
        });
        list.setOnItemClickListener((parent,v,i,id)->{
            if(!editing||!mapEditing||modePending||paused||i>=visible.size())return;
            EditorUiState.MapTool tool=visible.get(i);dialog.dismiss();
            if(tool.command.equals("coordinates"))mapPlacementCoordinates(false);
            else if(tool.command.equals("brush_coordinates"))mapPlacementCoordinates(true);
            else if(tool.command.equals("view"))mapViewTools();
            else editCommand(tool.command,tool.payload);
        });
        refresh.run();dialog.show();
        if(dialog.getWindow()!=null){
            dialog.getWindow().setLayout(Math.min(hud.getWidth(),dp(640)),Math.max(dp(180),hud.getHeight()-dp(24)));
            dialog.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN|WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
        }
    }
    private void mapViewTools(){
        editorChoices("Map camera and grid",new String[]{"Fit map","Top view","Focus spawn","Focus selection","Pan west","Pan east","Pan north","Pan south","Toggle terrain grid","Refine terrain grid","Water regions","Clear vegetation"},
            new Runnable[]{()->editCommand("map_view","fit"),()->editCommand("map_view","top"),()->editCommand("map_view","spawn"),
                ()->editCommand("map_view","selection"),()->editCommand("map_view","west"),()->editCommand("map_view","east"),
                ()->editCommand("map_view","north"),()->editCommand("map_view","south"),()->editCommand("map_view","grid"),
                ()->editCommand("map_refine_get",""),()->editCommand("map_water_get",""),()->editCommand("map_plants_get","")},true);
    }
    private void clearVegetationDialog(String raw){
        String[] parts=raw.split("\\t",-1);
        if(parts.length!=2||!parts[0].matches("[0-9]{1,20}"))return;
        try{
            int count=Integer.parseInt(parts[1]);if(count<0||count>384)return;
            new AlertDialog.Builder(this).setTitle(tr("Clear vegetation"))
                .setMessage(tr("Remove all plant placements? Undo is available.")+" ("+count+")")
                .setPositiveButton(tr("Apply"),(d,w)->{
                    if(editing&&mapEditing&&!modePending&&!paused)editCommand("map_plants_clear",parts[0]);
                }).setNegativeButton(tr("Cancel"),null).show();
        }catch(NumberFormatException ignored){}
    }
    private void waterRegionDialog(String raw){
        String[] rows=raw.split("\\n",-1);
        if(rows.length<1||rows.length>5||!rows[0].matches("[0-9]{1,20}"))return;
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        TextView help=new TextView(this);
        help.setText(tr("Up to four regions. One line: minimum X, minimum Z, maximum X, maximum Z, water level (m), separated by spaces. Use decimal points. Empty text removes water. Water applies approximate buoyancy and drag to solid collision shapes."));
        form.addView(help);
        EditText regions=new EditText(this);regions.setSingleLine(false);
        regions.setInputType(android.text.InputType.TYPE_CLASS_TEXT|android.text.InputType.TYPE_TEXT_FLAG_MULTI_LINE|android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        regions.setMinLines(4);
        regions.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(2048)});
        StringBuilder initial=new StringBuilder();
        for(int i=1;i<rows.length;i++){
            if(rows[i].split("\\t",-1).length!=5)return;
            if(i>1)initial.append('\n');
            initial.append(rows[i].replace('\t',' '));
        }
        regions.setText(initial.toString());form.addView(regions);
        TextView note=new TextView(this);form.addView(note);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Water regions")).setView(form)
            .setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!editing||!mapEditing||modePending||paused){dialog.dismiss();return;}
            try{
                org.json.JSONArray payload=new org.json.JSONArray().put(rows[0]);
                String input=regions.getText().toString().trim();
                if(!input.isEmpty())for(String row:input.split("\\n",-1)){
                    String line=row.trim();if(line.isEmpty())continue;
                    String[] values=line.split("\\s+");
                    if(values.length!=5||payload.length()>=5)throw new NumberFormatException();
                    org.json.JSONArray region=new org.json.JSONArray();
                    for(String value:values){
                        double n=Double.parseDouble(value);
                        if(!Double.isFinite(n))throw new NumberFormatException();
                        region.put(n);
                    }
                    payload.put(region);
                }
                dialog.dismiss();editCommand("map_water_checked",payload.toString());
            }catch(NumberFormatException|org.json.JSONException ex){note.setText(tr("Invalid water regions"));}
        });
    }
    private void terrainRefinementDialog(String raw){
        String[] parts=raw.split("\\t",-1);
        if(parts.length!=4||!parts[0].matches("[0-9]{1,20}"))return;
        try{
            int nx=Integer.parseInt(parts[1]),nz=Integer.parseInt(parts[2]);
            double spacing=Double.parseDouble(parts[3]);
            if(nx<2||nx>33||nz<2||nz>33||!Double.isFinite(spacing)||spacing<0.5||spacing>10)return;
            String summary=nx+" × "+nz+" → "+(2*nx-1)+" × "+(2*nz-1)+"\n"+
                Double.toString(spacing)+" → "+Double.toString(spacing/2)+" m\n\n"+
                tr("Keeps the existing terrain shape and objects. Enables finer sculpting and painting. Uses more memory; edited official maps become custom maps. Undo is available.");
            new AlertDialog.Builder(this).setTitle(tr("Refine terrain grid")).setMessage(summary)
                .setPositiveButton(tr("Apply"),(d,w)->{
                    if(editing&&mapEditing&&!modePending&&!paused)editCommand("map_refine_checked",parts[0]);
                }).setNegativeButton(tr("Cancel"),null).show();
        }catch(NumberFormatException ignored){}
    }
    private void mapTransformDialog(String raw){
        EditorUiState.MapTransform model=EditorUiState.MapTransform.parse(raw);
        if(model==null){editorMessage("Invalid map transform");return;}
        clearInput();
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        TextView help=new TextView(this);help.setText(tr(model.mask==8?"Linked object: only copying is available":"Choose a transform, then tap a destination or enter coordinates."));form.addView(help);
        ScrollView scroll=new ScrollView(this);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Transform selection")+" #"+model.id).setView(scroll).setNegativeButton(tr("Cancel"),null).create();
        for(int i=0;i<4;i++){
            final int mode=i;
            Button action=menuButton(model.label(mode),()->{
                if(!editing||!mapEditing||modePending||paused||!model.enabled(mode)){dialog.dismiss();return;}
                dialog.dismiss();editCommand("map_transform_checked",model.payload(mode));
            },false);
            action.setEnabled(model.enabled(mode));form.addView(action,new LinearLayout.LayoutParams(-1,-2));
        }
        dialog.show();
    }
    private void mapPlacementCoordinates(boolean brush){
        if(!editing||!mapEditing||modePending||paused)return;
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        final boolean linkAnchor=!brush&&mapStatusModel!=null&&EditorUiState.MapHud.linkTool(mapStatusModel.tool);
        final boolean moving=!brush&&mapStatusModel!=null&&"move_object".equals(mapStatusModel.tool);
        final boolean rotating=!brush&&mapStatusModel!=null&&"rotate_object".equals(mapStatusModel.tool);
        final boolean scaling=!brush&&mapStatusModel!=null&&"scale_object".equals(mapStatusModel.tool);
        final boolean copying=!brush&&mapStatusModel!=null&&"copy_object".equals(mapStatusModel.tool);
        TextView help=new TextView(this);help.setText(tr(brush?"Choose a terrain brush first. Set X and Z to apply one stroke.":linkAnchor?"Tap the first body, then set X and Z for a fixed terrain anchor.":moving?"Tap a map object, then set destination X and Z (0.5 m snap).":rotating?"Tap a map object, then set a direction point X and Z (15 degree snap).":scaling?"Tap a map object, then set a radius point X and Z. Mass and center stay fixed.":copying?"Tap a map object, then set copy X and Z. External links are not copied.":"Choose an object or objective tool first. Set X and Z on terrain, then confirm placement."));form.addView(help);
        EditText[] fields=new EditText[2];
        for(int i=0;i<2;i++){
            TextView label=new TextView(this);label.setText(tr(i==0?"X (m)":"Z (m)"));form.addView(label);
            fields[i]=new EditText(this);fields[i].setSingleLine(true);fields[i].setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
            EditorUiState.MapHud current=mapStatusModel;
            fields[i].setText(!brush&&current!=null&&current.stage!=0?java.math.BigDecimal.valueOf(i==0?current.x:current.z).toPlainString():"0");form.addView(fields[i]);
        }
        TextView note=new TextView(this);form.addView(note);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr(brush?"Brush coordinates":"Placement coordinates")).setView(form).setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!editing||!mapEditing||modePending||paused){dialog.dismiss();return;}
            try{
                double x=Double.parseDouble(fields[0].getText().toString().trim()),z=Double.parseDouble(fields[1].getText().toString().trim());
                if(!Double.isFinite(x)||!Double.isFinite(z)||Math.abs(x)>1000||Math.abs(z)>1000)throw new NumberFormatException();
                dialog.dismiss();editCommand(brush?"map_brush_at":"map_stage_at","["+x+","+z+"]");
            }catch(NumberFormatException ex){note.setText(tr("Invalid map placement coordinates"));}
        });
    }
    private void mapBridgesDialog(String message,int selectedId){
        SelectionInspector.MapBridges model=SelectionInspector.MapBridges.parse(message);
        if(model==null){editorMessage("Invalid bridge settings");return;}
        clearInput();
        if(selectedId!=0){
            for(SelectionInspector.MapBridges.Item item:model.items)if(item.id==selectedId){mapBridgeSettings(model,item);return;}
            editorMessage("Invalid map selection");return;
        }
        String[] names=new String[model.items.size()];
        for(int i=0;i<names.length;i++){
            SelectionInspector.MapBridges.Item item=model.items.get(i);double[] v=item.values;
            names[i]=(item.has(SelectionInspector.MapBridges.SELECTED)?"● ":"")+tr("Bridge")+" #"+item.id+" · "+
                tr("Bridge segments")+": "+(int)v[6]+" · "+tr("Bridge span (m)")+": "+briefNumber(Double.toString(Math.hypot(v[3]-v[0],v[5]-v[2])));
        }
        AlertDialog.Builder list=new AlertDialog.Builder(this).setTitle(tr("Bridge inspector")).setNegativeButton(tr("Close"),null)
            .setNeutralButton(tr("Refresh"),(d,w)->editCommand("map_bridges_ui",""));
        if(names.length==0)list.setMessage(tr("No bridges"));
        else list.setItems(names,(d,i)->mapBridgeSettings(model,model.items.get(i)));
        list.show();
    }
    private void mapBridgeSettings(SelectionInspector.MapBridges model,SelectionInspector.MapBridges.Item item){
        if(!editing||!mapEditing||modePending||paused)return;
        String[] labels={"Start X (m)","Start Y (m)","Start Z (m)","End X (m)","End Y (m)","End Z (m)",
            "Bridge segments","Deck width (m)","Deck thickness (m)","Segment mass (kg)","Pin break impulse",
            "Cable height (m)","Cable slack ratio","Cable break impulse"};
        String[] bounds={"−1000 … 1000","−100 … 100","−1000 … 1000","−1000 … 1000","−100 … 100","−1000 … 1000",
            "2 … 32","0.2 … 10","0.1 … 2","0.1 … 100000","> 0","0 … 10","1 … 1.5","> 0"};
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        TextView help=new TextView(this);help.setText(tr("Bridge ends must be level; zero cable height disables cables."));form.addView(help);
        if(item.has(SelectionInspector.MapBridges.REFERENCED)){
            TextView warning=new TextView(this);warning.setText(tr("Referenced bridge: geometry and segment count are locked"));form.addView(warning);
        }
        EditText[] fields=new EditText[14];
        for(int i=0;i<fields.length;i++){
            TextView label=new TextView(this);label.setText(tr(labels[i])+" ("+bounds[i]+")");form.addView(label);
            EditText field=new EditText(this);field.setSingleLine(true);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|
                (i==6?0:android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL)|(i<6?android.text.InputType.TYPE_NUMBER_FLAG_SIGNED:0));
            field.setText(i==6?Integer.toString((int)item.values[i]):Double.toString(item.values[i]));field.setEnabled(item.editable(i));form.addView(field);fields[i]=field;
        }
        TextView note=new TextView(this);form.addView(note);
        ScrollView scroll=new ScrollView(this);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Bridge inspector")+" #"+item.id).setView(scroll)
            .setPositiveButton(tr("Apply"),null).setNeutralButton(tr("Select on map"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_NEUTRAL).setOnClickListener(v->{
            dialog.dismiss();if(editing&&mapEditing&&!modePending&&!paused)editCommand("map_bridge_select",model.selection(item));
        });
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!editing||!mapEditing||modePending||paused){dialog.dismiss();return;}
            try{
                double[] next=item.values.clone();
                for(int i=0;i<next.length;i++)if(item.editable(i))next[i]=Double.parseDouble(fields[i].getText().toString().trim());
                String payload=model.payload(item,next);dialog.dismiss();editCommand("map_bridge_checked",payload);
            }catch(IllegalArgumentException ex){note.setText(tr("Invalid bridge settings"));}
        });
    }
    private void mapObjectsDialog(String message,int selectedId){
        SelectionInspector.MapObjects model=SelectionInspector.MapObjects.parse(message);
        if(model==null){editorMessage("Invalid map object settings");return;}
        clearInput();
        if(selectedId!=0){
            for(SelectionInspector.MapObjects.Item item:model.items)if(item.id==selectedId){mapObjectSettings(model,item);return;}
            editorMessage("Invalid map selection");return;
        }
        String[] names=new String[model.items.size()];
        for(int i=0;i<names.length;i++){
            SelectionInspector.MapObjects.Item item=model.items.get(i);
            String kind=item.has(SelectionInspector.MapObjects.TARGET)?"Training target":item.has(SelectionInspector.MapObjects.MOVING)?"Moving platform":SelectionInspector.MapObjects.NAMES[item.kind];
            names[i]=(item.has(SelectionInspector.MapObjects.SELECTED)?"● ":"")+tr(kind)+" #"+item.id+"  ("+
                briefNumber(Double.toString(item.values[0]))+", "+briefNumber(Double.toString(item.values[1]))+", "+briefNumber(Double.toString(item.values[2]))+")";
        }
        AlertDialog.Builder list=new AlertDialog.Builder(this).setTitle(tr("Object inspector")).setNegativeButton(tr("Close"),null)
            .setNeutralButton(tr("Refresh"),(d,w)->editCommand("map_objects_ui",""));
        if(names.length==0)list.setMessage(tr("No map objects"));
        else list.setItems(names,(d,i)->mapObjectSettings(model,model.items.get(i)));
        list.show();
    }
    private void mapObjectSettings(SelectionInspector.MapObjects model,SelectionInspector.MapObjects.Item item){
        if(!editing||!mapEditing||modePending||paused)return;
        String[] labels={"X (m)","Y (m)","Z (m)","Half extent X (m)","Half extent Y (m)","Half extent Z (m)","Mass (kg)",
            "Travel X (m)","Travel Y (m)","Travel Z (m)","Motion period (s)","Target health","Target points"};
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        if(item.has(SelectionInspector.MapObjects.LINKED)){
            TextView warning=new TextView(this);warning.setText(tr("Linked object: position, size and rotation are locked"));form.addView(warning);
        }
        EditText[] fields=new EditText[13];
        for(int i=0;i<fields.length;i++){
            if(i>=7&&i<=10&&!item.has(SelectionInspector.MapObjects.MOVING)||i>=11&&!item.has(SelectionInspector.MapObjects.TARGET))continue;
            TextView label=new TextView(this);label.setText(tr(labels[i]));form.addView(label);
            EditText field=new EditText(this);field.setSingleLine(true);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|
                (i==12?0:android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL)|(i<3||i>=7&&i<=9?android.text.InputType.TYPE_NUMBER_FLAG_SIGNED:0));
            field.setText(Double.toString(item.values[i]));field.setEnabled(item.editable(i));form.addView(field);fields[i]=field;
        }
        EditText[] turns=new EditText[3];
        if(!item.has(SelectionInspector.MapObjects.LINKED)){
            TextView hint=new TextView(this);hint.setText(tr("Relative world-axis rotation: X then Y then Z. Each angle: -180 to 180 degrees."));form.addView(hint);
            String[] axes={"Turn X (deg)","Turn Y (deg)","Turn Z (deg)"};
            for(int i=0;i<turns.length;i++){
                TextView label=new TextView(this);label.setText(tr(axes[i]));form.addView(label);
                EditText angle=new EditText(this);angle.setSingleLine(true);angle.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
                angle.setText("0");form.addView(angle);turns[i]=angle;
            }
        }
        TextView note=new TextView(this);form.addView(note);
        ScrollView scroll=new ScrollView(this);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Object inspector")+" #"+item.id).setView(scroll)
            .setPositiveButton(tr("Apply"),null).setNeutralButton(tr("Select on map"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();
        dialog.getButton(AlertDialog.BUTTON_NEUTRAL).setOnClickListener(v->{
            dialog.dismiss();if(editing&&mapEditing&&!modePending&&!paused)editCommand("map_object_select",model.selection(item));
        });
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!editing||!mapEditing||modePending||paused){dialog.dismiss();return;}
            try{
                double[] next=item.values.clone();
                for(int i=0;i<fields.length;i++)if(fields[i]!=null&&item.editable(i))next[i]=Double.parseDouble(fields[i].getText().toString().trim());
                double[] rotation=new double[3];
                for(int i=0;i<turns.length;i++)if(turns[i]!=null)rotation[i]=Double.parseDouble(turns[i].getText().toString().trim());
                String payload=model.payload(item,next,rotation);dialog.dismiss();editCommand("map_object_checked",payload);
            }catch(IllegalArgumentException ex){note.setText(tr("Invalid map object settings"));}
        });
    }
    private void closePartBrowser(){
        if(partDock!=null&&hud!=null)hud.removeView(partDock);
        partDock=null;partSearchField=null;partExpandButton=null;partExpanded=false;
        AlertDialog filters=partFilterDialog;partFilterDialog=null;if(filters!=null)filters.dismiss();
        AlertDialog old=partDialog;partDialog=null;if(old!=null)old.dismiss();fitEditorControls();
    }
    private int partWidth(){
        int w=hud.getWidth()-hud.getPaddingLeft()-hud.getPaddingRight();
        int h=SelectionInspector.dockHeight(hud.getHeight()-hud.getPaddingTop()-hud.getPaddingBottom(),hudTop.getMeasuredHeight(),editorPanel.getMeasuredHeight(),dp(2));
        return HudMetrics.partWidth(w,h,dp(420),dp(150),dp(720),partExpanded);
    }
    private void layoutPartBrowser(){
        if(partDock==null)return;
        int width=partWidth();if(width==0){closePartBrowser();return;}
        int top=hudTop.getMeasuredHeight()+dp(4);
        int height=SelectionInspector.dockHeight(hud.getHeight()-hud.getPaddingTop()-hud.getPaddingBottom(),hudTop.getMeasuredHeight(),editorPanel.getMeasuredHeight(),dp(4));
        if(height<=0){closePartBrowser();return;}
        FrameLayout.LayoutParams old=(FrameLayout.LayoutParams)partDock.getLayoutParams();
        if(old.width!=width||old.height!=height||old.topMargin!=top){
            FrameLayout.LayoutParams lp=new FrameLayout.LayoutParams(width,height,Gravity.TOP|Gravity.LEFT);lp.topMargin=top;
            partDock.setLayoutParams(lp);
        }
    }
    private void partBrowser(){
        if(!inspectorContext())return;
        if(partDock!=null||partDialog!=null){closePartBrowser();return;}
        closeInspector();clearInput();
        if(cachedParts==null||cachedParts.parts.isEmpty())cachedParts=PartCatalog.parse(catalog());
        final PartCatalog parts=cachedParts;
        final java.util.Set<String> favorites=parts.validFavorites(prefs.getStringSet("construction_favorites",java.util.Collections.emptySet()));
        final java.util.List<String> recent=parts.recent(prefs.getString("construction_recent",""));
        final boolean docked=partWidth()>0;
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        form.setBackgroundColor(CvPalette.PANEL);form.setClickable(true);form.setFocusableInTouchMode(true);
        LinearLayout searchRow=new LinearLayout(this);searchRow.setGravity(Gravity.CENTER_VERTICAL);
        EditText search=new EditText(this);search.setSingleLine(true);search.setHint(tr("Search parts"));search.setText(partSearch);
        search.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(128)});
        search.setImeOptions(android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI);partSearchField=search;
        search.setOnFocusChangeListener((v,focused)->{if(focused)clearInput();});searchRow.addView(search,new LinearLayout.LayoutParams(0,-2,1));
        final Button filterButton=menuButton("Filters",()->{},false);
        filterButton.setTextSize(12);filterButton.setMinHeight(dp(48));filterButton.setMinimumHeight(dp(48));filterButton.setPadding(dp(4),dp(2),dp(4),dp(2));
        searchRow.addView(filterButton,new LinearLayout.LayoutParams(-2,-2));
        if(docked){
            partExpandButton=compactHudButton("Expand parts catalog",()->{
                partExpanded=!partExpanded;applyButtonLabel(partExpandButton,partExpanded?"Collapse parts catalog":"Expand parts catalog");layoutPartBrowser();
            },false);searchRow.addView(partExpandButton,compactHudParams("Expand parts catalog"));
            Button close=compactHudButton("Close parts catalog",()->closePartBrowser(),false);searchRow.addView(close,compactHudParams("Close parts catalog"));
        }
        form.addView(searchRow,new LinearLayout.LayoutParams(-1,-2));
        TextView hint=new TextView(this);hint.setTextColor(CvPalette.MUTED);hint.setTextSize(11);hint.setSingleLine(true);hint.setEllipsize(android.text.TextUtils.TruncateAt.END);form.addView(hint);
        GridView list=new GridView(this);list.setNumColumns(GridView.AUTO_FIT);list.setColumnWidth(dp(148));list.setStretchMode(GridView.STRETCH_COLUMN_WIDTH);list.setHorizontalSpacing(dp(2));list.setVerticalSpacing(dp(2));form.addView(list,new LinearLayout.LayoutParams(-1,0,1));
        final java.util.ArrayList<PartCatalog.Part> visible=new java.util.ArrayList<>();
        final Runnable[] refresh=new Runnable[1];
        java.util.function.Consumer<PartCatalog.Part> choose=p->{
            if(!inspectorContext())return;
            java.util.List<String> updated=parts.remember(recent,p.id);recent.clear();recent.addAll(updated);
            prefs.edit().putString("construction_recent",android.text.TextUtils.join(",",recent)).apply();
            search.clearFocus();form.requestFocus();
            ((android.view.inputmethod.InputMethodManager)getSystemService(INPUT_METHOD_SERVICE)).hideSoftInputFromWindow(search.getWindowToken(),0);
            if(!docked||!partPinned||partExpanded)closePartBrowser();else refresh[0].run();
            editCommand("part",p.id);
        };
        android.widget.BaseAdapter adapter=new android.widget.BaseAdapter(){
            public int getCount(){return visible.size();}
            public Object getItem(int position){return visible.get(position);}
            public long getItemId(int position){return position;}
            public View getView(int position,View convert,android.view.ViewGroup parent){
                PartCatalog.Part part=visible.get(position);
                LinearLayout row;
                TextView details;Button star;
                if(convert==null){
                    row=new LinearLayout(NativeActivity.this);row.setGravity(Gravity.CENTER_VERTICAL);row.setPadding(dp(4),dp(2),dp(4),dp(2));
                    details=new TextView(NativeActivity.this);details.setTextColor(CvPalette.TEXT);details.setTextSize(12);details.setMinHeight(dp(48));details.setGravity(Gravity.CENTER_VERTICAL);
                    row.addView(details,new LinearLayout.LayoutParams(0,-2,1));
                    star=new Button(NativeActivity.this);star.setTextSize(23);star.setMinWidth(0);star.setMinimumWidth(dp(48));star.setMinimumHeight(dp(48));
                    row.addView(star,new LinearLayout.LayoutParams(dp(48),-2));row.setTag(new View[]{details,star});
                }else{row=(LinearLayout)convert;View[] views=(View[])row.getTag();details=(TextView)views[0];star=(Button)views[1];}
                details.setText(tr(part.name)+"\n"+part.dimensions+" · "+new java.text.DecimalFormat("0.##").format(part.mass)+" kg");
                details.setContentDescription(tr(part.name)+" · "+tr(part.category)+" · "+part.dimensions+" · "+part.mass+" kg");
                details.setOnClickListener(v->choose.accept(part));
                boolean favorite=favorites.contains(part.id);star.setText(favorite?"★":"☆");star.setContentDescription(tr(favorite?"Remove from favorites":"Add to favorites")+" — "+tr(part.name));
                CvUiStyle.button(star,dp(8),dp(1),255,favorite,false);
                star.setOnClickListener(v->{
                    if(!favorites.remove(part.id))favorites.add(part.id);
                    prefs.edit().putStringSet("construction_favorites",new java.util.HashSet<>(favorites)).apply();refresh[0].run();
                });
                return row;
            }
        };
        list.setAdapter(adapter);
        refresh[0]=()->{
            partSearch=search.getText().toString();
            int active=SelectionInspector.filterCount(partCategory,partSort,partFavoritesOnly);
            filterButton.setText(tr("Filters")+(active>0?" ("+active+")":""));
            visible.clear();visible.addAll(parts.filter(partCategory,partSearch,favorites,recent,this::tr,partFavoritesOnly,partSort));adapter.notifyDataSetChanged();
            hint.setText(visible.isEmpty()?tr("No matching parts"):tr(PartCatalog.CATEGORIES[Math.max(0,Math.min(partCategory,PartCatalog.CATEGORIES.length-1))])+" · "+visible.size()+"/"+parts.parts.size());
        };
        search.addTextChangedListener(new android.text.TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){refresh[0].run();}
            public void afterTextChanged(android.text.Editable e){}
        });
        filterButton.setOnClickListener(v->{
            if(!inspectorContext()||partFilterDialog!=null)return;
            search.clearFocus();form.requestFocus();
            ((android.view.inputmethod.InputMethodManager)getSystemService(INPUT_METHOD_SERVICE)).hideSoftInputFromWindow(search.getWindowToken(),0);
            LinearLayout options=new LinearLayout(this);options.setOrientation(LinearLayout.VERTICAL);options.setPadding(dp(12),dp(4),dp(12),dp(4));
            menuNote(options,"Part category");
            Spinner filter=new Spinner(this);filter.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,tr(PartCatalog.CATEGORIES)));
            filter.setSelection(Math.max(0,Math.min(PartCatalog.CATEGORIES.length-1,partCategory)));filter.setContentDescription(tr("Part category"));options.addView(filter,new LinearLayout.LayoutParams(-1,dp(48)));
            menuNote(options,"Sort parts");
            Spinner order=new Spinner(this);order.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,tr(PartCatalog.SORTS)));
            order.setSelection(PartCatalog.normalizeSort(partSort));order.setContentDescription(tr("Sort parts"));options.addView(order,new LinearLayout.LayoutParams(-1,dp(48)));
            CheckBox only=new CheckBox(this);only.setText(tr("Favorites only"));only.setChecked(partFavoritesOnly);only.setMinimumHeight(dp(48));options.addView(only);
            CheckBox pin=new CheckBox(this);pin.setText(tr("Keep open"));pin.setChecked(partPinned);pin.setMinimumHeight(dp(48));if(docked)options.addView(pin);
            ScrollView filterScroll=new ScrollView(this);filterScroll.addView(options);
            AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Filters")).setView(filterScroll)
                .setPositiveButton(tr("Apply"),(d,w)->{
                    if(!inspectorContext()||partSearchField!=search)return;
                    partCategory=filter.getSelectedItemPosition();partSort=PartCatalog.normalizeSort(order.getSelectedItemPosition());partFavoritesOnly=only.isChecked();
                    if(docked){partPinned=pin.isChecked();prefs.edit().putBoolean("construction_palette_pin",partPinned).apply();}
                    refresh[0].run();
                }).setNeutralButton(tr("Reset filters"),(d,w)->{
                    if(!inspectorContext()||partSearchField!=search)return;
                    partCategory=0;partSort=0;partFavoritesOnly=false;search.setText("");refresh[0].run();
                }).setNegativeButton(tr("Cancel"),null).create();
            partFilterDialog=dialog;dialog.setOnDismissListener(d->{if(partFilterDialog==dialog)partFilterDialog=null;});
            dialog.show();
        });
        list.setOnItemClickListener((parent,v,position,id)->{if(position<visible.size())choose.accept(visible.get(position));});
        refresh[0].run();
        if(docked){
            partDock=form;hud.addView(form,new FrameLayout.LayoutParams(partWidth(),dp(180),Gravity.TOP|Gravity.LEFT));layoutPartBrowser();fitEditorControls();form.requestFocus();
        }else{
            AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Browse parts")).setView(form).setNegativeButton(tr("Close"),null).create();
            partDialog=dialog;dialog.setOnDismissListener(d->{if(partDialog==dialog){partDialog=null;partSearchField=null;fitEditorControls();}});
            dialog.show();android.view.Window window=dialog.getWindow();
            if(window!=null){
                window.setLayout(-1,Math.max(dp(180),hud.getHeight()-dp(24)));
                window.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN|WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
            }
            form.requestFocus();
        }
    }
    // Discrete world-axis rotations: the diagram and buttons use the native
    // orientation table. The numeric picker remains an accessible fallback.
    private final class OrientationControl extends LinearLayout {
        private final NumberPicker index;
        OrientationControl(int initial){
            super(NativeActivity.this);setOrientation(VERTICAL);
            if(orientationTable==null)orientationTable=EditorUiState.Orientations.parse(orientationCatalog());
            TextView label=new TextView(NativeActivity.this);label.setText(tr("Spatial orientation"));label.setTextColor(CvPalette.TEXT);addView(label);
            index=new NumberPicker(NativeActivity.this);index.setMinValue(0);index.setMaxValue(23);index.setValue(initial);
            index.setContentDescription(tr("Spatial orientation"));
            if(orientationTable==null){addView(index);return;}
            final EditorUiState.Orientations table=orientationTable;
            LinearLayout preview=new LinearLayout(NativeActivity.this);preview.setGravity(Gravity.CENTER_VERTICAL);
            View axes=new View(NativeActivity.this){
                private final android.graphics.Paint paint=new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG);
                @Override protected void onDraw(android.graphics.Canvas canvas){
                    super.onDraw(canvas);
                    int[] basis=table.basis(index.getValue());
                    float cx=getWidth()*0.5f,cy=getHeight()*0.5f,scale=Math.min(getWidth(),getHeight())*0.30f;
                    int[] colors={0xfff0786e,0xff75d49a,0xff72b6ff};
                    String[] names={"X","Y","Z"};
                    paint.setStrokeWidth(dp(3));paint.setTextSize(dp(14));paint.setTypeface(Typeface.DEFAULT_BOLD);
                    for(int i=0;i<3;i++){
                        int x=basis[i*3],y=basis[i*3+1],z=basis[i*3+2];
                        float ex=cx+scale*(0.866f*x-0.866f*z),ey=cy+scale*(0.5f*x-y+0.5f*z);
                        paint.setColor(colors[i]);canvas.drawLine(cx,cy,ex,ey,paint);
                        canvas.drawCircle(ex,ey,dp(3),paint);canvas.drawText(names[i],ex+dp(4),ey-dp(3),paint);
                    }
                }
            };
            TextView description=new TextView(NativeActivity.this);description.setTextColor(CvPalette.MUTED);
            Runnable refresh=()->{
                int[] basis=table.basis(index.getValue());StringBuilder text=new StringBuilder();
                String[] names={"X","Y","Z"};
                for(int i=0;i<3;i++){
                    if(i>0)text.append(" · ");
                    for(int j=0;j<3;j++)if(basis[i*3+j]!=0)text.append(names[i]).append("→").append(basis[i*3+j]>0?"+":"−").append(names[j]);
                }
                description.setText(text);axes.setContentDescription(text);axes.invalidate();
            };
            preview.addView(axes,new LinearLayout.LayoutParams(0,dp(128),1));preview.addView(index,new LinearLayout.LayoutParams(-2,-2));addView(preview);addView(description);
            index.setOnValueChangedListener((picker,old,value)->refresh.run());
            for(int i=0;i<3;i++){
                final int axis=i;LinearLayout buttons=new LinearLayout(NativeActivity.this);
                for(int dir:new int[]{-1,1}){
                    final int direction=dir;String caption=new String[]{"X","Y","Z"}[i]+(dir<0?" −90°":" +90°");
                    Button button=menuButton(caption,()->{index.clearFocus();index.setValue(table.turn(index.getValue(),axis,direction));refresh.run();},false);
                    buttons.addView(button,new LinearLayout.LayoutParams(0,-2,1));
                }
                addView(buttons);
            }
            addView(menuButton("Reset orientation",()->{index.clearFocus();index.setValue(0);refresh.run();},false));refresh.run();
        }
        int getValue(){index.clearFocus();return index.getValue();}
    }
    private void placementDialog(String raw){
        EditorUiState.Placement state=EditorUiState.Placement.parse(raw);
        if(state==null){editorMessage("Invalid placement settings");return;}
        if(!inspectorContext())return;
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(12),dp(8),dp(12),dp(8));
        OrientationControl angles=new OrientationControl(state.orientation);form.addView(angles);
        NumberPicker layers=new NumberPicker(this);layers.setMinValue(0);layers.setMaxValue(16);layers.setValue(state.layer);layers.setWrapSelectorWheel(false);
        LinearLayout layerRow=new LinearLayout(this);layerRow.setGravity(Gravity.CENTER_VERTICAL);
        TextView layerLabel=new TextView(this);layerLabel.setText(tr("Placement layer"));layerLabel.setTextColor(CvPalette.TEXT);layerRow.addView(layerLabel,new LinearLayout.LayoutParams(0,-2,1));
        layers.setContentDescription(tr("Placement layer"));layerRow.addView(layers);form.addView(layerRow);
        CheckBox grid=new CheckBox(this);grid.setText(tr("Show construction grid"));grid.setChecked(state.grid);
        CheckBox mirror=new CheckBox(this);mirror.setText(tr("Mirror placement on X"));mirror.setChecked(state.mirror);
        CheckBox precise=new CheckBox(this);precise.setText(tr("Require placement preview"));precise.setChecked(state.precise);
        form.addView(grid);form.addView(mirror);form.addView(precise);
        TextView coords=new TextView(this);coords.setText(tr("Grid coordinates")+" (X/Z: −16…16; Y: 0…16)");coords.setTextColor(CvPalette.TEXT);form.addView(coords);
        LinearLayout row=new LinearLayout(this);EditText[] fields=new EditText[3];
        int[] positions={state.x,state.y,state.z};String[] axes={"X","Y","Z"};
        for(int i=0;i<3;i++){
            EditText field=new EditText(this);field.setSingleLine(true);field.setHint(axes[i]);field.setContentDescription(axes[i]);
            field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
            field.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(4)});
            field.setText(Integer.toString(positions[i]));field.setEnabled(state.part);fields[i]=field;row.addView(field,new LinearLayout.LayoutParams(0,-2,1));
        }
        form.addView(row);
        TextView note=new TextView(this);note.setTextColor(CvPalette.MUTED);
        note.setText(tr(state.part?"Preview coordinates stages a part without placing it.":"Choose a part first"));form.addView(note);
        ScrollView scroll=new ScrollView(this);scroll.addView(form);
        AlertDialog.Builder builder=new AlertDialog.Builder(this).setTitle(tr("Placement settings")).setView(scroll)
            .setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null);
        if(state.part)builder.setNeutralButton(tr("Preview coordinates"),null);
        AlertDialog dialog=builder.create();dialog.show();
        java.util.function.Consumer<Boolean> submit=stage->{
            if(!inspectorContext()){dialog.dismiss();return;}
            layers.clearFocus();int x=0,y=0,z=0;
            if(stage){
                int[] v=new int[3];boolean valid=true;
                for(int i=0;i<3;i++){
                    try{
                        v[i]=Integer.parseInt(fields[i].getText().toString().trim());
                        if(v[i]<(i==1?0:-16)||v[i]>16)throw new NumberFormatException();
                    }catch(NumberFormatException ex){fields[i].setError(tr("Invalid placement coordinates"));valid=false;}
                }
                if(!valid)return;
                x=v[0];y=v[1];z=v[2];
            }
            String payload=EditorUiState.Placement.payload(angles.getValue(),layers.getValue(),grid.isChecked(),mirror.isChecked(),precise.isChecked(),stage,x,y,z);
            dialog.dismiss();editCommand("placement_apply",payload);
        };
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->submit.accept(false));
        if(state.part)dialog.getButton(AlertDialog.BUTTON_NEUTRAL).setOnClickListener(v->submit.accept(true));
    }
    private void sharedEditorMenu(){
        if(!editing||mapEditing||modePending||paused)return;
        clearInput();editCommand("shared_ui","");
    }
    private void closeActiveRoomPanel(){
        if(activeRoomPanel!=null){AlertDialog old=activeRoomPanel;activeRoomPanel=null;old.dismiss();}
    }
    private void panelAction(LinearLayout body,String label,Runnable action,boolean primary,boolean enabled){
        Button b=menuButton(label,()->{closeActiveRoomPanel();action.run();},primary);b.setEnabled(enabled);
        LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);lp.setMargins(dp(4),dp(3),dp(4),dp(3));body.addView(b,lp);
    }
    private LinearLayout createRoomPanel(String title){
        closeActiveRoomPanel();clearInput();
        LinearLayout body=new LinearLayout(this);body.setOrientation(LinearLayout.VERTICAL);body.setPadding(dp(8),dp(4),dp(8),dp(8));
        ScrollView scroll=new ScrollView(this);scroll.addView(body);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr(title)).setView(scroll).setNegativeButton(tr("Close"),null).create();
        activeRoomPanel=dialog;dialog.setOnDismissListener(d->{if(activeRoomPanel==dialog)activeRoomPanel=null;});
        dialog.show();return body;
    }
    private void sharedConfirm(String message,String command){
        new AlertDialog.Builder(this).setMessage(tr(message)).setPositiveButton(tr("Continue"),(d,w)->{
            if(editing&&!mapEditing&&!paused&&!modePending)editCommand(command,"");
        }).setNegativeButton(tr("Cancel"),null).show();
    }
    private void showSharedWorkspace(String raw){
        ActiveRoom.Shared room=ActiveRoom.Shared.parse(raw);if(room==null)return;
        LinearLayout body=createRoomPanel("Shared vehicle editor");
        if(!room.active()){
            menuNote(body,"Private workspace — not connected");
            panelAction(body,"Host shared draft",()->sharedEditorDialog(true),true,true);
            panelAction(body,"Join shared draft",()->directRoomDialog(true,"",27853,false),false,true);
            panelAction(body,"Join shared editor from invitation",()->joinInvitationDialog(true),false,true);
            menuNote(body,"Room checkpoints");
            panelAction(body,"Host: restore saved room",()->sharedEditorDialog(true,true),false,true);
            panelAction(body,"Host: restore automatic checkpoint",()->sharedEditorDialog(true,true,true),false,true);
            return;
        }
        menuNote(body,tr(room.host()?"Host":"Guest")+" · "+tr(room.ready?"Connected":room.reconnecting?"Reconnecting":"Not connected"));
        menuNote(body,tr("Room revision")+": "+room.revision+" | "+tr("Local base")+": "+room.base);
        if(room.host())menuNote(body,tr("Participants")+": "+room.participants);
        if(room.pending)menuNote(body,"Waiting for room acknowledgment");
        if(room.pull)menuNote(body,"Pull required — preserve unpublished work");
        menuNote(body,room.status);
        panelAction(body,"Refresh room status",()->sharedEditorMenu(),false,true);
        menuNote(body,"Synchronization");
        panelAction(body,"Publish local edits",()->editCommand("shared_publish",""),true,room.publish());
        panelAction(body,"Merge independent edits",()->editCommand("shared_merge",""),false,room.publish());
        panelAction(body,"Pull latest (replace workspace)",()->sharedConfirm("Replace local workspace with the latest room revision? Unpublished changes will be lost.","shared_pull"),false,room.pullLatest());
        panelAction(body,room.automatic?"Disable automatic sync":"Enable automatic sync",()->editCommand("shared_auto",""),false,room.automatic||room.publish());
        if(room.host()){
            menuNote(body,"Host controls");
            panelAction(body,"Share shared editor invitation",()->editCommand("shared_invitation",""),false,room.ready);
            panelAction(body,"Host: undo published revision",()->sharedConfirm("Change the shared room history? All participants receive a new revision. Local workspaces remain unchanged until pulled.","shared_undo"),false,room.ready);
            panelAction(body,"Host: redo published revision",()->sharedConfirm("Change the shared room history? All participants receive a new revision. Local workspaces remain unchanged until pulled.","shared_redo"),false,room.ready);
            panelAction(body,"Host: save room checkpoint",()->new AlertDialog.Builder(this)
                .setMessage(tr("Save the published room draft? This replaces the previous room checkpoint, not your personal blueprints. Unpublished edits are excluded."))
                .setPositiveButton(tr("Save"),(d,w)->saveSharedRoom()).setNegativeButton(tr("Cancel"),null).show(),false,room.ready);
            panelAction(body,"Host: toggle automatic checkpoint",()->toggleAutoCheckpoint(),false,room.ready);
        }
        menuNote(body,"Leave room");
        panelAction(body,"Leave and keep local draft",()->sharedConfirm("Disconnect and keep this local workspace as your draft?","shared_keep"),false,true);
        panelAction(body,"Leave and restore original draft",()->sharedConfirm("Disconnect and discard workspace changes? Your original private draft will be restored.","shared_leave"),false,true);
    }
    private void showActiveGameRoom(String raw){
        ActiveRoom.Game room=ActiveRoom.Game.parse(raw);if(room==null)return;
        LinearLayout body=createRoomPanel("Current room");
        menuNote(body,tr(room.host?"Host":"Guest")+" · "+tr(room.status)+" · "+tr(room.mode()));
        if(room.capacity>0)menuNote(body,tr("Players")+": "+room.players.size()+"/"+room.capacity);
        else menuNote(body,"Waiting for room roster");
        if(room.competition>0){
            menuNote(body,tr("Round")+" "+room.round+" · "+tr(room.phaseLabel()));
            if(room.countdown>0)menuNote(body,tr("Start in")+" "+((room.countdown+119)/120)+" s");
            panelAction(body,room.voted()?"LAN cancel ready":"LAN ready / rematch",()->editCommand(room.voted()?"lan_unready":"lan_ready",""),true,room.canVote());
            panelAction(body,"LAN scoreboard",()->editCommand("lan_results",""),false,room.connected);
            panelAction(body,"LAN match history",()->editCommand("lan_history",""),false,room.connected);
        }
        panelAction(body,"Refresh room status",()->editCommand("lan_room_ui",""),false,true);
        if(room.competition==0&&!room.cooperative){
            menuNote(body,"Room layout");
            panelAction(body,"Save room layout as map",()->saveLanRoomLayout(),false,room.connected);
            panelAction(body,"Copy room layout JSON",()->captureRoomLayout(null,true),false,room.connected);
            if(room.host){
                panelAction(body,"Host world objects",()->lanSandboxMenu(true),false,room.connected);
                panelAction(body,"Disable guest building",()->editCommand("lan_build_deny",""),false,room.connected);
                panelAction(body,"Allow guest building",()->{
                    new AlertDialog.Builder(this).setMessage(tr("Allow all connected and future guests to place temporary world objects? Only the host can remove them."))
                        .setNegativeButton(tr("Cancel"),null).setPositiveButton(tr("Apply"),(d,w)->editCommand("lan_build_allow","")).show();
                },false,room.connected);
                panelAction(body,"Save constructed room layout",()->saveLanRoomLayout(true),false,room.connected);
                panelAction(body,"Copy constructed room JSON",()->captureRoomLayout(null,true,true),false,room.connected);
            }else{
                menuNote(body,room.guestBuild?"Guest building allowed":"Guest building disabled");
                if(room.buildStatus>0)menuNote(body,new String[]{"","Build request pending","Build request accepted","Build request refused"}[room.buildStatus]);
                panelAction(body,"Guest world objects",()->lanSandboxMenu(false),false,room.connected&&room.guestBuild&&room.buildStatus!=1);
                panelAction(body,"Synchronize constructed room layout",()->editCommand("lan_layout_sync",""),false,room.connected);
                panelAction(body,"Save constructed room layout",()->saveLanRoomLayout(true),false,room.connected);
                panelAction(body,"Copy constructed room JSON",()->captureRoomLayout(null,true,true),false,room.connected);
            }
        }
        menuNote(body,"Players");
        for(ActiveRoom.Player player:room.players){
            String name="#"+player.id+(player.id==room.local?" · "+tr("You"):"")+(player.team>0?" · "+tr("Team")+" "+player.team:"");
            String state=player.detached?"Reconnecting":player.ready?"Ready":"Not ready";
            menuNote(body,name+" | "+tr(state));
            if(room.admin()&&room.competition==0&&!room.cooperative&&player.id!=room.local){
                panelAction(body,tr(player.canBuild?"Disable player building":"Allow player building")+" #"+player.id,()->{
                    if(!editing&&!paused&&!modePending)editCommand(player.canBuild?"lan_build_player_deny":"lan_build_player_allow",Integer.toString(player.id));
                },false,true);
            }
            if(room.canKick(player))panelAction(body,tr("Remove player")+" #"+player.id,()->new AlertDialog.Builder(this)
                .setMessage(tr("Remove player without reconnect reservation?")+" #"+player.id)
                .setPositiveButton(tr("Remove"),(d,w)->{if(!editing&&!paused&&!modePending)editCommand("lan_kick",Integer.toString(player.id));})
                .setNegativeButton(tr("Cancel"),null).show(),false,true);
        }
        if(room.admin()){
            menuNote(body,"Host controls");
            panelAction(body,room.lock==1?"Unlock admission":"Lock admission",()->editCommand(room.lock==1?"lan_unlock":"lan_lock",""),false,true);
            panelAction(body,"Share LAN invitation",()->editCommand("lan_invitation",""),false,room.lock==0);
            panelAction(body,"Local room administration",()->editCommand("lan_admin",""),false,true);
        }
        panelAction(body,"Leave room",()->menuGarage(()->{}),false,true);
    }
    private void sharedEditorDialog(boolean host){sharedEditorDialog(host,false);}
    private AtomicFile sharedRoomFile(){return new AtomicFile(new File(getFilesDir(),"native-shared-room.json"));}
    private AtomicFile autoRoomFile(){return new AtomicFile(new File(getFilesDir(),"native-shared-room-auto.bin"));}
    private void stopAutoCheckpoint(){
        autoCheckpoint=false;autoCheckpointSaved=0;autoCheckpointDue=0;autoCheckpointGeneration.incrementAndGet();
    }
    private void toggleAutoCheckpoint(){
        if(handle==0||paused)return;
        long h=handle;
        new AlertDialog.Builder(this).setMessage("Toggle automatic checkpoints for this hosted room? Enabling replaces the previous automatic checkpoint after a successful save. Manual checkpoints are separate. Only published edits and room history are saved.")
            .setPositiveButton(tr("Toggle"),(d,n)->view.queueEvent(()->{
                if(autoCheckpoint){stopAutoCheckpoint();runOnUiThread(()->editorMessage("Automatic checkpoint OFF"));return;}
                if(sharedRoomRevision(h)==0){runOnUiThread(()->editorMessage("Only the active host can enable checkpoints"));return;}
                autoCheckpointGeneration.incrementAndGet();autoCheckpointSaved=0;autoCheckpointDue=0;autoCheckpoint=true;
                pollAutoCheckpoint(h,true);runOnUiThread(()->editorMessage("Automatic checkpoint ON"));
            })).setNegativeButton(tr("Cancel"),null).show();
    }
    // Called on GL owner thread, or after GLSurfaceView has paused.
    // One background write in flight, no unbounded write queue.
    private void pollAutoCheckpoint(long h,boolean force){
        if(!autoCheckpoint||h==0)return;
        long now=android.os.SystemClock.elapsedRealtime();
        if(!force&&now<autoCheckpointDue)return;
        autoCheckpointDue=now+2000;
        long generation=autoCheckpointGeneration.get();
        if(autoCheckpointCompletedGeneration==generation)autoCheckpointSaved=autoCheckpointCompletedRevision;
        long revision=sharedRoomRevision(h);
        if(revision==0||revision==autoCheckpointSaved||!autoCheckpointBusy.compareAndSet(false,true))return;
        byte[] data=exportSharedRoom(h);
        if(data==null){autoCheckpointBusy.set(false);return;}
        new Thread(()->{
            boolean saved=false;
            try{
                synchronized(autoCheckpointLock){
                    AtomicFile file=autoRoomFile();FileOutputStream stream=null;
                    try{stream=file.startWrite();stream.write(data);file.finishWrite(stream);saved=true;}
                    catch(java.io.IOException e){if(stream!=null)file.failWrite(stream);}
                }
                if(saved){autoCheckpointCompletedRevision=revision;autoCheckpointCompletedGeneration=generation;}
                else runOnUiThread(()->{if(!isDestroyed()&&autoCheckpointGeneration.get()==generation)editorMessage("Automatic checkpoint failed; will retry");});
            }finally{autoCheckpointBusy.set(false);}
        },"CV-room-checkpoint").start();
    }
    private void saveSharedRoom(){
        if(!editing||mapEditing||handle==0||paused||modePending)return;
        long h=handle;
        view.queueEvent(()->{
            byte[] data=exportSharedRoom(h);
            runOnUiThread(()->{
                if(isDestroyed()||isFinishing())return;
                if(data==null){editorMessage("Only the active host can save a room checkpoint");return;}
                AtomicFile file=sharedRoomFile();FileOutputStream stream=null;
                try{stream=file.startWrite();stream.write(data);file.finishWrite(stream);editorMessage("Published room checkpoint saved");}
                catch(java.io.IOException e){if(stream!=null)file.failWrite(stream);editorMessage("Room checkpoint save failed");}
            });
        });
    }
    private void loadSharedRoom(int port,String invitation,boolean automatic){
        if(!editing||mapEditing||handle==0||paused||modePending)return;
        ++sharedInvitationGeneration;
        if(automatic&&autoCheckpointBusy.get()){editorMessage("Automatic checkpoint write in progress");return;}
        try(java.io.FileInputStream stream=(automatic?autoRoomFile():sharedRoomFile()).openRead()){
            java.io.ByteArrayOutputStream bytes=new java.io.ByteArrayOutputStream();byte[] chunk=new byte[4096];int n;
            while((n=stream.read(chunk))!=-1){if(bytes.size()+n>ROOM_CHECKPOINT_LIMIT){editorMessage("Room checkpoint too large");return;}bytes.write(chunk,0,n);}
            byte[] data=bytes.toByteArray();long h=handle;
            view.queueEvent(()->{
                boolean ok=restoreSharedRoom(h,data,port,invitation);
                runOnUiThread(()->editorMessage(ok?"Saved draft hosted in a new room; guests must join again":"Restore failed: invalid checkpoint, occupied port or active room"));
            });
        }catch(java.io.IOException e){editorMessage("No readable room checkpoint");}
    }
    private void sharedEditorDialog(boolean host,boolean restore){sharedEditorDialog(host,restore,false);}
    private void sharedEditorDialog(boolean host,boolean restore,boolean automatic){
        if(!host){directRoomDialog(true,"",27853,false);return;}
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);
        TextView note=new TextView(this);note.setText("Trusted LAN only. Separate editing room. Edits are published explicitly. Merge independent changes by element ID, or preserve your draft before pulling a conflicting revision. The original private draft is kept until you choose to leave and keep the workspace.");form.addView(note);
        EditText ip=new EditText(this);ip.setSingleLine(true);ip.setHint("Host IPv4");if(!host)form.addView(ip);
        EditText port=new EditText(this);port.setInputType(android.text.InputType.TYPE_CLASS_NUMBER);port.setText("27853");form.addView(port);
        EditText code=new EditText(this);code.setInputType(android.text.InputType.TYPE_CLASS_TEXT|android.text.InputType.TYPE_TEXT_VARIATION_PASSWORD);code.setHint("Optional 64-hex invitation key");code.setSaveEnabled(false);form.addView(code);
        if(host){
            Button generate=new Button(this);generate.setText(tr("Generate and copy invitation"));generate.setOnClickListener(v->{String key=invitationKey();code.setText(key);copySensitive("Editor invitation",key);});form.addView(generate);
            Button prepare=new Button(this);prepare.setText(tr("Prepare invitation before hosting"));form.addView(prepare);
            prepare.setOnClickListener(v->{
                try{
                    int p=Integer.parseInt(port.getText().toString());String access=code.getText().toString();
                    if(p<1024||p>65535){port.setError(tr("Invalid port"));return;}
                    if(!access.isEmpty()&&!access.matches("[0-9a-fA-F]{64}")){code.setError(tr("Invalid room code"));return;}
                    offerInvitation(p,access,false,true,null);
                }catch(NumberFormatException ex){port.setError(tr("Invalid port"));}
            });
        }
        secureDialog(new AlertDialog.Builder(this).setTitle(tr(restore?"Restore checkpoint as new room":host?"Host shared editor":"Join shared editor")).setView(form).setPositiveButton(tr(host?"Host":"Join"),(dialog,which)->{
            try{
                int p=Integer.parseInt(port.getText().toString());String access=code.getText().toString();
                if(p<1024||p>65535||(!access.isEmpty()&&!access.matches("[0-9a-fA-F]{64}")))throw new IllegalArgumentException();
                if(restore)loadSharedRoom(p,access,automatic);
                else editCommand(host?"shared_host":"shared_join",new org.json.JSONArray().put(host?"":ip.getText().toString().trim()).put(p).put(access).toString());
            }catch(IllegalArgumentException e){editorMessage("Invalid shared editor settings");}
        }).setNegativeButton(tr("Cancel"),null).create());
    }
    private boolean libraryBusy;
    private long replacementGeneration;
    private boolean replacementPending;
    private AlertDialog replacementDialog;
    private boolean endReplacement(long generation){
        if(!replacementPending||generation!=replacementGeneration)return false;
        replacementPending=false;replacementDialog=null;modePending=false;++replacementGeneration;
        return !paused&&!isFinishing()&&!isDestroyed()&&handle!=0;
    }
    private void cancelReplacement(){
        if(!replacementPending)return;
        AlertDialog dialog=replacementDialog;
        replacementPending=false;replacementDialog=null;modePending=false;++replacementGeneration;
        if(dialog!=null)dialog.dismiss();
    }
    // Fresh GL snapshot, not the sampled HUD label. While checking and while
    // confirmation is visible, editor input and other mode changes are gated.
    private void guardDraftReplacement(boolean maps,boolean always,String title,Runnable proceed){
        if(!libraryAllowed(maps)||replacementPending)return;
        clearInput();closePartBrowser();closeInspector();modePending=true;replacementPending=true;
        final long generation=++replacementGeneration,owner=handle;
        int kind=maps?1:0;boolean linked=activeDraftId[kind]!=0;
        byte[] baseline=activeBaseline.get(kind),initial=initialDraft[kind];
        view.queueEvent(()->{
            byte[] live=captureNamedPayload(owner,maps);
            boolean warning=NamedLibrary.replacementNeedsWarning(live,baseline,initial,linked);
            runOnUiThread(()->{
                if(!replacementPending||generation!=replacementGeneration)return;
                if(owner!=handle||paused||isDestroyed()||isFinishing()){cancelReplacement();return;}
                if(!always&&!warning){if(endReplacement(generation))proceed.run();return;}
                String message=tr(maps?"Replace current map":"Replace current vehicle");
                if(warning)message+="\n\n"+tr(live==null?"Current draft could not be checked.":"Current draft may contain unsaved changes.");
                message+="\n\n"+tr("Existing named saves will not be deleted.");
                AlertDialog.Builder builder=new AlertDialog.Builder(this).setTitle(tr(title)).setMessage(message)
                    .setPositiveButton(tr("Replace"),(d,w)->{if(endReplacement(generation))proceed.run();})
                    .setNegativeButton(tr("Cancel"),(d,w)->endReplacement(generation));
                if(warning&&live!=null)builder.setNeutralButton(tr("Save copy first"),(d,w)->{
                    if(endReplacement(generation))saveNamedDialog(maps);
                });
                AlertDialog dialog=builder.create();replacementDialog=dialog;
                dialog.setOnDismissListener(d->endReplacement(generation));dialog.show();
            });
        });
    }
    private final int[] activeDraftId=new int[2];
    private final byte[][] activeSavedPayload=new byte[2][];
    private final java.util.concurrent.atomic.AtomicReferenceArray<byte[]> activeBaseline=new java.util.concurrent.atomic.AtomicReferenceArray<>(2);
    private final java.util.concurrent.atomic.AtomicReferenceArray<byte[]> durableRecovery=new java.util.concurrent.atomic.AtomicReferenceArray<>(2);
    private final java.util.concurrent.atomic.AtomicLongArray draftGeneration=new java.util.concurrent.atomic.AtomicLongArray(2);
    private final String[] draftStatus={"Checking draft","Checking draft"};
    private final boolean[] draftBackedUp=new boolean[2];
    private final java.util.concurrent.atomic.AtomicBoolean draftStatusQueued=new java.util.concurrent.atomic.AtomicBoolean();
    private long draftStatusDue; // GL owner thread
    private final byte[][] initialDraft=new byte[2][],ownedRecovery=new byte[2][],discardedRecovery=new byte[2][];
    private final Object recoveryLock=new Object();
    private final java.util.concurrent.atomic.AtomicLongArray recoveryGeneration=new java.util.concurrent.atomic.AtomicLongArray(2);
    private final java.util.concurrent.atomic.AtomicBoolean recoveryWriting=new java.util.concurrent.atomic.AtomicBoolean();
    private long recoveryDue; // GL owner, or after the GL thread has paused
    private static final long RECOVERY_INTERVAL_MS=15000;
    private LibraryStore recoveryStore(boolean maps){return new LibraryStore(getFilesDir(),maps,true);}
    private void clearActiveDraft(boolean maps){
        int kind=maps?1:0;
        activeDraftId[kind]=0;activeSavedPayload[kind]=null;activeBaseline.set(kind,null);
        draftGeneration.incrementAndGet(kind);draftStatus[kind]="Checking draft";draftBackedUp[kind]=false;
        refreshHudChrome();
    }
    private void bindActiveDraft(boolean maps,NamedLibrary.Entry entry,byte[] canonical){
        if(entry==null){clearActiveDraft(maps);return;}
        int kind=maps?1:0;
        activeDraftId[kind]=entry.id;activeSavedPayload[kind]=entry.bytes();activeBaseline.set(kind,canonical);
        draftGeneration.incrementAndGet(kind);draftStatus[kind]="Checking draft";draftBackedUp[kind]=false;
        refreshHudChrome();
    }
    private byte[] captureNamedPayload(long owner,boolean maps){
        if(!maps)return exportBlueprint(owner);
        String result=editorCommand(owner,"map_export","");
        return result!=null&&result.startsWith("MAP JSON\n")?result.substring("MAP JSON\n".length()).getBytes(StandardCharsets.UTF_8):null;
    }
    private void quickSaveVehicle(){quickSave(false);}
    private void quickSave(boolean maps){
        if(!libraryAllowed(maps))return;
        int kind=maps?1:0;
        if(activeDraftId[kind]==0){saveNamedDialog(maps);return;}
        try{
            NamedLibrary.Entry entry=libraryStore(maps).read().find(activeDraftId[kind]);
            if(!NamedLibrary.sameSavedPayload(entry,activeSavedPayload[kind])){
                clearActiveDraft(maps);Toast.makeText(this,tr("Active saved design changed. Save as a new design."),Toast.LENGTH_LONG).show();
                saveNamedDialog(maps);return;
            }
            final int id=entry.id;final byte[] expected=entry.bytes();
            new AlertDialog.Builder(this).setTitle(tr(maps?"Quick save map":"Quick save")).setMessage(tr("Update this saved design?")+"\n"+entry.name)
                .setPositiveButton(tr("Save"),(d,w)->captureLibrary(maps,id,null,expected,false))
                .setNegativeButton(tr("Cancel"),null).show();
        }catch(java.io.IOException ex){libraryFailure();}
    }
    // At most one UI sample pending; no storage or scratch validation on GL.
    private void pollDraftStatus(long owner,long now){
        if(owner==0||now<draftStatusDue||!draftStatusQueued.compareAndSet(false,true))return;
        draftStatusDue=now+2000;
        int bits=editorUiState(owner);
        if(!EditorUiState.has(bits,EditorUiState.EDIT)){draftStatusQueued.set(false);return;}
        boolean maps=EditorUiState.has(bits,EditorUiState.MAP);int kind=maps?1:0;
        long generation=draftGeneration.get(kind);
        byte[] live=exportRecoveryDraft(owner,maps);
        byte[] baseline=activeBaseline.get(kind);
        boolean backedUp=NamedLibrary.recoveryMatches(live,durableRecovery.get(kind));
        runOnUiThread(()->{
            try{
                if(owner!=handle||isDestroyed()||paused||!editing||mapEditing!=maps||generation!=draftGeneration.get(kind))return;
                draftStatus[kind]=NamedLibrary.draftState(live,baseline,activeDraftId[kind]!=0);
                draftBackedUp[kind]=backedUp;refreshHudChrome();
            }finally{draftStatusQueued.set(false);}
        });
    }
    // A worker never touches the live native handle. All recovery store
    // transactions (including restore/discard) share the same lock.
    private void persistRecovery(boolean maps,byte[] bytes,long generation){
        int kind=maps?1:0;
        synchronized(recoveryLock){
            if(recoveryGeneration.get(kind)!=generation)return;
            try{
                LibraryStore store=recoveryStore(maps);NamedLibrary old=store.read();
                if(!NamedLibrary.mayCheckpoint(maps,initialDraft[kind],bytes,old,ownedRecovery[kind],discardedRecovery[kind]))return;
                if(!validateLibraryPayload(maps,bytes))return;
                store.write(NamedLibrary.recovery(maps,bytes,System.currentTimeMillis()));
                ownedRecovery[kind]=bytes;
                durableRecovery.set(kind,bytes);
                discardedRecovery[kind]=null;
            }catch(java.io.IOException|RuntimeException ex){
                android.util.Log.w("CV","Private draft checkpoint failed",ex);
            }
        }
    }
    // Called on GL owner, or synchronously after GLSurfaceView.onPause.
    // The generation bump on pause invalidates a delayed older worker.
    private void pollPrivateRecovery(long owner,boolean force){
        if(owner==0)return;
        long now=android.os.SystemClock.elapsedRealtime();
        if(!force&&now<recoveryDue)return;
        recoveryDue=now+RECOVERY_INTERVAL_MS;
        int bits=editorUiState(owner);
        if(!EditorUiState.has(bits,EditorUiState.EDIT))return;
        boolean maps=EditorUiState.has(bits,EditorUiState.MAP);int kind=maps?1:0;
        if(force){
            long generation=recoveryGeneration.incrementAndGet(kind);
            byte[] bytes=exportRecoveryDraft(owner,maps);
            if(bytes!=null)persistRecovery(maps,bytes,generation);
            return;
        }
        if(!recoveryWriting.compareAndSet(false,true))return;
        long generation=recoveryGeneration.get(kind);
        byte[] bytes=exportRecoveryDraft(owner,maps);
        if(bytes==null||java.util.Arrays.equals(initialDraft[kind],bytes)){recoveryWriting.set(false);return;}
        new Thread(()->{
            try{persistRecovery(maps,bytes,generation);}
            finally{recoveryWriting.set(false);}
        },"CV-private-recovery").start();
    }
    private void recoveryMenu(){recoveryMenu(false);}
    private void recoveryMenu(boolean maps){
        if(!libraryAllowed(maps))return;
        try{
            final NamedLibrary data;
            synchronized(recoveryLock){data=recoveryStore(maps).read();}
            String title=maps?"Recover map draft":"Recover draft";
            if(data.entries().isEmpty()){
                new AlertDialog.Builder(this).setTitle(tr(title)).setMessage(tr("No recovery draft saved")).setPositiveButton(tr("OK"),null).show();return;
            }
            if(data.entries().size()!=1){libraryFailure();return;}
            NamedLibrary.Entry entry=data.entries().get(0);
            final byte[] snapshot=entry.bytes();
            String date=java.text.DateFormat.getDateTimeInstance().format(new java.util.Date(entry.modified));
            new AlertDialog.Builder(this).setTitle(tr(title))
                .setMessage(date+" · "+entry.size()+" B\n"+tr(maps?"Restore the map draft? Named maps are unchanged.":"Restore the recovery draft in the garage? Your named designs are unchanged."))
                .setPositiveButton(tr("Restore"),(d,w)->restoreRecovery(maps,snapshot))
                .setNeutralButton(tr("Discard"),(d,w)->new AlertDialog.Builder(this)
                    .setMessage(tr("Discard the recovery draft? Named designs are unchanged."))
                    .setPositiveButton(tr("Discard"),(a,b)->discardRecovery(maps,snapshot)).setNegativeButton(tr("Cancel"),null).show())
                .setNegativeButton(tr("Cancel"),null).show();
        }catch(java.io.IOException ex){libraryFailure();}
    }
    private void discardRecovery(boolean maps,byte[] expected){
        if(!libraryAllowed(maps))return;
        int kind=maps?1:0;
        synchronized(recoveryLock){
            try{
                LibraryStore store=recoveryStore(maps);NamedLibrary current=store.read();
                if(current.entries().size()!=1||!NamedLibrary.sameSavedPayload(current.entries().get(0),expected)){libraryFailure();return;}
                recoveryGeneration.incrementAndGet(kind);
                store.write(new NamedLibrary(maps));ownedRecovery[kind]=null;discardedRecovery[kind]=expected;
                durableRecovery.set(kind,null);draftGeneration.incrementAndGet(kind);draftBackedUp[kind]=false;refreshHudChrome();
                Toast.makeText(this,tr("Recovery draft discarded"),Toast.LENGTH_SHORT).show();
            }catch(java.io.IOException|RuntimeException ex){libraryFailure();}
        }
    }
    private void restoreRecovery(boolean maps,byte[] snapshot){
        guardDraftReplacement(maps,false,maps?"Recover map draft":"Recover draft",()->restoreRecoveryConfirmed(maps,snapshot));
    }
    private void restoreRecoveryConfirmed(boolean maps,byte[] snapshot){
        if(!libraryAllowed(maps))return;
        int kind=maps?1:0;
        synchronized(recoveryLock){
            try{
                NamedLibrary current=recoveryStore(maps).read();
                if(current.entries().size()!=1||!NamedLibrary.sameSavedPayload(current.entries().get(0),snapshot)){libraryFailure();return;}
                recoveryGeneration.incrementAndGet(kind);ownedRecovery[kind]=null;
            }catch(java.io.IOException ex){libraryFailure();return;}
        }
        libraryBusy=true;long h=handle;
        view.queueEvent(()->{
            boolean ok=false;
            if(validateLibraryPayload(maps,snapshot)){
                if(maps)ok="Map imported".equals(editorCommand(h,"map_import",new String(snapshot,StandardCharsets.UTF_8)));
                else ok=importBlueprint(h,snapshot);
            }
            final boolean restored=ok;int bits=editorUiState(h);
            runOnUiThread(()->{
                libraryBusy=false;
                if(h!=handle||isDestroyed()||isFinishing())return;
                if(restored){
                    clearActiveDraft(maps);
                    synchronized(recoveryLock){ownedRecovery[kind]=snapshot;discardedRecovery[kind]=null;durableRecovery.set(kind,snapshot);}
                }
                editorMessage(restored?(maps?"Map recovery draft restored":"Recovery draft restored"):(maps?"Invalid map":"Invalid blueprint"));applyEditorState(bits);
            });
        });
    }
    private static final int LIB_IMPORT_VEHICLE=181,LIB_IMPORT_MAP=182,LIB_EXPORT_VEHICLE=183,LIB_EXPORT_MAP=184;
    private static final int LIB_BACKUP_IMPORT_VEHICLE=185,LIB_BACKUP_IMPORT_MAP=186,LIB_BACKUP_EXPORT_VEHICLE=187,LIB_BACKUP_EXPORT_MAP=188;
    private static boolean libraryRequest(int request){return request>=LIB_IMPORT_VEHICLE&&request<=LIB_BACKUP_EXPORT_MAP;}
    private int libraryPicker,libraryExportId;
    private String libraryImportName;
    private final String[] librarySearch={"",""};
    private final boolean[] libraryFavorites={false,false};
    private final int[] librarySort={0,0};
    private boolean libraryAllowed(boolean maps){
        return editing&&(maps||!mapEditing)&&!paused&&!modePending&&handle!=0&&!isFinishing()&&!isDestroyed()&&!libraryBusy;
    }
    private LibraryStore libraryStore(boolean maps){return new LibraryStore(getFilesDir(),maps);}
    private void libraryFailure(){
        Toast.makeText(this,tr("Library operation failed. Existing files are retained."),Toast.LENGTH_LONG).show();
    }
    private void libraryMenu(){showLibrary(false);}
    private void showLibrary(boolean maps){
        if(!libraryAllowed(maps))return;
        final NamedLibrary data;
        try{data=libraryStore(maps).read();}catch(java.io.IOException ex){libraryFailure();return;}
        clearInput();
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(12),dp(8),dp(12),dp(8));
        final int kind=maps?1:0;
        EditText search=new EditText(this);search.setSingleLine(true);search.setHint(tr("Search saved designs"));search.setText(librarySearch[kind]);form.addView(search);
        LinearLayout filters=new LinearLayout(this);filters.setGravity(Gravity.CENTER_VERTICAL);
        CheckBox favorites=new CheckBox(this);favorites.setText(tr("Favorites"));favorites.setChecked(libraryFavorites[kind]);filters.addView(favorites,new LinearLayout.LayoutParams(0,-2,1));
        Spinner order=new Spinner(this);order.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,tr(new String[]{"Newest first","Oldest first","Name A–Z","Largest first"})));
        order.setSelection(librarySort[kind]);order.setContentDescription(tr("Sort designs"));filters.addView(order,new LinearLayout.LayoutParams(0,-2,1));form.addView(filters);
        TextView count=new TextView(this);count.setTextColor(CvPalette.MUTED);form.addView(count);
        ListView list=new ListView(this);form.addView(list,new LinearLayout.LayoutParams(-1,0,1));
        java.util.ArrayList<NamedLibrary.Entry> visible=new java.util.ArrayList<>();
        ArrayAdapter<String> rows=new ArrayAdapter<>(this,android.R.layout.simple_list_item_1,new java.util.ArrayList<String>());list.setAdapter(rows);
        TextView empty=new TextView(this);empty.setTextColor(CvPalette.MUTED);empty.setGravity(Gravity.CENTER);empty.setPadding(dp(8),dp(8),dp(8),dp(8));
        form.addView(empty,new LinearLayout.LayoutParams(-1,-2));list.setEmptyView(empty);
        java.text.DateFormat date=java.text.DateFormat.getDateTimeInstance(java.text.DateFormat.SHORT,java.text.DateFormat.SHORT);
        Runnable refresh=()->{
            librarySearch[kind]=search.getText().toString();libraryFavorites[kind]=favorites.isChecked();librarySort[kind]=Math.max(0,order.getSelectedItemPosition());
            visible.clear();visible.addAll(data.search(librarySearch[kind],libraryFavorites[kind],NamedLibrary.Sort.values()[librarySort[kind]]));
            rows.setNotifyOnChange(false);rows.clear();
            for(NamedLibrary.Entry e:visible)rows.add((e.favorite?"★ ":"")+e.name+"  #"+e.id+"\n"+date.format(new java.util.Date(e.modified))+" · "+e.size()+" B");
            rows.notifyDataSetChanged();
            empty.setText(tr(data.entries().isEmpty()?"No saved designs":"No matching designs"));
            count.setText(visible.size()+" / "+data.entries().size()+" · "+NamedLibrary.MAX_ENTRIES+" "+tr("maximum entries")+"\n"+tr("Saved JSON payload")+": "+data.payloadBytes()+" B");
        };
        search.addTextChangedListener(new android.text.TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){refresh.run();}
            public void afterTextChanged(android.text.Editable e){}
        });
        favorites.setOnCheckedChangeListener((b,checked)->refresh.run());
        order.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener(){
            @Override public void onItemSelected(AdapterView<?> parent,View child,int position,long id){refresh.run();}
            @Override public void onNothingSelected(AdapterView<?> parent){}
        });
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr(maps?"Map library":"Vehicle library")).setView(form).setNegativeButton(tr("Close"),null).create();
        list.setOnItemClickListener((parent,v,position,id)->{
            if(position>=visible.size())return;
            int entry=visible.get(position).id;dialog.dismiss();libraryEntryMenu(maps,entry);
        });
        LinearLayout actions=new LinearLayout(this);
        Button save=menuButton(maps?"Save map as":"Save blueprint as",()->{dialog.dismiss();saveNamedDialog(maps);},true);
        Button more=menuButton("Library tools",()->{dialog.dismiss();libraryTools(maps);},false);
        Button importFile=menuButton("Import file",()->{dialog.dismiss();importLibraryFile(maps);},false);
        actions.addView(save,new LinearLayout.LayoutParams(0,-2,1));actions.addView(importFile,new LinearLayout.LayoutParams(0,-2,1));actions.addView(more,new LinearLayout.LayoutParams(0,-2,1));form.addView(actions);
        refresh.run();dialog.show();
        if(dialog.getWindow()!=null){dialog.getWindow().setLayout(-1,-1);dialog.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN);}
    }
    private void libraryTools(boolean maps){
        if(!libraryAllowed(maps))return;
        String[] names=maps?new String[]{"Import map JSON","Export map JSON","Migrate old saves","Export library backup","Merge library backup","Recover map draft"}:
            new String[]{"Vehicle templates","Import blueprint JSON","Export blueprint JSON","Migrate old saves","Export library backup","Merge library backup"};
        new AlertDialog.Builder(this).setTitle(tr("Library tools")).setItems(tr(names),(d,i)->{
            if(!libraryAllowed(maps))return;
            if(!maps&&i==0){vehicleTemplates();return;}
            int action=maps?i:i-1;
            if(action==0)pasteJson(maps?"map_import":"blueprint_import");
            else if(action==1)editCommand(maps?"map_export":"blueprint_export","");
            else if(action==2)previewMigration(maps);
            else if(action==3)libraryBackupPicker(maps,false);
            else if(action==4)libraryBackupPicker(maps,true);
            else if(action==5&&maps)recoveryMenu(true);
        }).setNegativeButton(tr("Back"),(d,w)->showLibrary(maps)).show();
    }
    private static final String[] TEMPLATE_NAMES={"Six-wheel rover","Tow truck","Cargo carrier","Mobile lifting crane","Pulse rover","Orb rover","Armed tow truck","Compact four-wheel car","Off-road rover","Cooled electric rover","Eight-wheel heavy hauler","Patrol rover","Experimental sprung bogie"};
    private static final String[] TEMPLATE_IDS={"rover","tow","carrier","crane","pulse_rover","orb_rover","armed_tow","compact","offroad","electric","heavy_hauler","patrol_rover","sprung_bogie"};
    private static final String[] TEMPLATE_CATEGORIES={"All templates","Road and off-road","Freight and recovery","Combat and armor","Power and electricity"};
    private static final int[] TEMPLATE_GROUPS={1,2,2,2,3,3,3,1,1,4,2,3,1};
    private int templateCategory;
    private String templateSearch="";
    private String localizedDesignReport(String raw){
        StringBuilder report=new StringBuilder();
        for(String row:raw.split("\n")){
            int colon=row.indexOf(": ");
            if(report.length()>0)report.append('\n');
            if(colon<0)report.append(tr(row));
            else report.append(tr(row.substring(0,colon))).append(": ").append(tr(row.substring(colon+2)));
        }
        return report.toString();
    }
    private void templatePreview(String raw){
        int split=raw.indexOf('\n');if(split<0)return;
        String id=raw.substring(0,split);
        int index=java.util.Arrays.asList(TEMPLATE_IDS).indexOf(id);
        if(index<0)return;
        String name=TEMPLATE_NAMES[index];
        new AlertDialog.Builder(this).setTitle(tr(name)).setMessage(localizedDesignReport(raw.substring(split+1)))
            .setPositiveButton(tr("Use template"),(d,w)->{
                if(libraryAllowed(false))guardDraftReplacement(false,true,name,()->editCommandConfirmed("preset",id));
            }).setNegativeButton(tr("Back"),(d,w)->vehicleTemplates()).show();
    }
    private void vehicleTemplates(){
        if(!libraryAllowed(false))return;
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        LinearLayout filters=new LinearLayout(this);
        Spinner category=new Spinner(this);category.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,tr(TEMPLATE_CATEGORIES)));
        category.setSelection(templateCategory);category.setContentDescription(tr("Template category"));filters.addView(category,new LinearLayout.LayoutParams(0,-2,1));
        EditText search=new EditText(this);search.setSingleLine(true);search.setHint(tr("Search templates"));search.setText(templateSearch);
        search.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(128)});
        search.setImeOptions(android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI);filters.addView(search,new LinearLayout.LayoutParams(0,-2,1));
        form.addView(filters);
        TextView count=new TextView(this);form.addView(count);
        ListView list=new ListView(this);form.addView(list,new LinearLayout.LayoutParams(-1,0,1));
        java.util.ArrayList<Integer> visible=new java.util.ArrayList<>();
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("Vehicle templates")).setView(form).setNegativeButton(tr("Back"),(d,w)->showLibrary(false)).create();
        android.widget.BaseAdapter adapter=new android.widget.BaseAdapter(){
            public int getCount(){return visible.size();}
            public Object getItem(int i){return visible.get(i);}
            public long getItemId(int i){return visible.get(i);}
            public View getView(int i,View old,android.view.ViewGroup parent){
                TextView text=old instanceof TextView?(TextView)old:new TextView(NativeActivity.this);
                int index=visible.get(i);
                text.setText(tr(TEMPLATE_NAMES[index])+"  ·  "+tr(TEMPLATE_CATEGORIES[TEMPLATE_GROUPS[index]]));
                text.setTextSize(15);text.setTextColor(CvPalette.TEXT);text.setPadding(dp(8),dp(6),dp(8),dp(6));text.setMinHeight(dp(48));return text;
            }
        };
        list.setAdapter(adapter);
        Runnable refresh=()->{
            templateCategory=Math.max(0,category.getSelectedItemPosition());templateSearch=search.getText().toString();
            String query=templateSearch.trim().toLowerCase(java.util.Locale.ROOT);
            visible.clear();
            for(int i=0;i<TEMPLATE_IDS.length;i++){
                if(templateCategory!=0&&TEMPLATE_GROUPS[i]!=templateCategory)continue;
                String haystack=(TEMPLATE_IDS[i]+" "+TEMPLATE_NAMES[i]+" "+tr(TEMPLATE_NAMES[i])).toLowerCase(java.util.Locale.ROOT);
                if(haystack.contains(query))visible.add(i);
            }
            count.setText(tr("Matching templates")+": "+visible.size()+" / "+TEMPLATE_IDS.length);
            adapter.notifyDataSetChanged();
        };
        category.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){
            public void onItemSelected(android.widget.AdapterView<?> p,View v,int i,long id){refresh.run();}
            public void onNothingSelected(android.widget.AdapterView<?> p){}
        });
        search.addTextChangedListener(new android.text.TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){refresh.run();}
            public void afterTextChanged(android.text.Editable e){}
        });
        list.setOnItemClickListener((parent,v,i,id)->{
            if(!libraryAllowed(false)||i<0||i>=visible.size())return;
            String selected=TEMPLATE_IDS[visible.get(i)];dialog.dismiss();editCommand("preset_inspect",selected);
        });
        refresh.run();dialog.show();
        if(dialog.getWindow()!=null){
            dialog.getWindow().setLayout(Math.min(hud.getWidth(),dp(640)),Math.max(dp(180),hud.getHeight()-dp(24)));
            dialog.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN|WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
        }
    }
    private interface NameAction {void accept(String name);}
    private void libraryName(String title,String initial,NameAction action){
        EditText name=new EditText(this);name.setSingleLine(true);name.setText(initial);
        name.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(48)});
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr(title)).setView(name).setPositiveButton(tr("Save"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            String clean=NamedLibrary.cleanName(name.getText().toString());
            if(clean==null){name.setError(tr("Enter a name (1–48 characters)"));return;}
            dialog.dismiss();action.accept(clean);
        });
    }
    private void saveNamedDialog(boolean maps){
        if(!libraryAllowed(maps))return;
        libraryName(maps?"Save map as":"Save blueprint as","",name->captureLibrary(maps,0,name));
    }
    private void captureLibrary(boolean maps,int id,String name){
        captureLibrary(maps,id,name,null,true);
    }
    private void captureLibrary(boolean maps,int id,String name,byte[] expected,boolean reopen){
        if(!libraryAllowed(maps))return;
        libraryBusy=true;long h=handle;int kind=maps?1:0;long generation=draftGeneration.get(kind);
        view.queueEvent(()->{
            final byte[] snapshot=captureNamedPayload(h,maps);
            runOnUiThread(()->{
                libraryBusy=false;
                if(h!=handle||isDestroyed()||isFinishing())return;
                try{
                    LibraryStore store=libraryStore(maps);NamedLibrary current=store.read();
                    if(expected!=null&&!NamedLibrary.sameSavedPayload(current.find(id),expected)){
                        clearActiveDraft(maps);Toast.makeText(this,tr("Active saved design changed. Save as a new design."),Toast.LENGTH_LONG).show();return;
                    }
                    NamedLibrary changed=id==0?current.add(name,snapshot,System.currentTimeMillis()):current.replace(id,snapshot,System.currentTimeMillis());
                    store.write(changed);
                    if(generation==draftGeneration.get(kind))
                        bindActiveDraft(maps,id==0?changed.entries().get(changed.entries().size()-1):changed.find(id),snapshot);
                    editorMessage(maps?"Map saved":"Blueprint saved");
                    if(reopen&&libraryAllowed(maps))showLibrary(maps);
                }catch(java.io.IOException|IllegalArgumentException ex){libraryFailure();}
            });
        });
    }
    private void libraryEntryMenu(boolean maps,int id){
        if(!libraryAllowed(maps))return;
        final NamedLibrary.Entry entry;
        try{entry=libraryStore(maps).read().find(id);}catch(java.io.IOException ex){libraryFailure();return;}
        if(entry==null){libraryFailure();return;}
        String[] names=maps?new String[]{"Load","Replace with current draft","Rename","Duplicate",entry.favorite?"Remove from favorites":"Add to favorites","Copy saved JSON","Export file","Delete"}:
            new String[]{"Load","Replace with current draft","Rename","Duplicate",entry.favorite?"Remove from favorites":"Add to favorites","Copy saved JSON","Export file","Delete","Compare with current draft","Save current as variant","Tests for this saved design"};
        new AlertDialog.Builder(this).setTitle(entry.name).setItems(tr(names),(d,i)->{
            if(!libraryAllowed(maps))return;
            if(i==0){loadNamed(maps,id);return;}
            if(!maps&&i==8){compareSavedVehicle(id);return;}
            if(!maps&&i==9){saveVehicleVariant(id);return;}
            if(!maps&&i==10){trialHistoryDialog(NamedLibrary.trialDigest(entry.bytes()));return;}
            if(i==1||i==7){
                String question=i==1?"Replace this saved design with the current draft?":"Delete this saved design?";
                new AlertDialog.Builder(this).setTitle(entry.name).setMessage(tr(question))
                    .setPositiveButton(tr(i==7?"Delete":"Save"),(a,b)->{
                        if(!libraryAllowed(maps))return;
                        if(i==1)captureLibrary(maps,id,null,entry.bytes(),true);
                        else mutateLibrary(maps,id,3,null);
                    }).setNegativeButton(tr("Cancel"),null).show();
            }else if(i==2||i==3)libraryName(i==2?"Rename":"Duplicate",entry.name,n->mutateLibrary(maps,id,i==2?0:1,n));
            else if(i==4)mutateLibrary(maps,id,2,null);
            else if(i==5)copyLibraryEntry(maps,id);
            else exportLibraryFile(maps,entry);
        }).setNegativeButton(tr("Back"),(d,w)->showLibrary(maps)).show();
    }
    private void saveVehicleVariant(int id){
        if(!libraryAllowed(false))return;
        try{
            NamedLibrary data=libraryStore(false).read();
            libraryName("Save current as variant",data.variantName(id),name->{
                if(libraryAllowed(false))captureLibrary(false,0,name);
            });
        }catch(java.io.IOException|IllegalArgumentException ex){libraryFailure();}
    }
    private void compareSavedVehicle(int id){
        if(!libraryAllowed(false))return;
        try{
            NamedLibrary.Entry entry=libraryStore(false).read().find(id);
            if(entry==null)throw new java.io.IOException();
            String json=StandardCharsets.UTF_8.newDecoder().decode(java.nio.ByteBuffer.wrap(entry.bytes())).toString();
            clearInput();closePartBrowser();closeInspector();
            final long h=handle,generation=draftGeneration.get(0);
            libraryBusy=true;
            view.queueEvent(()->{
                String report=editorCommand(h,"design_compare",json);
                runOnUiThread(()->{
                    libraryBusy=false;
                    if(h!=handle||!libraryAllowed(false)||generation!=draftGeneration.get(0))return;
                    if(report==null||!report.startsWith("DESIGN COMPARE1\n")){
                        editorMessage(report==null?"Invalid blueprint":report);return;
                    }
                    new AlertDialog.Builder(this).setTitle(tr("Compare with current draft"))
                        .setMessage(tr("Saved reference")+": "+entry.name+" #"+entry.id+"\n\n"+localizedDesignReport(report.substring("DESIGN COMPARE1\n".length())))
                        .setPositiveButton(tr("OK"),null).setNegativeButton(tr("Back"),(dialog,which)->libraryEntryMenu(false,id)).show();
                });
            });
        }catch(java.io.IOException ex){libraryFailure();}
    }
    private void mutateLibrary(boolean maps,int id,int action,String name){
        if(!libraryAllowed(maps))return;
        try{
            LibraryStore store=libraryStore(maps);NamedLibrary data=store.read();long now=System.currentTimeMillis();
            switch(action){
                case 0:data=data.rename(id,name,now);break;
                case 1:data=data.duplicate(id,name,now);break;
                case 2:data=data.favorite(id,now);break;
                default:data=data.remove(id);break;
            }
            store.write(data);
            if(action==3&&activeDraftId[maps?1:0]==id)clearActiveDraft(maps);
            showLibrary(maps);
        }catch(java.io.IOException|IllegalArgumentException ex){libraryFailure();}
    }
    private void importLibraryFile(boolean maps){
        if(!libraryAllowed(maps))return;
        libraryName("Name imported design","",name->{
            if(!libraryAllowed(maps))return;
            libraryImportName=name;
            android.content.Intent pick=new android.content.Intent(android.content.Intent.ACTION_OPEN_DOCUMENT)
                .addCategory(android.content.Intent.CATEGORY_OPENABLE).setType("*/*");
            launchLibraryPicker(pick,maps?LIB_IMPORT_MAP:LIB_IMPORT_VEHICLE);
        });
    }
    private void exportLibraryFile(boolean maps,NamedLibrary.Entry entry){
        if(!libraryAllowed(maps))return;
        libraryExportId=entry.id;
        android.content.Intent create=new android.content.Intent(android.content.Intent.ACTION_CREATE_DOCUMENT)
            .addCategory(android.content.Intent.CATEGORY_OPENABLE).setType("application/json")
            .putExtra(android.content.Intent.EXTRA_TITLE,NamedLibrary.exportName(entry.name,maps));
        launchLibraryPicker(create,maps?LIB_EXPORT_MAP:LIB_EXPORT_VEHICLE);
    }
    private void libraryBackupPicker(boolean maps,boolean importing){
        if(!libraryAllowed(maps))return;
        android.content.Intent intent=new android.content.Intent(importing?android.content.Intent.ACTION_OPEN_DOCUMENT:android.content.Intent.ACTION_CREATE_DOCUMENT)
            .addCategory(android.content.Intent.CATEGORY_OPENABLE).setType(importing?"*/*":"application/octet-stream");
        if(!importing)intent.putExtra(android.content.Intent.EXTRA_TITLE,maps?"crafty-maps.cvlib":"crafty-vehicles.cvlib");
        launchLibraryPicker(intent,importing?(maps?LIB_BACKUP_IMPORT_MAP:LIB_BACKUP_IMPORT_VEHICLE):(maps?LIB_BACKUP_EXPORT_MAP:LIB_BACKUP_EXPORT_VEHICLE));
    }
    private void mergeBackupPreview(boolean maps,NamedLibrary backup){
        if(!libraryAllowed(maps)){
            Toast.makeText(this,tr("Return to the library to retry backup merge."),Toast.LENGTH_LONG).show();return;
        }
        try{
            LibraryStore store=libraryStore(maps);
            NamedLibrary current=store.read(),merged=current.mergeBackup(backup);
            final byte[] expected=current.encode();
            int added=merged.entries().size()-current.entries().size();
            int skipped=backup.entries().size()-added;
            String message=tr("New designs: ")+added+"\n"+tr("Identical designs skipped: ")+skipped+"\n"+
                tr("Existing designs and the current draft stay unchanged.")+"\n"+tr("Saved JSON payload")+": "+merged.payloadBytes()+" B";
            AlertDialog.Builder preview=new AlertDialog.Builder(this).setTitle(tr("Merge library backup")).setMessage(message);
            if(added==0){preview.setPositiveButton(tr("OK"),(d,w)->showLibrary(maps)).show();return;}
            preview.setNegativeButton(tr("Cancel"),(d,w)->showLibrary(maps)).setPositiveButton(tr("Merge"),(d,w)->{
                if(!libraryAllowed(maps))return;
                try{
                    LibraryStore latest=libraryStore(maps);
                    if(!java.util.Arrays.equals(expected,latest.read().encode())){
                        Toast.makeText(this,tr("Library changed. Review the backup again."),Toast.LENGTH_LONG).show();
                        mergeBackupPreview(maps,backup);return;
                    }
                    latest.write(merged);
                    Toast.makeText(this,tr("Library backup merged"),Toast.LENGTH_SHORT).show();
                    showLibrary(maps);
                }catch(java.io.IOException|RuntimeException ex){libraryFailure();}
            }).show();
        }catch(IllegalArgumentException ex){
            new AlertDialog.Builder(this).setTitle(tr("Merge library backup"))
                .setMessage(tr("Backup exceeds library capacity. No designs were changed."))
                .setPositiveButton(tr("OK"),(d,w)->showLibrary(maps)).show();
        }catch(java.io.IOException ex){libraryFailure();}
    }
    private void importBackupDocument(boolean maps,android.net.Uri uri){
        new Thread(()->{
            NamedLibrary validated=null;
            try(java.io.InputStream input=getContentResolver().openInputStream(uri)){
                if(input==null)throw new java.io.IOException();
                NamedLibrary candidate=NamedLibrary.decode(NamedLibrary.readBounded(input,NamedLibrary.MAX_BYTES),maps);
                boolean valid=true;
                for(NamedLibrary.Entry entry:candidate.entries()){
                    if(!validateLibraryPayload(maps,entry.bytes())){valid=false;break;}
                }
                if(valid)validated=candidate;
            }catch(java.io.IOException|RuntimeException ex){/* reject the entire backup */}
            final NamedLibrary backup=validated;
            runOnUiThread(()->{
                libraryBusy=false;
                if(isDestroyed()||isFinishing())return;
                if(backup==null){Toast.makeText(this,tr("Invalid or unreadable library backup"),Toast.LENGTH_LONG).show();return;}
                mergeBackupPreview(maps,backup);
            });
        },"CV-library-backup-import").start();
    }
    private void exportBackupDocument(boolean maps,android.net.Uri uri){
        new Thread(()->{
            boolean ok=false;
            try{
                byte[] snapshot=libraryStore(maps).read().encode();
                try(java.io.OutputStream output=getContentResolver().openOutputStream(uri,"wt")){
                    if(output==null)throw new java.io.IOException();
                    output.write(snapshot);output.flush();
                }
                ok=true;
            }catch(java.io.IOException|RuntimeException ex){/* provider may leave a partial file */}
            final boolean saved=ok;
            runOnUiThread(()->{
                libraryBusy=false;
                if(!isDestroyed()&&!isFinishing())Toast.makeText(this,tr(saved?"Library backup exported":"Export failed. Destination may contain an incomplete file."),saved?Toast.LENGTH_SHORT:Toast.LENGTH_LONG).show();
            });
        },"CV-library-backup-export").start();
    }
    private void launchLibraryPicker(android.content.Intent intent,int request){
        libraryBusy=true;libraryPicker=request;clearInput();
        try{startActivityForResult(intent,request);}
        catch(RuntimeException ex){libraryPicker=0;libraryBusy=false;libraryImportName=null;libraryExportId=0;libraryFailure();}
    }
    @Override protected void onSaveInstanceState(Bundle out){
        super.onSaveInstanceState(out);
        out.putInt("libraryPicker",libraryPicker);out.putInt("libraryExportId",libraryExportId);
        out.putString("libraryImportName",libraryImportName);
        out.putInt("replayPicker",replayPicker);out.putString("replayExportId",replayExportId);
    }
    @Override protected void onActivityResult(int request,int result,android.content.Intent data){
        super.onActivityResult(request,result,data);
        if(request==MODEL_IMAGE_EXPORT){
            if(result==RESULT_OK&&data!=null&&data.getData()!=null)exportModelImageTo(data.getData());
            return;
        }
        if(request==REPLAY_VIDEO){replayVideoResult(result,data);return;}
        if(replayRequest(request)){replayDocumentResult(request,result,data);return;}
        if(!libraryRequest(request)||request!=libraryPicker)return;
        final boolean maps=request==LIB_IMPORT_MAP||request==LIB_EXPORT_MAP;
        final boolean importing=request==LIB_IMPORT_VEHICLE||request==LIB_IMPORT_MAP;
        final int entryId=libraryExportId;final String name=libraryImportName;
        libraryPicker=0;libraryExportId=0;libraryImportName=null;
        if(result!=RESULT_OK||data==null||data.getData()==null){libraryBusy=false;return;}
        final android.net.Uri uri=data.getData();
        if(request==LIB_BACKUP_IMPORT_VEHICLE||request==LIB_BACKUP_IMPORT_MAP){importBackupDocument(request==LIB_BACKUP_IMPORT_MAP,uri);return;}
        if(request==LIB_BACKUP_EXPORT_VEHICLE||request==LIB_BACKUP_EXPORT_MAP){exportBackupDocument(request==LIB_BACKUP_EXPORT_MAP,uri);return;}
        if(importing){
            if(NamedLibrary.cleanName(name)==null){libraryBusy=false;libraryFailure();return;}
            new Thread(()->{
                byte[] validated=null;
                try(java.io.InputStream input=getContentResolver().openInputStream(uri)){
                    if(input==null)throw new java.io.IOException();
                    byte[] bytes=NamedLibrary.readBounded(input,NamedLibrary.MAX_PAYLOAD);
                    // Independent native scratch editor; no live handle or GL state.
                    if(validateLibraryPayload(maps,bytes))validated=bytes;
                }catch(java.io.IOException|RuntimeException ex){/* reject without touching storage */}
                final byte[] payload=validated;
                runOnUiThread(()->{
                    libraryBusy=false;
                    if(isDestroyed()||isFinishing())return;
                    if(payload==null){Toast.makeText(this,tr("Invalid or unreadable design file"),Toast.LENGTH_LONG).show();return;}
                    try{
                        LibraryStore store=libraryStore(maps);
                        store.write(store.read().add(name,payload,System.currentTimeMillis()));
                        Toast.makeText(this,tr("Design imported into library. Current draft unchanged."),Toast.LENGTH_LONG).show();
                        if(libraryAllowed(maps)&&!menuVisible())showLibrary(maps);
                    }catch(java.io.IOException|RuntimeException ex){libraryFailure();}
                });
            },"CV-library-import").start();
        }else{
            final byte[] payload;
            try{
                NamedLibrary.Entry entry=libraryStore(maps).read().find(entryId);
                if(entry==null)throw new java.io.IOException();
                payload=entry.bytes();
            }catch(java.io.IOException|RuntimeException ex){libraryBusy=false;libraryFailure();return;}
            new Thread(()->{
                try(java.io.OutputStream output=getContentResolver().openOutputStream(uri,"wt")){
                    if(output==null)throw new java.io.IOException();output.write(payload);output.flush();
                }catch(java.io.IOException|RuntimeException ex){
                    runOnUiThread(()->{libraryBusy=false;if(!isDestroyed()&&!isFinishing())Toast.makeText(this,tr("Export failed. Destination may contain an incomplete file."),Toast.LENGTH_LONG).show();});return;
                }
                runOnUiThread(()->{libraryBusy=false;if(!isDestroyed()&&!isFinishing())Toast.makeText(this,tr("Design exported"),Toast.LENGTH_SHORT).show();});
            },"CV-library-export").start();
        }
    }
    private void copyLibraryEntry(boolean maps,int id){
        try{
            NamedLibrary.Entry entry=libraryStore(maps).read().find(id);if(entry==null)throw new java.io.IOException();
            String json=StandardCharsets.UTF_8.newDecoder().decode(java.nio.ByteBuffer.wrap(entry.bytes())).toString();
            getSystemService(ClipboardManager.class).setPrimaryClip(ClipData.newPlainText("Crafty Vehicles JSON",json));editorMessage("JSON copied");
        }catch(java.io.IOException ex){libraryFailure();}
    }
    private void loadNamed(boolean maps,int id){
        guardDraftReplacement(maps,true,"Load",()->loadNamedConfirmed(maps,id));
    }
    private void loadNamedConfirmed(boolean maps,int id){
        if(!libraryAllowed(maps))return;
        try{
            NamedLibrary.Entry entry=libraryStore(maps).read().find(id);if(entry==null)throw new java.io.IOException();
            byte[] bytes=entry.bytes();
            final String json=maps?StandardCharsets.UTF_8.newDecoder().decode(java.nio.ByteBuffer.wrap(bytes)).toString():null;
            long h=handle;libraryBusy=true;int kind=maps?1:0;long generation=draftGeneration.get(kind);
            view.queueEvent(()->{
                boolean ok=maps?"Map imported".equals(editorCommand(h,"map_import",json)):importBlueprint(h,bytes);
                byte[] canonical=ok?captureNamedPayload(h,maps):null;
                int editorBits=editorUiState(h);
                runOnUiThread(()->{
                    libraryBusy=false;
                    if(h!=handle||isDestroyed()||isFinishing())return;
                    if(ok&&generation==draftGeneration.get(kind))bindActiveDraft(maps,entry,canonical);
                    editorMessage(ok?(maps?"Map imported":"Blueprint loaded"):(maps?"Invalid map":"Invalid blueprint"));applyEditorState(editorBits);
                });
            });
        }catch(java.io.IOException ex){libraryFailure();}
    }
    private void previewMigration(boolean maps){
        if(!libraryAllowed(maps))return;
        final NamedLibrary data;
        try{data=libraryStore(maps).read();}catch(java.io.IOException ex){libraryFailure();return;}
        java.util.ArrayList<Integer> slots=new java.util.ArrayList<>();
        java.util.ArrayList<byte[]> payloads=new java.util.ArrayList<>();
        java.util.ArrayList<String> names=new java.util.ArrayList<>();
        StringBuilder preview=new StringBuilder(tr("Copy old saves into the library. Original files will remain as backups."));
        int unreadable=0;
        for(int i=0;i<4;i++){
            if(data.migrated(i))continue;
            AtomicFile f=LibraryStore.legacy(getFilesDir(),maps,i);File base=f.getBaseFile();
            if(!base.exists()&&!new File(base.getPath()+".bak").exists()&&!new File(base.getPath()+".new").exists())continue;
            String name=maps?tr("Legacy map")+" "+(i+1):i==0?tr("Legacy quick save"):tr("Legacy vehicle")+" "+i;
            try(java.io.FileInputStream in=f.openRead()){
                byte[] bytes=NamedLibrary.readBounded(in,NamedLibrary.MAX_PAYLOAD);
                if(bytes.length==0)throw new java.io.IOException();
                slots.add(i);payloads.add(bytes);names.add(name);
                preview.append("\n").append(name).append(" — ").append(bytes.length).append(" B");
            }catch(java.io.IOException ex){unreadable++;}
        }
        if(unreadable>0)preview.append("\n").append(tr("Unreadable saves retained: ")).append(unreadable);
        if(slots.isEmpty()){new AlertDialog.Builder(this).setTitle(tr("Migrate old saves")).setMessage(preview+"\n"+tr("No readable unmigrated saves")).setPositiveButton(tr("OK"),null).show();return;}
        new AlertDialog.Builder(this).setTitle(tr("Migrate old saves")).setMessage(preview.toString())
            .setPositiveButton(tr("Copy"),(d,w)->{
                if(!libraryAllowed(maps))return;
                libraryBusy=true;long h=handle;
                view.queueEvent(()->{
                    boolean[] valid=new boolean[payloads.size()];
                    for(int i=0;i<valid.length;i++)valid[i]=validateLibraryPayload(maps,payloads.get(i));
                    runOnUiThread(()->{
                        libraryBusy=false;if(h!=handle||isDestroyed()||isFinishing())return;
                        int imported=0,rejected=0;
                        try{
                            LibraryStore store=libraryStore(maps);NamedLibrary current=store.read();
                            for(int i=0;i<valid.length;i++){
                                if(!valid[i]){rejected++;continue;}
                                if(current.migrated(slots.get(i)))continue;
                                current=current.migrate(slots.get(i),names.get(i),payloads.get(i),System.currentTimeMillis());imported++;
                            }
                            if(imported>0)store.write(current);
                            if(!paused)new AlertDialog.Builder(this).setTitle(tr("Migrate old saves")).setMessage(tr("Imported: ")+imported+"\n"+tr("Invalid saves retained: ")+rejected).setPositiveButton(tr("OK"),(a,b)->showLibrary(maps)).show();
                        }catch(java.io.IOException|IllegalArgumentException ex){libraryFailure();}
                    });
                });
            }).setNegativeButton(tr("Cancel"),null).show();
    }
    private void saveSettings(){
        prefs.edit() .putBoolean("replayAuto",replayAuto).putBoolean("replayLanAuto",replayLanAuto).putInt("replayLimit",replayLimit).putInt("touchSize",touchLayout.size).putInt("touchOpacity",touchLayout.opacity).putBoolean("touchMirrored",touchLayout.mirrored).putInt("steerInset",touchLayout.steerInset).putInt("pedalInset",touchLayout.pedalInset).putInt("steerRaise",touchLayout.steerRaise).putInt("pedalRaise",touchLayout.pedalRaise).putBoolean("coil",graphics.coil).putInt("renderScale",graphics.scale).putBoolean("linearUpscale",graphics.linear).putBoolean("materialDetail",graphics.material).putBoolean("fxaa",graphics.fxaa).putBoolean("textureDetail",graphics.texture).putInt("brightness",graphics.brightness).putInt("msaa",graphics.msaa).putBoolean("detailedModels",graphics.models).putInt("vegetationQuality",graphics.vegetation).putBoolean("extended",extended).putBoolean("showFps",showFps).putBoolean("vsync",vsync).putInt("fpsCap",fpsCap).putBoolean("soundEnabled",soundEnabled).putInt("soundVolume",soundVolume).putString("language",language).putBoolean("externalEnabled",externalEnabled).putBoolean("stickThrottle",stickThrottle).putInt("inputDeadzone",inputDeadzone).putInt("steeringCurve",steeringCurve).putInt("throttleCurve",throttleCurve).putBoolean("invertSteering",invertSteering).putBoolean("cameraStick",cameraStick).putInt("cameraSensitivity",cameraSensitivity).putInt("cameraAxes",cameraAxes).putBoolean("invertCameraX",invertCameraX).putBoolean("invertCameraY",invertCameraY).putBoolean("signedTriggers",signedTriggers).putString("keyboardBindings",keyboard.save()).putString("gamepadBindings",gamepad.save()).apply();
    }
    private void resetTiming(){synchronized(cameraLock){reset=true;}}
    private void settingsGraphics(LinearLayout form,SettingsDraft transaction){
        GraphicsSettings current=transaction.graphics;
        menuNote(form,"Last measured rendering configuration (applied settings)");
        RenderActual actual=currentHud==null?null:currentHud.render;
        if(actual==null)menuNote(form,"Waiting for game status");
        else{
            menuNote(form,tr("Render resolution")+": "+actual.width+" × "+actual.height+" | "+tr("Requested scale")+": "+actual.scale+"%");
            menuNote(form,"MSAA "+actual.samples+" / "+actual.requestedSamples+" | FXAA "+tr(actual.fxaa?"On":"Off")+" | "+tr("Surface texture")+" "+tr(actual.texture?"On":"Off"));
            menuNote(form,tr("Display refresh rate")+": "+(actual.displayHz>0?actual.displayHz+" Hz":"—")+" | "+tr("Scene brightness")+": "+actual.brightness+"%");
            menuNote(form,tr("VSync request")+": "+tr(actual.swapAccepted?"Accepted":"Unavailable")+" | "+tr(actual.fallback()?"Rendering fallback active":"No rendering fallback reported"));
        }
        final int[] caps={0,30,60,90,120,144};
        Spinner limit=settingsSpinner(form,"FPS limit",new String[]{"Unlimited","30","60","90","120","144"},indexOf(caps,transaction.fpsCap));
        CheckBox sync=settingsCheck(form,"Request VSync",transaction.vsync);
        String[] names={"Economy","Balanced","Base quality","High quality","Maximum quality","Custom quality"};
        Spinner preset=new Spinner(this);preset.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,tr(names)));
        int match=current.matchingPreset();preset.setSelection(match<0?GraphicsSettings.CUSTOM:match);form.addView(preset);
        TextView scaleLabel=new TextView(this);form.addView(scaleLabel);
        SeekBar scale=new SeekBar(this);scale.setMax(50);scale.setProgress(current.scale-50);form.addView(scale);
        CheckBox linear=new CheckBox(this);linear.setText(tr("Linear upscaling"));linear.setChecked(current.linear);form.addView(linear);
        CheckBox material=new CheckBox(this);material.setText(tr("Procedural material detail"));material.setChecked(current.material);form.addView(material);
        CheckBox spring=new CheckBox(this);spring.setText(tr("Detailed coil springs"));spring.setChecked(current.coil);form.addView(spring);
        CheckBox fxaa=new CheckBox(this);fxaa.setText(tr("FXAA anti-aliasing"));fxaa.setChecked(current.fxaa);form.addView(fxaa);
        CheckBox texture=new CheckBox(this);texture.setText(tr("Surface texture"));texture.setChecked(current.texture);form.addView(texture);
        TextView vegetationLabel=new TextView(this);vegetationLabel.setText(tr("Vegetation quality"));form.addView(vegetationLabel);
        Spinner vegetation=new Spinner(this);vegetation.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,
            tr(new String[]{"Vegetation off","Vegetation automatic","Vegetation full"})));
        vegetation.setSelection(current.vegetation);form.addView(vegetation);
        menuNote(form,"Map editor always shows vegetation. Video exports use automatic vegetation.");
        CheckBox models=settingsCheck(form,"Detailed part models (experimental)",current.models);
        menuNote(form,"Detailed models: local garage, driving, LAN and new replays. Old replays use legacy geometry.");
        TextView msaaLabel=new TextView(this);msaaLabel.setText(tr("Multisample anti-aliasing"));form.addView(msaaLabel);
        Spinner msaa=new Spinner(this);msaa.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,tr(new String[]{"MSAA off","MSAA 2x","MSAA 4x"})));
        msaa.setSelection(current.msaa==4?2:current.msaa==2?1:0);form.addView(msaa);
        TextView msaaHelp=new TextView(this);msaaHelp.setText(tr("MSAA depends on GPU support. Actual samples are shown in diagnostics."));form.addView(msaaHelp);
        final int[] samples={0,2,4};
        TextView brightnessLabel=new TextView(this);form.addView(brightnessLabel);
        SeekBar brightness=new SeekBar(this);brightness.setMax(40);brightness.setProgress(current.brightness-80);form.addView(brightness);
        brightnessLabel.setText(tr("Scene brightness")+": "+current.brightness+"%");
        brightness.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onProgressChanged(SeekBar bar,int progress,boolean user){brightnessLabel.setText(tr("Scene brightness")+": "+(progress+80)+"%");}
            public void onStartTrackingTouch(SeekBar bar){}
            public void onStopTrackingTouch(SeekBar bar){}
        });
        final boolean[] loading={false};
        Runnable refresh=()->{
            scaleLabel.setText(tr("3D resolution scale")+": "+(scale.getProgress()+50)+"%");
            if(!loading[0]){
                int m=new GraphicsSettings(scale.getProgress()+50,linear.isChecked(),material.isChecked(),spring.isChecked(),fxaa.isChecked(),texture.isChecked(),brightness.getProgress()+80,samples[msaa.getSelectedItemPosition()]).matchingPreset();
                preset.setSelection(m<0?GraphicsSettings.CUSTOM:m);
            }
        };
        scale.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onProgressChanged(SeekBar bar,int progress,boolean user){if(user)refresh.run();else scaleLabel.setText(tr("3D resolution scale")+": "+(progress+50)+"%");}
            public void onStartTrackingTouch(SeekBar bar){}
            public void onStopTrackingTouch(SeekBar bar){}
        });
        linear.setOnCheckedChangeListener((b,v)->refresh.run());material.setOnCheckedChangeListener((b,v)->refresh.run());spring.setOnCheckedChangeListener((b,v)->refresh.run());fxaa.setOnCheckedChangeListener((b,v)->refresh.run());texture.setOnCheckedChangeListener((b,v)->refresh.run());
        msaa.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){
            public void onItemSelected(android.widget.AdapterView<?> parent,View item,int position,long id){refresh.run();}
            public void onNothingSelected(android.widget.AdapterView<?> parent){}
        });
        // Preset selection is staged. Explicit load avoids overwriting manual controls.
        Button load=new Button(this);load.setText(tr("Load graphics preset"));CvUiStyle.button(load,dp(8),dp(1),255,false,false);
        form.addView(load);load.setOnClickListener(v->{
            int i=preset.getSelectedItemPosition();if(i<0||i>GraphicsSettings.MAXIMUM)return;
            Runnable applyPreset=()->{
                GraphicsSettings q=GraphicsSettings.preset(i);loading[0]=true;
                scale.setProgress(q.scale-50);linear.setChecked(q.linear);material.setChecked(q.material);spring.setChecked(q.coil);fxaa.setChecked(q.fxaa);texture.setChecked(q.texture);msaa.setSelection(q.msaa==4?2:q.msaa==2?1:0);
                loading[0]=false;refresh.run();
            };
            if(i==GraphicsSettings.MAXIMUM)new AlertDialog.Builder(this).setTitle(tr("Maximum quality")).setMessage(tr("Maximum quality adds GPU work and may reduce FPS. Load this preset?")).setPositiveButton(tr("Apply"),(d,w)->applyPreset.run()).setNegativeButton(tr("Cancel"),(d,w)->refresh.run()).show();
            else applyPreset.run();
        });
        TextView help=new TextView(this);help.setText(tr("Graphics changes affect the 3D view only; physics and touch UI stay unchanged. Choose a preset and load it, or adjust settings manually."));form.addView(help);
        refresh.run();
        captureSettings=()->{
            transaction.graphics=new GraphicsSettings(scale.getProgress()+50,linear.isChecked(),material.isChecked(),spring.isChecked(),fxaa.isChecked(),texture.isChecked(),brightness.getProgress()+80,samples[msaa.getSelectedItemPosition()],models.isChecked(),vegetation.getSelectedItemPosition());
            transaction.fpsCap=caps[limit.getSelectedItemPosition()];transaction.vsync=sync.isChecked();
        };
    }
    private SettingsDraft snapshotSettings(){
        SettingsDraft d=new SettingsDraft(graphics,touchLayout,keyboard,gamepad);
        d.fpsCap=fpsCap;d.vsync=vsync;d.extended=extended;d.showFps=showFps;d.sound=soundEnabled;d.volume=soundVolume;d.language=language;
        d.external=externalEnabled;d.stickThrottle=stickThrottle;d.deadzone=inputDeadzone;d.cameraStick=cameraStick;
        d.steeringCurve=steeringCurve;d.throttleCurve=throttleCurve;d.invertSteering=invertSteering;
        d.cameraSensitivity=cameraSensitivity;d.cameraAxes=cameraAxes;d.invertX=invertCameraX;d.invertY=invertCameraY;d.signedTriggers=signedTriggers;
        d.replayAuto=replayAuto;d.replayLanAuto=replayLanAuto;d.replayLimit=replayLimit;d.normalize();return d;
    }
    private void clearSettingsDraft(){
        settingsDraft=null;settingsCategory=SettingsDraft.Category.OVERVIEW;captureSettings=()->{};
    }
    private void leaveSettings(){
        clearSettingsDraft();
        if(navigation.back())buildMainMenu();else closeMainMenu();
    }
    private void applySettingsDraft(){
        if(settingsDraft==null||paused||modePending)return;
        captureSettings.run();SettingsDraft d=settingsDraft;d.normalize();
        if(!d.same(snapshotSettings())){
            clearInput();graphics=d.graphics;touchLayout=d.touch;fpsCap=d.fpsCap;vsync=d.vsync;extended=d.extended;showFps=d.showFps;
            replayAuto=d.replayAuto;replayLanAuto=d.replayLanAuto;replayLimit=d.replayLimit;
            long owner=handle;String autoRecord=replayAuto?"1":"0",lanAutoRecord=replayLanAuto?"1":"0";if(owner!=0)view.queueEvent(()->{if(owner==handle){editorCommand(owner,"replay_auto",autoRecord);editorCommand(owner,"replay_lan_auto",lanAutoRecord);}});
            soundEnabled=d.sound;soundVolume=d.volume;language=d.language;externalEnabled=d.external;stickThrottle=d.stickThrottle;
            inputDeadzone=d.deadzone;cameraStick=d.cameraStick;cameraSensitivity=d.cameraSensitivity;cameraAxes=d.cameraAxes;
            steeringCurve=d.steeringCurve;throttleCurve=d.throttleCurve;invertSteering=d.invertSteering;
            invertCameraX=d.invertX;invertCameraY=d.invertY;signedTriggers=d.signedTriggers;
            keyboard.load(d.keyboard.save());gamepad.load(d.gamepad.save());
            controls.configureExternal(externalEnabled,inputDeadzone,stickThrottle,steeringCurve,throttleCurve,invertSteering);applyTouchLayout();applyAudioSettings();saveSettings();resetTiming();
        }
        leaveSettings();refreshLanguage();
    }
    private void confirmDiscardSettings(Runnable action){
        if(settingsDraft==null){action.run();return;}
        captureSettings.run();
        if(settingsDraft.same(snapshotSettings())){action.run();return;}
        new AlertDialog.Builder(this).setMessage(tr("Discard unapplied settings changes?"))
            .setPositiveButton(tr("Discard"),(d,w)->action.run()).setNegativeButton(tr("Keep editing"),null).show();
    }
    private void settingsBack(){
        if(settingsCategory!=SettingsDraft.Category.OVERVIEW){
            captureSettings.run();settingsCategory=SettingsDraft.Category.OVERVIEW;buildMainMenu();
        }else confirmDiscardSettings(()->leaveSettings());
    }
    private void openSettingsCategory(SettingsDraft.Category category){
        captureSettings.run();settingsCategory=category;buildMainMenu();
    }
    private String settingsTitle(SettingsDraft.Category category){
        switch(category){
            case GRAPHICS:return "Graphics and display";
            case TOUCH:return "Touch controls";
            case CONTROLLERS:return "Controller settings";
            case KEYBOARD:return "Keyboard bindings";
            case GAMEPAD:return "Gamepad bindings";
            case AUDIO_LANGUAGE:return "Sound and language";
            case DIAGNOSTICS:return "Diagnostic settings";
            case REPLAYS:return "Replay settings";
            default:return "Settings";
        }
    }
    private CheckBox settingsCheck(LinearLayout body,String key,boolean checked){
        CheckBox field=new CheckBox(this);field.setText(tr(key));field.setChecked(checked);field.setMinHeight(dp(48));body.addView(field);return field;
    }
    private Spinner settingsSpinner(LinearLayout body,String key,String[] labels,int selected){
        menuNote(body,key);Spinner field=new Spinner(this);field.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,tr(labels)));
        field.setMinimumHeight(dp(48));field.setSelection(Math.max(0,Math.min(selected,labels.length-1)));body.addView(field);return field;
    }
    private static int indexOf(int[] values,int target){for(int i=0;i<values.length;i++)if(values[i]==target)return i;return 0;}
    private SeekBar settingsSlider(LinearLayout body,String key,int min,int max,int value){
        TextView label=new TextView(this);label.setTextColor(CvPalette.MUTED);body.addView(label);
        SeekBar field=new SeekBar(this);field.setMax(max-min);field.setProgress(value-min);field.setMinimumHeight(dp(48));body.addView(field);
        label.setText(tr(key)+": "+(field.getProgress()+min)+"%");
        field.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onProgressChanged(SeekBar b,int v,boolean user){label.setText(tr(key)+": "+(v+min)+"%");}
            public void onStartTrackingTouch(SeekBar b){}
            public void onStopTrackingTouch(SeekBar b){}
        });return field;
    }
    private void showConnectedControllers(){
        clearInput();
        StringBuilder report=new StringBuilder();int count=0;
        for(int id:InputDevice.getDeviceIds()){
            InputDevice device=InputDevice.getDevice(id);
            if(device==null||device.isVirtual())continue;
            int sources=device.getSources();
            boolean joystick=(sources&InputDevice.SOURCE_JOYSTICK)==InputDevice.SOURCE_JOYSTICK;
            boolean pad=(sources&InputDevice.SOURCE_GAMEPAD)==InputDevice.SOURCE_GAMEPAD;
            boolean keys=(sources&InputDevice.SOURCE_KEYBOARD)==InputDevice.SOURCE_KEYBOARD&&device.getKeyboardType()==InputDevice.KEYBOARD_TYPE_ALPHABETIC;
            if(!joystick&&!pad&&!keys)continue;
            if(++count>32)break;
            if(report.length()>0)report.append("\n\n");
            report.append(device.getName());
            if(pad||joystick)report.append(" · ").append(tr("Gamepad"));
            if(keys)report.append(" · ").append(tr("Keyboard"));
            if(joystick)for(InputDevice.MotionRange range:device.getMotionRanges()){
                if((range.getSource()&InputDevice.SOURCE_JOYSTICK)!=InputDevice.SOURCE_JOYSTICK)continue;
                report.append("\n").append(MotionEvent.axisToString(range.getAxis())).append(": ").append(range.getMin()).append(" … ").append(range.getMax())
                    .append(" · ").append(tr("Hardware dead zone")).append(" ").append(range.getFlat());
            }
        }
        if(report.length()==0)report.append(tr("No physical keyboard or gamepad detected"));
        TextView info=new TextView(this);info.setText(report.toString());info.setTextColor(CvPalette.TEXT);info.setTextSize(14);info.setPadding(dp(16),dp(8),dp(16),dp(8));
        ScrollView scroll=new ScrollView(this);scroll.addView(info);
        new AlertDialog.Builder(this).setTitle(tr("Connected controllers")).setView(scroll).setPositiveButton(tr("Close"),null)
            .setNeutralButton(tr("Refresh"),(dialog,which)->{if(!paused&&!isDestroyed())showConnectedControllers();}).show();
    }
    private void settingsControllers(LinearLayout body,SettingsDraft d){
        CheckBox external=settingsCheck(body,"Keyboard and gamepad",d.external),stick=settingsCheck(body,"Left stick controls throttle",d.stickThrottle);
        SeekBar dead=settingsSlider(body,"Gamepad dead zone",0,40,d.deadzone);
        String[] curves={"Linear response","Precise response","Strong response"};
        Spinner steering=settingsSpinner(body,"Steering response",curves,d.steeringCurve),throttle=settingsSpinner(body,"Throttle response",curves,d.throttleCurve);
        CheckBox invert=settingsCheck(body,"Invert analog steering",d.invertSteering);
        menuNote(body,"Response curves change analog inputs only. Digital controls retain full travel.");
        menuAction(body,"Connected controllers",()->showConnectedControllers(),false);
        CheckBox camera=settingsCheck(body,"Right stick camera",d.cameraStick);
        SeekBar sensitivity=settingsSlider(body,"Camera sensitivity",25,200,d.cameraSensitivity);
        Spinner axes=settingsSpinner(body,"Right stick axes",new String[]{"Automatic axis pair","Z / RZ","RX / RY"},d.cameraAxes);
        CheckBox ix=settingsCheck(body,"Invert camera horizontal",d.invertX),iy=settingsCheck(body,"Invert camera vertical",d.invertY);
        CheckBox signed=settingsCheck(body,"Signed trigger range (only if resting at minimum)",d.signedTriggers);
        menuNote(body,"Default keys: WASD / arrows, Space brake, F/R pulse, E/Q gears. Editor: R rotate, G grid, Page Up/Down layers, Delete erase, Ctrl+Z/Y undo/redo.");
        captureSettings=()->{
            d.external=external.isChecked();d.stickThrottle=stick.isChecked();d.deadzone=dead.getProgress();
            d.steeringCurve=AxisProfile.sanitizeCurve(steering.getSelectedItemPosition());d.throttleCurve=AxisProfile.sanitizeCurve(throttle.getSelectedItemPosition());d.invertSteering=invert.isChecked();
            d.cameraStick=camera.isChecked();d.cameraSensitivity=sensitivity.getProgress()+25;d.cameraAxes=AxisProfile.sanitize(axes.getSelectedItemPosition());
            d.invertX=ix.isChecked();d.invertY=iy.isChecked();d.signedTriggers=signed.isChecked();
        };
    }
    private void settingsAudio(LinearLayout body,SettingsDraft d){
        CheckBox sound=settingsCheck(body,"Game sound",d.sound);
        SeekBar volume=settingsSlider(body,"Sound volume",0,100,d.volume);
        String[] languages={"system","en","ru"};
        Spinner lang=settingsSpinner(body,"Language",new String[]{"System language","English","Русский"},"en".equals(d.language)?1:"ru".equals(d.language)?2:0);
        menuNote(body,"Language and sound change when settings are applied.");
        captureSettings=()->{d.sound=sound.isChecked();d.volume=volume.getProgress();d.language=languages[lang.getSelectedItemPosition()];};
    }
    private void settingsReplays(LinearLayout body,SettingsDraft d){
        CheckBox automatic=settingsCheck(body,"Automatically record local runs",d.replayAuto);
        CheckBox lanAutomatic=settingsCheck(body,"Automatically record LAN matches",d.replayLanAuto);
        menuNote(body,"LAN recordings are stored locally. One automatic fragment per round; unfinished fragments are retained.");
        TextView label=new TextView(this);body.addView(label);
        SeekBar count=new SeekBar(this);count.setMax(ReplayStore.MAX_LIMIT-1);count.setProgress(d.replayLimit-1);count.setMinimumHeight(dp(48));body.addView(count);
        label.setText(tr("Recent replay limit")+": "+d.replayLimit);
        count.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onProgressChanged(SeekBar bar,int v,boolean user){label.setText(tr("Recent replay limit")+": "+(v+1));}
            public void onStartTrackingTouch(SeekBar bar){}public void onStopTrackingTouch(SeekBar bar){}
        });
        menuNote(body,"A lower limit removes oldest ordinary recordings only after the next successful save. Favorites are protected.");
        menuNote(body,"Recorded scenes, terrain, synthesized sound and available objective state. Older recordings may lack terrain or objectives.");
        captureSettings=()->{d.replayAuto=automatic.isChecked();d.replayLanAuto=lanAutomatic.isChecked();d.replayLimit=count.getProgress()+1;};
    }
    private void settingsDiagnostics(LinearLayout body,SettingsDraft d){
        CheckBox detail=settingsCheck(body,"Extended diagnostics",d.extended);
        CheckBox counter=settingsCheck(body,"Show FPS overlay",d.showFps);
        menuNote(body,"Actual GPU samples and rendering fallback are shown in the diagnostic report.");
        menuNote(body,"Recording and game status remain visible when FPS is hidden.");
        captureSettings=()->{d.extended=detail.isChecked();d.showFps=counter.isChecked();};
        menuAction(body,"Diagnostics and benchmark",()->confirmDiscardSettings(()->{
            clearSettingsDraft();openPage(Page.DIAGNOSTICS);
        }),false);
    }
    private void buildSettingsPage(){
        if(settingsDraft==null){settingsDraft=snapshotSettings();settingsCategory=SettingsDraft.Category.OVERVIEW;}
        SettingsDraft d=settingsDraft;SettingsDraft.Category category=settingsCategory;captureSettings=()->{};
        LinearLayout shell=new LinearLayout(this);shell.setOrientation(LinearLayout.VERTICAL);shell.setPadding(dp(12),dp(8),dp(12),dp(8));
        LinearLayout header=new LinearLayout(this);header.setGravity(Gravity.CENTER_VERTICAL);
        header.addView(menuButton("Back",()->settingsBack(),false));
        TextView title=new TextView(this);title.setText(tr(settingsTitle(category)));title.setTextColor(CvPalette.TEXT);title.setTextSize(22);title.setTypeface(null,Typeface.BOLD);
        title.setPadding(dp(8),0,dp(8),0);header.addView(title,new LinearLayout.LayoutParams(0,-2,1));shell.addView(header);
        ScrollView scroll=new ScrollView(this);scroll.setFillViewport(true);
        LinearLayout body=new LinearLayout(this);body.setOrientation(LinearLayout.VERTICAL);
        switch(category){
            case GRAPHICS:settingsGraphics(body,d);break;
            case TOUCH:settingsTouch(body,d);break;
            case CONTROLLERS:settingsControllers(body,d);break;
            case KEYBOARD:settingsBindings(body,d,false);break;
            case GAMEPAD:settingsBindings(body,d,true);break;
            case AUDIO_LANGUAGE:settingsAudio(body,d);break;
            case DIAGNOSTICS:settingsDiagnostics(body,d);break;
            case REPLAYS:settingsReplays(body,d);break;
            default:
                menuNote(body,"Changes are staged until Apply. Back from a category keeps the draft.");
                for(SettingsDraft.Category c:SettingsDraft.Category.values())if(c!=SettingsDraft.Category.OVERVIEW)
                    menuAction(body,settingsTitle(c),()->openSettingsCategory(c),false);
                break;
        }
        scroll.addView(body,new ScrollView.LayoutParams(-1,-2));shell.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));
        LinearLayout footer=new LinearLayout(this);
        String reset=category==SettingsDraft.Category.OVERVIEW?"Reset all":"Reset category";
        Button defaults=menuButton(reset,()->{
            captureSettings.run();
            new AlertDialog.Builder(this).setMessage(tr(category==SettingsDraft.Category.OVERVIEW?"Reset all settings in the draft?":"Reset this category in the draft?"))
                .setPositiveButton(tr("Defaults"),(x,y)->{if(settingsDraft==d){d.reset(category,prerelease);buildMainMenu();}})
                .setNegativeButton(tr("Cancel"),null).show();
        },false);
        for(Button b:new Button[]{defaults,menuButton("Cancel",()->confirmDiscardSettings(()->leaveSettings()),false),menuButton("Apply",()->applySettingsDraft(),true)}){
            LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(0,-2,1);lp.setMargins(dp(2),dp(2),dp(2),dp(2));footer.addView(b,lp);
        }
        shell.addView(footer);mainMenu.addView(shell,new FrameLayout.LayoutParams(-1,-1));
    }
    private void applyAudioSettings(){
        ++audioGeneration;
        if(audio!=null){audio.configure(soundEnabled,soundVolume);audio.setActive(!paused&&hasWindowFocus());}
    }
    private String buildStamp(){
        try(java.io.BufferedReader reader=new java.io.BufferedReader(new java.io.InputStreamReader(getAssets().open("build-info.txt"),StandardCharsets.UTF_8))){
            String line=reader.readLine();return line==null?"build=unknown":line;
        }catch(java.io.IOException e){return "build=unknown";}
    }
    private void saveJournal(boolean copy){
        if(handle==0)return;
        String report=buildStamp()+"\n"+exportJournal(handle);
        // Bounded private file, rewritten rather than unbounded append.
        try(FileOutputStream file=openFileOutput("native-diagnostics.txt",MODE_PRIVATE)){
            file.write(report.getBytes(StandardCharsets.UTF_8));
            if(copy){
                ClipboardManager cm=(ClipboardManager)getSystemService(CLIPBOARD_SERVICE);
                cm.setPrimaryClip(ClipData.newPlainText("Crafty Vehicles diagnostics",report));
                Toast.makeText(this,tr("Report copied and saved"),Toast.LENGTH_SHORT).show();
            }
        }catch(java.io.IOException e){
            android.util.Log.e("CVNative","Journal save failed",e);
            if(copy)Toast.makeText(this,tr("Report save failed"),Toast.LENGTH_SHORT).show();
        }
    }
    @Override public void onCreate(Bundle state){
        super.onCreate(state);
        if(state!=null){
            libraryPicker=state.getInt("libraryPicker");libraryExportId=state.getInt("libraryExportId");libraryImportName=state.getString("libraryImportName");
            replayPicker=state.getInt("replayPicker");replayExportId=state.getString("replayExportId");
            libraryBusy=libraryRequest(libraryPicker)||replayRequest(replayPicker);
        }
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().getDecorView().setSystemUiVisibility(5894|1024|512);
        // Current shell is a development preview. Release uses an explicit
        // distribution channel, not the Java or CMake debug flag.
        prefs=getSharedPreferences("native_settings",MODE_PRIVATE);
        partPinned=prefs.getBoolean("construction_palette_pin",false);
        metricsAnchor=HudMetrics.anchor(prefs.getInt("hud_metrics_anchor",0));reportAnchor=HudMetrics.anchor(prefs.getInt("hud_report_anchor",100));
        metricsBottom=prefs.getBoolean("hud_metrics_bottom",false);reportBottom=prefs.getBoolean("hud_report_bottom",false);
        vehicleToolOrder=EditorUiState.parseOrder(prefs.getString("hud_vehicle_tools",""));mapToolOrder=EditorUiState.parseOrder(prefs.getString("hud_map_tools",""));
        replayAuto=prefs.getBoolean("replayAuto",false);replayLanAuto=prefs.getBoolean("replayLanAuto",false);replayLimit=ReplayStore.limit(prefs.getInt("replayLimit",ReplayStore.DEFAULT_LIMIT));
        replayStore=new ReplayStore(new File(getFilesDir(),"native-replays"));
        replayJournal=new ReplayJournal(new File(getFilesDir(),"native-replay-journals"),careerSession);
        language=UiLanguage.normalize(prefs.getString("language","system"));russian=UiLanguage.russian(language,java.util.Locale.getDefault());
        touchLayout=new TouchLayout(prefs.getInt("touchSize",TouchLayout.DEFAULT_SIZE),prefs.getInt("touchOpacity",TouchLayout.DEFAULT_OPACITY),prefs.getBoolean("touchMirrored",false),prefs.getInt("steerInset",0),prefs.getInt("pedalInset",0),prefs.getInt("steerRaise",0),prefs.getInt("pedalRaise",0));
        graphics=new GraphicsSettings(prefs.getInt("renderScale",100),prefs.getBoolean("linearUpscale",true),prefs.getBoolean("materialDetail",false),prefs.getBoolean("coil",false),prefs.getBoolean("fxaa",false),prefs.getBoolean("textureDetail",false),prefs.getInt("brightness",100),prefs.getInt("msaa",0),prefs.getBoolean("detailedModels",false),prefs.getInt("vegetationQuality",GraphicsSettings.VEGETATION_AUTO));extended=prefs.getBoolean("extended",prerelease);showFps=prefs.getBoolean("showFps",prerelease);
        vsync=prefs.getBoolean("vsync",!prerelease);fpsCap=prefs.getInt("fpsCap",prerelease?0:120);
        soundEnabled=prefs.getBoolean("soundEnabled",true);soundVolume=AudioSamples.clamp(prefs.getInt("soundVolume",60),0,100);
        externalEnabled=prefs.getBoolean("externalEnabled",true);stickThrottle=prefs.getBoolean("stickThrottle",true);inputDeadzone=AudioSamples.clamp(prefs.getInt("inputDeadzone",15),0,40);
        steeringCurve=AxisProfile.sanitizeCurve(prefs.getInt("steeringCurve",AxisProfile.LINEAR));throttleCurve=AxisProfile.sanitizeCurve(prefs.getInt("throttleCurve",AxisProfile.LINEAR));invertSteering=prefs.getBoolean("invertSteering",false);
        cameraStick=prefs.getBoolean("cameraStick",true);cameraSensitivity=AudioSamples.clamp(prefs.getInt("cameraSensitivity",100),25,200);
        cameraAxes=AxisProfile.sanitize(prefs.getInt("cameraAxes",AxisProfile.AUTO));invertCameraX=prefs.getBoolean("invertCameraX",false);invertCameraY=prefs.getBoolean("invertCameraY",false);signedTriggers=prefs.getBoolean("signedTriggers",false);
        keyboard.load(prefs.getString("keyboardBindings",""));gamepad.load(prefs.getString("gamepadBindings",""));
        controls.configureExternal(externalEnabled,inputDeadzone,stickThrottle,steeringCurve,throttleCurve,invertSteering);
        inputManager=(InputManager)getSystemService(INPUT_SERVICE);if(inputManager!=null)inputManager.registerInputDeviceListener(inputListener,new android.os.Handler(android.os.Looper.getMainLooper()));
        setVolumeControlStream(android.media.AudioManager.STREAM_MUSIC);
        audio=new GameAudio(this);audio.configure(soundEnabled,soundVolume);
        handle=create(prerelease);
        if(handle!=0){
            editorCommand(handle,"replay_auto",replayAuto?"1":"0");editorCommand(handle,"replay_lan_auto",replayLanAuto?"1":"0");initialDraft[0]=exportBlueprint(handle);
            String map=editorCommand(handle,"map_export","");
            if(map!=null&&map.startsWith("MAP JSON\n"))initialDraft[1]=map.substring("MAP JSON\n".length()).getBytes(StandardCharsets.UTF_8);
        }
        FrameLayout root=new FrameLayout(this);root.setMotionEventSplittingEnabled(true);
        hud=new FrameLayout(this);hud.setMotionEventSplittingEnabled(true);hud.setPadding(dp(20),dp(20),dp(20),dp(20));
        fps=new TextView(this);fps.setTextColor(Color.WHITE);fps.setTypeface(null,Typeface.BOLD);fps.setTextSize(14);
        fps.setBackgroundColor(CvPalette.PANEL);fps.setPadding(dp(8),dp(3),dp(8),dp(3));fps.setText("FPS --");fps.setMaxLines(3);
        status=new TextView(this);status.setTextColor(Color.WHITE);status.setBackgroundColor(0xd920313e);
        status.setPadding(dp(6),dp(2),dp(6),dp(2));status.setTextSize(11);status.setText(tr("Initializing native scene"));
        detailsScroll=new HudDetailScroll(this,status);
        view=new GLSurfaceView(this);
        view.setEGLContextClientVersion(3);
        view.setEGLConfigChooser(8,8,8,0,24,0);
        view.setPreserveEGLContextOnPause(false);
        view.setRenderer(new GLSurfaceView.Renderer(){
            private int width,height;
            private boolean ready;
            private long lastDisplaySample,lastAudioSample,lastCameraSample;
            private ControlState.Drive previousInput;
            private float displayHz;
            @Override public void onSurfaceCreated(GL10 unused,EGLConfig config){
                if(benchmarkRunning){
                    // Old context handles cannot be deleted in the new context.
                    if(benchmarkHandle!=0){destroy(benchmarkHandle);benchmarkHandle=0;}
                    finishBenchmarkGl("context changed");
                }
                String s=surface(handle);ready=s.startsWith("OK ");update(s);
            }
            @Override public void onSurfaceChanged(GL10 unused,int w,int h){width=w;height=h;}
            @Override public void onDrawFrame(GL10 unused){
                if(!ready||width<=0||height<=0)return;
                float y,p,z;boolean restart;
                synchronized(cameraLock){y=yaw;p=pitch;z=zoom;yaw=pitch=0;zoom=1;restart=reset;reset=false;}
                long displayNow=android.os.SystemClock.elapsedRealtime();
                if(lastDisplaySample==0||displayNow-lastDisplaySample>=1000){
                    Display display=view.getDisplay();
                    displayHz=display==null?0:display.getRefreshRate();
                    lastDisplaySample=displayNow;
                }
                if(benchmarkRunning){benchmarkFrame(width,height,displayHz);return;}
                if(galleryViewing){drawGallery(width,height,y,p,z);return;}
                if(galleryClosing)return;
                if(replayViewing){replayFrame(width,height,y,p,z,displayNow);return;}
                ControlState.Drive input=controls.drive();
                // Monotonic publication-to-GL-read latency, not end-to-end display latency.
                float inputAge=-1;
                if(previousInput!=null&&previousInput!=input&&!restart)
                    inputAge=Math.max(0,Math.min(60000,(System.nanoTime()-input.publishedNanos)/1000000f));
                previousInput=input;
                float dt=restart||lastCameraSample==0?0:Math.min(50,Math.max(0,displayNow-lastCameraSample))/1000f;
                lastCameraSample=displayNow;
                float scale=dt*cameraSensitivity/100f;
                y-=input.cameraX*2.4f*scale;p+=input.cameraY*1.6f*scale;
                GraphicsSettings quality=graphics;
                String s=frame(handle,width,height,input.throttle,input.steer,input.brake,y,p,z,quality.coil,restart,extended,fpsCap,vsync,displayHz,quality.scale,quality.linear,quality.material,quality.fxaa,quality.texture,quality.brightness,quality.msaa,quality.models,mapEditing?GraphicsSettings.VEGETATION_FULL:quality.vegetation,inputAge);
                if(s!=null&&s.startsWith("ERROR:")){
                    ready=false;
                    runOnUiThread(()->{if(audio!=null)audio.accept(0);});
                }
                if(ready){pollAutoCheckpoint(handle,false);pollPrivateRecovery(handle,false);pollDraftStatus(handle,displayNow);}
                if(displayNow-lastAudioSample>=50&&audioQueued.compareAndSet(false,true)){
                    lastAudioSample=displayNow;
                    final int generation=audioGeneration;
                    final long sample=ready?audioSample(handle):0;
                    runOnUiThread(()->{
                        try{if(generation==audioGeneration&&!paused&&!isDestroyed()&&audio!=null)audio.accept(sample);}
                        finally{audioQueued.set(false);}
                    });
                }
                // Native returns a report only about once a second. Never discard it.
                if(s!=null){
                    update(s);
                    final long owner=handle;
                    if(ready&&!editing&&!paused&&!modePending&&!galleryViewing&&!replayViewing&&s.startsWith("HUD3\n")){
                        long generation=runUiGeneration;String wire=editorCommand(owner,"equipment_ui","");
                        final String report=wire==null?"":wire;
                        runOnUiThread(()->{if(owner==handle)acceptEquipment(report,generation);});
                    }pollCareerOnGl(owner);pollReplayOnGl(owner);final int state=editorUiState(owner);
                    final String mapSnapshot=mapHud(owner);
                    final boolean mapChanged=!java.util.Objects.equals(mapSnapshot,lastMapHudOnGl);
                    if(mapChanged)lastMapHudOnGl=mapSnapshot;
                    if(state!=editorStateBits||mapChanged)runOnUiThread(()->{if(owner==handle&&!isDestroyed()){applyEditorState(state);if(mapChanged)applyMapStatus(mapSnapshot);}});
                }
            }
        });
        view.setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);
        cameraScale=new android.view.ScaleGestureDetector(this,new android.view.ScaleGestureDetector.SimpleOnScaleGestureListener(){
            @Override public boolean onScale(android.view.ScaleGestureDetector detector){
                float factor=detector.getScaleFactor();
                if(Float.isFinite(factor)&&factor>0)synchronized(cameraLock){zoom*=Math.max(0.5f,Math.min(2f,1f/factor));}
                return true;
            }
        });
        cameraScale.setQuickScaleEnabled(false);
        view.setOnTouchListener((v,e)->{
            if(layoutEditing||paused||(!replayViewing&&!galleryViewing&&(menuVisible()||modePending)))return true;
            int a=e.getActionMasked();
            if(a==MotionEvent.ACTION_DOWN){pinchSeen=false;}
            if(a==MotionEvent.ACTION_POINTER_DOWN)pinchSeen=true;
            cameraScale.onTouchEvent(e);
            if(a==MotionEvent.ACTION_DOWN){closeInspector();cameraPointer=e.getPointerId(0);lastX=downX=e.getX();lastY=downY=e.getY();moved=false;return true;}
            // A multi-pointer gesture must never end as a construction tap.
            if(a==MotionEvent.ACTION_POINTER_DOWN)moved=true;
            if(a==MotionEvent.ACTION_MOVE&&cameraPointer>=0){
                int i=e.findPointerIndex(cameraPointer);
                if(i>=0){float x=e.getX(i),y=e.getY(i);
                    if(Math.hypot(x-downX,y-downY)>dp(8))moved=true;
                    if(!pinchSeen&&(replayViewing||galleryViewing||!editing||moved)){synchronized(cameraLock){yaw+=(lastX-x)*0.006f;pitch+=(y-lastY)*0.004f;}}
                    lastX=x;lastY=y;
                }
            }
            if(a==MotionEvent.ACTION_UP&&editing&&!paused&&!modePending&&!moved&&cameraPointer>=0&&handle!=0&&v.getWidth()>0&&v.getHeight()>0&&Math.hypot(e.getX()-downX,e.getY()-downY)<=dp(8)){
                final float x=e.getX()/v.getWidth(),y=e.getY()/v.getHeight(),aspect=(float)v.getWidth()/v.getHeight();
                long h=handle;
                view.queueEvent(()->{String result=editorTap(h,x,y,aspect);int editorBits=editorUiState(h);String mapSnapshot=mapHud(h);lastMapHudOnGl=mapSnapshot;
                    runOnUiThread(()->{if(h==handle&&!isDestroyed()){editorMessage(result);applyEditorState(editorBits);applyMapStatus(mapSnapshot);}});});
            }
            if(a==MotionEvent.ACTION_CANCEL||a==MotionEvent.ACTION_UP)cameraPointer=-1;
            else if(a==MotionEvent.ACTION_POINTER_UP&&e.getPointerId(e.getActionIndex())==cameraPointer){
                int i=e.getActionIndex()==0?1:0;
                cameraPointer=e.getPointerId(i);lastX=e.getX(i);lastY=e.getY(i);moved=true;
            }
            return true;
        });
        root.addView(view,new FrameLayout.LayoutParams(-1,-1));
        root.addView(hud,new FrameLayout.LayoutParams(-1,-1));
        root.setOnApplyWindowInsetsListener((v,insets)->{applyInsets(insets);if(mainMenu!=null)mainMenu.setPadding(hud.getPaddingLeft(),hud.getPaddingTop(),hud.getPaddingRight(),hud.getPaddingBottom());fitTouchButtons();return insets;});
        LinearLayout top=new LinearLayout(this);hudTop=top;top.setOrientation(LinearLayout.VERTICAL);top.setMotionEventSplittingEnabled(true);
        LinearLayout header=new LinearLayout(this);header.setGravity(Gravity.CENTER_VERTICAL);header.setMotionEventSplittingEnabled(true);
        FrameLayout headerLabel=new FrameLayout(this);
        headerLabel.addView(fps,new FrameLayout.LayoutParams(-2,-2,Gravity.START|Gravity.CENTER_VERTICAL));
        header.addView(headerLabel,new LinearLayout.LayoutParams(0,-2,1));
        LinearLayout options=new LinearLayout(this);options.setMotionEventSplittingEnabled(true);
        modeButton=hudAction("Garage",()->switchMode());
        layoutButton=compactHudButton("Edit control layout",()->{},false);
        layoutButton.setOnClickListener(v->toggleControlLayout());
        layoutButton.setOnLongClickListener(v->{if(!layoutEditing)return false;if(editing){layoutReset=true;controlDraft.clear();editorToolDraft.clear();selectedEditorTool=null;selectedControl=null;refreshEditorToolbar(true);return true;}layoutReset=true;controlDraft.clear();selectedControl=null;metricsAnchor=0;reportAnchor=100;metricsBottom=false;reportBottom=false;applyPanelAnchors();applyTouchLayout();return true;});
        layoutMinus=compactHudButton("Decrease selected control size",()->{},false);layoutPlus=compactHudButton("Increase selected control size",()->{},false);
        layoutMinus.setOnClickListener(v->resizeSelectedControl(-10));layoutPlus.setOnClickListener(v->resizeSelectedControl(10));
        layoutMinus.setVisibility(View.GONE);layoutPlus.setVisibility(View.GONE);
        layoutPageButton=compactHudButton("Equipment pages",()->{},false);layoutPageButton.setOnClickListener(v->showEquipmentPages());layoutPageButton.setVisibility(View.GONE);
        for(Button action:new Button[]{hudAction("Menu",()->openMainMenu()),modeButton,hudAction("Camera",()->cameraControls()),hudAction("Details",()->showHudDetails()),layoutButton,layoutMinus,layoutPlus,layoutPageButton})
            options.addView(action,compactHudParams((String)action.getTag()));
        HorizontalScrollView headerActions=compactHudScroll(options);
        header.addView(headerActions,new LinearLayout.LayoutParams(-2,-2));top.addView(header,new LinearLayout.LayoutParams(-1,-2));
        refreshHudChrome();
        metricStrip=new GameMetricStrip(this);
        metricsDock=new HudDockRow(this,metricStrip,value->metricsAnchor=value);
        reportDock=new HudDockRow(this,detailsScroll,value->reportAnchor=value);
        top.addView(metricsDock,new LinearLayout.LayoutParams(-1,-2));
        top.addView(reportDock,new LinearLayout.LayoutParams(-1,-2));
        hud.addView(top,new FrameLayout.LayoutParams(-1,-2,Gravity.TOP));
        drivingHud=new FrameLayout(this);drivingHud.setMotionEventSplittingEnabled(true);
        driveRow=new FrameLayout(this);driveRow.setMotionEventSplittingEnabled(true);
        drivingHud.addView(driveRow,new FrameLayout.LayoutParams(-1,-1,Gravity.TOP));
        overflowActions=new LinearLayout(this);overflowActions.setMotionEventSplittingEnabled(true);
        overflowRail=compactHudScroll(overflowActions);overflowRail.setHorizontalScrollBarEnabled(true);overflowRail.setVisibility(View.GONE);
        drivingHud.addView(overflowRail,new FrameLayout.LayoutParams(-1,dp(52),Gravity.BOTTOM));
        hud.addView(drivingHud,new FrameLayout.LayoutParams(-1,-1,Gravity.TOP));
        hudBottomInfo=new LinearLayout(this);hudBottomInfo.setOrientation(LinearLayout.VERTICAL);
        hud.addView(hudBottomInfo,new FrameLayout.LayoutParams(-1,-2,Gravity.BOTTOM));applyPanelAnchors();
        addDriveControl("LEFT",ControlState.LEFT);addDriveControl("RIGHT",ControlState.RIGHT);
        addDriveControl("REV",ControlState.REVERSE);addDriveControl("BRAKE",ControlState.BRAKE);addDriveControl("DRIVE",ControlState.DRIVE);
        refreshQuickActions(true);
        editorPanel=new LinearLayout(this);editorPanel.setOrientation(LinearLayout.VERTICAL);
        editorHint=new TextView(this);editorHint.setTextColor(Color.WHITE);editorHint.setBackgroundColor(0xd920313e);editorHint.setTextSize(13);
        editorHint.setMaxLines(1);editorHint.setEllipsize(android.text.TextUtils.TruncateAt.END);
        editorHint.setOnClickListener(v->{if(editing&&!paused&&!modePending)new AlertDialog.Builder(this).setMessage(editorHint.getText()).setPositiveButton(tr("Close"),null).show();});
        editorHint.setText(tr("Select or choose a tool"));editorPanel.addView(editorHint,new LinearLayout.LayoutParams(-2,-2));
        mapStatus=new TextView(this);mapStatus.setTextSize(12);mapStatus.setMaxLines(2);mapStatus.setEllipsize(android.text.TextUtils.TruncateAt.END);
        mapStatus.setPadding(dp(6),dp(2),dp(6),dp(2));mapStatus.setBackgroundColor(0xe0223441);mapStatus.setVisibility(View.GONE);
        editorPanel.addView(mapStatus,new LinearLayout.LayoutParams(-2,-2));
        editorToolbar=new LinearLayout(this);editorToolbar.setOrientation(LinearLayout.HORIZONTAL);editorToolbar.setGravity(Gravity.CENTER_VERTICAL);
        editorToolScroll=compactHudScroll(editorToolbar);editorToolScroll.setHorizontalScrollBarEnabled(true);editorToolScroll.setMinimumHeight(dp(52));
        editorFloating=new FrameLayout(this);editorFloating.setMotionEventSplittingEnabled(true);editorFloating.setVisibility(View.GONE);
        hud.addView(editorFloating,new FrameLayout.LayoutParams(-1,0,Gravity.TOP));
        editorPanel.addView(editorToolScroll,new LinearLayout.LayoutParams(-2,-2));refreshEditorToolbar(true);
        editorPanel.setVisibility(View.GONE);
        hud.addView(editorPanel,new FrameLayout.LayoutParams(-1,-2,Gravity.BOTTOM));
        Runnable fitStatus=()->{
            int safeHeight=hud.getHeight()-hud.getPaddingTop()-hud.getPaddingBottom();
            int chrome=header.getMeasuredHeight()+(metricStrip.getVisibility()==View.VISIBLE?metricStrip.getMeasuredHeight():0)+(editing?editorPanel.getMeasuredHeight():dp(64));
            detailsScroll.setAvailableHeight(HudMetrics.reportBudget(safeHeight,chrome,dp(8)));
        };
        View.OnLayoutChangeListener statusBudget=(v,l,t,r,b,ol,ot,or,ob)->fitStatus.run();
        header.addOnLayoutChangeListener(statusBudget);metricStrip.addOnLayoutChangeListener(statusBudget);
        drivingHud.addOnLayoutChangeListener(statusBudget);editorPanel.addOnLayoutChangeListener(statusBudget);
        View.OnLayoutChangeListener dockBudget=(v,l,t,r,b,ol,ot,or,ob)->{layoutInspector();layoutPartBrowser();fitEditorControls();};
        hudTop.addOnLayoutChangeListener(dockBudget);editorPanel.addOnLayoutChangeListener(dockBudget);
        hudTop.addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob)->fitTouchButtons());
        hudBottomInfo.addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob)->fitTouchButtons());
        Runnable arrangeHud=()->{
            int safeWidth=hud.getWidth()-hud.getPaddingLeft()-hud.getPaddingRight();
            int actionCount=0;for(int i=0;i<options.getChildCount();i++)if(options.getChildAt(i).getVisibility()!=View.GONE)actionCount++;
            boolean stacked=safeWidth<dp(HudMetrics.headerWidth(actionCount));
            int orientation=stacked?LinearLayout.VERTICAL:LinearLayout.HORIZONTAL;
            if(header.getOrientation()!=orientation){
                header.setOrientation(orientation);
                headerLabel.setLayoutParams(stacked?new LinearLayout.LayoutParams(-1,-2):new LinearLayout.LayoutParams(0,-2,1));
                headerActions.setLayoutParams(new LinearLayout.LayoutParams(stacked?-1:-2,-2));
            }
            fitTouchButtons();
            fitStatus.run();
            layoutInspector();layoutPartBrowser();fitEditorControls();
        };
        hud.addOnLayoutChangeListener((view,l,t,r,b,ol,ot,or,ob)->arrangeHud.run());
        options.addOnLayoutChangeListener((view,l,t,r,b,ol,ot,or,ob)->arrangeHud.run());
        mainMenu=new FrameLayout(this);mainMenu.setBackgroundColor(CvPalette.BACKGROUND);mainMenu.setClickable(true);mainMenu.setFocusableInTouchMode(true);mainMenu.setPadding(dp(20),dp(20),dp(20),dp(20));
        root.addView(mainMenu,new FrameLayout.LayoutParams(-1,-1));hud.setVisibility(View.INVISIBLE);buildMainMenu();mainMenu.requestFocus();
        benchmarkOverlay=new LinearLayout(this);benchmarkOverlay.setOrientation(LinearLayout.HORIZONTAL);benchmarkOverlay.setBackgroundColor(0xd920313e);
        benchmarkProgress=new TextView(this);benchmarkProgress.setTextColor(Color.WHITE);benchmarkProgress.setPadding(dp(8),dp(8),dp(8),dp(8));
        benchmarkOverlay.addView(benchmarkProgress,new LinearLayout.LayoutParams(0,-2,1));
        benchmarkOverlay.addView(toggle("Cancel",()->benchmarkStop=true));benchmarkOverlay.setVisibility(View.GONE);
        root.addView(benchmarkOverlay,new FrameLayout.LayoutParams(-1,-2,Gravity.TOP));
        galleryOverlay=new LinearLayout(this);galleryOverlay.setOrientation(LinearLayout.VERTICAL);galleryOverlay.setBackgroundColor(0xe020313e);
        galleryLabel=new TextView(this);galleryLabel.setTextColor(Color.WHITE);galleryLabel.setPadding(dp(8),dp(4),dp(8),dp(4));galleryOverlay.addView(galleryLabel);
        LinearLayout galleryControls=new LinearLayout(this);
        galleryControls.addView(toggle("◀",()->galleryStep(-1)));galleryControls.addView(toggle("▶",()->galleryStep(1)));
        galleryControls.addView(toggle("Choose part",()->chooseGalleryPart()));
        galleryModeButton=toggle("Detailed models",()->{galleryDetailed=!galleryDetailed;updateGalleryLabel();});galleryControls.addView(galleryModeButton);
        galleryTextureButton=toggle("Textures on",()->{galleryTexture=!galleryTexture;updateGalleryLabel();});galleryControls.addView(galleryTextureButton);
        galleryOrientationButton=toggle("Orientation",()->{
            String[] orientationOptions=new String[24];for(int i=0;i<24;i++)orientationOptions[i]=tr("Orientation")+" "+(i+1);
            new AlertDialog.Builder(this).setTitle(tr("Orientation")).setSingleChoiceItems(orientationOptions,galleryOrientation,(d,i)->{galleryOrientation=i;updateGalleryLabel();d.dismiss();}).setNegativeButton(tr("Cancel"),null).show();
        });galleryControls.addView(galleryOrientationButton);
        galleryHealthButton=toggle("Model health",()->{galleryHealth=galleryHealth==100?50:galleryHealth==50?0:100;updateGalleryLabel();});galleryControls.addView(galleryHealthButton);
        galleryStateButton=toggle("Preview state",()->{galleryState=galleryState<0?0:galleryState==0?50:galleryState==50?100:-1;updateGalleryLabel();});galleryControls.addView(galleryStateButton);
        galleryControls.addView(toggle("Review model",()->reviewGalleryPart()));
        galleryControls.addView(toggle("Capture model comparison",()->requestGalleryShot()));
        galleryControls.addView(toggle("Export model comparison image",()->exportModelImage()));
        galleryControls.addView(toggle("Model review report",()->exportModelReview()));
        galleryControls.addView(toggle("Reset camera",()->galleryReset=true));galleryControls.addView(toggle("Close",()->exitGallery()));
        HorizontalScrollView galleryScroll=new HorizontalScrollView(this);galleryScroll.addView(galleryControls);
        galleryOverlay.addView(galleryScroll);galleryOverlay.setVisibility(View.GONE);
        root.addView(galleryOverlay,new FrameLayout.LayoutParams(-1,-2,Gravity.BOTTOM));
        recognitionOverlay=new LinearLayout(this);recognitionOverlay.setOrientation(LinearLayout.VERTICAL);recognitionOverlay.setBackgroundColor(0xe020313e);
        recognitionLabel=new TextView(this);recognitionLabel.setTextColor(Color.WHITE);recognitionLabel.setPadding(dp(8),dp(4),dp(8),dp(4));recognitionOverlay.addView(recognitionLabel);
        LinearLayout recognitionControls=new LinearLayout(this);
        recognitionControls.addView(toggle("Answer",()->answerRecognition()));
        recognitionControls.addView(toggle("Reset camera",()->galleryReset=true));
        recognitionControls.addView(toggle("Close",()->exitGallery()));
        recognitionOverlay.addView(recognitionControls);recognitionOverlay.setVisibility(View.GONE);
        root.addView(recognitionOverlay,new FrameLayout.LayoutParams(-1,-2,Gravity.BOTTOM));
        replayOverlay=new LinearLayout(this);replayOverlay.setOrientation(LinearLayout.VERTICAL);replayOverlay.setBackgroundColor(0xe020313e);
        replayOverlay.setPadding(dp(8),dp(4),dp(8),dp(4));
        replayClockLabel=new TextView(this);replayClockLabel.setTextColor(Color.WHITE);replayOverlay.addView(replayClockLabel);
        replaySeek=new SeekBar(this);replayOverlay.addView(replaySeek,new LinearLayout.LayoutParams(-1,dp(48)));
        replaySeek.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onStartTrackingTouch(SeekBar s){replayDragging=true;playbackClock.pause(replayNow());resetReplayAudio();}
            public void onProgressChanged(SeekBar s,int v,boolean user){if(user){playbackClock.pause(replayNow());playbackClock.seek(v*1000L,replayNow());resetReplayAudio();replayClockLabel.setText(ReplayStatus.clock(v*1000L)+" / "+ReplayStatus.clock(playbackClock.duration()));}}
            public void onStopTrackingTouch(SeekBar s){replayDragging=false;}
        });
        LinearLayout transport=new LinearLayout(this);
        replayPlay=toggle("Play",()->{playbackClock.toggle(replayNow());resetReplayAudio();});transport.addView(replayPlay);
        transport.addView(toggle("◀",()->replayStep(-1)));transport.addView(toggle("▶",()->replayStep(1)));
        transport.addView(toggle("0.5×",()->{playbackClock.speed(0.5,replayNow());resetReplayAudio();}));
        transport.addView(toggle("1×",()->{playbackClock.speed(1,replayNow());resetReplayAudio();}));
        transport.addView(toggle("2×",()->{playbackClock.speed(2,replayNow());resetReplayAudio();}));
        replayCamera=toggle("Original camera",()->{directorPreview=false;updateDirectorButton();replayOriginal=!replayOriginal;replayCamera.setText(tr(replayOriginal?"Original camera":"Free camera"));});
        transport.addView(replayCamera);
        directorButton=toggle("Director",()->directorMenu());transport.addView(directorButton);
        transport.addView(toggle("+",()->{synchronized(cameraLock){zoom*=0.85f;}}));
        transport.addView(toggle("-",()->{synchronized(cameraLock){zoom*=1.18f;}}));
        transport.addView(toggle("X−",()->{synchronized(cameraLock){replayPanX-=1;}}));
        transport.addView(toggle("X+",()->{synchronized(cameraLock){replayPanX+=1;}}));
        transport.addView(toggle("Z−",()->{synchronized(cameraLock){replayPanZ-=1;}}));
        transport.addView(toggle("Z+",()->{synchronized(cameraLock){replayPanZ+=1;}}));
        transport.addView(toggle("Close",()->exitReplayViewer()));
        HorizontalScrollView replayControls=new HorizontalScrollView(this);replayControls.addView(transport);
        replayOverlay.addView(replayControls,new LinearLayout.LayoutParams(-1,-2));
        replayNotice=new TextView(this);replayNotice.setTextColor(Color.WHITE);replayNotice.setText(tr("Recorded scenes, terrain, synthesized sound and available objective state. Older recordings may lack terrain or objectives."));replayOverlay.addView(replayNotice);
        replayContextLabel=new TextView(this);replayContextLabel.setTextColor(Color.WHITE);replayContextLabel.setVisibility(View.GONE);replayOverlay.addView(replayContextLabel);
        replayOverlay.setVisibility(View.GONE);root.addView(replayOverlay,new FrameLayout.LayoutParams(-1,-2,Gravity.BOTTOM));
        setContentView(root);root.requestApplyInsets();
        if(handle==0){status.setText("ERROR: demo creation");closeMainMenu();}
    }
    @Override protected void onResume(){
        super.onResume();synchronized(cameraLock){reset=true;}paused=false;view.onResume();applyAudioSettings();
    }
    @Override protected void onPause(){
        finishControlLayout(false);liveEquipment=null;liveEquipmentWire="";equipmentPage=0;
        if(videoCancel!=null)videoCancel.set(true);
        closeBluetoothInvitation();closeWifiDirect();closeInvitationQr();
        cancelReplacement();
        closePartBrowser();closeInspector();closeEquipmentPanel();closeActiveRoomPanel();++runUiGeneration;
        ++sharedInvitationGeneration;
        closeRoomBrowser();pendingRoom=null;
        final boolean interruptedJoin=joinActive;
        if(interruptedJoin){joinActive=false;++joinGeneration;dismissJoinProgress();modePending=false;}
        clearInput();
        ++audioGeneration;
        if(audio!=null)audio.setActive(false);
        ++replayLoadGeneration;
        view.onPause();paused=true;
        if(galleryViewing||galleryClosing){if(handle!=0)galleryClose(handle,false);finishGalleryUi();}
        if(replayViewing||replayLoading){
            if(handle!=0)closeReplay(handle);
            replayViewing=false;replayLoading=false;replayDragging=false;modePending=false;
            playbackClock.pause(replayNow());replayOverlay.setVisibility(View.GONE);mainMenu.setVisibility(View.VISIBLE);hud.setVisibility(View.INVISIBLE);
        }
        if(benchmarkRunning){
            // Context may be destroyed; native destroy deliberately makes no GL calls.
            if(benchmarkHandle!=0){destroy(benchmarkHandle);benchmarkHandle=0;}
            benchmarkReport+=benchmarkSuite==BenchmarkPlan.SUITE_SUSTAINED?BenchmarkPlan.sustainedSummary(benchmarkReport):BenchmarkPlan.modelSummary(benchmarkReport);
            benchmarkReport+="END interrupted completed="+benchmarkIndex+"/"+benchmarkCases.size()+"\n";
            benchmarkRunning=false;finishBenchmarkUi();
        }
        if(handle!=0){
            drainCareerWhilePaused(handle);editorCommand(handle,"replay_stop","");pollReplayOnGl(handle);
            if(interruptedJoin){
                String result=editorCommand(handle,sharedJoin?"shared_join_cancel":"lan_join_cancel","");
                if("OK EDIT".equals(result))editorMessage(result);
            }
            pollPrivateRecovery(handle,true);
            pollAutoCheckpoint(handle,true);stopAutoCheckpoint();suspendNetwork(handle);
        }saveJournal(false);super.onPause();
    }
    @Override public void onWindowFocusChanged(boolean focused){
        super.onWindowFocusChanged(focused);++audioGeneration;if(!focused)clearInput();if(audio!=null)audio.setActive(focused&&!paused);
    }
    @Override protected void onDestroy(){
        if(videoCancel!=null)videoCancel.set(true);
        if(videoDialog!=null){videoDialog.dismiss();videoDialog=null;}
        closeBluetoothInvitation();closeWifiDirect();closePartBrowser();
        cancelReplacement();
        ++replayLoadGeneration;
        closeRoomBrowser();pendingRoom=null;joinActive=false;++joinGeneration;dismissJoinProgress();
        if(!paused){view.onPause();paused=true;}
        if(benchmarkHandle!=0){destroy(benchmarkHandle);benchmarkHandle=0;}
        clearInput();if(inputManager!=null){inputManager.unregisterInputDeviceListener(inputListener);inputManager=null;}
        if(audio!=null){audio.close();audio=null;}
        long h=handle;if(h!=0){drainCareerWhilePaused(h);editorCommand(h,"replay_stop","");pollReplayOnGl(h);}handle=0;if(h!=0)destroy(h);
        super.onDestroy();
    }
}
