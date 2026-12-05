package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.HashMap;
import java.util.Map;

// UI-thread state. Distinct key codes and devices are independent; only
// bounded, immutable mixed values are published through ControlState.
final class ExternalInput {
    private static final int LIMIT=16;
    static final class Device {
        final Map<Integer,Integer> keys=new HashMap<>();
        boolean armed;
        float throttle,steer,cameraX,cameraY;
    }
    private final Map<Integer,Device> devices=new HashMap<>();
    private boolean enabled=true,stickThrottle=true;
    private int deadzone=15,steeringCurve=AxisProfile.LINEAR,throttleCurve=AxisProfile.LINEAR;
    private boolean invertSteering;
    static float dead(float value,int percent){
        if(Float.isNaN(value)||Float.isInfinite(value))return 0;
        float v=Math.max(-1f,Math.min(1f,value)),d=Math.max(0,Math.min(40,percent))/100f;
        return Math.abs(v)<=d?0:Math.copySign((Math.abs(v)-d)/(1-d),v);
    }
    void configure(boolean enable,int percent,boolean stick){
        configure(enable,percent,stick,AxisProfile.LINEAR,AxisProfile.LINEAR,false);
    }
    void configure(boolean enable,int percent,boolean stick,int steering,int throttle,boolean invert){
        enabled=enable;deadzone=Math.max(0,Math.min(40,percent));stickThrottle=stick;
        steeringCurve=AxisProfile.sanitizeCurve(steering);throttleCurve=AxisProfile.sanitizeCurve(throttle);invertSteering=invert;clear();
    }
    private Device device(int id){
        Device d=devices.get(id);
        if(d==null&&devices.size()<LIMIT){d=new Device();devices.put(id,d);}
        return d;
    }
    void clear(){devices.clear();}
    void remove(int id){devices.remove(id);}
    void key(int id,int key,int bit,boolean down,boolean repeat){
        if(!enabled)return;
        if(!down){Device d=devices.get(id);if(d!=null)d.keys.remove(key);return;}
        if(repeat)return;
        Device d=device(id);if(d!=null&&d.keys.size()<32)d.keys.put(key,bit);
    }
    void axes(int id,float x,float y,float gas,float reverse,float hatX,float hatY,float cameraX,float cameraY){
        if(!enabled)return;
        Device d=device(id);if(d==null)return;
        float sx=dead(x,deadzone),sy=dead(y,deadzone);
        float g=Math.max(0,dead(gas,deadzone)),r=Math.max(0,dead(reverse,deadzone));
        float hx=dead(hatX,deadzone),hy=dead(hatY,deadzone),cx=dead(cameraX,deadzone),cy=dead(cameraY,deadzone);
        if(!d.armed){
            // After focus loss, mode switch, or disconnect, first require
            // all movement controls to be physically neutral.
            if(sx==0&&sy==0&&g==0&&r==0&&hx==0&&hy==0&&cx==0&&cy==0)d.armed=true;
            d.throttle=d.steer=d.cameraX=d.cameraY=0;return;
        }
        d.cameraX=cx;d.cameraY=cy;
        // Hats remain discrete directional overrides, as do touch/keys.
        d.steer=hx!=0?-hx:AxisProfile.invert(AxisProfile.response(-sx,steeringCurve),invertSteering);
        d.throttle=hy!=0?-hy:AxisProfile.response(g!=0||r!=0?g-r:stickThrottle?-sy:0,throttleCurve);
    }
    float camera(boolean horizontal){
        float pos=0,neg=0;for(Device d:devices.values()){float v=horizontal?d.cameraX:d.cameraY;pos=Math.max(pos,v);neg=Math.min(neg,v);}return pos+neg;
    }
    int mask(){
        int m=0;for(Device d:devices.values())for(int bit:d.keys.values())m|=bit;return m;
    }
    float axis(boolean throttle){
        float pos=0,neg=0;
        for(Device d:devices.values()){
            float v=throttle?d.throttle:d.steer;pos=Math.max(pos,v);neg=Math.min(neg,v);
        }
        return pos+neg;
    }
}
