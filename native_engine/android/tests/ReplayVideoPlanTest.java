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
        ReplayVideoPlan hevc=new ReplayVideoPlan(2,1,2,0,1000000,2000000,true,ReplayVideoPlan.HEVC,4,120,true,true,true,true,true);
        check(hevc.videoMime().equals("video/hevc")&&hevc.documentMime().equals("video/mp4")&&hevc.extension().equals(".mp4")&&hevc.audio&&hevc.msaa==4&&hevc.brightness==120&&hevc.models&&hevc.fxaa,"HEVC and independent quality");
        ReplayVideoPlan webm=new ReplayVideoPlan(0,0,0,0,1000000,2000000,false,ReplayVideoPlan.WEBM,0,80,false,false,false,false,false);
        check(webm.videoMime().equals("video/x-vnd.on2.vp8")&&webm.documentMime().equals("video/webm")&&webm.extension().equals(".webm")&&!webm.audio,"WebM mapping");
        check(p.format==ReplayVideoPlan.AVC&&p.videoMime().equals("video/avc")&&!p.hud&&!p.russian,"legacy AVC default without HUD");
        ReplayVideoPlan hud=new ReplayVideoPlan(1,2,1,1000000,2000001,3000000,false,ReplayVideoPlan.AVC,0,100,false,false,false,false,false,ReplayCameraPath.EMPTY,true,true);
        check(hud.hud&&hud.russian&&hud.frames==p.frames&&hud.pts(60)==p.pts(60)&&hud.sceneTime(60)==p.sceneTime(60)&&hud.reservedBytes()==p.reservedBytes(),"HUD does not alter timing or storage policy");
        ReplayVideoPlan opus=new ReplayVideoPlan(0,1,0,0,1000000,2000000,true,ReplayVideoPlan.WEBM,0,100,false,false,false,false,false);
        check(opus.opus()&&opus.audioMime().equals("audio/opus")&&opus.supportedApi(29)&&!opus.supportedApi(28),"Opus WebM API guard");
        check(webm.supportedApi(24)&&!hevc.supportedApi(28)&&hevc.supportedApi(29)&&hevc.audioMime().equals("audio/mp4a-latm"),"container compatibility");
        check(opus.videoTimestamp(1,33000)&&!opus.videoTimestamp(1,36000)&&!opus.videoTimestamp(30,1000000),"timestamp quantization tolerance");
        check(opus.audioTimestampRange(0,980000)&&!opus.audioTimestampRange(0,700000)&&!opus.audioTimestampRange(150000,1000000),"audio range validation");
        check(opus.reservedBytes()>webm.reservedBytes(),"remux storage reserve");
        try{new ReplayVideoPlan(0,0,0,0,1,1,false,ReplayVideoPlan.AVC,3,100,false,false,false,false,false);throw new AssertionError("MSAA");}catch(IllegalArgumentException expected){}
        try{ReplayVideoPlan.parseSeconds("1e3");throw new AssertionError("numeric format");}catch(IllegalArgumentException expected){}
    }
}
