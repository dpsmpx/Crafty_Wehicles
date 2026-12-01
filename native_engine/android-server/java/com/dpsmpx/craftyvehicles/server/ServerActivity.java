package com.dpsmpx.craftyvehicles.server;

import android.Manifest;
import android.app.*;
import android.content.*;
import android.content.pm.PackageManager;
import android.os.*;
import android.text.InputType;
import android.view.View;
import android.widget.*;

public final class ServerActivity extends Activity {
    private final Handler main=new Handler(Looper.getMainLooper());
    private ServerService service;
    private boolean bound;
    private TextView status;
    private EditText port,capacity,grace,player;
    private Spinner mode;
    private CheckBox lan,discover;
    private Button start,stop,lock,unlock,kick,history;
    private final Runnable refresh=new Runnable(){
        @Override public void run(){
            int state=service==null?ServerService.IDLE:service.state();
            boolean idle=service!=null&&state==ServerService.IDLE;
            boolean running=state==ServerService.RUNNING;
            status.setText(service==null?"Connecting to local service":service.status());
            start.setEnabled(idle);stop.setEnabled(state==ServerService.STARTING||running);
            lock.setEnabled(running);unlock.setEnabled(running);kick.setEnabled(running);history.setEnabled(running);
            port.setEnabled(idle);capacity.setEnabled(idle&&mode.getSelectedItemPosition()<2);
            grace.setEnabled(idle);mode.setEnabled(idle);lan.setEnabled(idle);discover.setEnabled(idle&&lan.isChecked());
            main.postDelayed(this,500);
        }
    };
    private final ServiceConnection connection=new ServiceConnection(){
        @Override public void onServiceConnected(ComponentName name,IBinder binder){service=((ServerService.LocalBinder)binder).service();}
        @Override public void onServiceDisconnected(ComponentName name){service=null;}
    };
    private EditText field(LinearLayout layout,String label,String initial){
        TextView caption=new TextView(this);caption.setText(label);layout.addView(caption);
        EditText edit=new EditText(this);edit.setSingleLine(true);edit.setInputType(InputType.TYPE_CLASS_NUMBER);edit.setText(initial);layout.addView(edit);return edit;
    }
    private Button button(LinearLayout layout,String text,View.OnClickListener action){
        Button b=new Button(this);b.setText(text);b.setOnClickListener(action);layout.addView(b);return b;
    }
    @Override public void onCreate(Bundle saved){
        super.onCreate(saved);
        ScrollView scroll=new ScrollView(this);LinearLayout content=new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);int padding=(int)(16*getResources().getDisplayMetrics().density);content.setPadding(padding,padding,padding,padding);
        scroll.addView(content);setContentView(scroll);
        TextView title=new TextView(this);title.setText("Crafty Vehicles Server");title.setTextSize(24);content.addView(title);
        TextView note=new TextView(this);note.setText("Trusted LAN only. No account authentication or encryption. Do not expose the port to the Internet. Running with the screen off may consume battery.");content.addView(note);
        mode=new Spinner(this);mode.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,new String[]{"Sandbox","Cargo co-op","Duel","Teams 2x2","Service duel"}));content.addView(mode);
        port=field(content,"TCP port (1024–65535)","27851");
        capacity=field(content,"Player limit (1–8; match modes use fixed capacity)","8");
        grace=field(content,"Reconnect grace seconds (0–30)","30");
        lan=new CheckBox(this);lan.setText("Allow connections from trusted LAN (all IPv4 interfaces)");content.addView(lan);
        discover=new CheckBox(this);discover.setText("Advertise room by UDP");content.addView(discover);
        start=button(content,"Start server",v->startRoom());
        stop=button(content,"Stop server",v->{if(service!=null)service.stopRoom("Stopped");});
        status=new TextView(this);status.setTextIsSelectable(true);status.setTextSize(14);content.addView(status);
        lock=button(content,"Lock admission",v->{if(service!=null)service.admin(0,0);});
        unlock=button(content,"Unlock admission",v->{if(service!=null)service.admin(1,0);});
        player=field(content,"Player ID to remove","");
        kick=button(content,"Remove player",v->{
            try{
                int id=Integer.parseInt(player.getText().toString());
                if(id<1||id>1000000)throw new NumberFormatException();
                new AlertDialog.Builder(this).setMessage("Remove player #"+id+" without reconnect reservation?")
                    .setPositiveButton("Remove",(d,w)->{if(service!=null)service.admin(2,id);}).setNegativeButton("Cancel",null).show();
            }catch(NumberFormatException e){Toast.makeText(this,"Invalid player ID",Toast.LENGTH_SHORT).show();}
        });
        history=button(content,"Copy latest match history (JSONL)",v->{
            if(service!=null)service.history(text->{
                if(isFinishing()||isDestroyed())return;
                if(text.isEmpty()){Toast.makeText(this,"No completed matches",Toast.LENGTH_SHORT).show();return;}
                getSystemService(android.content.ClipboardManager.class).setPrimaryClip(ClipData.newPlainText("Server history",text));
                Toast.makeText(this,"History copied",Toast.LENGTH_SHORT).show();
            });
        });
        TextView journal=new TextView(this);journal.setText("Completed matches are appended to private app storage: matches.jsonl. Copy exports the current room's latest 16 records.");content.addView(journal);
        if(Build.VERSION.SDK_INT>=33&&checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)!=PackageManager.PERMISSION_GRANTED)
            requestPermissions(new String[]{Manifest.permission.POST_NOTIFICATIONS},75);
    }
    private void startRoom(){
        if(service==null||service.state()!=ServerService.IDLE)return;
        try{
            int p=Integer.parseInt(port.getText().toString()),c=Integer.parseInt(capacity.getText().toString()),g=Integer.parseInt(grace.getText().toString());
            int m=mode.getSelectedItemPosition();
            if(m>=2)c=m==3?4:2;
            if(p<1024||p>65535||c<1||c>8||g<0||g>30)throw new NumberFormatException();
            Intent intent=new Intent(this,ServerService.class).setAction(ServerService.START).putExtra("port",p).putExtra("capacity",c).putExtra("grace",g)
                .putExtra("mode",m).putExtra("lan",lan.isChecked()).putExtra("discover",discover.isChecked());
            if(Build.VERSION.SDK_INT>=26)startForegroundService(intent);else startService(intent);
        }catch(NumberFormatException e){Toast.makeText(this,"Invalid server settings",Toast.LENGTH_SHORT).show();}
        catch(RuntimeException e){Toast.makeText(this,"Unable to start foreground server",Toast.LENGTH_LONG).show();}
    }
    @Override protected void onStart(){
        super.onStart();bound=bindService(new Intent(this,ServerService.class),connection,BIND_AUTO_CREATE);main.post(refresh);
    }
    @Override protected void onStop(){
        main.removeCallbacks(refresh);if(bound){unbindService(connection);bound=false;}service=null;super.onStop();
    }
}
