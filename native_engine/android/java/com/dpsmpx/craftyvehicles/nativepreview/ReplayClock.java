package com.dpsmpx.craftyvehicles.nativepreview;
// Explicit monotonic millisecond inputs; timeline position is microseconds.
final class ReplayClock {
    private long duration,position,anchor;
    private double speed=1;
    private boolean playing;
    // Cursor is advanced only for a dispatched audio window, not per frame.
    private long audioLast=-1,audioEpoch;
    private boolean audioRun;
    static final class AudioWindow {
        final long from,time,epoch;final float speed;final boolean ended;
        AudioWindow(long from,long time,long epoch,double speed,boolean ended){
            this.from=from;this.time=time;this.epoch=epoch;this.speed=(float)speed;this.ended=ended;
        }
    }
    private void resetAudio(){
        ++audioEpoch;audioRun=playing;audioLast=position==0?-1:position;
    }
    synchronized void open(long duration,long now){this.duration=Math.max(0,duration);position=0;anchor=now;speed=1;playing=duration>0;resetAudio();}
    synchronized long position(long now){
        if(!playing)return position;
        long value=Math.min(duration,position+(long)(Math.max(0,now-anchor)*1000.0*speed));
        if(value>=duration){position=duration;anchor=now;playing=false;}
        return value;
    }
    synchronized void seek(long value,long now){position=Math.max(0,Math.min(duration,value));anchor=now;resetAudio();}
    synchronized void toggle(long now){
        long current=position(now);
        if(playing){position=current;playing=false;}
        else if(duration>0){position=current==duration?0:current;playing=true;}
        anchor=now;resetAudio();
    }
    synchronized void pause(long now){position=position(now);anchor=now;playing=false;resetAudio();}
    synchronized void speed(double value,long now){position=position(now);anchor=now;speed=value==0.5||value==1||value==2?value:1;resetAudio();}
    synchronized boolean playing(){return playing;}
    synchronized long duration(){return duration;}
    synchronized long audioEpoch(){return audioEpoch;}
    synchronized AudioWindow audioWindow(long now){
        long time=position(now);
        if(!audioRun||(!playing&&audioLast>=time))return null;
        AudioWindow result=new AudioWindow(audioLast,time,audioEpoch,speed,!playing);
        audioLast=time;return result;
    }
}
