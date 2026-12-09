package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.Objects;

// All edits are isolated from the live Activity until Apply.
final class SettingsDraft {
    enum Category {OVERVIEW,GRAPHICS,TOUCH,CONTROLLERS,KEYBOARD,GAMEPAD,AUDIO_LANGUAGE,DIAGNOSTICS,REPLAYS}
    GraphicsSettings graphics;
    TouchLayout touch;
    final KeyBindings keyboard,gamepad;
    int fpsCap,volume,deadzone,cameraSensitivity,cameraAxes;
    int steeringCurve=AxisProfile.LINEAR,throttleCurve=AxisProfile.LINEAR;
    boolean invertSteering;
    int replayLimit=50;boolean replayAuto,replayLanAuto;
    boolean vsync,extended,showFps,sound,external,stickThrottle,cameraStick,invertX,invertY,signedTriggers;
    String language;
    SettingsDraft(GraphicsSettings graphics,TouchLayout touch,KeyBindings keyboard,KeyBindings gamepad){
        this.graphics=graphics;this.touch=touch;this.keyboard=keyboard.copy();this.gamepad=gamepad.copy();
    }
    void reset(Category category,boolean prerelease){
        switch(category){
            case GRAPHICS:graphics=GraphicsSettings.defaults();fpsCap=prerelease?0:120;vsync=!prerelease;break;
            case TOUCH:touch=TouchLayout.defaults();break;
            case CONTROLLERS:external=true;stickThrottle=true;deadzone=15;cameraStick=true;cameraSensitivity=100;cameraAxes=AxisProfile.AUTO;invertX=invertY=signedTriggers=invertSteering=false;steeringCurve=throttleCurve=AxisProfile.LINEAR;break;
            case KEYBOARD:keyboard.reset();break;
            case GAMEPAD:gamepad.reset();break;
            case AUDIO_LANGUAGE:sound=true;volume=60;language="system";break;
            case DIAGNOSTICS:extended=prerelease;showFps=prerelease;break;
            case REPLAYS:replayLimit=50;replayAuto=replayLanAuto=false;break;
            case OVERVIEW:
                for(Category c:Category.values())if(c!=Category.OVERVIEW)reset(c,prerelease);break;
        }
    }
    static int cap(int value){for(int v:new int[]{0,30,60,90,120,144})if(v==value)return value;return 0;}
    void normalize(){
        replayLimit=Math.max(1,Math.min(200,replayLimit));fpsCap=cap(fpsCap);volume=Math.max(0,Math.min(100,volume));deadzone=Math.max(0,Math.min(40,deadzone));
        cameraSensitivity=Math.max(25,Math.min(200,cameraSensitivity));cameraAxes=AxisProfile.sanitize(cameraAxes);
        steeringCurve=AxisProfile.sanitizeCurve(steeringCurve);throttleCurve=AxisProfile.sanitizeCurve(throttleCurve);
        if(!"en".equals(language)&&!"ru".equals(language))language="system";
    }
    boolean same(SettingsDraft o){
        if(o==null)return false;
        GraphicsSettings a=graphics,b=o.graphics;
        return a.scale==b.scale&&a.brightness==b.brightness&&a.msaa==b.msaa&&a.linear==b.linear&&a.material==b.material&&a.coil==b.coil&&a.fxaa==b.fxaa&&a.texture==b.texture&&a.models==b.models&&a.vegetation==b.vegetation
            &&touch.same(o.touch)&&replayLimit==o.replayLimit&&replayAuto==o.replayAuto&&replayLanAuto==o.replayLanAuto
            &&fpsCap==o.fpsCap&&volume==o.volume&&deadzone==o.deadzone&&cameraSensitivity==o.cameraSensitivity&&cameraAxes==o.cameraAxes
            &&vsync==o.vsync&&extended==o.extended&&showFps==o.showFps&&sound==o.sound&&external==o.external&&stickThrottle==o.stickThrottle&&cameraStick==o.cameraStick
            &&steeringCurve==o.steeringCurve&&throttleCurve==o.throttleCurve&&invertSteering==o.invertSteering
            &&invertX==o.invertX&&invertY==o.invertY&&signedTriggers==o.signedTriggers&&Objects.equals(language,o.language)
            &&keyboard.save().equals(o.keyboard.save())&&gamepad.save().equals(o.gamepad.save());
    }
}
