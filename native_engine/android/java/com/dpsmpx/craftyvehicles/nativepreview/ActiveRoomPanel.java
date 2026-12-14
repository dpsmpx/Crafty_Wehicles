package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.view.*;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import com.dpsmpx.craftyvehicles.net.LanInvitation;
import java.util.function.*;

// Active room UI, not a network session. Checked native payloads and
// confirmations stay identical; Activity owns game and workspace state.
final class ActiveRoomPanel {
    interface Buttons {Button create(String key,Runnable action,boolean primary);}
    private final Activity host;
    private final Function<String,String> translate;
    private final BooleanSupplier sharedAllowed,gameAllowed;
    private final Runnable clear,joinShared,joinSharedInvite,refreshShared,saveShared,toggleCheckpoint,garage;
    private final IntConsumer hostShared;
    private final Consumer<Boolean> saveLayout,copyLayout,sandbox;
    private final BiConsumer<String,String> command;
    private final Buttons buttons;
    private final BiConsumer<LinearLayout,String> note;
    private AlertDialog activeRoomPanel;
    ActiveRoomPanel(Activity host,Function<String,String> translate,BooleanSupplier sharedAllowed,BooleanSupplier gameAllowed,
        Runnable clear,IntConsumer hostShared,Runnable joinShared,Runnable joinSharedInvite,Runnable refreshShared,Runnable saveShared,
        Runnable toggleCheckpoint,Consumer<Boolean> saveLayout,Consumer<Boolean> copyLayout,Consumer<Boolean> sandbox,Runnable garage,
        BiConsumer<String,String> command,Buttons buttons,BiConsumer<LinearLayout,String> note){
        this.host=host;this.translate=translate;this.sharedAllowed=sharedAllowed;this.gameAllowed=gameAllowed;
        this.clear=clear;this.hostShared=hostShared;this.joinShared=joinShared;this.joinSharedInvite=joinSharedInvite;
        this.refreshShared=refreshShared;this.saveShared=saveShared;this.toggleCheckpoint=toggleCheckpoint;
        this.saveLayout=saveLayout;this.copyLayout=copyLayout;this.sandbox=sandbox;this.garage=garage;
        this.command=command;this.buttons=buttons;this.note=note;
    }
    private String tr(String s){return translate.apply(s);}
    private int dp(float v){return Math.round(v*host.getResources().getDisplayMetrics().density);}
    private Button menuButton(String key,Runnable action,boolean primary){return buttons.create(key,action,primary);}
    private void menuNote(LinearLayout body,String key){note.accept(body,key);}
    void closeActiveRoomPanel(){
        if(activeRoomPanel!=null){AlertDialog old=activeRoomPanel;activeRoomPanel=null;old.dismiss();}
    }
    private void panelAction(LinearLayout body,String label,Runnable action,boolean primary,boolean enabled){
        Button b=menuButton(label,()->{closeActiveRoomPanel();action.run();},primary);b.setEnabled(enabled);
        LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);lp.setMargins(dp(4),dp(3),dp(4),dp(3));body.addView(b,lp);
    }
    private LinearLayout createRoomPanel(String title){
        closeActiveRoomPanel();clear.run();
        LinearLayout body=new LinearLayout(host);body.setOrientation(LinearLayout.VERTICAL);body.setPadding(dp(8),dp(4),dp(8),dp(8));
        ScrollView scroll=new ScrollView(host);scroll.addView(body);
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr(title)).setView(scroll).setNegativeButton(tr("Close"),null).create();
        activeRoomPanel=dialog;dialog.setOnDismissListener(d->{if(activeRoomPanel==dialog)activeRoomPanel=null;});
        dialog.show();return body;
    }
    private void sharedConfirm(String message,String command){
        new AlertDialog.Builder(host).setMessage(tr(message)).setPositiveButton(tr("Continue"),(d,w)->{
            if(sharedAllowed.getAsBoolean())this.command.accept(command,"");
        }).setNegativeButton(tr("Cancel"),null).show();
    }
    void showSharedWorkspace(String raw){
        ActiveRoom.Shared room=ActiveRoom.Shared.parse(raw);if(room==null)return;
        LinearLayout body=createRoomPanel("Shared vehicle editor");
        if(!room.active()){
            menuNote(body,"Private workspace — not connected");
            panelAction(body,"Host shared draft",()->hostShared.accept(0),true,true);
            panelAction(body,"Join shared draft",()->joinShared.run(),false,true);
            panelAction(body,"Join shared editor from invitation",()->joinSharedInvite.run(),false,true);
            menuNote(body,"Room checkpoints");
            panelAction(body,"Host: restore saved room",()->hostShared.accept(1),false,true);
            panelAction(body,"Host: restore automatic checkpoint",()->hostShared.accept(2),false,true);
            return;
        }
        menuNote(body,tr(room.host()?"Host":"Guest")+" · "+tr(room.ready?"Connected":room.reconnecting?"Reconnecting":"Not connected"));
        menuNote(body,tr("Room revision")+": "+room.revision+" | "+tr("Local base")+": "+room.base);
        if(room.host())menuNote(body,tr("Participants")+": "+room.participants);
        if(room.pending)menuNote(body,"Waiting for room acknowledgment");
        if(room.pull)menuNote(body,"Pull required — preserve unpublished work");
        menuNote(body,room.status);
        panelAction(body,"Refresh room status",()->refreshShared.run(),false,true);
        menuNote(body,"Synchronization");
        panelAction(body,"Publish local edits",()->command.accept("shared_publish",""),true,room.publish());
        panelAction(body,"Merge independent edits",()->command.accept("shared_merge",""),false,room.publish());
        panelAction(body,"Pull latest (replace workspace)",()->sharedConfirm("Replace local workspace with the latest room revision? Unpublished changes will be lost.","shared_pull"),false,room.pullLatest());
        panelAction(body,room.automatic?"Disable automatic sync":"Enable automatic sync",()->command.accept("shared_auto",""),false,room.automatic||room.publish());
        if(room.host()){
            menuNote(body,"Host controls");
            panelAction(body,"Share shared editor invitation",()->command.accept("shared_invitation",""),false,room.ready);
            panelAction(body,"Host: undo published revision",()->sharedConfirm("Change the shared room history? All participants receive a new revision. Local workspaces remain unchanged until pulled.","shared_undo"),false,room.ready);
            panelAction(body,"Host: redo published revision",()->sharedConfirm("Change the shared room history? All participants receive a new revision. Local workspaces remain unchanged until pulled.","shared_redo"),false,room.ready);
            panelAction(body,"Host: save room checkpoint",()->new AlertDialog.Builder(host)
                .setMessage(tr("Save the published room draft? This replaces the previous room checkpoint, not your personal blueprints. Unpublished edits are excluded."))
                .setPositiveButton(tr("Save"),(d,w)->saveShared.run()).setNegativeButton(tr("Cancel"),null).show(),false,room.ready);
            panelAction(body,"Host: toggle automatic checkpoint",()->toggleCheckpoint.run(),false,room.ready);
        }
        menuNote(body,"Leave room");
        panelAction(body,"Leave and keep local draft",()->sharedConfirm("Disconnect and keep this local workspace as your draft?","shared_keep"),false,true);
        panelAction(body,"Leave and restore original draft",()->sharedConfirm("Disconnect and discard workspace changes? Your original private draft will be restored.","shared_leave"),false,true);
    }
    void showActiveGameRoom(String raw){
        ActiveRoom.Game room=ActiveRoom.Game.parse(raw);if(room==null)return;
        LinearLayout body=createRoomPanel("Current room");
        menuNote(body,tr(room.host?"Host":"Guest")+" · "+tr(room.status)+" · "+tr(room.mode()));
        if(room.capacity>0)menuNote(body,tr("Players")+": "+room.players.size()+"/"+room.capacity);
        else menuNote(body,"Waiting for room roster");
        if(room.competition>0){
            menuNote(body,tr("Round")+" "+room.round+" · "+tr(room.phaseLabel()));
            if(room.countdown>0)menuNote(body,tr("Start in")+" "+((room.countdown+119)/120)+" s");
            panelAction(body,room.voted()?"LAN cancel ready":"LAN ready / rematch",()->command.accept(room.voted()?"lan_unready":"lan_ready",""),true,room.canVote());
            panelAction(body,"LAN scoreboard",()->command.accept("lan_results",""),false,room.connected);
            panelAction(body,"LAN match history",()->command.accept("lan_history",""),false,room.connected);
        }
        panelAction(body,"Refresh room status",()->command.accept("lan_room_ui",""),false,true);
        if(room.competition==0&&!room.cooperative){
            menuNote(body,"Room layout");
            panelAction(body,"Save room layout as map",()->saveLayout.accept(false),false,room.connected);
            panelAction(body,"Copy room layout JSON",()->copyLayout.accept(false),false,room.connected);
            if(room.host){
                panelAction(body,"Host world objects",()->sandbox.accept(true),false,room.connected);
                panelAction(body,"Disable guest building",()->command.accept("lan_build_deny",""),false,room.connected);
                panelAction(body,"Allow guest building",()->{
                    new AlertDialog.Builder(host).setMessage(tr("Allow all connected and future guests to place temporary world objects? Only the host can remove them."))
                        .setNegativeButton(tr("Cancel"),null).setPositiveButton(tr("Apply"),(d,w)->command.accept("lan_build_allow","")).show();
                },false,room.connected);
                panelAction(body,"Save constructed room layout",()->saveLayout.accept(true),false,room.connected);
                panelAction(body,"Copy constructed room JSON",()->copyLayout.accept(true),false,room.connected);
            }else{
                menuNote(body,room.guestBuild?"Guest building allowed":"Guest building disabled");
                if(room.buildStatus>0)menuNote(body,new String[]{"","Build request pending","Build request accepted","Build request refused"}[room.buildStatus]);
                panelAction(body,"Guest world objects",()->sandbox.accept(false),false,room.connected&&room.guestBuild&&room.buildStatus!=1);
                panelAction(body,"Synchronize constructed room layout",()->command.accept("lan_layout_sync",""),false,room.connected);
                panelAction(body,"Save constructed room layout",()->saveLayout.accept(true),false,room.connected);
                panelAction(body,"Copy constructed room JSON",()->copyLayout.accept(true),false,room.connected);
            }
        }
        menuNote(body,"Players");
        for(ActiveRoom.Player player:room.players){
            String name="#"+player.id+(player.id==room.local?" · "+tr("You"):"")+(player.team>0?" · "+tr("Team")+" "+player.team:"");
            String state=player.detached?"Reconnecting":player.ready?"Ready":"Not ready";
            menuNote(body,name+" | "+tr(state));
            if(room.admin()&&room.competition==0&&!room.cooperative&&player.id!=room.local){
                panelAction(body,tr(player.canBuild?"Disable player building":"Allow player building")+" #"+player.id,()->{
                    if(gameAllowed.getAsBoolean())command.accept(player.canBuild?"lan_build_player_deny":"lan_build_player_allow",Integer.toString(player.id));
                },false,true);
            }
            if(room.canKick(player))panelAction(body,tr("Remove player")+" #"+player.id,()->new AlertDialog.Builder(host)
                .setMessage(tr("Remove player without reconnect reservation?")+" #"+player.id)
                .setPositiveButton(tr("Remove"),(d,w)->{if(gameAllowed.getAsBoolean())command.accept("lan_kick",Integer.toString(player.id));})
                .setNegativeButton(tr("Cancel"),null).show(),false,true);
        }
        if(room.admin()){
            menuNote(body,"Host controls");
            panelAction(body,room.lock==1?"Unlock admission":"Lock admission",()->command.accept(room.lock==1?"lan_unlock":"lan_lock",""),false,true);
            panelAction(body,"Share LAN invitation",()->command.accept("lan_invitation",""),false,room.lock==0);
            panelAction(body,"Local room administration",()->command.accept("lan_admin",""),false,true);
        }
        panelAction(body,"Leave room",()->garage.run(),false,true);
    }
}
