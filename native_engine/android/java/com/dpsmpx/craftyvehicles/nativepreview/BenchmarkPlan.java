package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.ArrayList;
import java.util.List;

// Independent sweeps, not the exponential Cartesian product of settings.
// Every run uses a fresh deterministic local fixture and scripted controls.
final class BenchmarkPlan {
    static final long WARM_MS=4000, MEASURE_MS=8000;
    static final long SUSTAINED_WINDOW_MS=30000;
    static final int SUSTAINED_WINDOWS=6;
    static final int SUITE_MODELS=0,SUITE_FULL=1,SUITE_SUSTAINED=2;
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
    static List<Case> sustainedComparison(){
        ArrayList<Case> cases=new ArrayList<>();
        for(Case c:modelComparison())if(c.scene==STRESS)cases.add(c);
        return cases;
    }
    static List<Case> suite(int suite){
        if(suite==SUITE_MODELS)return modelComparison();
        if(suite==SUITE_SUSTAINED)return sustainedComparison();
        if(suite==SUITE_FULL)return full();
        throw new IllegalArgumentException("unknown benchmark suite");
    }
    static String suiteName(int suite){
        return suite==SUITE_MODELS?"models_abba":suite==SUITE_SUSTAINED?"models_sustained_abba":"full";
    }
    static long windowMs(int suite){return suite==SUITE_SUSTAINED?SUSTAINED_WINDOW_MS:MEASURE_MS;}
    static int windows(int suite){return suite==SUITE_SUSTAINED?SUSTAINED_WINDOWS:1;}
    static long nominalDurationMs(List<Case> cases,int suite){
        return cases.size()*(WARM_MS+windowMs(suite)*windows(suite));
    }
    static long nominalDurationMs(List<Case> cases){return nominalDurationMs(cases,SUITE_FULL);}
    static long scriptTime(long elapsed,int suite){
        return suite==SUITE_SUSTAINED?Math.max(0,elapsed)%12000:elapsed;
    }
    // Android thermal status 4 is CRITICAL; unknown status is not zero.
    static boolean thermalStop(int thermal){return thermal>=4;}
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
    // Quantitative screening only: visual quality, latency, heat and real
    // driving still need physical acceptance. Require every measured case,
    // not the average of the two ABBA phases, to meet the target.
    private static void targetScreen(StringBuilder out,java.util.List<java.util.Map<String,String>> rows,boolean driving){
        for(int variant=0;variant<2;variant++){
            double minFps=Double.POSITIVE_INFINITY,minLow1=Double.POSITIVE_INFINITY,minLow01=Double.POSITIVE_INFINITY;
            double minHz=Double.POSITIVE_INFINITY,maxHz=0,dropped=0;
            boolean lows=true,physics=true,physicsMiss=false;
            for(int i=0;i<4;i++){
                if((i==1||i==2)!=(variant==1))continue;
                java.util.Map<String,String> row=rows.get(i);
                minFps=Math.min(minFps,number(row,"fps"));
                double low1=number(row,"low1"),low01=number(row,"low01");
                if(!positive(low1)||!positive(low01))lows=false;
                minLow1=Math.min(minLow1,low1);minLow01=Math.min(minLow01,low01);
                if(driving){
                    double hz=number(row,"physics_hz"),lost=number(row,"dropped");
                    if(!positive(hz)||!Double.isFinite(lost)||lost!=Math.floor(lost)
                        ||!"play".equals(row.get("mode"))||!"0".equals(row.get("lan")))physics=false;
                    else{
                        minHz=Math.min(minHz,hz);maxHz=Math.max(maxHz,hz);dropped+=lost;
                        physicsMiss|=hz<119||hz>121||lost>0;
                    }
                }
            }
            String prefix=variant==0?"legacy":"detailed";
            out.append(' ').append(prefix).append("_min_fps=").append(fmt(minFps))
                .append(' ').append(prefix).append("_min_low1=").append(fmt(lows?minLow1:Double.NaN))
                .append(' ').append(prefix).append("_min_low01=").append(fmt(lows?minLow01:Double.NaN))
                .append(' ').append(prefix).append("_fps120=").append(minFps>=120?"met":"below")
                .append(' ').append(prefix).append("_physics120=")
                .append(!driving?"not_applicable":physicsMiss?"outside_screen":!physics?"unknown":"within_screen");
            if(driving)out.append(' ').append(prefix).append("_min_physics_hz=").append(fmt(physics?minHz:Double.NaN))
                .append(' ').append(prefix).append("_max_physics_hz=").append(fmt(physics?maxHz:Double.NaN))
                .append(' ').append(prefix).append("_dropped_sum=").append(fmt(physics?dropped:Double.NaN));
        }
    }
    private static java.util.Map<String,String> parseRow(String line){
        String[] tokens=line.split(" +");
        java.util.Map<String,String> row=new java.util.HashMap<>();
        boolean duplicate=false;
        for(String token:tokens){
            int eq=token.indexOf('=');
            if(eq>0&&row.put(token.substring(0,eq),token.substring(eq+1))!=null)duplicate=true;
        }
        if(duplicate)row.put("invalid","true");
        return row;
    }
    private static boolean validSample(java.util.Map<String,String> row,int phase){
        if(row==null||row.containsKey("invalid")||!Boolean.toString(phase==1||phase==2).equals(row.get("models"))
            ||!positive(number(row,"fps"))||!positive(number(row,"frames"))||!positive(number(row,"ms"))
            ||number(row,"fallback_frames")!=0)return false;
        for(int k=0;k<MATCHED.length;k++){
            String value=row.get(MATCHED[k]);
            if(value==null||value.equals("N/A")||value.isEmpty()||(k<EXPECTED.length&&!EXPECTED[k].equals(value)))return false;
        }
        return "0".equals(row.get("actual_fxaa"))&&"1".equals(row.get("actual_texture"))
            &&"0".equals(row.get("actual_msaa"))&&"100".equals(row.get("actual_brightness"));
    }
    static String modelSummary(String report){
        java.util.Map<String,java.util.List<java.util.Map<String,String>>> groups=new java.util.LinkedHashMap<>();
        for(int scene:new int[]{EDITOR,STRESS,CONVOY})groups.put(sceneName(scene),new ArrayList<>());
        for(String line:report.split("\\r?\\n")){
            if(!line.startsWith("RESULT models_high_"))continue;
            String[] tokens=line.split(" +");
            if(tokens.length<3)continue;
            java.util.Map<String,String> row=parseRow(line);
            if(row.put("name",tokens[1])!=null)row.put("invalid","true");
            java.util.List<java.util.Map<String,String>> group=groups.get(row.get("scene"));
            if(group!=null)group.add(row);
        }
        StringBuilder out=new StringBuilder("MODEL_ABBA_SUMMARY v2 (equal-weight case means; delta_pct = detailed vs legacy; fps120 per-case mean screen; physics120 screen 119-121 Hz and zero dropped; not a device acceptance verdict)\n");
        for(java.util.Map.Entry<String,java.util.List<java.util.Map<String,String>>> entry:groups.entrySet()){
            java.util.List<java.util.Map<String,String>> rows=entry.getValue();
            out.append("MODEL_ABBA scene=").append(entry.getKey());
            if(rows.size()!=4){out.append(" status=incomplete_or_duplicate samples=").append(rows.size()).append('\n');continue;}
            boolean ok=true;
            for(int i=0;i<4;i++){
                java.util.Map<String,String> row=rows.get(i);
                ok&=ABBA[i].equals(row.get("name"))&&validSample(row,i);
                for(String key:MATCHED)ok&=java.util.Objects.equals(row.get(key),rows.get(0).get(key));
            }
            if(!ok){out.append(" status=not_comparable\n");continue;}
            out.append(" status=matched");
            for(String key:new String[]{"fps","low1","low01","p99_ms","cpu_ms","sim_ms","gpu_ms","tris_avg","draws_avg","upload_bytes_avg","reused_bytes_avg",
                    "source_components_avg","box_lod_saved_avg","culled_components_avg","cylinder_lod_components_avg","merged_components_saved_avg","physics_hz",
                    "world_tick_ms","world_integrate_ms","world_ccd_ms","world_contacts_ms","world_solve_ms","world_over_budget_pct",
                    "world_sat_avg","world_sweep_avg","world_swept_builds_avg","world_index_builds_avg","world_index_refits_avg"})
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
            out.append(" thermal_status=").append(!known?"unknown":same?"unchanged":"changed");
            targetScreen(out,rows,!entry.getKey().equals("editor"));
            out.append('\n');
        }
        return out.toString();
    }
    // Match the corresponding 30-second window in each ABBA phase.
    // Do not average percentiles into a claimed whole-phase percentile.
    static String sustainedSummary(String report){
        StringBuilder out=new StringBuilder("SUSTAINED_ABBA_SUMMARY v2 (matched windows; per-case mean FPS and physics screen; not proof of thermal stability)\n");
        for(int window=1;window<=SUSTAINED_WINDOWS;window++){
            StringBuilder rows=new StringBuilder();
            for(String line:report.split("\\r?\\n")){
                String prefix="WINDOW "+window+" ";
                if(line.startsWith(prefix))rows.append("RESULT ").append(line.substring(prefix.length())).append('\n');
            }
            String summary=modelSummary(rows.toString());
            for(String line:summary.split("\\r?\\n"))
                if(line.startsWith("MODEL_ABBA scene=stress_yard "))
                    out.append("SUSTAINED window=").append(window).append(' ').append(line.substring("MODEL_ABBA ".length())).append('\n');
        }
        // Per-phase drift compares the first and final window only,
        // never reports a missing/invalid sample as zero.
        for(int phase=0;phase<ABBA.length;phase++){
            String name=ABBA[phase];
            java.util.List<java.util.Map<String,String>> windows=new ArrayList<>();
            boolean valid=true;
            for(String line:report.split("\\r?\\n")){
                if(!line.startsWith("WINDOW "))continue;
                String[] tokens=line.split(" +",4);
                if(tokens.length<3||!name.equals(tokens[2]))continue;
                java.util.Map<String,String> row=parseRow(line);
                valid&=Integer.toString(windows.size()+1).equals(tokens[1])&&"stress_yard".equals(row.get("scene"))&&validSample(row,phase);
                windows.add(row);
            }
            out.append("SUSTAINED_DRIFT phase=").append(name);
            if(windows.size()!=SUSTAINED_WINDOWS||!valid){
                out.append(" status=incomplete_or_invalid\n");continue;
            }
            java.util.Map<String,String> first=windows.get(0),last=windows.get(SUSTAINED_WINDOWS-1);
            boolean matched=true;
            for(java.util.Map<String,String> row:windows)
                for(String key:MATCHED)matched&=java.util.Objects.equals(first.get(key),row.get(key));
            if(!matched){out.append(" status=not_comparable\n");continue;}
            double a=number(first,"fps"),b=number(last,"fps");
            out.append(" status=matched first_fps=").append(fmt(a)).append(" last_fps=").append(fmt(b))
                .append(" fps_delta_pct=").append(fmt(100*(b-a)/a))
                .append(" battery_delta_c=").append(fmt(number(last,"battery_temp_c")-number(first,"battery_temp_c")))
                .append(" first_thermal=").append(first.getOrDefault("thermal_status","N/A"))
                .append(" last_thermal=").append(last.getOrDefault("thermal_status","N/A")).append('\n');
        }
        return out.toString();
    }
    static String sceneName(int scene){return scene==EDITOR?"editor":scene==STRESS?"stress_yard":"convoy";}
    static float throttle(long ms){return ms<2000?0:ms<7000?0.65f:ms<9500?-0.4f:0.5f;}
    static float steer(long ms){return ms<4000?0:ms<7000?0.35f:ms<9500?-0.35f:0;}
    static boolean brake(long ms){return ms>=9500&&ms<10500;}
}
