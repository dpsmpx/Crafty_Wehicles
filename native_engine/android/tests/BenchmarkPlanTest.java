package com.dpsmpx.craftyvehicles.nativepreview;
public final class BenchmarkPlanTest {
    private static void check(boolean b){if(!b)throw new AssertionError();}
    public static void main(String[] args){
        java.util.List<BenchmarkPlan.Case> cases=BenchmarkPlan.full();
        check(cases.size()==72);
        java.util.List<BenchmarkPlan.Case> focused=BenchmarkPlan.modelComparison();
        check(focused.size()==12&&BenchmarkPlan.nominalDurationMs(focused)==144000);
        check(BenchmarkPlan.nominalDurationMs(cases)==864000);
        java.util.List<BenchmarkPlan.Case> sustained=BenchmarkPlan.suite(BenchmarkPlan.SUITE_SUSTAINED);
        check(sustained.size()==4&&BenchmarkPlan.windows(BenchmarkPlan.SUITE_SUSTAINED)==6&&BenchmarkPlan.windowMs(BenchmarkPlan.SUITE_SUSTAINED)==30000);
        check(BenchmarkPlan.nominalDurationMs(sustained,BenchmarkPlan.SUITE_SUSTAINED)==736000);
        for(int k=0;k<4;k++)check(sustained.get(k).scene==BenchmarkPlan.STRESS&&sustained.get(k).quality.models==(k==1||k==2));
        check(BenchmarkPlan.scriptTime(13000,BenchmarkPlan.SUITE_SUSTAINED)==1000&&BenchmarkPlan.scriptTime(13000,BenchmarkPlan.SUITE_FULL)==13000);
        check(!BenchmarkPlan.thermalStop(-1)&&!BenchmarkPlan.thermalStop(3)&&BenchmarkPlan.thermalStop(4)&&BenchmarkPlan.thermalStop(6));
        int index=0;
        for(BenchmarkPlan.Case c:cases)if(c.name.startsWith("models_high_")){
            BenchmarkPlan.Case f=focused.get(index++);
            check(c.name.equals(f.name)&&c.scene==f.scene&&c.cap==f.cap&&c.vsync==f.vsync&&c.details==f.details);
            GraphicsSettings a=c.quality,b=f.quality;
            check(a.models==b.models&&a.scale==b.scale&&a.linear==b.linear&&a.material==b.material&&a.coil==b.coil&&a.fxaa==b.fxaa&&a.texture==b.texture&&a.brightness==b.brightness&&a.msaa==b.msaa);
        }
        check(index==12);
        focused.clear();
        check(BenchmarkPlan.modelComparison().size()==12&&BenchmarkPlan.full().size()==72);
        java.util.Set<String> keys=new java.util.HashSet<>();
        for(BenchmarkPlan.Case c:cases)check(keys.add(c.scene+":"+c.name));
        for(int scene:new int[]{0,1})for(String name:new String[]{"base","material","coil","fxaa","texture","msaa2","msaa4","maximum","high","scale50_nearest","scale75_linear","brightness80","brightness120"})check(keys.contains(scene+":"+name));
        for(int scene:new int[]{0,1,2}){
            BenchmarkPlan.Case legacy=null,detailed=null;
            for(BenchmarkPlan.Case c:cases)if(c.scene==scene){if(c.name.equals("models_legacy"))legacy=c;else if(c.name.equals("models_detailed"))detailed=c;}
            check(legacy!=null&&detailed!=null&&!legacy.quality.models&&detailed.quality.models);
            check(legacy.quality.texture&&detailed.quality.texture&&legacy.quality.scale==detailed.quality.scale&&legacy.cap==detailed.cap&&legacy.vsync==detailed.vsync);
        }
        for(int scene:new int[]{0,1,2}){
            java.util.List<BenchmarkPlan.Case> high=new java.util.ArrayList<>();
            int start=-1;
            for(int i=0;i<cases.size();i++){
                BenchmarkPlan.Case c=cases.get(i);
                if(c.scene==scene&&c.name.startsWith("models_high_")){
                    if(start<0)start=i;
                    check(i==start+high.size());high.add(c);
                }
            }
            check(high.size()==4);
            for(int i=0;i<high.size();i++){
                BenchmarkPlan.Case c=high.get(i);GraphicsSettings q=c.quality;
                check(q.models==(i==1||i==2));
                check(q.scale==100&&q.linear&&q.material&&q.coil&&!q.fxaa&&q.texture&&q.brightness==100&&q.msaa==0);
                check(c.cap==0&&!c.vsync&&!c.details);
            }
            check(high.get(0).quality==high.get(3).quality&&high.get(1).quality==high.get(2).quality);
        }
        check(keys.contains("1:base_repeat")&&keys.contains("2:maximum")&&keys.contains("1:cap120_vsync"));
        check(BenchmarkPlan.throttle(0)==0&&BenchmarkPlan.throttle(8000)<0&&BenchmarkPlan.brake(10000));
        StringBuilder report=new StringBuilder();
        String common=" scene=editor scale=100 linear=true material=true coil=true fxaa=false texture=true brightness=100 msaa=0 cap=0 vsync=false extended=false render=2400x1080 actual_fxaa=0 actual_texture=1 actual_msaa=0 actual_brightness=100 display_hz=120 swap_accepted=1 frames=800 ms=8000 fallback_frames=0 thermal_status=1 battery_temp_c=34";
        String[] abba={"models_high_legacy_a","models_high_detailed_a","models_high_detailed_b","models_high_legacy_b"};
        for(int i=0;i<4;i++)report.append("RESULT ").append(abba[i]).append(common)
            .append(" models=").append(i==1||i==2).append(" fps=").append(new int[]{100,80,84,104}[i])
            .append(" tris_avg=").append(i==1||i==2?2000:1000).append(" gpu_ms=N/A\n");
        String raw=report.toString(),summary=BenchmarkPlan.modelSummary(raw);
        check(summary.contains("scene=editor status=matched fps_legacy=102.000 fps_detailed=82.000 fps_delta_pct=-19.608"));
        check(summary.contains("tris_avg_legacy=1000.000 tris_avg_detailed=2000.000 tris_avg_delta_pct=100.000"));
        check(summary.contains("gpu_ms_legacy=N/A gpu_ms_detailed=N/A gpu_ms_delta_pct=N/A"));
        check(summary.contains("scene=stress_yard status=incomplete_or_duplicate samples=0"));
        check(summary.contains("thermal_status=unchanged"));
        check(BenchmarkPlan.modelSummary(raw.replaceFirst("fallback_frames=0","fallback_frames=1")).contains("scene=editor status=not_comparable"));
        check(BenchmarkPlan.modelSummary(raw.replaceFirst("render=2400x1080","render=1920x1080")).contains("scene=editor status=not_comparable"));
        check(BenchmarkPlan.modelSummary(raw.replaceFirst("models=false","models=true")).contains("scene=editor status=not_comparable"));
        check(BenchmarkPlan.modelSummary(raw.replaceFirst("fps=100","fps=NaN")).contains("scene=editor status=not_comparable"));
        check(BenchmarkPlan.modelSummary(raw.replaceFirst("fps=100","fps=100 fps=110")).contains("scene=editor status=not_comparable"));
        check(BenchmarkPlan.modelSummary(raw+raw).contains("scene=editor status=incomplete_or_duplicate samples=8"));
        check(BenchmarkPlan.modelSummary(raw.substring(0,raw.lastIndexOf("RESULT"))).contains("scene=editor status=incomplete_or_duplicate samples=3"));
        StringBuilder longReport=new StringBuilder();
        for(int phase=0;phase<4;phase++)for(int window=1;window<=6;window++){
            int fps=(phase==1||phase==2?80:100)-(window-1)*2;
            longReport.append("WINDOW ").append(window).append(' ').append(abba[phase])
                .append(common.replace("scene=editor","scene=stress_yard").replace("ms=8000","ms=30000"))
                .append(" models=").append(phase==1||phase==2).append(" fps=").append(fps).append('\n');
        }
        String longRaw=longReport.toString(),longSummary=BenchmarkPlan.sustainedSummary(longRaw);
        check(longSummary.contains("window=1 scene=stress_yard status=matched fps_legacy=100.000 fps_detailed=80.000"));
        check(longSummary.contains("window=6 scene=stress_yard status=matched fps_legacy=90.000 fps_detailed=70.000"));
        check(longSummary.contains("phase=models_high_legacy_a status=matched first_fps=100.000 last_fps=90.000 fps_delta_pct=-10.000"));
        check(BenchmarkPlan.sustainedSummary("").contains("status=incomplete_or_invalid"));
        check(BenchmarkPlan.sustainedSummary(longRaw+longRaw).contains("status=incomplete_or_duplicate samples=8"));
        check(summary.contains("legacy_min_fps=100.000")&&summary.contains("legacy_fps120=below")&&summary.contains("legacy_physics120=not_applicable"));
        String driving=raw.replace("scene=editor","scene=stress_yard").replace("fps=100","fps=125").replace("fps=104","fps=121")
            .replace("gpu_ms=N/A","gpu_ms=N/A physics_hz=120 dropped=0 mode=play lan=0 low1=65 low01=40");
        String drivingSummary=BenchmarkPlan.modelSummary(driving);
        String measured=driving.replace("gpu_ms=N/A","gpu_ms=N/A world_tick_ms=2 world_solve_ms=0.5 world_sat_avg=12");
        String measuredSummary=BenchmarkPlan.modelSummary(measured);
        check(measuredSummary.contains("world_tick_ms_legacy=2.000 world_tick_ms_detailed=2.000 world_tick_ms_delta_pct=0.000"));
        check(measuredSummary.contains("world_solve_ms_legacy=0.500 world_solve_ms_detailed=0.500"));
        check(drivingSummary.contains("world_tick_ms_legacy=N/A world_tick_ms_detailed=N/A"));
        check(drivingSummary.contains("legacy_fps120=met legacy_physics120=within_screen"));
        check(drivingSummary.contains("legacy_min_low1=65.000 legacy_min_low01=40.000"));
        check(drivingSummary.contains("detailed_fps120=below detailed_physics120=within_screen"));
        check(BenchmarkPlan.modelSummary(driving.replaceFirst("dropped=0","dropped=1")).contains("legacy_physics120=outside_screen"));
        check(BenchmarkPlan.modelSummary(driving.replaceFirst("physics_hz=120","physics_hz=118")).contains("legacy_physics120=outside_screen"));
        check(BenchmarkPlan.modelSummary(driving.replaceFirst("physics_hz=120","physics_hz=N/A")).contains("legacy_physics120=unknown"));
        check(BenchmarkPlan.modelSummary(driving.replaceFirst("mode=play","mode=edit")).contains("legacy_physics120=unknown"));
        check(BenchmarkPlan.modelSummary(driving.replaceFirst("low1=65","low1=N/A")).contains("legacy_min_low1=N/A"));
        check(BenchmarkPlan.sustainedSummary(longRaw.replaceFirst("WINDOW 3 models_high_legacy_a","WINDOW 2 models_high_legacy_a")).contains("phase=models_high_legacy_a status=incomplete_or_invalid"));
        check(BenchmarkPlan.sustainedSummary(longRaw.replaceFirst("WINDOW 3 models_high_legacy_a ([^\\n]*)","WINDOW 3 models_high_legacy_a $1 fps=200")).contains("phase=models_high_legacy_a status=incomplete_or_invalid"));
        check(BenchmarkPlan.sustainedSummary(longRaw.replaceFirst("WINDOW 3 models_high_legacy_a ([^\\n]*)render=2400x1080","WINDOW 3 models_high_legacy_a $1render=1920x1080")).contains("phase=models_high_legacy_a status=not_comparable"));
        System.out.println("benchmark plan checks passed");
    }
}
