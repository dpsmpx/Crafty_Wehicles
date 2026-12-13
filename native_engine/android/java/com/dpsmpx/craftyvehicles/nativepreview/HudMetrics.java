package com.dpsmpx.craftyvehicles.nativepreview;

final class HudMetrics {
    static final int NONE=0,MISSION=1,TRAINING=2,COMBINED=3,MATCH=4,RACE=5,CARGO=6;
    static final int ELAPSED=1,REMAINING=2;
    static final int MIN_TILE_DP=64,COMPACT_STATUS_LINES=2;
    // Inputs are measured pixels, including the actual scaled text line height.
    static int detailHeight(int available,int normalLimit,int lineHeight,int padding,boolean compact){
        long preferred=compact?(long)Math.max(0,lineHeight)*COMPACT_STATUS_LINES+Math.max(0,padding):Math.max(0,normalLimit);
        return (int)Math.min(Math.max(0,available),preferred);
    }
    // Wide screens dock prose at the left. Narrow screens retain the whole width.
    static int reportWidth(int safeWidth,int wideThreshold){
        int width=Math.max(0,safeWidth);
        return width>=Math.max(1,wideThreshold)?(int)((long)width*55/100):width;
    }
    // Reserve half the safe height for the scene whenever the fixed chrome fits.
    static int anchor(int value){return Math.max(0,Math.min(100,value));}
    static int dockOffset(int width,int childWidth,int anchor){return (int)((long)Math.max(0,width-Math.max(0,childWidth))*anchor(anchor)/100);}
    static int dockAnchor(int width,int childWidth,int x,int previous){
        int room=Math.max(0,width-Math.max(0,childWidth));if(room==0)return anchor(previous);
        return anchor((int)Math.round(100.0*x/room));
    }
    static boolean bottomDock(boolean previous,int verticalDelta,int threshold){
        int limit=Math.max(1,threshold);
        return verticalDelta>=limit||verticalDelta> -limit&&previous;
    }
    static int controlHeight(int safeHeight,int top,int bottom){return (int)Math.max(0,(long)Math.max(0,safeHeight)-Math.max(0,top)-Math.max(0,bottom));}
    static int headerWidth(int visibleActions){return 140+Math.max(0,visibleActions)*52;}
    static int partWidth(int safeWidth,int safeHeight,int dp420,int dp150,int maxWidth,boolean expanded){
        if(safeWidth<dp420||safeHeight<dp150)return 0;
        return expanded?safeWidth:Math.min(maxWidth,(int)((long)safeWidth*2/3));
    }
    static int reportBudget(int safeHeight,int fixedChrome,int gap){
        long height=Math.max(0,safeHeight);
        return (int)Math.max(0,height-height/2-Math.max(0,fixedChrome)-Math.max(0,gap));
    }
    final double speed,heat,integrity,seconds;
    final int overheated,objective,done,total,timer,group,loaded,reserve;
    private HudMetrics(double speed,double heat,int overheated,int objective,int done,int total,int timer,double seconds,double integrity,int group,int loaded,int reserve){
        this.speed=speed;this.heat=heat;this.overheated=overheated;this.objective=objective;this.done=done;this.total=total;
        this.timer=timer;this.seconds=seconds;this.integrity=integrity;this.group=group;this.loaded=loaded;this.reserve=reserve;
    }
    private static double number(String text,double max){
        double n=Double.parseDouble(text);
        if(!Double.isFinite(n)||(n<0&&n!=-1)||n>max)throw new IllegalArgumentException("Invalid metric");
        return n;
    }
    private static int integer(String text,int max){
        int n=Integer.parseInt(text);if(n< -1||n>max)throw new IllegalArgumentException("Invalid metric");return n;
    }
    static HudMetrics parse(String text){
        if(text==null||text.length()>256)return null;
        String[] f=text.split("\t",-1);if(f.length!=12)return null;
        try{
            double speed=number(f[0],1000000),heat=number(f[1],1000000),seconds=number(f[7],1000000000),integrity=number(f[8],100);
            int hot=integer(f[2],100000000),objective=integer(f[3],6),done=integer(f[4],100000000),total=integer(f[5],100000000),
                timer=integer(f[6],2),group=integer(f[9],4),loaded=integer(f[10],100000000),reserve=integer(f[11],100000000);
            if(objective<0||timer<0||(done<0)!=(total<0)||done>total||(timer==0)!=(seconds<0)||
                (group<1&&(group!=-1||loaded!=-1||reserve!=-1))||(group>=1&&(loaded<0||reserve<0)))return null;
            return new HudMetrics(speed,heat,hot,objective,done,total,timer,seconds,integrity,group,loaded,reserve);
        }catch(IllegalArgumentException ex){return null;}
    }
    static int progress(double fraction){
        if(!Double.isFinite(fraction))return 0;
        return (int)Math.round(Math.max(0,Math.min(1,fraction))*1000);
    }
    int objectiveProgress(){return total>0?progress((double)done/total):0;}
    static String clock(double seconds,boolean remaining){
        if(!Double.isFinite(seconds)||seconds<0)return "—";
        long n=(long)(remaining?Math.ceil(seconds):Math.floor(seconds));
        return n/60+":"+(n%60<10?"0":"")+n%60;
    }
    String objectiveLabel(){
        switch(objective){
            case TRAINING:return "Training targets";
            case COMBINED:return "Combined mission";
            case MATCH:return "Match objectives";
            case RACE:return "Checkpoints";
            case CARGO:return "Co-op cargo";
            default:return "Mission objectives";
        }
    }
}
