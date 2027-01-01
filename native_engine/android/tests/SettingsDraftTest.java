package com.dpsmpx.craftyvehicles.nativepreview;
public final class SettingsDraftTest {
    static void check(boolean b,String label){if(!b)throw new AssertionError(label);}
    public static void main(String[] args){
        int[] defaults=new int[KeyBindings.COUNT];defaults[0]=1;defaults[1]=2;
        KeyBindings keyboard=new KeyBindings(defaults,new int[]{1,2,3});
        KeyBindings gamepad=new KeyBindings(defaults,new int[]{1,2,3});
        SettingsDraft baseline=new SettingsDraft(GraphicsSettings.defaults(),TouchLayout.defaults(),keyboard,gamepad);
        baseline.reset(SettingsDraft.Category.OVERVIEW,true);
        SettingsDraft d=new SettingsDraft(GraphicsSettings.defaults(),TouchLayout.defaults(),keyboard,gamepad);
        d.reset(SettingsDraft.Category.OVERVIEW,true);
        check(d.same(baseline),"same defaults");
        d.touch=d.touch.withInput(TouchLayout.SWIPE,20,75);
        check(!d.same(baseline)&&baseline.touch.scheme==TouchLayout.DUAL,"isolated touch scheme");
        d.touch=d.touch.withPosition(true,15,30).withStyle(120,50,true);
        d.reset(SettingsDraft.Category.CONTROLLERS,true);
        check(d.touch.scheme==TouchLayout.SWIPE&&d.touch.deadzone==20&&d.touch.sensitivity==75,"style and gamepad reset preserve sticks");
        d.touch=d.touch.withInput(-1,60,0);
        check(d.touch.scheme==TouchLayout.DUAL&&d.touch.deadzone==40&&d.touch.sensitivity==25,"touch preference bounds");
        d.reset(SettingsDraft.Category.TOUCH,true);
        check(d.same(baseline)&&d.touch.deadzone==12&&d.touch.sensitivity==100,"touch defaults");
        d.replayLanAuto=true;check(!d.same(baseline)&&!d.replayAuto,"LAN opt-in independent of local recording");
        d.reset(SettingsDraft.Category.REPLAYS,true);check(d.same(baseline)&&!d.replayLanAuto,"replay reset disables LAN auto");
        d.steeringCurve=AxisProfile.PRECISE;d.throttleCurve=AxisProfile.STRONG;d.invertSteering=true;
        check(!d.same(baseline),"analog curves mark draft dirty");
        d.reset(SettingsDraft.Category.GRAPHICS,true);check(d.steeringCurve==AxisProfile.PRECISE&&d.invertSteering,"graphics reset preserves input profiles");
        d.steeringCurve=-5;d.throttleCurve=99;d.normalize();check(d.steeringCurve==AxisProfile.LINEAR&&d.throttleCurve==AxisProfile.LINEAR,"invalid profile fallback");
        d.reset(SettingsDraft.Category.CONTROLLERS,true);check(d.same(baseline),"controller reset restores linear profiles and inversion");
        d.showFps=false;check(!d.same(baseline)&&d.extended,"FPS overlay is independent of diagnostics");
        d.reset(SettingsDraft.Category.DIAGNOSTICS,true);check(d.same(baseline),"diagnostic category resets FPS preference");
        d.touch=d.touch.withPosition(false,70,30);check(!d.same(baseline),"positions mark draft dirty");d.reset(SettingsDraft.Category.TOUCH,true);check(d.same(baseline),"reset positions");
        d.graphics=new GraphicsSettings(100,true,false,false,false,false,100,0,false,0);
        check(!d.same(baseline),"vegetation mode marks draft dirty");
        d.reset(SettingsDraft.Category.GRAPHICS,true);
        check(d.same(baseline)&&d.graphics.vegetation==GraphicsSettings.VEGETATION_AUTO,"vegetation reset automatic");
        // Isolate the graphics change before changing another category.
        d.graphics=new GraphicsSettings(100,true,false,false,false,false,100,0,true);
        check(!d.same(baseline),"model mode marks graphics draft dirty");
        d.reset(SettingsDraft.Category.GRAPHICS,true);
        check(!d.graphics.models&&d.same(baseline),"model mode reset to legacy");
        d.keyboard.bind(0,2);
        check(keyboard.get(0)==1&&keyboard.get(1)==2&&d.keyboard.get(0)==2&&d.keyboard.get(1)==1,"isolated key swap");
        d.graphics=new GraphicsSettings(100,true,false,false,false,false,100,0,true);
        d.reset(SettingsDraft.Category.GRAPHICS,true);
        check(!d.graphics.models&&d.keyboard.get(0)==2&&d.keyboard.get(1)==1&&!d.same(baseline),"graphics reset preserves changed keyboard");
        d.graphics=GraphicsSettings.preset(GraphicsSettings.MAXIMUM);d.touch=new TouchLayout(150,35,true);d.volume=10;d.language="ru";
        check(!d.same(baseline),"dirty draft");
        d.reset(SettingsDraft.Category.GRAPHICS,true);
        check(d.graphics.matchingPreset()==GraphicsSettings.BASE&&d.touch.mirrored&&d.volume==10&&d.keyboard.get(0)==2&&d.language.equals("ru"),"category reset isolated");
        d.reset(SettingsDraft.Category.KEYBOARD,true);
        check(d.keyboard.get(0)==1&&d.gamepad.get(0)==1&&d.touch.mirrored,"binding defaults");
        d.fpsCap=59;d.volume=120;d.deadzone=-5;d.cameraSensitivity=999;d.cameraAxes=7;d.language="unknown";d.normalize();
        check(d.fpsCap==0&&d.volume==100&&d.deadzone==0&&d.cameraSensitivity==200&&d.cameraAxes==AxisProfile.AUTO&&d.language.equals("system"),"validation");
        d.reset(SettingsDraft.Category.OVERVIEW,true);
        check(d.same(baseline),"reset all");
        d.reset(SettingsDraft.Category.OVERVIEW,false);
        check(d.fpsCap==120&&d.vsync&&!d.extended&&!d.showFps,"release defaults");
        check(baseline.fpsCap==0&&!baseline.vsync&&baseline.extended,"original snapshot unchanged");
        System.out.println("Transactional settings draft and category defaults passed");
    }
}
