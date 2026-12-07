package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.net.wifi.p2p.WifiP2pConfig;
import android.net.wifi.p2p.WifiP2pDevice;
import android.net.wifi.p2p.WifiP2pManager;
import android.os.Handler;
import android.os.Looper;
import android.view.View;
import android.widget.*;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashSet;
import java.util.Set;
import java.util.function.Function;

// Experimental P2P network setup only. Game traffic still goes through
// existing reviewed TCP/TLS room admission. No peer IDs or group data saved.
final class WifiDirectPanel {
    interface Join {void open(String ip,boolean shared);}
    private final Activity owner;
    private final Function<String,String> tr;
    private final Join join;
    private final Runnable host;
    private final Handler main=new Handler(Looper.getMainLooper());
    private WifiP2pManager manager;
    private WifiP2pManager.Channel channel;
    private AlertDialog dialog;
    private TextView status,group;
    private LinearLayout peers;
    private Button gameJoin,editorJoin,hostRoom,search,create,disconnect,cancel;
    private boolean closed,discovering,busy,formed,groupOwner;
    private int operation,refreshSerial;
    private String address;
    private final Runnable refresh=new Runnable(){
        @Override public void run(){
            if(!live())return;
            refreshState();main.postDelayed(this,2000);
        }
    };
    WifiDirectPanel(Activity owner,Function<String,String> tr,Join join,Runnable host){
        this.owner=owner;this.tr=tr;this.join=join;this.host=host;
    }
    private String t(String key){return tr.apply(key);}
    private boolean live(){return !closed&&dialog!=null&&dialog.isShowing()&&!owner.isFinishing()&&!owner.isDestroyed()&&channel!=null;}
    private Button button(LinearLayout layout,String key,Runnable action){
        Button b=new Button(owner);b.setText(t(key));b.setOnClickListener(v->{if(live())action.run();});layout.addView(b);return b;
    }
    private void note(LinearLayout layout,String key){TextView v=new TextView(owner);v.setText(t(key));layout.addView(v);}
    void show(){
        if(closed)return;
        try{
            manager=(WifiP2pManager)owner.getApplicationContext().getSystemService(Context.WIFI_P2P_SERVICE);
            if(manager!=null)channel=manager.initialize(owner,Looper.getMainLooper(),()->{
                if(closed)return;
                Toast.makeText(owner,t("Wi-Fi Direct service disconnected."),Toast.LENGTH_LONG).show();close();
            });
        }catch(RuntimeException e){channel=null;}
        if(channel==null){Toast.makeText(owner,t("Wi-Fi Direct is unavailable on this device."),Toast.LENGTH_LONG).show();close();return;}
        LinearLayout body=new LinearLayout(owner);body.setOrientation(LinearLayout.VERTICAL);
        note(body,"Set up a Wi-Fi Direct group first. The group owner can then host a game or shared editor.");
        note(body,"Only connect to devices you trust. Wi-Fi Direct does not authenticate a game room.");
        status=new TextView(owner);body.addView(status);
        group=new TextView(owner);body.addView(group);
        search=button(body,"Find nearby devices",()->operate("Wi-Fi Direct discovery requested.",listener->manager.discoverPeers(channel,listener),true));
        create=button(body,"Create Wi-Fi Direct group",()->confirm("Creating or changing a Wi-Fi Direct group may interrupt another connection.",()->operate("Wi-Fi Direct group requested.",listener->manager.createGroup(channel,listener),false)));
        cancel=button(body,"Cancel Wi-Fi Direct connection",()->operate("Wi-Fi Direct connection cancellation requested.",listener->manager.cancelConnect(channel,listener),false));
        disconnect=button(body,"Disconnect Wi-Fi Direct group",()->confirm("Disconnecting the group may interrupt current network games.",()->operate("Wi-Fi Direct group removal requested.",listener->manager.removeGroup(channel,listener),false)));
        hostRoom=button(body,"Create room",()->host.run());
        gameJoin=button(body,"Direct game IP",()->{if(formed&&!groupOwner&&address!=null)join.open(address,false);});
        editorJoin=button(body,"Direct shared editor IP",()->{if(formed&&!groupOwner&&address!=null)join.open(address,true);});
        note(body,"Nearby devices (unverified)");
        peers=new LinearLayout(owner);peers.setOrientation(LinearLayout.VERTICAL);body.addView(peers);
        ScrollView scroll=new ScrollView(owner);scroll.addView(body);
        dialog=new AlertDialog.Builder(owner).setTitle(t("Wi-Fi Direct (experimental)")).setView(scroll).setNegativeButton(t("Close"),null).create();
        dialog.setOnDismissListener(d->close());
        updateButtons();dialog.show();refresh.run();
    }
    private void updateButtons(){
        search.setEnabled(!busy&&!formed);
        create.setEnabled(!busy&&!formed);
        cancel.setEnabled(true);
        disconnect.setEnabled(!busy&&formed);
        hostRoom.setEnabled(!busy&&formed&&groupOwner);
        gameJoin.setEnabled(!busy&&formed&&!groupOwner&&address!=null);
        editorJoin.setEnabled(gameJoin.isEnabled());
        for(int i=0;i<peers.getChildCount();i++)peers.getChildAt(i).setEnabled(!busy&&!formed);
    }
    private interface Request {void call(WifiP2pManager.ActionListener listener);}
    private void operate(String message,Request request,boolean scan){
        if(!live()||(busy&&scan))return;
        final int serial=++operation;busy=true;updateButtons();
        status.setText(t("Waiting for Android Wi-Fi Direct…"));
        try{
            request.call(new WifiP2pManager.ActionListener(){
                @Override public void onSuccess(){
                    if(!live()||serial!=operation)return;
                    busy=false;if(scan)discovering=true;
                    status.setText(t(message));updateButtons();refreshState();
                }
                @Override public void onFailure(int reason){
                    if(!live()||serial!=operation)return;
                    busy=false;status.setText(t("Wi-Fi Direct request failed. Check Wi-Fi, permissions and Location setting.")+" ("+reason+")");
                    updateButtons();
                }
            });
        }catch(RuntimeException e){
            busy=false;status.setText(t("Wi-Fi Direct request failed. Check Wi-Fi, permissions and Location setting."));updateButtons();
        }
        main.postDelayed(()->{
            if(live()&&serial==operation&&busy){++operation;busy=false;status.setText(t("Wi-Fi Direct request timed out."));updateButtons();}
        },10000);
    }
    private void confirm(String message,Runnable action){
        new AlertDialog.Builder(owner).setMessage(t(message)).setPositiveButton(t("Continue"),(d,w)->{if(live())action.run();})
            .setNegativeButton(t("Cancel"),null).show();
    }
    private void refreshState(){
        if(!live())return;
        final int serial=++refreshSerial;
        try{
            manager.requestConnectionInfo(channel,info->{
                if(!live()||serial!=refreshSerial)return;
                formed=info!=null&&info.groupFormed;groupOwner=formed&&info.isGroupOwner;
                address=formed&&info.groupOwnerAddress!=null?RoomDirectory.p2pOwnerAddress(info.groupOwnerAddress.getHostAddress()):null;
                group.setText(!formed?t("No Wi-Fi Direct group"):t(groupOwner?"Group owner":"Group client")+
                    (address==null?"":" · "+address));
                updateButtons();
            });
            manager.requestPeers(channel,list->{
                if(!live()||serial!=refreshSerial)return;
                ArrayList<WifiP2pDevice> devices=new ArrayList<>(list.getDeviceList());
                Collections.sort(devices,(a,b)->RoomDirectory.p2pPeerLabel(a.deviceName).compareToIgnoreCase(RoomDirectory.p2pPeerLabel(b.deviceName)));
                peers.removeAllViews();Set<String> seen=new HashSet<>();
                for(WifiP2pDevice peer:devices){
                    if(seen.size()>=24)break;
                    final String id=peer.deviceAddress;
                    if(!RoomDirectory.p2pPeerAddress(id)||!seen.add(id.toLowerCase(java.util.Locale.ROOT)))continue;
                    String name=RoomDirectory.p2pPeerLabel(peer.deviceName);
                    Button b=new Button(owner);b.setText((name.isEmpty()?t("Nearby device"):name)+" · "+id.substring(id.length()-5));
                    b.setOnClickListener(v->{
                        if(!live()||formed||busy)return;
                        confirm("Connect to the selected nearby device?",()->{
                            if(formed||busy)return;
                            WifiP2pConfig config=new WifiP2pConfig();config.deviceAddress=id;
                            operate("Wi-Fi Direct connection requested.",listener->manager.connect(channel,config,listener),false);
                        });
                    });
                    peers.addView(b);
                }
                updateButtons();
            });
        }catch(RuntimeException e){
            formed=false;groupOwner=false;address=null;peers.removeAllViews();
            status.setText(t("Wi-Fi Direct request failed. Check Wi-Fi, permissions and Location setting."));updateButtons();
        }
    }
    void close(){
        if(closed)return;
        closed=true;++operation;++refreshSerial;main.removeCallbacksAndMessages(null);
        // Keep a formed group for gameplay. Stop only discovery initiated here.
        if(manager!=null&&channel!=null){
            try{if(discovering)manager.stopPeerDiscovery(channel,null);}catch(RuntimeException ignored){}
            if(android.os.Build.VERSION.SDK_INT>=27)try{channel.close();}catch(RuntimeException ignored){}
        }
        channel=null;
        if(dialog!=null){AlertDialog old=dialog;dialog=null;old.dismiss();}
    }
}
