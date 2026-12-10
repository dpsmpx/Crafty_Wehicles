package com.dpsmpx.craftyvehicles.nativepreview;

public final class ReplayContextTextTest {
    private static void check(boolean value,String label){if(!value)throw new AssertionError(label);}
    public static void main(String[] args){
        check(ReplayContextText.format(null,false).isEmpty()&&ReplayContextText.format(new long[0],true).isEmpty(),"old scene-only recordings have no invented HUD");
        long[] training={-2,2,0,1,3,120,100,0};
        String text=ReplayContextText.format(training,false);
        check(text.contains("Training")&&text.contains("1/3")&&text.contains("Score")&&text.contains("100"),"training progress");
        check(ReplayContextText.format(training,true).contains("Тренировка"),"frozen Russian locale");
        long[] mission={-2,1,1,3,3,360,0,3};
        check(ReplayContextText.format(mission,false).contains("Gold"),"mission medal");
        long[] ai={-3,11,3,1200,1,1,5,4,12,0,0,0,0,0,0,0,0,0,0,1};
        text=ReplayContextText.format(ai,false);
        check(text.contains("Draw")&&text.contains("Laps")&&text.contains("1/3 : 1/3"),"circuit draw and lap counts");
        check(ReplayContextText.format(java.util.Arrays.copyOf(ai,19),false).isEmpty(),"reject obsolete offline HUD payload");
        long[] offline=new long[20];offline[0]=-3;offline[1]=6;offline[19]=2;
        check(ReplayContextText.format(offline,false).contains("Highland capture 2 vs 2"),"explicit offline Highland capture");
        check(ReplayContextText.format(offline,true).contains("Захват зон в нагорье 2 на 2"),"offline Highland translation");
        offline[1]=0;check(ReplayContextText.format(offline,false).contains("Highland duel"),"Highland duel replay");
        offline[1]=1;check(ReplayContextText.format(offline,false).contains("Highland battle 2 vs 2"),"Highland teams replay");
        offline[19]=1;check(ReplayContextText.format(offline,false).contains("Team match")&&!ReplayContextText.format(offline,false).contains("Highland"),"explicit standard replay");
        offline[19]=0;check(ReplayContextText.format(offline,false).isEmpty(),"reject explicit legacy layout");
        offline[19]=3;check(ReplayContextText.format(offline,false).isEmpty(),"reject unknown layout");
        offline[19]=2;offline[1]=11;check(ReplayContextText.format(offline,false).isEmpty(),"reject incompatible layout");
        long[] convoy=new long[32];convoy[0]=-2;convoy[1]=4;convoy[4]=3;convoy[8]=16;convoy[9]=1;convoy[17]=3|(11<<4)|(13<<8);convoy[18+3]=1;convoy[22]=8;convoy[23]=-9;convoy[27]=100;convoy[28]=50;convoy[29]=75;convoy[30]=25;
        text=ReplayContextText.format(convoy,false);
        check(text.contains("Vehicle 1 *")&&text.contains("50%")&&text.contains("(8, -9)")&&text.contains("Repairable damage"),"detailed convoy");
        long[] lan={4,2,1,120,0,0,0,0,0,0,-1,1,1,1,1,1,2,0};
        text=ReplayContextText.format(lan,false);
        check(text.contains("Recording player")&&text.contains("2/3"),"LAN viewer perspective");
        long[] highland={7,2,1,120,8,7,39,0,0,0,-1,0,0};
        text=ReplayContextText.format(highland,false);
        check(text.contains("Highland capture 2x2")&&text.contains("Capture score")&&text.contains("8 : 7")&&text.contains("Contested"),"explicit large capture replay HUD");
        check(ReplayContextText.format(highland,true).contains("Захват зон в нагорье 2×2"),"localized large capture replay HUD");
        check(ReplayContextText.format(new long[]{-2,2},false).isEmpty(),"malformed context");
    }
}
