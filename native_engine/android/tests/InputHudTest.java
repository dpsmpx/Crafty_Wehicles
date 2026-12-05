package com.dpsmpx.craftyvehicles.nativepreview;
public final class InputHudTest {
    private static void check(boolean ok,String msg){if(!ok)throw new AssertionError(msg);}
    public static void main(String[] args){
        ControlState s=new ControlState();
        ControlState.Drive neutral=s.drive();
        s.clear();check(s.drive()==neutral,"unchanged input does not publish");
        s.down(ControlState.DRIVE,0);ControlState.Drive pressed=s.drive();
        check(pressed!=neutral&&pressed.throttle==1,"changed input publishes");
        s.down(ControlState.DRIVE,1);check(s.drive()==pressed,"duplicate held pedal does not republish");
        s.up(ControlState.DRIVE,1);check(s.drive()==pressed,"another pointer still holds pedal");
        s.down(ControlState.LEFT,1);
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
        s.clear();s.configureExternal(true,15,true);
        s.externalAxes(1,0,0,0,0,0,0,1,1);check(s.drive().cameraX==0,"camera neutral gate");
        s.externalAxes(1,0,0,0,0,0,0,0,0);
        s.externalAxes(1,0,0,0,0,0,0,1,-1);check(s.drive().cameraX==1&&s.drive().cameraY==-1&&s.drive().throttle==0,"camera independent");
        s.removeDevice(1);check(s.drive().cameraX==0&&s.drive().cameraY==0,"camera unplug");
        for(int curve:new int[]{AxisProfile.LINEAR,AxisProfile.PRECISE,AxisProfile.STRONG,-1,99}){
            float previous=-1;
            for(int i=-100;i<=100;i++){
                float input=i/100f,out=AxisProfile.response(input,curve);
                check(out>=previous&&out>=-1&&out<=1,"monotonic bounded analog curve");
                check(Math.abs(out+AxisProfile.response(-input,curve))<1e-6,"symmetric curve");
                previous=out;
            }
            check(AxisProfile.response(-1,curve)==-1&&AxisProfile.response(0,curve)==0&&AxisProfile.response(1,curve)==1,"full endpoints");
        }
        check(AxisProfile.response(.5f,AxisProfile.PRECISE)==.375f&&AxisProfile.response(.5f,AxisProfile.STRONG)==.625f,"curve response values");
        check(AxisProfile.response(Float.NaN,AxisProfile.STRONG)==0,"invalid response neutral");
        s.configureExternal(true,0,true,AxisProfile.PRECISE,AxisProfile.STRONG,true);
        s.externalAxes(9,.5f,-.5f,0,0,0,0);check(s.drive().throttle==0&&s.drive().steer==0,"profile change requires neutral");
        s.externalAxes(9,0,0,0,0,0,0);
        s.externalAxes(9,.5f,-.5f,0,0,0,0);check(s.drive().steer==.375f&&s.drive().throttle==.625f,"independent shaped axes and inversion");
        s.externalAxes(9,0,0,.5f,.5f,0,0);check(s.drive().throttle==0,"opposed triggers remain neutral");
        s.externalAxes(9,0,0,.5f,0,-1,-1);check(s.drive().steer==1&&s.drive().throttle==1,"hat ignores analog settings");
        s.down(ControlState.RIGHT,1);s.down(ControlState.BRAKE,2);check(s.drive().steer==-1&&s.drive().throttle==0&&s.drive().brake,"digital priority unchanged");
        s.clear();
        int[] defaults=new int[KeyBindings.COUNT];defaults[0]=10;defaults[1]=11;
        KeyBindings bindings=new KeyBindings(defaults,new int[]{10,11,12});
        bindings.bind(0,11);check(bindings.get(0)==11&&bindings.get(1)==10,"conflict swaps");
        bindings.bind(2,12);bindings.bind(0,0);check(bindings.action(0)==-1&&bindings.action(12)==2,"unbind");
        String stored=bindings.save();bindings.reset();check(bindings.get(0)==10&&bindings.load(stored)&&bindings.get(0)==0,"persist");
        check(!bindings.load("10,10")&&bindings.save().equals(stored),"invalid preference unchanged");
        check(AxisProfile.select(0,true,true)==AxisProfile.Z_RZ,"default camera pair");
        check(AxisProfile.select(0,false,true)==AxisProfile.RX_RY,"alternate pair");
        check(AxisProfile.select(1,false,true)==0&&AxisProfile.select(2,true,false)==0,"explicit unavailable pair neutral");
        check(AxisProfile.sanitize(99)==0&&AxisProfile.select(99,false,false)==0,"invalid profile safe");
        check(!AxisProfile.centered(0,1)&&AxisProfile.centered(-2,1),"centered axis detection");
        check(AxisProfile.normalize(-1,-2,1,0,false,false)==-0.5f,"asymmetric axis");
        check(AxisProfile.normalize(.1f,-1,1,.2f,false,false)==0,"hardware flat");
        check(AxisProfile.normalize(5,-1,1,0,false,false)==1,"clamp");
        check(AxisProfile.normalize(Float.NaN,-1,1,0,false,false)==0,"invalid sample");
        check(AxisProfile.normalize(0,-1,1,0,true,false)==0,"legacy trigger rest");
        check(AxisProfile.normalize(-1,-1,1,0,true,true)==0&&AxisProfile.normalize(0,-1,1,0,true,true)==.5f,"signed trigger");
        check(AxisProfile.normalize(1,0,1,0,true,false)==1,"ordinary trigger");
        check(AxisProfile.normalize(3,1,5,0,true,true)==.5f,"offset pedal");
        check(AxisProfile.invert(.5f,true)==-.5f&&AxisProfile.invert(.5f,false)==.5f,"camera inversion");
        HudInsets p=HudInsets.corners(30,40,50,60).merge(new HudInsets(70,0,0,12)).padded(20);
        check(p.left==90&&p.top==60&&p.right==70&&p.bottom==80,"all corners and cutout");
        TouchLayout touchDefaults=TouchLayout.defaults();
        check(touchDefaults.size==100&&touchDefaults.opacity==85&&!touchDefaults.mirrored,"default touch layout");
        TouchLayout custom=new TouchLayout(999,-5,true);
        check(custom.size==150&&custom.opacity==35&&custom.mirrored,"clamp touch preferences");
        check(custom.alpha()==89&&new TouchLayout(-1,200,false).alpha()==255,"opacity bounds");
        for(int width:new int[]{240,300,480,720,1080})for(int scale:new int[]{85,100,150}){
            TouchLayout layout=new TouchLayout(scale,85,false);
            int fit=layout.fitWidth(width,64,2);
            check(fit>0&&fit<=layout.preferredWidth(64)&&5*(fit+4)<=width,"five disjoint controls");
        }
        check(touchDefaults.fitWidth(1000,64,2)==64,"unconstrained default");
        for(int width:new int[]{160,240,300,480,720,1080})for(boolean mirror:new boolean[]{false,true})for(int scale:new int[]{85,100,150})for(int pos:new int[]{0,50,100}){
            TouchLayout layout=new TouchLayout(scale,85,mirror,pos,pos,100,50);
            TouchLayout.Geometry g=layout.geometry(width,64,50,48,2,48);
            check(g.steerX>=0&&g.pedalX>=0&&g.steerX+g.steerWidth<=width&&g.pedalX+g.pedalWidth<=width,"safe bounds");
            check(g.stacked||g.steerX+g.steerWidth<=g.pedalX||g.pedalX+g.pedalWidth<=g.steerX,"no overlapping banks");
            check(g.stacked?g.steerY+g.height<=g.pedalY:g.width>=48,"touch target or stacked fallback");
        }
        check(new TouchLayout(100,85,false,120,-2,200,30).steerInset==100,"position clamped");
        check(touchDefaults.withPosition(true,80,40).withStyle(150,55,true).steerRaise==40,"style preserves placement");
        System.out.println("Input and HUD tests passed");
    }
}
