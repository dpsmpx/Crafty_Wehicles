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
        cases.addAll(modelComparison());
        // Repeat baseline to expose thermal / scheduling drift across the suite.
        cases.add(new Case("base_repeat",STRESS,settings[0],0,false,false));
        return cases;
    }
    // Exactly the same High ABBA cases as the full suite, available
    // independently for rapid model acceptance on a physical device.
    static List<Case> modelComparison(){
        ArrayList<Case> cases=new ArrayList<>();
        for(int scene:new int[]{EDITOR,STRESS,CONVOY}){
            GraphicsSettings a=q(100,true,true,true,false,true,100,0);
            GraphicsSettings b=new GraphicsSettings(100,true,true,true,false,true,100,0,true);
            cases.add(new Case("models_high_legacy_a",scene,a,0,false,false));
            cases.add(new Case("models_high_detailed_a",scene,b,0,false,false));
            cases.add(new Case("models_high_detailed_b",scene,b,0,false,false));
            cases.add(new Case("models_high_legacy_b",scene,a,0,false,false));
        }
        return cases;
    }
    static long nominalDurationMs(List<Case> cases){
        return cases.size()*(WARM_MS+MEASURE_MS);
    }
    // Analyze only the explicitly matched High ABBA cases. Preserve raw
    // results, reject duplicates or incomparable settings, and never
    // substitute zeros for missing samples.
    private static final String[] ABBA={"models_high_legacy_a","models_high_detailed_a","models_high_detailed_b","models_high_legacy_b"};
    private static final String[] MATCHED={"scale","linear","material","coil","fxaa","texture","brightness","msaa","cap","vsync","extended",
        "render","actual_fxaa","actual_texture","actual_msaa","actual_brightness","display_hz","swap_accepted"};
    private static final String[] EXPECTED={"100","true","true","true","false","true","100","0","0","false","false"};
    private static double number(java.util.Map<String,String> row,String key){
        try{
            double value=Double.parseDouble(row.getOrDefault(key,"N/A"));
            return Double.isFinite(value)&&value>=0?value:Double.NaN;
        }catch(NumberFormatException e){return Double.NaN;}
    }
    private static boolean positive(double v){return Double.isFinite(v)&&v>0;}
    private static String fmt(double v){return Double.isFinite(v)?String.format(java.util.Locale.ROOT,"%.3f",v):"N/A";}
    private static double mean(double a,double b){return Double.isFinite(a)&&Double.isFinite(b)?a/2+b/2:Double.NaN;}
    private static void metric(StringBuilder out,java.util.List<java.util.Map<String,String>> rows,String metric){
        double a=mean(number(rows.get(0),metric),number(rows.get(3),metric));
        double b=mean(number(rows.get(1),metric),number(rows.get(2),metric));
        out.append(' ').append(metric).append("_legacy=").append(fmt(a))
            .append(' ').append(metric).append("_detailed=").append(fmt(b))
            .append(' ').append(metric).append("_delta_pct=").append(fmt(a>0?100*(b-a)/a:Double.NaN));
    }
    static String modelSummary(String report){
        java.util.Map<String,java.util.List<java.util.Map<String,String>>> groups=new java.util.LinkedHashMap<>();
        for(int scene:new int[]{EDITOR,STRESS,CONVOY})groups.put(sceneName(scene),new ArrayList<>());
        for(String line:report.split("\\r?\\n")){
            if(!line.startsWith("RESULT models_high_"))continue;
            String[] tokens=line.split(" +");
            if(tokens.length<3)continue;
            java.util.Map<String,String> row=new java.util.HashMap<>();
            row.put("name",tokens[1]);
            boolean duplicate=false;
            for(int i=2;i<tokens.length;i++){
                int eq=tokens[i].indexOf('=');
                if(eq>0&&row.put(tokens[i].substring(0,eq),tokens[i].substring(eq+1))!=null)duplicate=true;
            }
            if(duplicate)row.put("invalid","true");
            java.util.List<java.util.Map<String,String>> group=groups.get(row.get("scene"));
            if(group!=null)group.add(row);
        }
        StringBuilder out=new StringBuilder("MODEL_ABBA_SUMMARY v1 (equal-weight case means; delta_pct = detailed vs legacy; not a device acceptance verdict)\n");
        for(java.util.Map.Entry<String,java.util.List<java.util.Map<String,String>>> entry:groups.entrySet()){
            java.util.List<java.util.Map<String,String>> rows=entry.getValue();
            out.append("MODEL_ABBA scene=").append(entry.getKey());
            if(rows.size()!=4){out.append(" status=incomplete_or_duplicate samples=").append(rows.size()).append('\n');continue;}
            boolean ok=true;
            for(int i=0;i<4;i++){
                java.util.Map<String,String> row=rows.get(i);
                ok&=ABBA[i].equals(row.get("name"))&&Boolean.toString(i==1||i==2).equals(row.get("models"))
                    &&!row.containsKey("invalid")&&positive(number(row,"fps"))&&positive(number(row,"frames"))
                    &&positive(number(row,"ms"))&&number(row,"fallback_frames")==0;
                for(int k=0;k<MATCHED.length;k++){
                    String value=row.get(MATCHED[k]);
                    ok&=value!=null&&!value.equals("N/A")&&value.equals(rows.get(0).get(MATCHED[k]));
                    if(k<EXPECTED.length)ok&=EXPECTED[k].equals(value);
                }
                ok&="0".equals(row.get("actual_fxaa"))&&"1".equals(row.get("actual_texture"))
                    &&"0".equals(row.get("actual_msaa"))&&"100".equals(row.get("actual_brightness"));
            }
            if(!ok){out.append(" status=not_comparable\n");continue;}
            out.append(" status=matched");
            for(String key:new String[]{"fps","low1","low01","p99_ms","cpu_ms","sim_ms","gpu_ms","tris_avg","draws_avg","upload_bytes_avg","reused_bytes_avg",
                    "source_components_avg","box_lod_saved_avg","culled_components_avg","cylinder_lod_components_avg","merged_components_saved_avg","physics_hz"})
                metric(out,rows,key);
            double a=number(rows.get(0),"fps"),d=number(rows.get(3),"fps");
            out.append(" legacy_repeat_delta_pct=").append(fmt(100*(d-a)/a));
            double first=number(rows.get(0),"battery_temp_c"),last=number(rows.get(3),"battery_temp_c");
            out.append(" battery_delta_c=").append(fmt(last-first));
            String thermal=rows.get(0).get("thermal_status");
            boolean known=thermal!=null&&!thermal.equals("N/A"),same=known;
            for(java.util.Map<String,String> row:rows){
                String v=row.get("thermal_status");known&=v!=null&&!v.equals("N/A");same&=v!=null&&v.equals(thermal);
            }
            out.append(" thermal_status=").append(!known?"unknown":same?"unchanged":"changed").append('\n');
        }
        return out.toString();
    }
    static String sceneName(int scene){return scene==EDITOR?"editor":scene==STRESS?"stress_yard":"convoy";}
    static float throttle(long ms){return ms<2000?0:ms<7000?0.65f:ms<9500?-0.4f:0.5f;}
    static float steer(long ms){return ms<4000?0:ms<7000?0.35f:ms<9500?-0.35f:0;}
    static boolean brake(long ms){return ms>=9500&&ms<10500;}
}
