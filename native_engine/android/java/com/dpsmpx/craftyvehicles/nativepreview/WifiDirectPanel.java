package com.dpsmpx.craftyvehicles.nativepreview;

import android.Manifest;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.content.pm.PackageManager;
import android.net.wifi.p2p.WifiP2pConfig;
import android.net.wifi.p2p.WifiP2pDevice;
import android.net.wifi.p2p.WifiP2pManager;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;
import java.util.function.BiConsumer;
import java.util.function.Function;

/** Optional OS-managed local link. Never creates a game room or authenticates a peer. */
final class WifiDirectPanel {
    private final Activity activity;
    private final Function<String,String> tr;
    private final BiConsumer<Boolean,String> join;
    private final Runnable host, browser;
    private final Handler handler=new Handler(Looper.getMainLooper());
    private WifiP2pManager manager;
    private WifiP2pManager.Channel channel;
    private AlertDialog dialog, leaveConfirmation;
    private TextView status, connection;
    private LinearLayout peers;
    private Button create, discover, leave, game, editor, hosting, scan;
    private String ownerIp="", peerSignature="";
    private boolean group, owner, busy, discoveryStarted;
    private int generation, linkRevision;
    private Runnable timeout;
    private final Runnable poll=new Runnable(){
        @Override public void run(){
            if(dialog==null)return;
            refresh();
            if(dialog!=null)handler.postDelayed(this,2000);
        }
    };

    WifiDirectPanel(Activity activity,Function<String,String> tr,BiConsumer<Boolean,String> join,
                    Runnable host,Runnable browser){
        this.activity=activity;this.tr=tr;this.join=join;this.host=host;this.browser=browser;
    }
    private String t(String key){return tr.apply(key);}
    private boolean active(int token){return dialog!=null&&generation==token;}
    private String permission(){
        return Build.VERSION.SDK_INT>=33?Manifest.permission.NEARBY_WIFI_DEVICES:Manifest.permission.ACCESS_FINE_LOCATION;
    }
    private boolean permitted(){return activity.checkSelfPermission(permission())==PackageManager.PERMISSION_GRANTED;}
    private void message(String key){
        new AlertDialog.Builder(activity).setTitle(t("Wi-Fi Direct")).setMessage(t(key))
            .setPositiveButton(t("OK"),null).show();
    }
    void show(){
        close();
        if(!activity.getPackageManager().hasSystemFeature(PackageManager.FEATURE_WIFI_DIRECT)){
            message("Wi-Fi Direct is unavailable on this device.");return;
        }
        if(!permitted()){
            new AlertDialog.Builder(activity).setTitle(t("Wi-Fi Direct"))
                .setMessage(t("Allow nearby Wi-Fi access for direct links. Manual IP and offline play do not need it."))
                .setPositiveButton(t("Allow"),(d,w)->activity.requestPermissions(new String[]{permission()},7219))
                .setNegativeButton(t("Cancel"),null).show();
            return;
        }
        manager=(WifiP2pManager)activity.getApplicationContext().getSystemService(Context.WIFI_P2P_SERVICE);
        if(manager==null){message("Wi-Fi Direct is unavailable on this device.");return;}
        if(channel==null){
            try{channel=manager.initialize(activity.getApplicationContext(),Looper.getMainLooper(),()->{
                boolean visible=dialog!=null;channel=null;close();if(visible&&!activity.isFinishing()&&!activity.isDestroyed())message("Wi-Fi Direct disconnected. Reopen to retry.");
            });}catch(RuntimeException e){message("Wi-Fi Direct unavailable. Check Wi-Fi and permissions.");return;}
        }
        if(channel==null){message("Wi-Fi Direct unavailable. Check Wi-Fi and permissions.");return;}
        LinearLayout body=new LinearLayout(activity);body.setOrientation(LinearLayout.VERTICAL);
        int pad=Math.round(12*activity.getResources().getDisplayMetrics().density);body.setPadding(pad,pad,pad,pad);
        label(body,"Create a direct group or select a nearby device. Confirm the connection in Android if asked.");
        label(body,"Only a local link: use the normal room host, invitation or reviewed connection afterwards.");
        status=label(body,"Wi-Fi Direct ready");connection=label(body,"No confirmed direct group");
        create=button(body,"Create Wi-Fi Direct group",()->perform("Creating group…",a->manager.createGroup(channel,a)));
        discover=button(body,"Find nearby devices",()->perform("Finding nearby devices…",a->{
            discoveryStarted=true;manager.discoverPeers(channel,a);
        }));
        peers=new LinearLayout(activity);peers.setOrientation(LinearLayout.VERTICAL);body.addView(peers);
        hosting=button(body,"Create room",()->{close();host.run();});
        game=button(body,"Direct game IP",()->openJoin(false));
        editor=button(body,"Direct shared editor IP",()->openJoin(true));
        scan=button(body,"Find LAN rooms",()->{close();browser.run();});
        leave=button(body,"Leave Wi-Fi Direct group",()->{
            leaveConfirmation=new AlertDialog.Builder(activity)
                .setMessage(t("Leave the direct group? Active connections may be interrupted."))
                .setPositiveButton(t("Leave"),(d,w)->{if(group)perform("Leaving group…",a->manager.removeGroup(channel,a));})
                .setNegativeButton(t("Cancel"),null).show();
        });
        ScrollView scroll=new ScrollView(activity);scroll.addView(body);
        AlertDialog current=new AlertDialog.Builder(activity).setTitle(t("Wi-Fi Direct")).setView(scroll)
            .setNegativeButton(t("Close"),null).create();
        dialog=current;
        current.setOnDismissListener(d->{if(dialog==current)close();});
        updateButtons();current.show();handler.post(poll);
    }
    private TextView label(LinearLayout body,String key){
        TextView v=new TextView(activity);v.setText(t(key));body.addView(v);return v;
    }
    private Button button(LinearLayout body,String key,Runnable action){
        Button b=new Button(activity);b.setText(t(key));b.setOnClickListener(v->action.run());body.addView(b);return b;
    }
    private void updateButtons(){
        create.setEnabled(!busy&&!group);
        discover.setEnabled(!busy&&!group);
        leave.setEnabled(!busy&&group);
        hosting.setEnabled(!busy&&group&&owner);
        boolean canJoin=!busy&&WifiDirectLink.canJoin(group,owner,ownerIp);
        game.setEnabled(canJoin);editor.setEnabled(canJoin);scan.setEnabled(!busy&&group);
        for(int i=0;i<peers.getChildCount();i++)peers.getChildAt(i).setEnabled(!busy&&!group);
    }
    private void openJoin(boolean shared){
        if(busy||!WifiDirectLink.canJoin(group,owner,ownerIp))return;
        String ip=ownerIp;close();join.accept(shared,ip);
    }
    private interface Operation {void run(WifiP2pManager.ActionListener listener);}
    private void perform(String label,Operation op){
        if(dialog==null||busy||channel==null)return;
        final int token=generation, revision=++linkRevision;busy=true;status.setText(t(label));updateButtons();
        timeout=()->finish("Wi-Fi Direct request timed out. Retry.",token,revision);
        handler.postDelayed(timeout,15000);
        try{op.run(new WifiP2pManager.ActionListener(){
            public void onSuccess(){finish("Request accepted by Android",token,revision);}
            public void onFailure(int reason){finish(reason==WifiP2pManager.BUSY?"Wi-Fi Direct busy. Retry.":"Wi-Fi Direct request failed",token,revision);}
        });}catch(RuntimeException e){finish("Wi-Fi Direct unavailable. Check Wi-Fi and permissions.",token,revision);}
    }
    private void finish(String key,int token,int revision){
        if(!active(token)||!busy||revision!=linkRevision)return;
        if(timeout!=null){handler.removeCallbacks(timeout);timeout=null;}
        ++linkRevision;busy=false;status.setText(t(key));updateButtons();refresh();
    }
    private void refresh(){
        if(dialog==null||channel==null)return;
        if(!permitted()){close();return;}
        final int token=generation, revision=linkRevision;
        try{
            manager.requestConnectionInfo(channel,info->{
                if(!active(token)||revision!=linkRevision)return;
                group=info!=null&&info.groupFormed;owner=group&&info.isGroupOwner;ownerIp="";
                if(group&&info.groupOwnerAddress!=null){
                    String ip=info.groupOwnerAddress.getHostAddress();
                    ownerIp=WifiDirectLink.ownerAddress(ip);
                }
                connection.setText(group?t(owner?"Direct group owner":"Direct group client")+
                    (ownerIp.isEmpty()?"":" · "+ownerIp):t("No confirmed direct group"));
                updateButtons();
            });
            manager.requestPeers(channel,list->{
                if(!active(token)||revision!=linkRevision)return;
                List<WifiP2pDevice> devices=new ArrayList<>();
                if(list!=null)for(WifiP2pDevice d:list.getDeviceList()){
                    if(d!=null&&d.deviceAddress!=null&&WifiDirectLink.validPeer(d.deviceAddress))devices.add(d);
                }
                devices.sort(Comparator.comparing(d->d.deviceAddress));
                if(devices.size()>24)devices=new ArrayList<>(devices.subList(0,24));
                StringBuilder signature=new StringBuilder();
                for(WifiP2pDevice d:devices)signature.append(d.deviceAddress).append('|').append(d.deviceName).append('|').append(d.status).append('\n');
                if(signature.toString().equals(peerSignature))return;
                peerSignature=signature.toString();peers.removeAllViews();
                for(WifiP2pDevice d:devices){
                    String address=d.deviceAddress;
                    String name=WifiDirectLink.peerName(d.deviceName);
                    button(peers,(name.isEmpty()?t("Nearby device"):name)+" · "+address,()->{
                        if(group)return;
                        WifiP2pConfig config=new WifiP2pConfig();config.deviceAddress=address;
                        perform("Connecting device…",a->manager.connect(channel,config,a));
                    });
                }
                updateButtons();
            });
        }catch(RuntimeException e){status.setText(t("Wi-Fi Direct unavailable. Check Wi-Fi and permissions."));}
    }
    void close(){
        handler.removeCallbacksAndMessages(null);timeout=null;++generation;++linkRevision;
        if(leaveConfirmation!=null){leaveConfirmation.dismiss();leaveConfirmation=null;}
        AlertDialog old=dialog;dialog=null;
        if(old!=null)old.dismiss();
        if(discoveryStarted&&manager!=null&&channel!=null){
            try{manager.stopPeerDiscovery(channel,null);}catch(RuntimeException ignored){}
        }
        discoveryStarted=false;group=false;owner=false;busy=false;ownerIp="";peerSignature="";
        // Do not remove the OS group: the game may now be using it.
    }
    void destroy(){
        close();
        if(channel!=null&&Build.VERSION.SDK_INT>=27){try{channel.close();}catch(RuntimeException ignored){}}
        channel=null;manager=null;
    }
}
