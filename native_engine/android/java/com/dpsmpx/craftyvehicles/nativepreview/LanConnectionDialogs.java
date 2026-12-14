package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.view.*;
import android.widget.*;
import java.util.function.*;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.os.Build;
import com.dpsmpx.craftyvehicles.net.LanInvitation;

// Forms only. NativeActivity owns actual networking, pending state, and
// invitation generation checks for active rooms.
final class LanConnectionDialogs {
    interface RestoreRoom {void restore(int port,String key,boolean automatic);}
    private final Activity activity;
    private final Function<String,String> translate;
    private final Function<String[],String[]> labels;
    private final BooleanSupplier joinAllowed,joinConfirmAllowed,hostAllowed;
    private final Consumer<Runnable> garage;
    private final BiConsumer<String,String> command;
    private final Consumer<String> message;
    private final Runnable beginHost;
    private final BiConsumer<Integer,String> prepareGame,prepareEditor;
    private final RestoreRoom restoreRoom;
    private final BiConsumer<LinearLayout,String> note;
    LanConnectionDialogs(Activity activity,Function<String,String> translate,Function<String[],String[]> labels,
        BooleanSupplier joinAllowed,BooleanSupplier joinConfirmAllowed,BooleanSupplier hostAllowed,
        Consumer<Runnable> garage,BiConsumer<String,String> command,Consumer<String> message,Runnable beginHost,
        BiConsumer<Integer,String> prepareGame,BiConsumer<Integer,String> prepareEditor,RestoreRoom restoreRoom,
        BiConsumer<LinearLayout,String> note){
        this.activity=activity;this.translate=translate;this.labels=labels;
        this.joinAllowed=joinAllowed;this.joinConfirmAllowed=joinConfirmAllowed;this.hostAllowed=hostAllowed;
        this.garage=garage;this.command=command;this.message=message;this.beginHost=beginHost;
        this.prepareGame=prepareGame;this.prepareEditor=prepareEditor;this.restoreRoom=restoreRoom;this.note=note;
    }
    private String tr(String s){return translate.apply(s);}
    private String[] tr(String[] s){return labels.apply(s);}
    private int dp(float v){return Math.round(v*activity.getResources().getDisplayMetrics().density);}
    private void editCommand(String name,String payload){command.accept(name,payload);}
    private void editorMessage(String value){message.accept(value);}
    private void menuNote(LinearLayout body,String value){note.accept(body,value);}
    static String invitationKey(){
        byte[] bytes=new byte[32];new java.security.SecureRandom().nextBytes(bytes);
        StringBuilder text=new StringBuilder(64);
        for(byte b:bytes){int n=b&255;text.append("0123456789abcdef".charAt(n>>>4)).append("0123456789abcdef".charAt(n&15));}
        return text.toString();
    }
    void copySensitive(String label,String value){
        ClipData clip=ClipData.newPlainText(label,value);
        if(Build.VERSION.SDK_INT>=24){
            android.os.PersistableBundle extras=new android.os.PersistableBundle();
            extras.putBoolean("android.content.extra.IS_SENSITIVE",true);
            clip.getDescription().setExtras(extras);
        }
        activity.getSystemService(ClipboardManager.class).setPrimaryClip(clip);
    }
    static void secureDialog(AlertDialog dialog){
        dialog.show();
        if(dialog.getWindow()!=null)dialog.getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
    }

    void joinInvitationDialog(boolean sharedOnly,LanInvitation received){
        if(!joinAllowed.getAsBoolean())return;
        LinearLayout form=new LinearLayout(activity);form.setOrientation(LinearLayout.VERTICAL);
        TextView note=new TextView(activity);note.setText(tr("Paste an invitation from a trusted host. Nothing connects until you confirm."));form.addView(note);
        EditText token=new EditText(activity);token.setSingleLine(true);token.setSaveEnabled(false);
        token.setInputType(android.text.InputType.TYPE_CLASS_TEXT|android.text.InputType.TYPE_TEXT_VARIATION_PASSWORD);
        token.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(LanInvitation.MAX_LENGTH)});
        token.setHint(sharedOnly?"CVEDIT1|…":"CVLAN1 / CVEDIT1");form.addView(token);
        if(received!=null&&(!sharedOnly||received.sharedEditor))token.setText(received.encode());
        Button paste=new Button(activity);paste.setText(tr("Paste invitation"));form.addView(paste);
        paste.setOnClickListener(v->{
            ClipData clip=activity.getSystemService(ClipboardManager.class).getPrimaryClip();
            CharSequence raw=clip==null||clip.getItemCount()!=1?null:clip.getItemAt(0).getText();
            if(raw==null||raw.length()>LanInvitation.MAX_LENGTH||(sharedOnly?LanInvitation.parseShared(raw.toString()):LanInvitation.parseAny(raw.toString()))==null){
                token.setError(tr("Invalid or unsupported invitation"));return;
            }
            token.setText(raw);
        });
        AlertDialog dialog=new AlertDialog.Builder(activity).setTitle(tr("Join from invitation")).setView(form)
            .setPositiveButton(tr("Review invitation"),null).setNegativeButton(tr("Cancel"),null).create();
        secureDialog(dialog);
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            LanInvitation invite=sharedOnly?LanInvitation.parseShared(token.getText().toString()):LanInvitation.parseAny(token.getText().toString());
            if(invite==null){token.setError(tr("Invalid or unsupported invitation"));return;}
            token.setText("");dialog.dismiss();
            String summary=tr(invite.sharedEditor?"Shared vehicle editor":"LAN driving session")+"\n"+invite.endpoint()+"\n"+tr(invite.protectedRoom()?"Private room (invitation key)":"Open room (not authenticated)")+
                "\n"+tr("Trusted local network only. Do not expose the port to the Internet.");
            AlertDialog confirm=new AlertDialog.Builder(activity).setTitle(tr("Confirm LAN connection")).setMessage(summary)
                .setPositiveButton(tr("Join"),(d,w)->{
                    if(!joinConfirmAllowed.getAsBoolean())return;
                    garage.accept(()->editCommand(invite.sharedEditor?"shared_join":"lan_join",new org.json.JSONArray().put(invite.address).put(invite.port).put(invite.code).toString()));
                }).setNegativeButton(tr("Cancel"),null).create();
            secureDialog(confirm);
        });
    }

    void lanDialog(boolean host,boolean cooperative,int competition){
        if(!host){directRoomDialog(false,"",27851,false);return;}
        final boolean match=competition!=0;
        if(!hostAllowed.getAsBoolean())return;
        LinearLayout form=new LinearLayout(activity);form.setOrientation(LinearLayout.VERTICAL);
        TextView warning=new TextView(activity);warning.setText("Trusted local network only. TLS 1.3. Open rooms are not authenticated; use a random invitation key for private rooms. Do not forward this port to the Internet. Returning to EDIT or leaving the app disconnects.");
        form.addView(warning);
        EditText address=new EditText(activity);address.setSingleLine(true);address.setHint("Host IPv4 address");
        if(!host)form.addView(address);
        TextView label=new TextView(activity);label.setText(tr("TCP port (1024–65535)"));form.addView(label);
        EditText port=new EditText(activity);port.setInputType(android.text.InputType.TYPE_CLASS_NUMBER);port.setText("27851");form.addView(port);
        EditText capacity=new EditText(activity);capacity.setInputType(android.text.InputType.TYPE_CLASS_NUMBER);capacity.setText((competition==2||competition==5)?"4":match?"2":"8");capacity.setEnabled(!match);
        final boolean highlandAvailable=!cooperative&&(competition==1||competition==2||competition==5);
        CheckBox selectedMap=new CheckBox(activity);selectedMap.setText(tr(highlandAvailable?"Highland battlefield (256 × 256 m)":"Use selected / imported map"));selectedMap.setEnabled(!match||highlandAvailable);
        final Spinner cargoRoute=new Spinner(activity);
        if(cooperative){
            cargoRoute.setAdapter(new ArrayAdapter<String>(activity,android.R.layout.simple_spinner_dropdown_item,
                tr(new String[]{"Basic cargo delivery","Mixed-surface two-cargo route","Three-cargo logistics route","Two-player cargo relay (change carrier at exchange)","Use selected / imported map"})));
        }
        CheckBox advertise=new CheckBox(activity);advertise.setText(tr("Advertise room on local network"));advertise.setChecked(true);
        EditText code=new EditText(activity);code.setSingleLine(true);code.setHint("Optional invitation key (64 hex characters)");
        code.setInputType(android.text.InputType.TYPE_CLASS_TEXT|android.text.InputType.TYPE_TEXT_VARIATION_PASSWORD);code.setSaveEnabled(false);form.addView(code);
        if(host){Button generate=new Button(activity);generate.setText(tr("Generate and copy private invitation key"));generate.setOnClickListener(v->{String key=invitationKey();code.setText(key);copySensitive("Room invitation",key);});form.addView(generate);}
        if(host){
            Button prepare=new Button(activity);prepare.setText(tr("Prepare invitation before hosting"));form.addView(prepare);
            prepare.setOnClickListener(v->{
                try{
                    int selectedPort=Integer.parseInt(port.getText().toString());
                    String access=code.getText().toString();
                    if(selectedPort<1024||selectedPort>65535){port.setError(tr("Invalid port"));return;}
                    if(!access.isEmpty()&&!access.matches("[0-9a-fA-F]{64}")){code.setError(tr("Invalid room code"));return;}
                    prepareGame.accept(selectedPort,access);
                }catch(NumberFormatException ex){port.setError(tr("Invalid port"));}
            });
            TextView capacityLabel=new TextView(activity);capacityLabel.setText(tr("Maximum players including host (1–8)"));
            form.addView(capacityLabel);form.addView(capacity);
            if(cooperative){
                TextView routeLabel=new TextView(activity);routeLabel.setText(tr("Cooperative contract"));form.addView(routeLabel);form.addView(cargoRoute);
            }else form.addView(selectedMap);
            form.addView(advertise);
            TextView note=new TextView(activity);note.setText(tr(cooperative?"Selected map must have cargo-only goals.":match?"All players confirm ready in Game actions > Current room. 180 second limit. Service duel has repair credits.":"Sandbox uses map physics, not mission scoring."));form.addView(note);
        }
        ScrollView hostScroll=new ScrollView(activity);hostScroll.addView(form);
        secureDialog(new AlertDialog.Builder(activity).setTitle(tr(host?(cooperative?"Host LAN cargo co-op":match?"Host LAN match":"Host LAN driving session"):"Join LAN session")).setView(hostScroll).setPositiveButton(tr(host?"Host":"Join"),(d,w)->{
            try{
                int p=Integer.parseInt(port.getText().toString());
                if(p<1024||p>65535){editorMessage("Invalid port");return;}
                int maxPlayers=host?Integer.parseInt(capacity.getText().toString()):8;
                if(maxPlayers<1||maxPlayers>8){editorMessage("Invalid player limit");return;}
                String access=code.getText().toString();
                if(!access.isEmpty()&&!access.matches("[0-9a-fA-F]{64}")){editorMessage("Invalid room code");return;}
                beginHost.run();
                int mapChoice=cooperative?new int[]{0,2,3,4,1}[cargoRoute.getSelectedItemPosition()]:selectedMap.isChecked()?(highlandAvailable?5:1):0;
                if(host)editCommand(cooperative?"lan_host_coop":competition==1?"lan_host_duel":competition==2?"lan_host_teams":competition==3?"lan_host_service":competition==4?"lan_host_race":competition==5?"lan_host_capture":competition==6?"lan_host_slalom":"lan_host",new org.json.JSONArray().put(p).put(maxPlayers).put(mapChoice).put(advertise.isChecked()?1:0).put(access).toString());
                else editCommand("lan_join",new org.json.JSONArray().put(address.getText().toString().trim()).put(p).put(access).toString());
            }catch(NumberFormatException e){editorMessage("Invalid room settings");}
        }).setNegativeButton(tr("Cancel"),null).create());
    }

    void directRoomDialog(boolean shared,String initialAddress,int initialPort,boolean codeRequired){
        if(!joinAllowed.getAsBoolean())return;
        LinearLayout form=new LinearLayout(activity);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(12),dp(8),dp(12),dp(8));
        menuNote(form,"Trusted local network only. Do not expose the port to the Internet.");
        menuNote(form,shared?"Shared vehicle editor":"LAN driving session");
        EditText address=new EditText(activity);address.setSingleLine(true);address.setHint(tr("Host IPv4 address"));address.setText(initialAddress);
        address.setInputType(android.text.InputType.TYPE_CLASS_TEXT|android.text.InputType.TYPE_TEXT_VARIATION_URI);
        address.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(15)});form.addView(address);
        EditText port=new EditText(activity);port.setSingleLine(true);port.setInputType(android.text.InputType.TYPE_CLASS_NUMBER);port.setText(Integer.toString(initialPort));
        port.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(5)});form.addView(port);
        EditText code=new EditText(activity);code.setSingleLine(true);code.setSaveEnabled(false);code.setHint(tr("Optional invitation key (64 hex characters)"));
        code.setInputType(android.text.InputType.TYPE_CLASS_TEXT|android.text.InputType.TYPE_TEXT_VARIATION_PASSWORD);
        code.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(64)});form.addView(code);
        if(codeRequired)menuNote(form,"This discovered room reports that an invitation key is required.");
        menuNote(form,"Invitation keys are never saved in connection history.");
        ScrollView scroll=new ScrollView(activity);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(activity).setTitle(tr(shared?"Join shared editor":"Join LAN session")).setView(scroll)
            .setPositiveButton(tr("Review connection"),null).setNegativeButton(tr("Cancel"),null).create();
        secureDialog(dialog);
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            String ip=address.getText().toString().trim(),access=code.getText().toString();
            if(!RoomDirectory.validAddress(ip)){address.setError(tr("Invalid IPv4 address"));return;}
            int p;try{p=Integer.parseInt(port.getText().toString());}catch(NumberFormatException ex){port.setError(tr("Invalid port"));return;}
            if(p<1024||p>65535){port.setError(tr("Invalid port"));return;}
            if((codeRequired&&access.isEmpty())||(!access.isEmpty()&&!access.matches("[0-9a-fA-F]{64}"))){code.setError(tr("Invalid room code"));return;}
            code.setText("");dialog.dismiss();
            String summary=tr(shared?"Shared vehicle editor":"LAN driving session")+"\n"+ip+":"+p+"\n"+
                tr(access.isEmpty()?"Open room (not authenticated)":"Private room (invitation key)")+"\n"+tr("Trusted local network only. Do not expose the port to the Internet.");
            secureDialog(new AlertDialog.Builder(activity).setTitle(tr("Confirm LAN connection")).setMessage(summary).setPositiveButton(tr("Join"),(d,w)->{
                if(!joinConfirmAllowed.getAsBoolean())return;
                garage.accept(()->editCommand(shared?"shared_join":"lan_join",new org.json.JSONArray().put(ip).put(p).put(access).toString()));
            }).setNegativeButton(tr("Cancel"),null).create());
        });
    }

    void sharedEditorDialog(boolean host,boolean restore,boolean automatic){
        if(!host){directRoomDialog(true,"",27853,false);return;}
        LinearLayout form=new LinearLayout(activity);form.setOrientation(LinearLayout.VERTICAL);
        TextView note=new TextView(activity);note.setText("Trusted LAN only. Separate editing room. Edits are published explicitly. Merge independent changes by element ID, or preserve your draft before pulling a conflicting revision. The original private draft is kept until you choose to leave and keep the workspace.");form.addView(note);
        EditText ip=new EditText(activity);ip.setSingleLine(true);ip.setHint("Host IPv4");if(!host)form.addView(ip);
        EditText port=new EditText(activity);port.setInputType(android.text.InputType.TYPE_CLASS_NUMBER);port.setText("27853");form.addView(port);
        EditText code=new EditText(activity);code.setInputType(android.text.InputType.TYPE_CLASS_TEXT|android.text.InputType.TYPE_TEXT_VARIATION_PASSWORD);code.setHint("Optional 64-hex invitation key");code.setSaveEnabled(false);form.addView(code);
        if(host){
            Button generate=new Button(activity);generate.setText(tr("Generate and copy invitation"));generate.setOnClickListener(v->{String key=invitationKey();code.setText(key);copySensitive("Editor invitation",key);});form.addView(generate);
            Button prepare=new Button(activity);prepare.setText(tr("Prepare invitation before hosting"));form.addView(prepare);
            prepare.setOnClickListener(v->{
                try{
                    int p=Integer.parseInt(port.getText().toString());String access=code.getText().toString();
                    if(p<1024||p>65535){port.setError(tr("Invalid port"));return;}
                    if(!access.isEmpty()&&!access.matches("[0-9a-fA-F]{64}")){code.setError(tr("Invalid room code"));return;}
                    prepareEditor.accept(p,access);
                }catch(NumberFormatException ex){port.setError(tr("Invalid port"));}
            });
        }
        secureDialog(new AlertDialog.Builder(activity).setTitle(tr(restore?"Restore checkpoint as new room":host?"Host shared editor":"Join shared editor")).setView(form).setPositiveButton(tr(host?"Host":"Join"),(dialog,which)->{
            try{
                int p=Integer.parseInt(port.getText().toString());String access=code.getText().toString();
                if(p<1024||p>65535||(!access.isEmpty()&&!access.matches("[0-9a-fA-F]{64}")))throw new IllegalArgumentException();
                if(restore)restoreRoom.restore(p,access,automatic);
                else editCommand(host?"shared_host":"shared_join",new org.json.JSONArray().put(host?"":ip.getText().toString().trim()).put(p).put(access).toString());
            }catch(IllegalArgumentException e){editorMessage("Invalid shared editor settings");}
        }).setNegativeButton(tr("Cancel"),null).create());
    }
}
