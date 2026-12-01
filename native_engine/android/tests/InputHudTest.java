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
        HudInsets p=HudInsets.corners(30,40,50,60).merge(new HudInsets(70,0,0,12)).padded(20);
        check(p.left==90&&p.top==60&&p.right==70&&p.bottom==80,"all corners and cutout");
        System.out.println("Input and HUD tests passed");
    }
}
