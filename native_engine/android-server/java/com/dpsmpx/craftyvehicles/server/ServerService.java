package com.dpsmpx.craftyvehicles.server;

import com.dpsmpx.craftyvehicles.net.LanInvitation;
import android.app.*;
import android.content.*;
import android.content.pm.ServiceInfo;
import android.os.*;
import java.io.File;
import java.net.*;
import java.util.Enumeration;

public final class ServerService extends Service {
    static { System.loadLibrary("cv_server"); }
    static final String START="com.dpsmpx.craftyvehicles.server.START", STOP="com.dpsmpx.craftyvehicles.server.STOP";
    private static final String CHANNEL="cv_server";
    private static final int NOTICE=75;
    static final int IDLE=0, STARTING=1, RUNNING=2, STOPPING=3;
    private static native long nativeStart(int port,int capacity,int grace,int mode,boolean lan,boolean discover,String journal,byte[] map,String code);
    static native boolean nativeValidateMap(byte[] map,boolean cooperative);
    private static native boolean nativeAdvance(long handle,long elapsed);
    private static native String nativeStatus(long handle);
    private static native String nativeDashboard(long handle);
    private static native String nativeHistory(long handle);
    private static native String nativeInvitation(long handle);
    private static native boolean nativeAdmin(long handle,int action,int player);
    private static native void nativeStop(long handle);
    final class LocalBinder extends Binder { ServerService service(){return ServerService.this;} }
    private final LocalBinder binder=new LocalBinder();
    private final RunRequests requests=new RunRequests();
    private final Handler main=new Handler(Looper.getMainLooper());
    private HandlerThread thread;
    private Handler worker;
    private PowerManager.WakeLock wake;
    private volatile int state=IDLE;
    private volatile String status="Stopped";
    private volatile String result="";
    private volatile String diagnostics="No server session yet",lastHistory="";
    private volatile ServerDashboard dashboard;
    private volatile RoomConfig activeConfig;
    private boolean destroyed;
    // The following fields and native object are owned only by worker.
    private long handle,last,statusDue,addressDue,startedAt,memoryDue;
    private long pssKiB=-1;
    private volatile int memoryTrim=-1;
    private boolean lanEnabled;
    private volatile long generation;
    private volatile boolean adminPending;
    private String addresses="";
    private final Runnable tick=new Runnable(){
        @Override public void run(){
            if(state!=RUNNING||handle==0)return;
            long now=SystemClock.elapsedRealtimeNanos(), elapsed=Math.max(0,now-last);last=now;
            final long run=generation;
            if(!nativeAdvance(handle,elapsed)){
                diagnostics=nativeStatus(handle);lastHistory=nativeHistory(handle);
                main.post(()->{if(generation==run&&state==RUNNING)stopRoom("Simulation or journal failed. Copy recent history and diagnostics; export saved history before clearing or restarting.");});return;
            }
            if(now>=addressDue){addresses=lanEnabled?localAddresses():"Loopback only: 127.0.0.1\n";addressDue=now+5000000000L;}
            if(now>=memoryDue){pssKiB=Debug.getPss();memoryDue=now+5000000000L;}
            if(now>=statusDue){
                String thermal="unavailable";
                if(Build.VERSION.SDK_INT>=29)thermal=Integer.toString(getSystemService(PowerManager.class).getCurrentThermalStatus());
                diagnostics=nativeStatus(handle)+"\nUptime "+((now-startedAt)/1000000000L)+" s | thermal "+thermal+" | process PSS "+(pssKiB>=0?Long.toString(pssKiB)+" KiB":"unavailable")+" | trim "+memoryTrim;
                dashboard=ServerDashboard.parse(nativeDashboard(handle));
                status=addresses+diagnostics;
                statusDue=now+500000000L;
            }
            if(state==RUNNING&&generation==run)worker.postDelayed(this,4);
        }
    };
    @Override public void onCreate(){
        super.onCreate();
        ServerLanguage.choose(ServerFiles.prefs(this).getString("uiLanguage","system"));
        thread=new HandlerThread("CV-server");thread.start();worker=new Handler(thread.getLooper());
        refreshLanguage();
    }
    // Main-thread presentation update only. Never restart or reconfigure the room.
    void refreshLanguage(){
        NotificationManager manager=getSystemService(NotificationManager.class);
        if(manager==null)return;
        try{
            if(Build.VERSION.SDK_INT>=26){
                NotificationChannel channel=new NotificationChannel(CHANNEL,ServerLanguage.text("Crafty Vehicles server"),NotificationManager.IMPORTANCE_LOW);
                manager.createNotificationChannel(channel);
            }
            if(state==STARTING||state==RUNNING)manager.notify(NOTICE,notification());
        }catch(RuntimeException ignored){
            // Notification permission or platform restrictions must not stop simulation.
        }
    }
    @Override public IBinder onBind(Intent intent){return binder;}
    int state(){return state;}
    String status(){return status+(result.isEmpty()?"":"\n"+result);}
    String diagnostics(){return diagnostics;}
    ServerDashboard dashboard(){return state==RUNNING?dashboard:null;}
    RoomConfig activeConfig(){return state==RUNNING||state==STARTING?activeConfig:null;}
    long roomGeneration(){return generation;}
    boolean adminBusy(){return adminPending;}
    void adminFor(long run,int action,int player){
        if(!invitationActive(run))return;
        if(action==2||((action==3||action==4)&&player!=0)){ServerDashboard d=dashboard();if(d==null||!d.contains(player))return;}
        admin(action,player);
    }
    private Notification notification(){
        PendingIntent open=PendingIntent.getActivity(this,0,new Intent(this,ServerActivity.class),PendingIntent.FLAG_IMMUTABLE|PendingIntent.FLAG_UPDATE_CURRENT);
        PendingIntent stop=PendingIntent.getService(this,1,new Intent(this,ServerService.class).setAction(STOP),PendingIntent.FLAG_IMMUTABLE|PendingIntent.FLAG_UPDATE_CURRENT);
        Notification.Builder b=Build.VERSION.SDK_INT>=26?new Notification.Builder(this,CHANNEL):new Notification.Builder(this);
        return b.setSmallIcon(android.R.drawable.ic_menu_manage).setContentTitle(ServerLanguage.text("Crafty Vehicles server"))
            .setContentText(ServerLanguage.text("Local multiplayer server active")).setOngoing(true).setContentIntent(open)
            .addAction(android.R.drawable.ic_menu_close_clear_cancel,ServerLanguage.text("Stop"),stop).build();
    }
    @Override public int onStartCommand(Intent intent,int flags,int startId){
        if(intent==null){stopSelf();return START_NOT_STICKY;}
        if(STOP.equals(intent.getAction())){stopRoom("Stopped");return START_NOT_STICKY;}
        if(!START.equals(intent.getAction())){if(state==IDLE)stopSelf();return START_NOT_STICKY;}
        if(state!=IDLE)return START_NOT_STICKY;
        final long run=++generation;requests.reset(run);
        // Satisfy the foreground-service start contract before validation.
        try{
            if(Build.VERSION.SDK_INT>=34)startForeground(NOTICE,notification(),ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE);
            else startForeground(NOTICE,notification());
        }catch(RuntimeException e){status="Foreground start failed";stopSelf(startId);return START_NOT_STICKY;}
        final String access=intent.getStringExtra("code");intent.removeExtra("code");
        final RoomConfig config;
        try{if(ServerFiles.importing()||ServerFiles.journalBusy()||!RoomConfig.validInvite(access))throw new IllegalArgumentException();config=new RoomConfig(intent.getIntExtra("port",27851),intent.getIntExtra("capacity",8),intent.getIntExtra("grace",30),intent.getIntExtra("mode",0),intent.getBooleanExtra("lan",false),intent.getBooleanExtra("discover",false),intent.getBooleanExtra("custom",false));}
        catch(IllegalArgumentException e){status="Invalid room settings or storage operation active";stopForeground(true);stopSelf(startId);return START_NOT_STICKY;}
        try{
            PowerManager power=getSystemService(PowerManager.class);
            wake=power.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK,"CraftyVehicles:server");
            wake.setReferenceCounted(false);wake.acquire();
        }catch(RuntimeException e){
            status="Foreground start failed: "+e.getClass().getSimpleName();releaseWake();stopForeground(true);stopSelf(startId);return START_NOT_STICKY;
        }
        dashboard=null;activeConfig=config;state=STARTING;status="Starting server";result="";
        final String journal=new File(getFilesDir(),"matches.jsonl").getAbsolutePath();
        worker.post(()->{
            if(state!=STARTING||generation!=run)return;
            byte[] map=null;
            try{if(config.custom)map=ServerFiles.loadMap(this);}
            catch(java.io.IOException|RuntimeException e){main.post(()->{if(generation==run)stopRoom("Selected map cannot be read");});return;}
            if(map!=null&&!nativeValidateMap(map,config.mode==1)){
                main.post(()->{if(generation==run)stopRoom("Selected map is invalid for this mode");});return;
            }
            if(state!=STARTING||generation!=run)return;
            handle=nativeStart(config.port,config.capacity,config.grace,config.mode,config.lan,config.discover,journal,map,access==null?"":access);
            if(handle==0){main.post(()->{if(generation==run)stopRoom("Start failed: check port, configuration and storage");});return;}
            lanEnabled=config.lan;
            main.post(()->{
                if(destroyed||state!=STARTING||generation!=run)return;
                ServerFiles.save(this,config);
                lastHistory="";diagnostics="Server starting";
                state=RUNNING;worker.post(()->{if(state!=RUNNING||generation!=run)return;last=startedAt=SystemClock.elapsedRealtimeNanos();statusDue=addressDue=memoryDue=0;pssKiB=-1;memoryTrim=-1;tick.run();});
            });
        });
        return START_NOT_STICKY;
    }
    private static String localAddresses(){
        StringBuilder text=new StringBuilder("Local IPv4:");
        try{
            Enumeration<NetworkInterface> all=NetworkInterface.getNetworkInterfaces();
            if(all!=null)while(all.hasMoreElements()){
                NetworkInterface network=all.nextElement();
                if(!network.isUp()||network.isLoopback())continue;
                Enumeration<InetAddress> ips=network.getInetAddresses();
                while(ips.hasMoreElements()){
                    InetAddress ip=ips.nextElement();
                    if(ip instanceof Inet4Address&&!ip.isLoopbackAddress())text.append(' ').append(ip.getHostAddress());
                }
            }
        }catch(SocketException|SecurityException ignored){}
        return text.append('\n').toString();
    }
    void admin(int action,int player){
        if(state!=RUNNING||adminPending)return;
        adminPending=true;final long run=generation;
        worker.post(()->{
            if(state==RUNNING&&generation==run&&handle!=0){
                result=nativeAdmin(handle,action,player)?"Command accepted":"Command refused";
                dashboard=ServerDashboard.parse(nativeDashboard(handle));
            }
            main.post(()->{if(generation==run)adminPending=false;});
        });
    }
    interface InvitationCallback {void result(long run,String[] invites);}
    boolean invitationActive(long run){return !destroyed&&state==RUNNING&&generation==run;}
    void invitation(InvitationCallback callback){
        final long run=generation;
        if(!invitationActive(run)){callback.result(run,new String[0]);return;}
        worker.post(()->{
            String[] invites=new String[0];
            if(state==RUNNING&&generation==run&&handle!=0){
                String data=nativeInvitation(handle);
                if(data!=null){
                    String[] fields=data.split("\n",-1);
                    if(fields.length==2)try{
                        int port=Integer.parseInt(fields[0]);
                        java.util.ArrayList<String> items=new java.util.ArrayList<>();
                        for(String ip:LanInvitation.localAddresses()){
                            LanInvitation invite=LanInvitation.create(ip,port,fields[1]);
                            if(invite!=null)items.add(invite.encode());
                        }
                        invites=items.toArray(new String[0]);
                    }catch(NumberFormatException ignored){}
                }
            }
            final String[] result=invites;
            main.post(()->{if(invitationActive(run))callback.result(run,result);});
        });
    }
    interface HistoryCallback {void result(String text);}
    void history(HistoryCallback callback){
        final long run=generation;
        if(state==IDLE){callback.result(lastHistory);return;}
        if(state!=RUNNING||!requests.beginHistory(run))return;
        worker.post(()->{
            final String text=state==RUNNING&&generation==run&&handle!=0?nativeHistory(handle):"";
            main.post(()->{if(requests.finishHistory(run)&&!destroyed&&state==RUNNING&&generation==run)callback.result(text);});
        });
    }
    void stopRoom(String message){
        if(destroyed||state==STOPPING)return;
        if(state==IDLE){stopSelf();return;}
        state=STOPPING;dashboard=null;activeConfig=null;status="Stopping";++generation;requests.reset(generation);adminPending=false;worker.removeCallbacks(tick);
        worker.post(()->{
            dispose();
            main.post(()->{
                if(destroyed)return;
                releaseWake();stopForeground(true);status=message;result="";state=IDLE;stopSelf();
            });
        });
    }
    private void dispose(){if(handle!=0){lastHistory=nativeHistory(handle);nativeStop(handle);handle=0;}}
    private void releaseWake(){if(wake!=null){if(wake.isHeld())wake.release();wake=null;}}
    @Override public void onTrimMemory(int level){super.onTrimMemory(level);memoryTrim=level;}
    @Override public void onDestroy(){
        destroyed=true;state=STOPPING;++generation;requests.reset(generation);worker.removeCallbacks(tick);worker.post(this::dispose);thread.quitSafely();
        releaseWake();stopForeground(true);super.onDestroy();
    }
}
