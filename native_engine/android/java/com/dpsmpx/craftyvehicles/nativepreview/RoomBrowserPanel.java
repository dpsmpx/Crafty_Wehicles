package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.view.*;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import com.dpsmpx.craftyvehicles.net.LanInvitation;
import java.util.function.*;

// Dialog-scoped room discovery and history presentation. Native discovery
// is supplied by Activity; a process-wide Scan still serializes workers.
final class RoomBrowserPanel {
    interface Buttons {Button create(String key,Runnable action,boolean primary);}
    interface Actions {void add(LinearLayout body,String key,Runnable action,boolean primary);}
    interface Rows {void add(LinearLayout body,String a,Runnable first,String b,Runnable second);}
    interface Direct {void open(boolean shared,String address,int port,boolean required);}
    private static final RoomDirectory.Scan roomScan=new RoomDirectory.Scan();
    private final Activity host;
    private final Function<String,String> translate;
    private final Supplier<FrameLayout> hud;
    private final BooleanSupplier openAllowed,scanAllowed,resultAllowed;
    private final Runnable clear,join,bluetooth,wifi;
    private final Direct direct;
    private final Supplier<RoomDirectory> read;
    private final Consumer<RoomDirectory> save;
    private final RoomDirectory.Scan.Scanner discover;
    private final Buttons buttons;
    private final Actions actions;
    private final Rows rows;
    private final BiConsumer<LinearLayout,String> note;
    private boolean discovering;
    private RoomDirectory.Filter roomFilter=RoomDirectory.Filter.ALL;
    private int discoveryGeneration;
    private AlertDialog roomBrowser;
    private java.util.List<RoomDirectory.Found> discoveredRooms=java.util.Collections.emptyList();
    private boolean roomScanDone;
    private String roomScanStatus="";
    RoomBrowserPanel(Activity host,Function<String,String> translate,Supplier<FrameLayout> hud,
        BooleanSupplier openAllowed,BooleanSupplier scanAllowed,BooleanSupplier resultAllowed,
        Runnable clear,Runnable join,Runnable bluetooth,Runnable wifi,Direct direct,
        Supplier<RoomDirectory> read,Consumer<RoomDirectory> save,RoomDirectory.Scan.Scanner discover,
        Buttons buttons,Actions actions,Rows rows,BiConsumer<LinearLayout,String> note){
        this.host=host;this.translate=translate;this.hud=hud;
        this.openAllowed=openAllowed;this.scanAllowed=scanAllowed;this.resultAllowed=resultAllowed;
        this.clear=clear;this.join=join;this.bluetooth=bluetooth;this.wifi=wifi;this.direct=direct;
        this.read=read;this.save=save;this.discover=discover;
        this.buttons=buttons;this.actions=actions;this.rows=rows;this.note=note;
    }
    private String tr(String s){return translate.apply(s);}
    private int dp(float v){return Math.round(v*host.getResources().getDisplayMetrics().density);}
    private Button menuButton(String key,Runnable action,boolean primary){return buttons.create(key,action,primary);}
    private void menuAction(LinearLayout body,String key,Runnable action,boolean primary){actions.add(body,key,action,primary);}
    private void menuRow(LinearLayout body,String a,Runnable first,String b,Runnable second){rows.add(body,a,first,b,second);}
    private void menuNote(LinearLayout body,String key){note.accept(body,key);}
    private void cancelRoomScan(){roomScan.cancel();++discoveryGeneration;discovering=false;}
    void closeRoomBrowser(){
        cancelRoomScan();
        if(roomBrowser!=null){AlertDialog old=roomBrowser;roomBrowser=null;old.dismiss();}
        discoveredRooms=java.util.Collections.emptyList();roomScanDone=false;roomScanStatus="";
    }
    void showRoomBrowser(boolean scan){
        if(!openAllowed.getAsBoolean())return;
        closeRoomBrowser();clear.run();roomFilter=RoomDirectory.Filter.ALL;
        LinearLayout shell=new LinearLayout(host);shell.setOrientation(LinearLayout.VERTICAL);shell.setPadding(dp(8),dp(6),dp(8),dp(6));
        shell.setBackgroundColor(CvPalette.BACKGROUND);
        ScrollView scroll=new ScrollView(host);LinearLayout body=new LinearLayout(host);body.setOrientation(LinearLayout.VERTICAL);
        scroll.addView(body);shell.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("Join room")).setView(shell).setNegativeButton(tr("Close"),null).create();
        roomBrowser=dialog;
        dialog.setOnDismissListener(d->{if(roomBrowser==dialog){roomBrowser=null;cancelRoomScan();discoveredRooms=java.util.Collections.emptyList();}});
        renderRoomBrowser(body,dialog);dialog.show();
        if(dialog.getWindow()!=null){
            int available=hud.get().getHeight()-hud.get().getPaddingTop()-hud.get().getPaddingBottom();
            dialog.getWindow().setLayout(-1,Math.max(dp(180),available));
        }
        if(scan)scanRoomBrowser(body,dialog);
    }
    private void renderRoomBrowser(LinearLayout body,AlertDialog owner){
        if(roomBrowser!=owner)return;
        body.removeAllViews();
        menuNote(body,"Trusted local network only. Do not expose the port to the Internet.");
        menuAction(body,"Join from invitation",()->{closeRoomBrowser();join.run();},true);
        menuAction(body,"Receive Bluetooth invitation",()->bluetooth.run(),false);
        menuAction(body,"Wi-Fi Direct (experimental)",()->wifi.run(),false);
        menuRow(body,"Direct game IP",()->{closeRoomBrowser();direct.open(false,"",27851,false);},
            "Direct shared editor IP",()->{closeRoomBrowser();direct.open(true,"",27853,false);});
        if(discovering){
            menuNote(body,"Searching local IPv4 network…");
            menuAction(body,"Cancel search",()->{cancelRoomScan();roomScanDone=false;renderRoomBrowser(body,owner);},false);
        }else menuAction(body,"Find LAN rooms",()->scanRoomBrowser(body,owner),false);
        menuRow(body,"All rooms",()->{roomFilter=RoomDirectory.Filter.ALL;renderRoomBrowser(body,owner);},
            "Game rooms",()->{roomFilter=RoomDirectory.Filter.GAME;renderRoomBrowser(body,owner);});
        menuAction(body,"Shared editor rooms",()->{roomFilter=RoomDirectory.Filter.EDITOR;renderRoomBrowser(body,owner);},false);
        if(roomScanDone){
            menuNote(body,"Discovered LAN rooms (unverified)");
            if(discoveredRooms.isEmpty())menuNote(body,roomScanStatus.isEmpty()?"No rooms found. Check local network or use direct IP.":roomScanStatus);
            java.util.List<RoomDirectory.Found> visible=RoomDirectory.filtered(discoveredRooms,roomFilter);
            if(!discoveredRooms.isEmpty()&&visible.isEmpty())menuNote(body,"No rooms match the filter");
            for(RoomDirectory.Found room:visible){
                RoomDirectory.Endpoint e=room.endpoint;
                menuNote(body,e.display()+" · "+tr(room.mode)+" · "+room.players+"/"+room.capacity+
                    (room.players==room.capacity?" · "+tr("Room reports full"):""));
                menuAction(body,tr("Join")+" · "+tr(e.protectedRoom?"Private room (invitation key)":"Open room (not authenticated)"),()->{
                    closeRoomBrowser();direct.open(e.shared,e.ip,e.port,e.protectedRoom);
                },false);
            }
        }
        RoomDirectory.HistoryGroups history=new RoomDirectory.HistoryGroups(read.get().entries);
        menuNote(body,"Saved endpoints — last successful connection, not current availability");
        if(history.isEmpty())menuNote(body,"No successful connections recorded");
        for(boolean favorite:new boolean[]{true,false}){
            java.util.List<RoomDirectory.Recent> group=history.group(favorite);
            if(!group.isEmpty())menuNote(body,favorite?"Favorites":"Recent connections");
            for(RoomDirectory.Recent item:group){
                RoomDirectory.Endpoint e=item.endpoint;
                menuNote(body,e.display()+" · "+tr(e.shared?"Shared vehicle editor":"LAN driving session"));
                menuNote(body,tr(e.protectedRoom?"Last connection was private":"Last connection was open"));
                LinearLayout row=new LinearLayout(host);
                Button join=menuButton("Join",()->{closeRoomBrowser();direct.open(e.shared,e.ip,e.port,false);},false);
                row.addView(join,new LinearLayout.LayoutParams(0,-2,1));
                Button star=menuButton(item.favorite?"Remove from favorites":"Add to favorites",()->{
                    RoomDirectory latest=read.get();latest.toggle(e.id());save.accept(latest);renderRoomBrowser(body,owner);
                },false);row.addView(star,new LinearLayout.LayoutParams(0,-2,2));
                Button remove=menuButton("Remove",()->{
                    RoomDirectory latest=read.get();latest.remove(e.id());save.accept(latest);renderRoomBrowser(body,owner);
                },false);row.addView(remove,new LinearLayout.LayoutParams(0,-2,1));body.addView(row);
            }
        }
        if(!history.isEmpty())menuAction(body,"Clear non-favorite history",()->new AlertDialog.Builder(host)
            .setMessage(tr("Clear recent connections while keeping favorites?")).setPositiveButton(tr("Clear"),(d,w)->{
                RoomDirectory latest=read.get();latest.clearRecent();save.accept(latest);renderRoomBrowser(body,owner);
            }).setNegativeButton(tr("Cancel"),null).show(),false);
    }
    private void scanRoomBrowser(LinearLayout body,AlertDialog owner){
        if(roomBrowser!=owner||discovering||!scanAllowed.getAsBoolean())return;
        discovering=true;roomScanDone=false;roomScanStatus="";discoveredRooms=java.util.Collections.emptyList();
        final int generation=++discoveryGeneration;renderRoomBrowser(body,owner);
        roomScan.start(discover,result->{
            java.util.List<RoomDirectory.Found> rows=RoomDirectory.discovery(result);
            host.runOnUiThread(()->{
                if(generation!=discoveryGeneration||roomBrowser!=owner||!resultAllowed.getAsBoolean())return;
                discovering=false;roomScanDone=true;discoveredRooms=rows;
                if(result!=null&&result.startsWith("ERROR:"))roomScanStatus="LAN discovery unavailable";
                renderRoomBrowser(body,owner);
            });
        });
    }
}
