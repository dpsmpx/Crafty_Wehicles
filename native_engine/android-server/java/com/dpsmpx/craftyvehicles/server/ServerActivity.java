package com.dpsmpx.craftyvehicles.server;

import com.dpsmpx.craftyvehicles.net.LanInvitation;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import com.dpsmpx.craftyvehicles.ui.CvUiStyle;
import android.Manifest;
import android.app.*;
import android.content.*;
import android.content.pm.PackageManager;
import android.os.*;
import android.net.Uri;
import java.io.InputStream;
import java.io.OutputStream;
import java.io.IOException;
import android.text.InputType;
import android.view.View;
import android.widget.*;

public final class ServerActivity extends Activity {
    private final Handler main=new Handler(Looper.getMainLooper());
    private ServerService service;
    private boolean bound;
    private TextView status;
    private EditText port,capacity,grace,code;
    private Spinner mode;
    private CheckBox lan,discover,custom;
    private Button importMap,clearMap;
    private TextView mapStatus;
    private boolean observedImport;
    private static final String[] MODES={"Sandbox","Cargo co-op","Duel","Teams 2x2","Service duel","Sprint race","Capture 2x2","Slalom race","Highland duel","Highland teams 2x2","Highland capture 2x2"};
    private final java.util.Map<TextView,String> labels=new java.util.LinkedHashMap<>();
    private String mapMessage="No imported map",mapError=null;
    private void label(TextView view,String key){labels.put(view,key);view.setText(ServerLanguage.text(key));}
    private void mapMessage(String key){mapMessage=key;mapError=null;refreshMapMessage();}
    private void refreshMapMessage(){
        mapStatus.setText(mapError==null?ServerLanguage.text(mapMessage):ServerLanguage.text("Import rejected: ")+ServerLanguage.text(mapError)+ServerLanguage.text(" (previous map retained)"));
    }
    private void modeLabels(int selected){
        mode.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,ServerLanguage.labels(MODES)));
        mode.setSelection(Math.max(0,Math.min(MODES.length-1,selected)));
    }
    private void copySensitive(String value){
        ClipData clip=ClipData.newPlainText("Crafty Vehicles invitation",value);
        if(Build.VERSION.SDK_INT>=24){
            PersistableBundle extras=new PersistableBundle();extras.putBoolean("android.content.extra.IS_SENSITIVE",true);
            clip.getDescription().setExtras(extras);
        }
        getSystemService(ClipboardManager.class).setPrimaryClip(clip);
    }
    private void secureDialog(AlertDialog dialog){
        dialog.show();
        if(dialog.getWindow()!=null)dialog.getWindow().addFlags(android.view.WindowManager.LayoutParams.FLAG_SECURE);
    }
    private AlertDialog invitationQrDialog;
    private void closeInvitationQr(){
        if(invitationQrDialog!=null){AlertDialog old=invitationQrDialog;invitationQrDialog=null;old.dismiss();}
    }
    private void showInvitationQr(LanInvitation invite){
        closeInvitationQr();
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);
        TextView note=new TextView(this);note.setText(invite.endpoint()+"\n"+ServerLanguage.text("Scan with another device, copy the text, then review the invitation in Crafty Vehicles.")+
            (invite.protectedRoom()?"\n"+ServerLanguage.text("Invitation includes the private room key. Share only with intended players."):""));
        form.addView(note);
        form.addView(new com.dpsmpx.craftyvehicles.ui.InvitationQrView(this,invite,ServerLanguage.text("Invitation QR code")));
        ScrollView scroll=new ScrollView(this);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(ServerLanguage.text("Invitation QR code")).setView(scroll).setPositiveButton(ServerLanguage.text("Close"),null).create();
        if(dialog.getWindow()!=null)dialog.getWindow().addFlags(android.view.WindowManager.LayoutParams.FLAG_SECURE);
        invitationQrDialog=dialog;
        dialog.setOnDismissListener(d->{if(invitationQrDialog==dialog)invitationQrDialog=null;});
        dialog.show();
    }
    private void shareInvitation(){
        final ServerService owner=service;
        if(owner==null||owner.state()!=ServerService.RUNNING)return;
        owner.invitation((run,tokens)->{
            if(isFinishing()||isDestroyed()||service!=owner||!owner.invitationActive(run))return;
            java.util.ArrayList<LanInvitation> invites=new java.util.ArrayList<>();
            java.util.ArrayList<String> labels=new java.util.ArrayList<>();
            for(String token:tokens){LanInvitation invite=LanInvitation.parse(token);if(invite!=null){invites.add(invite);labels.add(invite.endpoint());}}
            if(invites.isEmpty()){
                Toast.makeText(this,ServerLanguage.text("Invitation unavailable. Enable LAN, unlock admission and check local IPv4."),Toast.LENGTH_LONG).show();return;
            }
            AlertDialog choose=new AlertDialog.Builder(this).setTitle(ServerLanguage.text("Choose address reachable by your player"))
                .setItems(labels.toArray(new String[0]),(dialog,i)->{
                    if(service!=owner||!owner.invitationActive(run))return;
                    LanInvitation invite=invites.get(i);
                    String detail=invite.endpoint()+"\n"+ServerLanguage.text(invite.protectedRoom()?"Invitation includes the private room key. Share only with intended players.":"Open room (not authenticated)")+
                        "\n"+ServerLanguage.text("Trusted local network only. Do not expose the port to the Internet.");
                    Button qr=new Button(this);qr.setText(ServerLanguage.text("Show invitation QR code"));
                    AlertDialog share=new AlertDialog.Builder(this).setTitle(ServerLanguage.text("Share LAN invitation")).setMessage(detail).setView(qr)
                        .setPositiveButton(ServerLanguage.text("Share"),(d,w)->{
                            if(service!=owner||!owner.invitationActive(run))return;
                            Intent send=new Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT,invite.encode());
                            try{startActivity(Intent.createChooser(send,ServerLanguage.text("Share LAN invitation")));}
                            catch(ActivityNotFoundException ex){Toast.makeText(this,ServerLanguage.text("No sharing app available"),Toast.LENGTH_SHORT).show();}
                        }).setNeutralButton(ServerLanguage.text("Copy"),(d,w)->{
                            if(service==owner&&owner.invitationActive(run)){copySensitive(invite.encode());Toast.makeText(this,ServerLanguage.text("Invitation copied"),Toast.LENGTH_SHORT).show();}
                        }).setNegativeButton(ServerLanguage.text("Cancel"),null).create();
                    qr.setOnClickListener(v->{
                        share.dismiss();
                        if(service==owner&&owner.invitationActive(run)&&!isFinishing()&&!isDestroyed())showInvitationQr(invite);
                    });
                    secureDialog(share);
                }).setNegativeButton(ServerLanguage.text("Cancel"),null).create();
            secureDialog(choose);
        });
    }
    private void languageDialog(){
        String[] choices={"system","en","ru"};
        int[] selected={"en".equals(ServerLanguage.choice())?1:"ru".equals(ServerLanguage.choice())?2:0};
        new AlertDialog.Builder(this).setTitle(ServerLanguage.text("Language"))
            .setSingleChoiceItems(ServerLanguage.labels(new String[]{"System language","English","Русский"}),selected[0],(dialog,which)->selected[0]=which)
            .setPositiveButton(ServerLanguage.text("Apply"),(dialog,which)->{
                String choice=choices[selected[0]];
                ServerFiles.prefs(this).edit().putString("uiLanguage",choice).apply();
                ServerLanguage.choose(choice);
                int current=mode.getSelectedItemPosition();
                for(java.util.Map.Entry<TextView,String> entry:labels.entrySet())entry.getKey().setText(ServerLanguage.text(entry.getValue()));
                modeLabels(current);refreshMapMessage();rosterSignature="";showPage(selectedPage);
                status.setText(ServerLanguage.status(service==null?"Connecting to local service":service.status()));
                if(service!=null)service.refreshLanguage();
            }).setNegativeButton(ServerLanguage.text("Cancel"),null).show();
    }
    private Button generateKey;
    private static final int PICK_MAP=77, EXPORT_JOURNAL=78;
    private Button copyDiagnostics,exportJournal,clearJournal;
    private Button primary,admission,history,shareInvitation;
    private TextView roomState,roomSummary,playerSummary,journalSummary,permissionSummary;
    private LinearLayout playerRows;
    private String rosterSignature="";
    private final LinearLayout[] pages=new LinearLayout[4];
    private final Button[] tabs=new Button[4];
    private static final String[] TAB_NAMES={"Room","Players","History","Settings"};
    private int selectedPage,lastPrimaryState=-1;
    private int dp(int value){return Math.round(value*getResources().getDisplayMetrics().density);}
    private void style(Button b,boolean mainAction,boolean danger){
        CvUiStyle.button(b,dp(CvPalette.RADIUS_DP),Math.max(1,dp(1)),255,mainAction,danger);
        b.setMinimumHeight(dp(mainAction?CvPalette.PRIMARY_DP:CvPalette.TOUCH_DP));
    }
    private TextView heading(LinearLayout layout,String key){
        TextView t=new TextView(this);label(t,key);t.setTextColor(CvPalette.TEXT);t.setTextSize(20);
        t.setPadding(0,dp(12),0,dp(6));layout.addView(t);return t;
    }
    private TextView note(LinearLayout layout,String key){
        TextView t=new TextView(this);if(key!=null)label(t,key);t.setTextColor(CvPalette.MUTED);t.setTextSize(14);
        t.setPadding(0,dp(4),0,dp(8));layout.addView(t);return t;
    }
    private void setText(TextView view,String value){if(!value.contentEquals(view.getText()))view.setText(value);}
    private void showPage(int page){
        selectedPage=Math.max(0,Math.min(pages.length-1,page));
        if(selectedPage==3&&status!=null)setText(status,ServerLanguage.status(service==null?"Connecting to local service":service.status()));
        for(int i=0;i<pages.length;i++){
            View wrapper=(View)pages[i].getParent().getParent();
            wrapper.setVisibility(i==selectedPage?View.VISIBLE:View.GONE);
            tabs[i].setSelected(i==selectedPage);
            style(tabs[i],i==selectedPage,false);
            tabs[i].setContentDescription(ServerLanguage.text(TAB_NAMES[i])+(i==selectedPage?", "+ServerLanguage.text("Selected"):""));
        }
    }
    private void refreshDashboard(int state,boolean idle,boolean running){
        ServerService owner=service;
        String stateKey=owner==null?"Connecting to local service":state==ServerService.RUNNING?"Running":state==ServerService.STARTING?"Starting server":state==ServerService.STOPPING?"Stopping":"Stopped";
        setText(roomState,ServerLanguage.text(stateKey));
        roomState.setTextColor(running?CvPalette.SUCCESS:state==ServerService.STARTING||state==ServerService.STOPPING?CvPalette.WARNING:CvPalette.TEXT);
        int primaryState=ServerDashboard.canStop(state)?1:state==ServerService.STOPPING?2:0;
        if(primaryState!=lastPrimaryState){style(primary,primaryState==0,primaryState==1);lastPrimaryState=primaryState;}
        setText(primary,ServerLanguage.text(primaryState==1?"Stop server":primaryState==2?"Stopping":"Start server"));
        primary.setEnabled(ServerDashboard.canStop(state)||idle);
        RoomConfig config=owner==null?null:owner.activeConfig();
        ServerDashboard d=owner==null?null:owner.dashboard();
        String waiting=ServerLanguage.text(running?"Waiting for server snapshot":"No active room");
        setText(roomSummary,config==null?waiting:ServerLanguage.text(MODES[config.mode])+" · "+ServerLanguage.text(config.lan?"Trusted LAN":"Loopback only")+
            (d==null?"":" · TCP "+d.port+" · "+d.connected()+"/"+d.capacity+" "+ServerLanguage.text("Connected")));
        setText(playerSummary,d==null?waiting:d.connected()+"/"+d.capacity+" "+ServerLanguage.text("Connected")+" · "+(d.players.size()-d.connected())+" "+ServerLanguage.text("Reserved"));
        setText(admission,ServerLanguage.text(d!=null&&d.locked?"Unlock admission":"Lock admission"));
        admission.setEnabled(d!=null&&!owner.adminBusy());
        shareInvitation.setEnabled(d!=null&&!d.locked&&config!=null&&config.lan);
        setText(journalSummary,d==null?ServerLanguage.text("Saved history remains on this device."):ServerLanguage.text("Journal usage")+": "+d.journalBytes+" B · "+d.segments+"/4"+(d.journalFailed?" · "+ServerLanguage.text("Journal full or failed"):""));
        journalSummary.setTextColor(d!=null&&d.journalFailed?CvPalette.ERROR:CvPalette.MUTED);
        String signature=d==null?"none":Long.toString(owner.roomGeneration())+":"+d.buildAvailable+":"+d.globalBuild+":"+d.players.stream().map(x->x.id+":"+x.reserved+":"+x.canBuild).collect(java.util.stream.Collectors.joining(","));
        if(!signature.equals(rosterSignature)){
            rosterSignature=signature;playerRows.removeAllViews();
            if(d!=null&&d.buildAvailable){
                final long run=owner.roomGeneration();
                LinearLayout controls=new LinearLayout(this);
                for(int action:new int[]{3,4,5}){
                    Button b=new Button(this);b.setText(ServerLanguage.text(action==3?"Allow all builders":action==4?"Deny all builders":"Clear construction"));
                    style(b,false,action==5);controls.addView(b,new LinearLayout.LayoutParams(0,-2,1));
                    b.setOnClickListener(v->{
                        if(service!=owner||!owner.invitationActive(run))return;
                        if(action==5)new AlertDialog.Builder(this).setMessage(ServerLanguage.text("Remove unattached temporary objects?"))
                            .setPositiveButton(ServerLanguage.text("Remove"),(dialog,which)->owner.adminFor(run,5,0))
                            .setNegativeButton(ServerLanguage.text("Cancel"),null).show();
                        else owner.adminFor(run,action,0);
                    });
                }
                playerRows.addView(controls,new LinearLayout.LayoutParams(-1,-2));
            }
            if(d==null||d.players.isEmpty()){
                TextView empty=new TextView(this);empty.setText(ServerLanguage.text(d==null?"No active room":"No players"));empty.setTextColor(CvPalette.MUTED);playerRows.addView(empty);
            }else for(ServerDashboard.Player entry:d.players){
                final long run=owner.roomGeneration();
                LinearLayout row=new LinearLayout(this);row.setGravity(android.view.Gravity.CENTER_VERTICAL);
                TextView identity=new TextView(this);identity.setText("#"+entry.id+" · "+ServerLanguage.text(entry.reserved?"Reserved":"Connected"));identity.setTextColor(CvPalette.TEXT);
                row.addView(identity,new LinearLayout.LayoutParams(0,-2,1));
                Button remove=new Button(this);remove.setText(ServerLanguage.text("Remove"));style(remove,false,true);row.addView(remove);
                remove.setOnClickListener(v->{
                    if(service!=owner||!owner.invitationActive(run))return;
                    new AlertDialog.Builder(this).setMessage(ServerLanguage.text("Remove player #")+entry.id+ServerLanguage.text(" without reconnect reservation?"))
                        .setPositiveButton(ServerLanguage.text("Remove"),(dialog,which)->{if(service==owner)owner.adminFor(run,2,entry.id);})
                        .setNegativeButton(ServerLanguage.text("Cancel"),null).show();
                });
                if(d.buildAvailable){
                    Button build=new Button(this);build.setText(ServerLanguage.text(entry.canBuild?"Deny building":"Allow building"));style(build,false,false);row.addView(build);
                    build.setOnClickListener(v->{if(service==owner)owner.adminFor(run,entry.canBuild?4:3,entry.id);});
                }
                playerRows.addView(row,new LinearLayout.LayoutParams(-1,-2));
            }
        }
        for(int i=0;i<playerRows.getChildCount();i++){
            View row=playerRows.getChildAt(i);
            if(row instanceof LinearLayout){
                LinearLayout group=(LinearLayout)row;
                for(int j=0;j<group.getChildCount();j++)if(group.getChildAt(j) instanceof Button)
                    group.getChildAt(j).setEnabled(d!=null&&!owner.adminBusy());
            }
        }
        boolean notifications=Build.VERSION.SDK_INT<33||checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)==PackageManager.PERMISSION_GRANTED;
        setText(permissionSummary,ServerLanguage.text(notifications?"Notification permission granted":"Notification permission not granted"));
    }
    private final Runnable refresh=new Runnable(){
        @Override public void run(){
            int state=service==null?ServerService.IDLE:service.state();
            boolean importing=ServerFiles.importing();
            boolean storageBusy=ServerFiles.journalBusy();
            boolean idle=service!=null&&state==ServerService.IDLE&&!importing&&!storageBusy;
            if(observedImport&&!importing){boolean present=ServerFiles.hasMap(ServerActivity.this);mapMessage(present?"Imported map saved in private storage":"No imported map");}
            observedImport=importing;
            boolean running=state==ServerService.RUNNING;
            if(selectedPage==3)setText(status,ServerLanguage.status(service==null?"Connecting to local service":service.status()));
            refreshDashboard(state,idle,running);history.setEnabled(running||idle);
            copyDiagnostics.setEnabled(service!=null);exportJournal.setEnabled(idle);clearJournal.setEnabled(idle);
            port.setEnabled(idle);code.setEnabled(idle);generateKey.setEnabled(idle);capacity.setEnabled(idle&&mode.getSelectedItemPosition()<2);
            grace.setEnabled(idle);mode.setEnabled(idle);lan.setEnabled(idle);discover.setEnabled(idle&&lan.isChecked());
            boolean mapMode=mode.getSelectedItemPosition()<2;
            custom.setEnabled(idle&&mapMode);importMap.setEnabled(idle&&mapMode);clearMap.setEnabled(idle);
            if(!mapMode)custom.setChecked(false);
            main.postDelayed(this,500);
        }
    };
    private final ServiceConnection connection=new ServiceConnection(){
        @Override public void onServiceConnected(ComponentName name,IBinder binder){service=((ServerService.LocalBinder)binder).service();rosterSignature="";service.refreshLanguage();}
        @Override public void onServiceDisconnected(ComponentName name){service=null;}
    };
    private EditText field(LinearLayout layout,String label,String initial){
        TextView caption=new TextView(this);label(caption,label);caption.setTextColor(CvPalette.MUTED);layout.addView(caption);
        EditText edit=new EditText(this);edit.setSingleLine(true);edit.setInputType(InputType.TYPE_CLASS_NUMBER);edit.setText(initial);edit.setTextColor(CvPalette.TEXT);edit.setMinimumHeight(dp(CvPalette.TOUCH_DP));layout.addView(edit);return edit;
    }
    private Button button(LinearLayout layout,String text,View.OnClickListener action){
        Button b=new Button(this);label(b,text);style(b,false,text.startsWith("Clear"));
        b.setOnClickListener(action);LinearLayout.LayoutParams params=new LinearLayout.LayoutParams(-1,-2);params.bottomMargin=dp(6);layout.addView(b,params);return b;
    }
    @Override public void onCreate(Bundle saved){
        super.onCreate(saved);
        ServerLanguage.choose(ServerFiles.prefs(this).getString("uiLanguage","system"));
        LinearLayout shell=new LinearLayout(this);shell.setOrientation(LinearLayout.VERTICAL);shell.setBackgroundColor(CvPalette.BACKGROUND);shell.setPadding(dp(12),dp(8),dp(12),dp(8));setContentView(shell);
        TextView title=new TextView(this);label(title,"Crafty Vehicles Server");title.setTextSize(24);title.setTextColor(CvPalette.TEXT);shell.addView(title);
        roomState=note(shell,null);roomState.setTextSize(18);
        roomSummary=note(shell,null);
        primary=new Button(this);primary.setText(ServerLanguage.text("Start server"));style(primary,true,false);primary.setEnabled(false);
        primary.setOnClickListener(v->{if(service==null)return;if(ServerDashboard.canStop(service.state()))service.stopRoom("Stopped");else startRoom();});
        shell.addView(primary,new LinearLayout.LayoutParams(-1,-2));
        LinearLayout nav=new LinearLayout(this);nav.setOrientation(LinearLayout.HORIZONTAL);
        for(int i=0;i<tabs.length;i++){
            final int page=i;Button tab=new Button(this);label(tab,TAB_NAMES[i]);style(tab,false,false);tab.setTextSize(14);
            tab.setOnClickListener(v->showPage(page));tabs[i]=tab;
            LinearLayout.LayoutParams params=new LinearLayout.LayoutParams(0,-2,1);params.setMargins(dp(2),dp(6),dp(2),dp(6));nav.addView(tab,params);
        }
        shell.addView(nav,new LinearLayout.LayoutParams(-1,-2));
        FrameLayout pageHost=new FrameLayout(this);shell.addView(pageHost,new LinearLayout.LayoutParams(-1,0,1));
        for(int i=0;i<pages.length;i++){
            LinearLayout page=new LinearLayout(this);page.setOrientation(LinearLayout.VERTICAL);pages[i]=page;
            ScrollView scroll=new ScrollView(this);scroll.setFillViewport(true);scroll.addView(page);
            FrameLayout wrapper=new FrameLayout(this);wrapper.addView(scroll,new FrameLayout.LayoutParams(-1,-1));
            // The page root is inside a persistent scroll view: no form rebuild on navigation.
            pageHost.addView(wrapper,new FrameLayout.LayoutParams(-1,-1));
        }
        LinearLayout content=pages[0];heading(content,"Room configuration");
        mode=new Spinner(this);modeLabels(0);content.addView(mode);
        port=field(content,"TCP port (1024–65535)","27851");
        capacity=field(content,"Player limit (1–8; match modes use fixed capacity)","8");
        grace=field(content,"Reconnect grace seconds (0–30)","30");
        heading(content,"Network and security");
        code=field(content,"Optional invitation key (64 hex characters)","");
        code.setInputType(InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_VARIATION_PASSWORD);code.setSaveEnabled(false);
        generateKey=button(content,"Generate and copy private invitation key",v->{if(ServerFiles.importing()||service==null||service.state()!=ServerService.IDLE)return;String key=invitationKey();code.setText(key);copySensitive(key);});
        lan=new CheckBox(this);label(lan,"Allow connections from trusted LAN (all IPv4 interfaces)");content.addView(lan);
        discover=new CheckBox(this);label(discover,"Advertise room by UDP");content.addView(discover);
        note(content,"Trusted LAN only. TLS 1.3. Open rooms are not authenticated; use a random invitation key for private rooms. Do not expose the port to the Internet. Running with the screen off may consume battery.");
        heading(content,"Map");
        custom=new CheckBox(this);label(custom,"Use imported map (sandbox / cargo co-op)");content.addView(custom);
        mapStatus=new TextView(this);content.addView(mapStatus);
        importMap=button(content,"Import map JSON",v->{
            Intent pick=new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*");
            startActivityForResult(pick,PICK_MAP);
        });
        clearMap=button(content,"Clear imported map",v->{
            if(ServerFiles.importing()||service==null||service.state()!=ServerService.IDLE)return;
            ServerFiles.clearMap(this);custom.setChecked(false);mapMessage("No imported map");
            ServerFiles.prefs(this).edit().putBoolean("custom",false).apply();
        });
        RoomConfig savedConfig=ServerFiles.load(this);
        port.setText(Integer.toString(savedConfig.port));capacity.setText(Integer.toString(savedConfig.capacity));grace.setText(Integer.toString(savedConfig.grace));
        mode.setSelection(savedConfig.mode);lan.setChecked(savedConfig.lan);discover.setChecked(savedConfig.discover);
        boolean hasMap=ServerFiles.hasMap(this);observedImport=ServerFiles.importing();
        custom.setChecked(savedConfig.custom&&hasMap);mapMessage(observedImport?"Validating map...":hasMap?"Imported map saved in private storage":savedConfig.custom?"Selected map is missing; import again":"No imported map");
        LinearLayout players=pages[1];heading(players,"Room administration");
        playerSummary=note(players,null);
        admission=button(players,"Lock admission",v->{
            ServerService owner=service;ServerDashboard d=owner==null?null:owner.dashboard();
            if(d!=null)owner.adminFor(owner.roomGeneration(),d.locked?1:0,0);
        });admission.setEnabled(false);
        shareInvitation=button(players,"Share LAN invitation",v->shareInvitation());shareInvitation.setEnabled(false);
        heading(players,"Player roster");
        playerRows=new LinearLayout(this);playerRows.setOrientation(LinearLayout.VERTICAL);players.addView(playerRows);
        LinearLayout historyPage=pages[2];heading(historyPage,"Recent matches");
        history=button(historyPage,"Copy latest match history (JSONL)",v->{
            if(service!=null)service.history(text->{
                if(isFinishing()||isDestroyed())return;
                if(text.isEmpty()){Toast.makeText(this,ServerLanguage.text("No completed matches"),Toast.LENGTH_SHORT).show();return;}
                getSystemService(android.content.ClipboardManager.class).setPrimaryClip(ClipData.newPlainText("Server history",text));
                Toast.makeText(this,ServerLanguage.text("History copied"),Toast.LENGTH_SHORT).show();
            });
        });
        LinearLayout settings=pages[3];heading(settings,"General");
        button(settings,"Language",v->languageDialog());
        button(settings,"About",v->com.dpsmpx.craftyvehicles.ui.AboutDialog.show(this,
            ServerLanguage.russian(ServerLanguage.effective(ServerLanguage.choice(),java.util.Locale.getDefault())),true));
        permissionSummary=note(settings,null);
        if(Build.VERSION.SDK_INT>=33)button(settings,"Request notification permission",v->{if(checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)!=PackageManager.PERMISSION_GRANTED)requestPermissions(new String[]{Manifest.permission.POST_NOTIFICATIONS},75);});
        heading(settings,"Diagnostics");
        status=new TextView(this);status.setTextColor(CvPalette.TEXT);status.setTextIsSelectable(true);status.setTextSize(14);settings.addView(status);
        copyDiagnostics=button(settings,"Copy server diagnostics",v->{
            if(service==null)return;
            getSystemService(android.content.ClipboardManager.class).setPrimaryClip(ClipData.newPlainText("Server diagnostics",service.diagnostics()));
            Toast.makeText(this,ServerLanguage.text("Diagnostics copied (no addresses or invitation keys)"),Toast.LENGTH_SHORT).show();
        });
        heading(historyPage,"Saved match history");journalSummary=note(historyPage,null);
        exportJournal=button(historyPage,"Export saved match history (JSONL)",v->{
            if(!storageIdle())return;
            Intent save=new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                .setType("application/octet-stream").putExtra(Intent.EXTRA_TITLE,"crafty-vehicles-matches.jsonl");
            startActivityForResult(save,EXPORT_JOURNAL);
        });
        clearJournal=button(historyPage,"Clear saved match history",v->{
            if(!storageIdle())return;
            new AlertDialog.Builder(this).setTitle(ServerLanguage.text("Permanently clear saved history?"))
                .setMessage(ServerLanguage.text("All four local history segments will be deleted. Export a copy first. Exported files and the current in-memory history are not changed."))
                .setNegativeButton(ServerLanguage.text("Cancel"),null).setPositiveButton(ServerLanguage.text("Delete"),(dialog,which)->journalOperation(null,true)).show();
        });
        note(historyPage,"History is append-only, up to four 1 MiB segments. No automatic deletion. Stop the server to export or clear saved history. A full or damaged journal prevents further recording; export before clearing. Copy latest exports the latest 16 records held in memory.");
        showPage(saved==null?0:saved.getInt("dashboardPage",0));
        refreshDashboard(ServerService.IDLE,false,false);
        if(Build.VERSION.SDK_INT>=33&&checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)!=PackageManager.PERMISSION_GRANTED)
            requestPermissions(new String[]{Manifest.permission.POST_NOTIFICATIONS},75);
    }
    @Override protected void onActivityResult(int request,int result,Intent data){
        super.onActivityResult(request,result,data);
        if(request==EXPORT_JOURNAL){if(result==RESULT_OK&&data!=null&&data.getData()!=null)journalOperation(data.getData(),false);return;}
        if(request!=PICK_MAP||result!=RESULT_OK||data==null||data.getData()==null)return;
        if(service==null||service.state()!=ServerService.IDLE||!ServerFiles.beginImport())return;
        final Uri uri=data.getData();final boolean cooperative=mode.getSelectedItemPosition()==1;
        observedImport=true;mapMessage("Validating map...");
        final Context app=getApplicationContext();
        new Thread(()->{
            String failure=null;
            try(InputStream input=app.getContentResolver().openInputStream(uri)){
                if(input==null)throw new IOException("Cannot open map");
                byte[] bytes=ServerFiles.readMap(input);
                if(!ServerService.nativeValidateMap(bytes,cooperative))throw new IOException("Invalid map or unsupported mission");
                ServerFiles.saveMap(app,bytes);
            }catch(IOException|RuntimeException e){failure=e.getMessage()==null?"Import failed":e.getMessage();}
            finally{ServerFiles.finishImport();}
            final String message=failure;
            main.post(()->{
                observedImport=false;if(isFinishing()||isDestroyed())return;
                if(message==null){custom.setChecked(true);mapMessage("Imported map saved");}
                else {mapError=message;refreshMapMessage();}
            });
        },"CV-map-import").start();
    }
    private boolean storageIdle(){
        return service!=null&&service.state()==ServerService.IDLE&&!ServerFiles.importing()&&!ServerFiles.journalBusy();
    }
    private void journalOperation(Uri destination,boolean clear){
        if(!storageIdle()||!ServerFiles.beginJournalOperation()){
            Toast.makeText(this,ServerLanguage.text("Stop the server and retry the storage operation"),Toast.LENGTH_LONG).show();return;
        }
        final Context app=getApplicationContext();
        new Thread(()->{
            String message=clear?"Saved history cleared":"Saved history exported";
            try{
                if(clear){ServerFiles.clearJournal(app);}
                else{
                    try(OutputStream output=app.getContentResolver().openOutputStream(destination,"w")){
                        if(output==null)throw new IOException("Cannot open destination");
                        ServerFiles.exportJournal(app,output);
                    }
                }
            }catch(IOException|RuntimeException e){message="History operation failed: "+e.getMessage();}
            finally{ServerFiles.finishJournalOperation();}
            final String result=message;
            main.post(()->{if(!isFinishing()&&!isDestroyed())Toast.makeText(this,ServerLanguage.status(result),Toast.LENGTH_LONG).show();});
        },"CV-history-storage").start();
    }
    private static String invitationKey(){
        byte[] bytes=new byte[32];new java.security.SecureRandom().nextBytes(bytes);
        StringBuilder text=new StringBuilder(64);
        for(byte b:bytes){int n=b&255;text.append("0123456789abcdef".charAt(n>>>4)).append("0123456789abcdef".charAt(n&15));}
        return text.toString();
    }
    private void startRoom(){
        if(service==null||service.state()!=ServerService.IDLE||ServerFiles.importing()||ServerFiles.journalBusy())return;
        try{
            int m=mode.getSelectedItemPosition();
            int p=Integer.parseInt(port.getText().toString()),c=m>=2?RoomConfig.matchCapacity(m):Integer.parseInt(capacity.getText().toString()),g=Integer.parseInt(grace.getText().toString());
            RoomConfig config=new RoomConfig(p,c,g,m,lan.isChecked(),discover.isChecked(),custom.isChecked());
            String access=code.getText().toString();if(!RoomConfig.validInvite(access))throw new IllegalArgumentException();
            Intent intent=new Intent(this,ServerService.class).setAction(ServerService.START).putExtra("port",config.port).putExtra("capacity",config.capacity).putExtra("grace",config.grace)
                .putExtra("mode",config.mode).putExtra("lan",config.lan).putExtra("discover",config.discover).putExtra("custom",config.custom).putExtra("code",access);
            if(Build.VERSION.SDK_INT>=26)startForegroundService(intent);else startService(intent);
        }catch(IllegalArgumentException e){Toast.makeText(this,ServerLanguage.text("Invalid server settings"),Toast.LENGTH_SHORT).show();}
        catch(RuntimeException e){Toast.makeText(this,ServerLanguage.text("Unable to start foreground server"),Toast.LENGTH_LONG).show();}
    }
    @Override protected void onSaveInstanceState(Bundle out){
        super.onSaveInstanceState(out);out.putInt("dashboardPage",selectedPage);
    }
    @Override public void onBackPressed(){if(selectedPage!=0)showPage(0);else super.onBackPressed();}
    @Override protected void onStart(){
        super.onStart();bound=bindService(new Intent(this,ServerService.class),connection,BIND_AUTO_CREATE);main.post(refresh);
    }
    @Override protected void onStop(){
        closeInvitationQr();
        main.removeCallbacks(refresh);if(bound){unbindService(connection);bound=false;}service=null;super.onStop();
    }
}
