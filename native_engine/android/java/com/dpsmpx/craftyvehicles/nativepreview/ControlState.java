package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.HashSet;
import java.util.ArrayList;

// UI-thread ownership, one immutable drive sample for the GL thread.
// Different pointer IDs on the same button are independent.
final class ControlState {
    static final int LEFT=1, RIGHT=2, DRIVE=4, REVERSE=8, BRAKE=16;
    private final ArrayList<HashSet<Integer>> fingers=new ArrayList<>();
    private volatile int mask;
    private final ExternalInput external=new ExternalInput();
    // Each surface owns its original pointer until release. A second finger
    // left on the same pad must never take over, even across a pause.
    final class Stick {
        private final boolean aim;
        private int owner=-1;
        private float x,y;
        private boolean precise,brakeOnRelease,engaged;
        // Set only by real movement on the drive pad. A camera gesture or a
        // tap in the neutral zone cannot arm the brake.
        void configureDrive(boolean fine,boolean brake){
            if(aim||(precise==fine&&brakeOnRelease==brake))return;
            reset();precise=fine;brakeOnRelease=brake;publish();
        }
        private Runnable changed;
        private boolean lastBrake;
        void onDriveChanged(Runnable action){changed=action;}
        boolean braking(){return engaged&&x==0&&y==0;}
        Stick(boolean aim){this.aim=aim;}
        int pointer(){return owner;}
        float x(){return x;}
        float y(){return y;}
        void start(int id,float dx,float dy,int zone){
            if(owner!=-1||id<0)return;
            owner=id;move(id,dx,dy,zone);
        }
        void move(int id,float dx,float dy,int zone){
            if(id<0||owner!=id)return;
            float radius=(float)Math.hypot(dx,dy);
            float strength=ExternalInput.dead(radius,zone);
            if(strength==0){x=y=0;}
            else if(aim){
                float scale=AxisProfile.response(strength,AxisProfile.PRECISE)/radius;
                x=dx*scale;y=dy*scale;
            }else{
                // Release the minor axis smoothly near straight travel and pivot.
                // Full diagonals retain both full throttle and full steering.
                float major=Math.max(Math.abs(dx),Math.abs(dy));
                int straight=precise?20:12;
                x=ExternalInput.dead(dx/major,straight)*strength;
                y=ExternalInput.dead(dy/major,straight)*strength;
                if(precise){
                    x=AxisProfile.response(x,AxisProfile.PRECISE);
                    y=AxisProfile.response(y,AxisProfile.PRECISE);
                }
                engaged=brakeOnRelease;
            }
            publish();
        }
        void end(int id){if(id>=0&&id==owner){owner=-1;x=y=0;publish();}}
        void cancel(){reset();publish();}
        private void reset(){owner=-1;x=y=0;engaged=false;}
    }
    final Stick movement=new Stick(false),look=new Stick(true);
    // Drag from the fire key to fine-tune the camera. Only a valid
    // release of the original contact can request a single shot.
    static final class FireDrag {
        private int owner=-1;
        private float lastX,lastY;
        private boolean moved;
        float dx,dy;
        void start(int id,float x,float y){
            owner=id;lastX=x;lastY=y;moved=false;dx=dy=0;
        }
        int pointer(){return owner;}
        boolean move(int id,float x,float y,float slop){
            if(owner<0||owner!=id)return false;
            dx=x-lastX;dy=y-lastY;
            if(!moved&&Math.hypot(dx,dy)<=slop)return false;
            moved=true;lastX=x;lastY=y;return true;
        }
        boolean end(int id){
            if(owner<0||id!=owner)return false;
            cancel();return true;
        }
        void cancel(){owner=-1;dx=dy=0;}
    }
    final FireDrag fire=new FireDrag();
    static final class Drive {
        final float throttle,steer,cameraX,cameraY;final boolean brake,touchCamera;
        final long publishedNanos;
        Drive(float throttle,float steer,boolean brake,float cameraX,float cameraY,boolean touchCamera){this.touchCamera=touchCamera;this.throttle=throttle;this.steer=steer;this.brake=brake;this.cameraX=cameraX;this.cameraY=cameraY;this.publishedNanos=System.nanoTime();}
    }
    private volatile Drive drive=new Drive(0,0,false,0,0,false);
    ControlState(){for(int i=0;i<5;i++)fingers.add(new HashSet<Integer>());}
    private HashSet<Integer> set(int bit){return fingers.get(Integer.numberOfTrailingZeros(bit));}
    private void publish(){
        int next=0;for(int i=0;i<5;i++)if(!fingers.get(i).isEmpty())next|=1<<i;
        mask=next;
        int combined=next|external.mask();
        float t=(combined&(DRIVE|REVERSE))!=0?throttle(combined):external.axis(true);
        float s=(combined&(LEFT|RIGHT))!=0?steer(combined):external.axis(false);
        if(movement.owner>=0){t=-movement.y;s=-movement.x;}
        else if(t!=0||s!=0)movement.engaged=false; // Keys or a gamepad took over.
        boolean brake=held(combined,BRAKE)||movement.braking();
        t=brake?0:t;
        boolean touchCamera=look.owner>=0;
        float cx=touchCamera?look.x:external.camera(true),cy=touchCamera?look.y:external.camera(false);
        Drive previous=drive;
        // Only changed effective input publishes a new immutable sample.
        if(previous.throttle!=t||previous.steer!=s||previous.brake!=brake||previous.cameraX!=cx||previous.cameraY!=cy||previous.touchCamera!=touchCamera)
            drive=new Drive(t,s,brake,cx,cy,touchCamera);
        if(previous.throttle!=t||previous.steer!=s||previous.brake!=brake||movement.lastBrake!=movement.braking()){
            movement.lastBrake=movement.braking();
            if(movement.changed!=null)movement.changed.run();
        }
    }
    void down(int bit,int id){set(bit).add(id);publish();}
    void up(int bit,int id){set(bit).remove(id);publish();}
    void cancel(int bit){set(bit).clear();publish();}
    void clear(){for(HashSet<Integer> f:fingers)f.clear();movement.reset();look.reset();fire.cancel();external.clear();publish();}
    void configureExternal(boolean enabled,int deadzone,boolean stick){external.configure(enabled,deadzone,stick);publish();}
    void configureExternal(boolean enabled,int deadzone,boolean stick,int steering,int throttle,boolean invert){external.configure(enabled,deadzone,stick,steering,throttle,invert);publish();}
    void externalKey(int device,int key,int bit,boolean down,boolean repeat){external.key(device,key,bit,down,repeat);publish();}
    void externalAxes(int device,float x,float y,float gas,float reverse,float hatX,float hatY){externalAxes(device,x,y,gas,reverse,hatX,hatY,0,0);}
    void externalAxes(int device,float x,float y,float gas,float reverse,float hatX,float hatY,float cameraX,float cameraY){external.axes(device,x,y,gas,reverse,hatX,hatY,cameraX,cameraY);publish();}
    void removeDevice(int device){external.remove(device);publish();}
    Drive drive(){return drive;}
    int snapshot(){return mask;}
    static boolean held(int mask,int bit){return (mask&bit)!=0;}
    static float throttle(int mask){return (held(mask,DRIVE)?1:0)-(held(mask,REVERSE)?1:0);}
    // Vehicle forward is +Z, therefore its local right is -X.
    static float steer(int mask){return (held(mask,LEFT)?1:0)-(held(mask,RIGHT)?1:0);}
}
