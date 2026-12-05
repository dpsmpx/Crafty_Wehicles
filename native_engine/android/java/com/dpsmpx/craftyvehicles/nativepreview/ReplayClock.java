package com.dpsmpx.craftyvehicles.nativepreview;
// Explicit monotonic millisecond inputs; timeline position is microseconds.
final class ReplayClock {
    private long duration,position,anchor;
    private double speed=1;
    private boolean playing;
    synchronized void open(long duration,long now){this.duration=Math.max(0,duration);position=0;anchor=now;speed=1;playing=duration>0;}
    synchronized long position(long now){
        if(!playing)return position;
        long value=Math.min(duration,position+(long)(Math.max(0,now-anchor)*1000.0*speed));
        if(value>=duration){position=duration;anchor=now;playing=false;}
        return value;
    }
    synchronized void seek(long value,long now){position=Math.max(0,Math.min(duration,value));anchor=now;}
    synchronized void toggle(long now){
        long current=position(now);
        if(playing){position=current;playing=false;}
        else if(duration>0){position=current==duration?0:current;playing=true;}
        anchor=now;
    }
    synchronized void pause(long now){position=position(now);anchor=now;playing=false;}
    synchronized void speed(double value,long now){position=position(now);anchor=now;speed=value==0.5||value==1||value==2?value:1;}
    synchronized boolean playing(){return playing;}
    synchronized long duration(){return duration;}
}
