package com.dpsmpx.craftyvehicles.nativepreview;
public final class ReplayClockTest {
    static void check(boolean b,String label){if(!b)throw new AssertionError(label);}
    public static void main(String[] args){
        ReplayClock c=new ReplayClock();c.open(2000000,1000);
        check(c.position(1250)==250000,"monotonic play");c.pause(1500);
        check(c.position(2000)==500000&&!c.playing(),"pause");
        c.seek(1000000,2000);c.speed(0.5,2000);c.toggle(2000);
        check(c.position(2500)==1250000,"half speed");c.speed(2,2500);
        check(c.position(3000)==2000000&&!c.playing(),"end clamps");
        c.toggle(3000);check(c.position(3100)==200000,"restart");
        c.seek(-1,3100);check(c.position(3100)==0,"clamp seek");
        c.open(0,0);check(!c.playing(),"single sample");
        c.open(200000,0);c.pause(0);
        check(c.audioWindow(0)==null,"paused silent");
        c.toggle(0);ReplayClock.AudioWindow first=c.audioWindow(25);
        check(first!=null&&first.from==-1&&first.time==25000&&first.speed==1&&!first.ended,"start includes initial timestamp");
        ReplayClock.AudioWindow next=c.audioWindow(75);
        check(next.from==25000&&next.time==75000&&next.epoch==first.epoch,"contiguous window");
        c.pause(80);check(c.audioWindow(100)==null&&c.audioEpoch()!=first.epoch,"pause invalidates queued sound");
        c.seek(100000,100);c.speed(2,100);c.toggle(100);
        next=c.audioWindow(125);check(next.from==100000&&next.time==150000&&next.speed==2,"seek baseline and speed");
        c.position(150);next=c.audioWindow(150);
        check(next.from==150000&&next.time==200000&&next.ended,"natural end delivered once");
        check(c.audioWindow(200)==null,"no repeated terminal cue");
        c.toggle(200);next=c.audioWindow(210);check(next.from==-1&&next.time==20000,"restart new window");
    }
}
