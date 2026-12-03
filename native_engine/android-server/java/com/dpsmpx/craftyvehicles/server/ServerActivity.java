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
    private EditText port,capacity,grace,player,code;
    private Spinner mode;
    private CheckBox lan,discover,custom;
    private Button importMap,clearMap;
    private TextView mapStatus;
    private boolean observedImport;
    private static final String[] MODES={"Sandbox","Cargo co-op","Duel","Teams 2x2","Service duel","Sprint race","Capture 2x2","Slalom race"};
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
                    AlertDialog share=new AlertDialog.Builder(this).setTitle(ServerLanguage.text("Share LAN invitation")).setMessage(detail)
                        .setPositiveButton(ServerLanguage.text("Share"),(d,w)->{
                            if(service!=owner||!owner.invitationActive(run))return;
                            Intent send=new Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT,invite.encode());
                            try{startActivity(Intent.createChooser(send,ServerLanguage.text("Share LAN invitation")));}
                            catch(ActivityNotFoundException ex){Toast.makeText(this,ServerLanguage.text("No sharing app available"),Toast.LENGTH_SHORT).show();}
                        }).setNeutralButton(ServerLanguage.text("Copy"),(d,w)->{
                            if(service==owner&&owner.invitationActive(run)){copySensitive(invite.encode());Toast.makeText(this,ServerLanguage.text("Invitation copied"),Toast.LENGTH_SHORT).show();}
                        }).setNegativeButton(ServerLanguage.text("Cancel"),null).create();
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
                modeLabels(current);refreshMapMessage();
                status.setText(ServerLanguage.status(service==null?"Connecting to local service":service.status()));
                if(service!=null)service.refreshLanguage();
            }).setNegativeButton(ServerLanguage.text("Cancel"),null).show();
    }
    private Button generateKey;
    private static final int PICK_MAP=77, EXPORT_JOURNAL=78;
    private Button copyDiagnostics,exportJournal,clearJournal;
    private Button start,stop,lock,unlock,kick,history,shareInvitation;
    private final Runnable refresh=new Runnable(){
        @Override public void run(){
            int state=service==null?ServerService.IDLE:service.state();
            boolean importing=ServerFiles.importing();
            boolean storageBusy=ServerFiles.journalBusy();
            boolean idle=service!=null&&state==ServerService.IDLE&&!importing&&!storageBusy;
            if(observedImport&&!importing){boolean present=ServerFiles.hasMap(ServerActivity.this);mapMessage(present?"Imported map saved in private storage":"No imported map");}
            observedImport=importing;
            boolean running=state==ServerService.RUNNING;
            status.setText(ServerLanguage.status(service==null?"Connecting to local service":service.status()));
            start.setEnabled(idle);stop.setEnabled(state==ServerService.STARTING||running);
            lock.setEnabled(running);unlock.setEnabled(running);kick.setEnabled(running);history.setEnabled(running||idle);shareInvitation.setEnabled(running);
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
        @Override public void onServiceConnected(ComponentName name,IBinder binder){service=((ServerService.LocalBinder)binder).service();service.refreshLanguage();}
        @Override public void onServiceDisconnected(ComponentName name){service=null;}
    };
    private EditText field(LinearLayout layout,String label,String initial){
        TextView caption=new TextView(this);label(caption,label);layout.addView(caption);
        EditText edit=new EditText(this);edit.setSingleLine(true);edit.setInputType(InputType.TYPE_CLASS_NUMBER);edit.setText(initial);layout.addView(edit);return edit;
    }
    private Button button(LinearLayout layout,String text,View.OnClickListener action){
        Button b=new Button(this);label(b,text);int densityRadius=Math.round(CvPalette.RADIUS_DP*getResources().getDisplayMetrics().density);
        CvUiStyle.button(b,densityRadius,Math.max(1,Math.round(getResources().getDisplayMetrics().density)),255,"Start server".equals(text),"Stop server".equals(text));
        b.setMinimumHeight(Math.round(CvPalette.TOUCH_DP*getResources().getDisplayMetrics().density));b.setOnClickListener(action);layout.addView(b);return b;
    }
    @Override public void onCreate(Bundle saved){
        super.onCreate(saved);
        ServerLanguage.choose(ServerFiles.prefs(this).getString("uiLanguage","system"));
        ScrollView scroll=new ScrollView(this);LinearLayout content=new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);int padding=(int)(16*getResources().getDisplayMetrics().density);content.setPadding(padding,padding,padding,padding);
        scroll.setBackgroundColor(CvPalette.BACKGROUND);scroll.addView(content);setContentView(scroll);
        TextView title=new TextView(this);label(title,"Crafty Vehicles Server");title.setTextSize(24);content.addView(title);
        TextView note=new TextView(this);label(note,"Trusted LAN only. TLS 1.3. Open rooms are not authenticated; use a random invitation key for private rooms. Do not expose the port to the Internet. Running with the screen off may consume battery.");content.addView(note);
        button(content,"Language",v->languageDialog());
        mode=new Spinner(this);modeLabels(0);content.addView(mode);
        port=field(content,"TCP port (1024–65535)","27851");
        capacity=field(content,"Player limit (1–8; match modes use fixed capacity)","8");
        grace=field(content,"Reconnect grace seconds (0–30)","30");
        code=field(content,"Optional invitation key (64 hex characters)","");
        code.setInputType(InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_VARIATION_PASSWORD);code.setSaveEnabled(false);
        generateKey=button(content,"Generate and copy private invitation key",v->{if(ServerFiles.importing()||service==null||service.state()!=ServerService.IDLE)return;String key=invitationKey();code.setText(key);copySensitive(key);});
        lan=new CheckBox(this);label(lan,"Allow connections from trusted LAN (all IPv4 interfaces)");content.addView(lan);
        discover=new CheckBox(this);label(discover,"Advertise room by UDP");content.addView(discover);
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
        start=button(content,"Start server",v->startRoom());
        stop=button(content,"Stop server",v->{if(service!=null)service.stopRoom("Stopped");});
        status=new TextView(this);status.setTextIsSelectable(true);status.setTextSize(14);content.addView(status);
        lock=button(content,"Lock admission",v->{if(service!=null)service.admin(0,0);});
        unlock=button(content,"Unlock admission",v->{if(service!=null)service.admin(1,0);});
        shareInvitation=button(content,"Share LAN invitation",v->shareInvitation());
        player=field(content,"Player ID to remove","");
        kick=button(content,"Remove player",v->{
            try{
                int id=Integer.parseInt(player.getText().toString());
                if(id<1||id>1000000)throw new NumberFormatException();
                new AlertDialog.Builder(this).setMessage(ServerLanguage.text("Remove player #")+id+ServerLanguage.text(" without reconnect reservation?"))
                    .setPositiveButton(ServerLanguage.text("Remove"),(d,w)->{if(service!=null)service.admin(2,id);}).setNegativeButton(ServerLanguage.text("Cancel"),null).show();
            }catch(NumberFormatException e){Toast.makeText(this,ServerLanguage.text("Invalid player ID"),Toast.LENGTH_SHORT).show();}
        });
        history=button(content,"Copy latest match history (JSONL)",v->{
            if(service!=null)service.history(text->{
                if(isFinishing()||isDestroyed())return;
                if(text.isEmpty()){Toast.makeText(this,ServerLanguage.text("No completed matches"),Toast.LENGTH_SHORT).show();return;}
                getSystemService(android.content.ClipboardManager.class).setPrimaryClip(ClipData.newPlainText("Server history",text));
                Toast.makeText(this,ServerLanguage.text("History copied"),Toast.LENGTH_SHORT).show();
            });
        });
        copyDiagnostics=button(content,"Copy server diagnostics",v->{
            if(service==null)return;
            getSystemService(android.content.ClipboardManager.class).setPrimaryClip(ClipData.newPlainText("Server diagnostics",service.diagnostics()));
            Toast.makeText(this,ServerLanguage.text("Diagnostics copied (no addresses or invitation keys)"),Toast.LENGTH_SHORT).show();
        });
        exportJournal=button(content,"Export saved match history (JSONL)",v->{
            if(!storageIdle())return;
            Intent save=new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                .setType("application/octet-stream").putExtra(Intent.EXTRA_TITLE,"crafty-vehicles-matches.jsonl");
            startActivityForResult(save,EXPORT_JOURNAL);
        });
        clearJournal=button(content,"Clear saved match history",v->{
            if(!storageIdle())return;
            new AlertDialog.Builder(this).setTitle(ServerLanguage.text("Permanently clear saved history?"))
                .setMessage(ServerLanguage.text("All four local history segments will be deleted. Export a copy first. Exported files and the current in-memory history are not changed."))
                .setNegativeButton(ServerLanguage.text("Cancel"),null).setPositiveButton(ServerLanguage.text("Delete"),(dialog,which)->journalOperation(null,true)).show();
        });
        TextView journal=new TextView(this);label(journal,"History is append-only, up to four 1 MiB segments. No automatic deletion. Stop the server to export or clear saved history. A full or damaged journal prevents further recording; export before clearing. Copy latest exports the latest 16 records held in memory.");content.addView(journal);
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
    @Override protected void onStart(){
        super.onStart();bound=bindService(new Intent(this,ServerService.class),connection,BIND_AUTO_CREATE);main.post(refresh);
    }
    @Override protected void onStop(){
        main.removeCallbacks(refresh);if(bound){unbindService(connection);bound=false;}service=null;super.onStop();
    }
}
