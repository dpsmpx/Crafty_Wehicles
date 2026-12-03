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
    }
}
