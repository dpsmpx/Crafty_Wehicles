package com.dpsmpx.craftyvehicles.nativepreview;
public final class ReplayVideoPlanTest {
    static void check(boolean b,String label){if(!b)throw new AssertionError(label);}
    public static void main(String[] args){
        ReplayVideoPlan p=new ReplayVideoPlan(1,2,1,1000000,2000001,3000000);
        check(p.frames==61&&p.pts(0)==0&&p.pts(60)==1000000&&p.sceneTime(60)==2000000,"exclusive clip end and fixed PTS");
        for(int i=1;i<p.frames;i++)check(p.pts(i)>p.pts(i-1)&&p.sceneTime(i)<p.end,"monotonic timestamps");
        check(ReplayVideoPlan.parseSeconds("1,234567")==1234567&&ReplayVideoPlan.seconds(1234567).equals("1.234567"),"microsecond range");
        ReplayVideoPlan max=new ReplayVideoPlan(2,2,2,0,120000000,1800000000);
        check(max.frames==7200&&max.reservedBytes()<=ReplayVideoPlan.MAX_FILE,"bounded clip");
        try{new ReplayVideoPlan(0,0,0,0,120000001,1800000000);throw new AssertionError("duration");}catch(IllegalArgumentException expected){}
        try{new ReplayVideoPlan(0,0,0,100,100,100);throw new AssertionError("empty");}catch(IllegalArgumentException expected){}
        try{ReplayVideoPlan.parseSeconds("1e3");throw new AssertionError("numeric format");}catch(IllegalArgumentException expected){}
    }
}
