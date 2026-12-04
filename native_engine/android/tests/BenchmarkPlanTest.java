package com.dpsmpx.craftyvehicles.nativepreview;
public final class BenchmarkPlanTest {
    private static void check(boolean b){if(!b)throw new AssertionError();}
    public static void main(String[] args){
        java.util.List<BenchmarkPlan.Case> cases=BenchmarkPlan.full();
        check(cases.size()==72);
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
        System.out.println("benchmark plan checks passed");
    }
}
