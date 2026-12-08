package com.dpsmpx.craftyvehicles.nativepreview;

import android.content.Context;
import android.media.AudioAttributes;
import android.media.AudioManager;
import android.media.SoundPool;
import android.os.SystemClock;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;

// All calls on the Activity UI thread. SoundPool owns mixing/playback.
// At most four streams, nine tiny generated assets, no per-frame allocation here.
final class GameAudio implements AutoCloseable {
    private final AudioManager manager;
    private SoundPool pool;
    private final int[] ids=new int[AudioSamples.COUNT],streams=new int[AudioSamples.COUNT];
    private final boolean[] loaded=new boolean[AudioSamples.COUNT];
    private final long[] lastCue=new long[AudioSamples.COUNT];
    private final File[] files=new File[AudioSamples.COUNT];
    private boolean active,enabled,focused,requested,closed;
    private float volume;
    private int engineStream,rollingStream,remoteEquipmentStream;
    private long lastRemoteEquipment;
    private final AudioManager.OnAudioFocusChangeListener listener=this::focus;
    GameAudio(Context context){
        manager=(AudioManager)context.getSystemService(Context.AUDIO_SERVICE);
        try{
            pool=new SoundPool.Builder().setMaxStreams(4).setAudioAttributes(new AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_GAME).setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION).build()).build();
            pool.setOnLoadCompleteListener((p,id,status)->{
                if(closed||p!=pool)return;
                for(int i=0;i<ids.length;i++)if(ids[i]==id){loaded[i]=status==0;if(files[i]!=null&&files[i].delete())files[i]=null;break;}
            });
            for(int i=0;i<ids.length;i++){
                files[i]=new File(context.getCacheDir(),"cv-audio-v1-"+i+".wav");
                try(FileOutputStream out=new FileOutputStream(files[i])){out.write(AudioSamples.wav(i));}
                ids[i]=pool.load(files[i].getAbsolutePath(),1);
            }
        }catch(IOException|RuntimeException e){close();android.util.Log.w("CVNative","Audio unavailable",e);}
    }
    void configure(boolean enable,int percent){
        enabled=enable;volume=AudioSamples.clamp(percent,0,100)/100f;
        if(!enabled||volume==0){stop();abandon();}
        else if(active)request();
    }
    void setActive(boolean value){
        if(closed)return;
        active=value;
        if(!value){stop();abandon();}
        else if(enabled&&volume>0)request();
    }
    @SuppressWarnings("deprecation") private void request(){
        if(requested||manager==null||closed)return;
        requested=manager.requestAudioFocus(listener,AudioManager.STREAM_MUSIC,AudioManager.AUDIOFOCUS_GAIN)==AudioManager.AUDIOFOCUS_REQUEST_GRANTED;
        focused=requested;
    }
    @SuppressWarnings("deprecation") private void abandon(){
        if(requested&&manager!=null)manager.abandonAudioFocus(listener);
        requested=focused=false;
    }
    private void focus(int change){
        if(closed||!requested)return;
        focused=change==AudioManager.AUDIOFOCUS_GAIN;
        if(!focused)stop(); // even duck requests silence the game, rather than compete
        if(change==AudioManager.AUDIOFOCUS_LOSS)abandon();
    }
    void accept(long sample){accept(sample,1);}
    void silence(){stop();}
    void accept(long sample,float speed){
        if(closed||pool==null||!active||!enabled||!focused||volume==0)return;
        int level=AudioSamples.engine(sample),cues=AudioSamples.cues(sample);
        if(level==0)stopEngine();
        else if(loaded[AudioSamples.ENGINE]){
            float gain=volume*AudioSamples.gain(level),pitch=AudioSamples.playbackRate(AudioSamples.pitch(level),speed);
            if(engineStream==0)engineStream=pool.play(ids[AudioSamples.ENGINE],gain,gain,3,-1,pitch);
            else{pool.setVolume(engineStream,gain,gain);pool.setRate(engineStream,pitch);}
        }
        int rolling=AudioSamples.rolling(sample),attenuation=AudioSamples.rollingGain(sample),pan=AudioSamples.rollingPan(sample);
        if(rolling==0||attenuation==0||(cues&24)!=0)stopRolling();
        else if(loaded[AudioSamples.ENGINE]){
            float gain=volume*AudioSamples.gain(rolling)*attenuation/100f*0.55f;
            float left=gain*AudioSamples.stereoLeft(pan),right=gain*AudioSamples.stereoRight(pan),pitch=AudioSamples.playbackRate(AudioSamples.pitch(rolling),speed);
            if(rollingStream==0)rollingStream=pool.play(ids[AudioSamples.ENGINE],left,right,2,-1,pitch);
            else{pool.setVolume(rollingStream,left,right);pool.setRate(rollingStream,pitch);}
        }
        long now=SystemClock.elapsedRealtime();
        // Terminal result supersedes the simultaneous ordinary goal chime.
        if((cues&24)!=0)cues&=~4;
        for(int id=AudioSamples.PULSE;id<AudioSamples.COUNT;id++){
            if((cues&(1<<(id-1)))==0||!loaded[id]||(lastCue[id]!=0&&now-lastCue[id]<180))continue;
            lastCue[id]=now;
            if(streams[id]!=0)pool.stop(streams[id]);
            float gain=volume*0.65f,left=gain,right=gain;
            if(id==AudioSamples.REMOTE_PULSE){
                gain*=AudioSamples.remoteGain(sample)/100f;
                left=gain*AudioSamples.stereoLeft(AudioSamples.remotePan(sample));
                right=gain*AudioSamples.stereoRight(AudioSamples.remotePan(sample));
            }
            // Never let a distant event evict the local engine or terminal cue.
            int priority=id==AudioSamples.SUCCESS||id==AudioSamples.FAILURE?4:id==AudioSamples.REMOTE_PULSE?0:1;
            streams[id]=pool.play(ids[id],left,right,priority,0,AudioSamples.playbackRate(1,speed));
        }
        int equipment=AudioSamples.remoteEquipment(sample);
        if(equipment>0&&equipment<=2&&AudioSamples.equipmentGain(sample)>0&&(cues&24)==0&&(lastRemoteEquipment==0||now-lastRemoteEquipment>=180)){
            int id=equipment==1?AudioSamples.COUPLING:AudioSamples.MECHANISM;
            if(loaded[id]){
                lastRemoteEquipment=now;
                if(remoteEquipmentStream!=0)pool.stop(remoteEquipmentStream);
                float gain=volume*0.55f*AudioSamples.equipmentGain(sample)/100f;
                int epan=AudioSamples.equipmentPan(sample);
                remoteEquipmentStream=pool.play(ids[id],gain*AudioSamples.stereoLeft(epan),gain*AudioSamples.stereoRight(epan),0,0,AudioSamples.playbackRate(1,speed));
            }
        }
    }
    private void stopEngine(){if(pool!=null&&engineStream!=0)pool.stop(engineStream);engineStream=0;}
    private void stopRolling(){if(pool!=null&&rollingStream!=0)pool.stop(rollingStream);rollingStream=0;}
    private void stop(){
        stopEngine();stopRolling();if(pool!=null&&remoteEquipmentStream!=0)pool.stop(remoteEquipmentStream);remoteEquipmentStream=0;lastRemoteEquipment=0;if(pool!=null)for(int i=1;i<streams.length;i++){if(streams[i]!=0)pool.stop(streams[i]);streams[i]=0;lastCue[i]=0;}
    }
    @Override public void close(){
        if(closed)return;
        stop();abandon();closed=true;
        if(pool!=null){pool.setOnLoadCompleteListener(null);pool.release();pool=null;}
        for(File f:files)if(f!=null)f.delete();
    }
}
