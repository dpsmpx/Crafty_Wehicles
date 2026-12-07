package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothManager;
import android.bluetooth.BluetoothServerSocket;
import android.bluetooth.BluetoothSocket;
import android.os.Handler;
import android.os.Looper;
import android.view.WindowManager;
import android.widget.Toast;
import com.dpsmpx.craftyvehicles.net.LanInvitation;
import java.io.IOException;
import java.util.ArrayList;
import java.util.Collections;
import java.util.UUID;
import java.util.function.Consumer;
import java.util.function.Function;

// Experimental, paired-peer invitation transfer only. No device discovery,
// insecure RFCOMM, background service, stored credentials or game transport.
final class BluetoothInvitationPanel {
    private static final UUID SERVICE=UUID.fromString("6a7b3b04-c4c5-4710-a0da-2ac5d13f7e11");
    private static final int ACK=0x06;
    private static final int TIMEOUT=30000;
    private final Activity owner;
    private final Function<String,String> tr;
    private final Consumer<LanInvitation> received;
    private final Handler main=new Handler(Looper.getMainLooper());
    private final Object lock=new Object();
    private BluetoothSocket socket;
    private BluetoothServerSocket listener;
    private AlertDialog dialog;
    private volatile boolean closed;
    BluetoothInvitationPanel(Activity owner,Function<String,String> tr,Consumer<LanInvitation> received){
        this.owner=owner;this.tr=tr;this.received=received;
    }
    private String t(String key){return tr.apply(key);}
    private boolean live(){return !closed&&!owner.isFinishing()&&!owner.isDestroyed();}
    private void toast(String key){if(live())Toast.makeText(owner,t(key),Toast.LENGTH_LONG).show();}
    private void secure(AlertDialog d){
        dialog=d;
        if(d.getWindow()!=null)d.getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        d.show();
    }
    void show(LanInvitation outgoing){
        if(!live())return;
        final BluetoothAdapter adapter;
        final ArrayList<BluetoothDevice> devices=new ArrayList<>();
        final ArrayList<String> labels=new ArrayList<>();
        try{
            BluetoothManager manager=owner.getSystemService(BluetoothManager.class);
            adapter=manager==null?null:manager.getAdapter();
            if(adapter==null||!adapter.isEnabled()){toast("Enable Bluetooth in Android settings first.");close();return;}
            devices.addAll(adapter.getBondedDevices());
            Collections.sort(devices,(a,b)->a.getAddress().compareTo(b.getAddress()));
            if(devices.size()>64)devices.subList(64,devices.size()).clear();
            for(BluetoothDevice d:devices){
                String name=RoomDirectory.p2pPeerLabel(d.getName());
                String address=d.getAddress();
                labels.add((name.isEmpty()?t("Nearby device"):name)+" · "+address);
            }
        }catch(RuntimeException e){toast("Bluetooth invitation unavailable.");close();return;}
        if(devices.isEmpty()){toast("Pair the intended device in Android Bluetooth settings first.");close();return;}
        AlertDialog pick=new AlertDialog.Builder(owner)
            .setTitle(t(outgoing==null?"Receive Bluetooth invitation":"Send Bluetooth invitation"))
            .setItems(labels.toArray(new String[0]),(d,i)->{
                if(!live())return;
                BluetoothDevice peer=devices.get(i);
                AlertDialog confirm=new AlertDialog.Builder(owner)
                    .setTitle(t(outgoing==null?"Receive Bluetooth invitation":"Send Bluetooth invitation"))
                    .setMessage(labels.get(i)+"\n"+t(outgoing==null?
                        "Wait for one invitation from this paired device. No game connection is automatic.":
                        "Send the room invitation to this paired device only. It may include the private room key."))
                    .setPositiveButton(t("Continue"),(x,w)->{if(live())transfer(adapter,peer,outgoing);})
                    .setNegativeButton(t("Cancel"),(x,w)->close()).create();
                confirm.setOnCancelListener(x->close());secure(confirm);
            }).setNegativeButton(t("Cancel"),(d,w)->close()).create();
        pick.setOnCancelListener(d->close());secure(pick);
    }
    private void transfer(BluetoothAdapter adapter,BluetoothDevice peer,LanInvitation outgoing){
        AlertDialog waiting=new AlertDialog.Builder(owner)
            .setTitle(t(outgoing==null?"Receive Bluetooth invitation":"Send Bluetooth invitation"))
            .setMessage(t("Waiting for paired Bluetooth device (30 seconds)…"))
            .setNegativeButton(t("Cancel"),(d,w)->close()).create();
        waiting.setOnCancelListener(d->close());secure(waiting);
        main.postDelayed(()->{if(live()){toast("Bluetooth invitation timed out.");close();}},TIMEOUT);
        new Thread(()->{
            LanInvitation result=null;
            boolean success=false;
            try{
                if(peer.getBondState()!=BluetoothDevice.BOND_BONDED)throw new IOException("Not bonded");
                BluetoothSocket link;
                if(outgoing==null){
                    BluetoothServerSocket server=adapter.listenUsingRfcommWithServiceRecord("Crafty Vehicles invitation",SERVICE);
                    synchronized(lock){
                        if(closed){server.close();return;}
                        listener=server;
                    }
                    link=server.accept(TIMEOUT);
                }else link=peer.createRfcommSocketToServiceRecord(SERVICE);
                synchronized(lock){
                    if(closed){link.close();return;}
                    socket=link;
                }
                if(outgoing!=null)link.connect();
                BluetoothDevice remote=link.getRemoteDevice();
                if(!peer.getAddress().equalsIgnoreCase(remote.getAddress())||remote.getBondState()!=BluetoothDevice.BOND_BONDED)
                    throw new IOException("Unexpected peer");
                if(outgoing==null){
                    result=LanInvitation.readBluetooth(link.getInputStream());
                    link.getOutputStream().write(ACK);link.getOutputStream().flush();
                }else{
                    outgoing.writeBluetooth(link.getOutputStream());
                    if(link.getInputStream().read()!=ACK)throw new IOException("No acknowledgment");
                }
                success=true;
            }catch(IOException|RuntimeException ignored){
                // Deliberately omit exception, peer identity and token from logs.
            }finally{closeSockets();}
            final LanInvitation invitation=result;
            final boolean ok=success;
            main.post(()->{
                if(!live())return;
                if(ok)toast(outgoing==null?"Bluetooth invitation received":"Bluetooth invitation delivered");
                else toast("Bluetooth invitation failed. Check pairing and retry.");
                close();
                if(ok&&invitation!=null)received.accept(invitation);
            });
        },"CV-Bluetooth-invitation").start();
    }
    private void closeSockets(){
        synchronized(lock){
            if(socket!=null){try{socket.close();}catch(IOException ignored){}socket=null;}
            if(listener!=null){try{listener.close();}catch(IOException ignored){}listener=null;}
        }
    }
    void close(){
        if(closed)return;
        closed=true;main.removeCallbacksAndMessages(null);closeSockets();
        if(dialog!=null){AlertDialog old=dialog;dialog=null;old.dismiss();}
    }
}
