package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.HashSet;
import java.util.ArrayList;

// UI-thread ownership, one atomic published bitmask for the GL thread.
// Different pointer IDs on the same button are independent.
final class ControlState {
    static final int LEFT=1, RIGHT=2, DRIVE=4, REVERSE=8, BRAKE=16;
    private final ArrayList<HashSet<Integer>> fingers=new ArrayList<>();
    private volatile int mask;
    private final ExternalInput external=new ExternalInput();
    static final class Drive {
        final float throttle,steer,cameraX,cameraY;final boolean brake;
        final long publishedNanos;
        Drive(float throttle,float steer,boolean brake,float cameraX,float cameraY){this.throttle=throttle;this.steer=steer;this.brake=brake;this.cameraX=cameraX;this.cameraY=cameraY;this.publishedNanos=System.nanoTime();}
    }
    private volatile Drive drive=new Drive(0,0,false,0,0);
    ControlState(){for(int i=0;i<5;i++)fingers.add(new HashSet<Integer>());}
    private HashSet<Integer> set(int bit){return fingers.get(Integer.numberOfTrailingZeros(bit));}
    private void publish(){
        int next=0;for(int i=0;i<5;i++)if(!fingers.get(i).isEmpty())next|=1<<i;
        mask=next;
        int combined=next|external.mask();
        float t=(combined&(DRIVE|REVERSE))!=0?throttle(combined):external.axis(true);
        float s=(combined&(LEFT|RIGHT))!=0?steer(combined):external.axis(false);
        boolean brake=held(combined,BRAKE);
        t=brake?0:t;
        float cx=external.camera(true),cy=external.camera(false);
        Drive previous=drive;
        // Only changed effective input publishes a new immutable sample.
        if(previous.throttle!=t||previous.steer!=s||previous.brake!=brake||previous.cameraX!=cx||previous.cameraY!=cy)
            drive=new Drive(t,s,brake,cx,cy);
    }
    void down(int bit,int id){set(bit).add(id);publish();}
    void up(int bit,int id){set(bit).remove(id);publish();}
    void cancel(int bit){set(bit).clear();publish();}
    void clear(){for(HashSet<Integer> f:fingers)f.clear();external.clear();publish();}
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
