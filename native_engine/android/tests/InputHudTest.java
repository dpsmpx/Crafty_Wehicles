package com.dpsmpx.craftyvehicles.nativepreview;
public final class InputHudTest {
    private static void check(boolean ok,String msg){if(!ok)throw new AssertionError(msg);}
    public static void main(String[] args){
        ControlState s=new ControlState();
        s.down(ControlState.DRIVE,0);s.down(ControlState.LEFT,1);
        check(ControlState.throttle(s.snapshot())==1&&ControlState.steer(s.snapshot())==1,"drive+left in vehicle coordinates");
        s.down(ControlState.BRAKE,2);check(ControlState.held(s.snapshot(),ControlState.BRAKE),"third pointer");
        s.down(ControlState.DRIVE,3);s.up(ControlState.DRIVE,0);
        check(ControlState.throttle(s.snapshot())==1,"second finger remains");
        s.up(ControlState.LEFT,1);check(ControlState.throttle(s.snapshot())==1&&ControlState.steer(s.snapshot())==0,"release steer only");
        s.cancel(ControlState.BRAKE);check(!ControlState.held(s.snapshot(),ControlState.BRAKE),"cancel brake");
        s.down(ControlState.REVERSE,4);check(ControlState.throttle(s.snapshot())==0,"opposing pedals neutral");
        s.up(ControlState.DRIVE,3);check(ControlState.throttle(s.snapshot())==-1,"remaining reverse");
        s.clear();s.down(ControlState.RIGHT,5);check(ControlState.steer(s.snapshot())==-1,"right in vehicle coordinates");
        s.down(ControlState.LEFT,6);check(ControlState.steer(s.snapshot())==0,"opposite steering neutral");
        s.clear();check(s.snapshot()==0,"pause clears all");
        s.configureExternal(true,15,true);
        s.externalKey(7,10,ControlState.DRIVE,true,false);
        s.externalKey(7,11,ControlState.DRIVE,true,false);
        s.externalKey(7,10,ControlState.DRIVE,false,false);
        check(s.drive().throttle==1,"independent key codes");
        s.externalKey(8,10,ControlState.REVERSE,true,false);
        check(s.drive().throttle==0,"opposing device keys neutral");
        s.removeDevice(8);check(s.drive().throttle==1,"disconnect releases its keys only");
        s.down(ControlState.BRAKE,1);check(s.drive().brake&&s.drive().throttle==0,"brake wins across inputs");
        s.clear();
        s.externalKey(7,11,ControlState.DRIVE,true,true);check(s.drive().throttle==0,"held key repeat cannot rearm");
        s.externalAxes(9,1,-1,0,0,0,0);check(s.drive().steer==0&&s.drive().throttle==0,"non-neutral first sample gated");
        s.externalAxes(9,0,0,0,0,0,0);
        s.externalAxes(9,0.5f,-0.5f,0,0,0,0);
        check(s.drive().steer<0&&s.drive().throttle>0&&s.drive().throttle<0.5f,"rescaled stick");
        s.externalAxes(9,0.1f,0,1,0,0,0);check(s.drive().steer==0&&s.drive().throttle==1,"trigger and dead zone");
        s.externalAxes(9,0,0,1,1,0,0);check(s.drive().throttle==0,"opposed triggers neutral");
        s.externalAxes(9,1,0,0,0,-1,-1);check(s.drive().steer==1&&s.drive().throttle==1,"hat overrides stick");
        s.down(ControlState.RIGHT,2);check(s.drive().steer==-1,"touch digital priority");
        s.cancel(ControlState.RIGHT);check(s.drive().steer==1,"touch release preserves gamepad");
        s.removeDevice(9);check(s.drive().throttle==0&&s.drive().steer==0,"gamepad unplug neutral");
        s.configureExternal(true,40,false);
        s.externalAxes(9,0,0,0,0,0,0);s.externalAxes(9,0.3f,-1,0,0,0,0);
        check(s.drive().steer==0&&s.drive().throttle==0,"disabled stick throttle");
        s.externalAxes(9,Float.NaN,0,Float.POSITIVE_INFINITY,0,0,0);check(s.drive().steer==0&&s.drive().throttle==0,"non-finite axes neutral");
        s.configureExternal(false,15,true);s.externalKey(7,10,ControlState.DRIVE,true,false);
        check(s.drive().throttle==0,"disabled external");
        s.down(ControlState.DRIVE,1);check(s.drive().throttle==1,"touch unchanged");
        HudInsets p=HudInsets.corners(30,40,50,60).merge(new HudInsets(70,0,0,12)).padded(20);
        check(p.left==90&&p.top==60&&p.right==70&&p.bottom==80,"all corners and cutout");
        System.out.println("Input and HUD tests passed");
    }
}
