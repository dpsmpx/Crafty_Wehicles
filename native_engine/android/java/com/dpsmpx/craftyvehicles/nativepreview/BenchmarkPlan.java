package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.ArrayList;
import java.util.List;

// Independent sweeps, not the exponential Cartesian product of settings.
// Every run uses a fresh deterministic local fixture and scripted controls.
final class BenchmarkPlan {
    static final long WARM_MS=4000, MEASURE_MS=8000;
    static final int EDITOR=0, STRESS=1, CONVOY=2;
    static final class Case {
        final String name;
        final int scene,cap;
        final boolean vsync,details;
        final GraphicsSettings quality;
        Case(String name,int scene,GraphicsSettings quality,int cap,boolean vsync,boolean details){
            this.name=name;this.scene=scene;this.quality=quality;this.cap=cap;this.vsync=vsync;this.details=details;
        }
    }
    static GraphicsSettings q(int scale,boolean linear,boolean material,boolean coil,boolean fxaa,boolean texture,int brightness,int msaa){
        return new GraphicsSettings(scale,linear,material,coil,fxaa,texture,brightness,msaa);
    }
    static List<Case> full(){
        ArrayList<Case> cases=new ArrayList<>();
        String[] names={"base","material","coil","fxaa","texture","msaa2","msaa4","brightness80","brightness120","scale50_nearest","scale50_linear","scale75_nearest","scale75_linear","material_texture","high","high_fxaa","high_texture","high_fxaa_texture","maximum","economy","balanced"};
        GraphicsSettings[] settings={
            q(100,true,false,false,false,false,100,0),
            q(100,true,true,false,false,false,100,0),
            q(100,true,false,true,false,false,100,0),
            q(100,true,false,false,true,false,100,0),
            q(100,true,false,false,false,true,100,0),
            q(100,true,false,false,false,false,100,2),
            q(100,true,false,false,false,false,100,4),
            q(100,true,false,false,false,false,80,0),
            q(100,true,false,false,false,false,120,0),
            q(50,false,false,false,false,false,100,0),
            q(50,true,false,false,false,false,100,0),
            q(75,false,false,false,false,false,100,0),
            q(75,true,false,false,false,false,100,0),
            q(100,true,true,false,false,true,100,0),
            GraphicsSettings.preset(GraphicsSettings.HIGH),
            q(100,true,true,true,true,false,100,0),
            q(100,true,true,true,false,true,100,0),
            q(100,true,true,true,true,true,100,0),
            GraphicsSettings.preset(GraphicsSettings.MAXIMUM),
            GraphicsSettings.preset(GraphicsSettings.ECONOMY),
            GraphicsSettings.preset(GraphicsSettings.BALANCED)};
        for(int scene:new int[]{EDITOR,STRESS})for(int i=0;i<names.length;i++)
            cases.add(new Case(names[i],scene,settings[i],0,false,false));
        for(int cap:new int[]{30,60,90,120,144})cases.add(new Case("cap"+cap,STRESS,settings[0],cap,false,false));
        cases.add(new Case("vsync",STRESS,settings[0],0,true,false));
        cases.add(new Case("cap120_vsync",STRESS,settings[0],120,true,false));
        cases.add(new Case("extended_diagnostics",STRESS,settings[0],0,false,true));
        for(int i:new int[]{0,14,18})cases.add(new Case(names[i],CONVOY,settings[i],0,false,false));
        // Matched A/B model geometry, identical texture and rendering settings.
        for(int scene:new int[]{EDITOR,STRESS,CONVOY}){
            cases.add(new Case("models_legacy",scene,q(100,true,false,false,false,true,100,0),0,false,false));
            cases.add(new Case("models_detailed",scene,new GraphicsSettings(100,true,false,false,false,true,100,0,true),0,false,false));
        }
        // High quality + texture: ABBA pairs counter first-order thermal
        // drift within each fixture. Keep the original lightweight pairs
        // above for comparison with earlier benchmark logs.
        for(int scene:new int[]{EDITOR,STRESS,CONVOY}){
            GraphicsSettings a=q(100,true,true,true,false,true,100,0);
            GraphicsSettings b=new GraphicsSettings(100,true,true,true,false,true,100,0,true);
            cases.add(new Case("models_high_legacy_a",scene,a,0,false,false));
            cases.add(new Case("models_high_detailed_a",scene,b,0,false,false));
            cases.add(new Case("models_high_detailed_b",scene,b,0,false,false));
            cases.add(new Case("models_high_legacy_b",scene,a,0,false,false));
        }
        // Repeat baseline to expose thermal / scheduling drift across the suite.
        cases.add(new Case("base_repeat",STRESS,settings[0],0,false,false));
        return cases;
    }
    static String sceneName(int scene){return scene==EDITOR?"editor":scene==STRESS?"stress_yard":"convoy";}
    static float throttle(long ms){return ms<2000?0:ms<7000?0.65f:ms<9500?-0.4f:0.5f;}
    static float steer(long ms){return ms<4000?0:ms<7000?0.35f:ms<9500?-0.35f:0;}
    static boolean brake(long ms){return ms>=9500&&ms<10500;}
}
