package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.view.*;
import android.widget.*;
import java.util.function.*;

// UI-thread presentation. Storage, GL, replay generations, recording,
// playback, document picker and worker ownership remain in NativeActivity.
final class ReplayDialogs {
    interface Rows {void add(LinearLayout body,String left,Runnable first,String right,Runnable second);}
    interface Actions {void add(LinearLayout body,String key,Runnable action,boolean primary);}
    interface VideoLaunch {void launch(ReplayVideoPlan plan,AlertDialog dialog);}
    private final Activity activity;
    private final Function<String,String> translate;
    private final BiConsumer<LinearLayout,String> note;
    private final Rows rows;
    private final Actions actions;
    ReplayDialogs(Activity activity,Function<String,String> translate,BiConsumer<LinearLayout,String> note,Rows rows,Actions actions){
        this.activity=activity;this.translate=translate;this.note=note;this.rows=rows;this.actions=actions;
    }
    private String tr(String s){return translate.apply(s);}
    private int dp(float v){return Math.round(v*activity.getResources().getDisplayMetrics().density);}
    private void menuNote(LinearLayout body,String value){note.accept(body,value);}
    private void menuRow(LinearLayout body,String left,Runnable first,String right,Runnable second){rows.add(body,left,first,right,second);}
    private void menuAction(LinearLayout body,String key,Runnable action,boolean primary){actions.add(body,key,action,primary);}
    void recording(ReplayStatus s,String replaySaveError,int checkpointFrames,String checkpointError,Runnable start,Runnable stop,Runnable retry){
        String message=s==null?tr("Waiting for game status"):s.active()?"REC "+ReplayStatus.clock(s.duration)+" · "+s.count+" "+tr("Scene samples"):s.pending()?tr("Replay awaiting save"):tr("Recording stopped");
        if(!replaySaveError.isEmpty())message+="\n"+tr(replaySaveError);
        if(s!=null&&s.active())message+="\n"+tr("Checkpoint samples")+": "+checkpointFrames+" / "+s.count;
        if(!checkpointError.isEmpty())message+="\n"+tr(checkpointError);
        AlertDialog.Builder dialog=new AlertDialog.Builder(activity).setTitle(tr("Replay recording")).setMessage(message).setNegativeButton(tr("Close"),null);
        if(s!=null&&s.active())dialog.setPositiveButton(tr("Stop recording"),(d,w)->stop.run());
        else if(s!=null&&s.pending())dialog.setPositiveButton(tr("Retry save"),(d,w)->{retry.run();});
        else dialog.setPositiveButton(tr("Start fragment recording"),(d,w)->start.run());
        dialog.show();
    }
    void library(ReplayStore store,Consumer<String> document,Runnable recover,Consumer<ReplayStore.Entry> watch,
        Consumer<String> share,Consumer<ReplayStore.Entry> video,Predicate<ReplayStore.Entry> favorite,Predicate<String> remove,Runnable refresh){
        ReplayLibraryModel model=new ReplayLibraryModel(store.entries(),java.util.Locale.getDefault(),java.util.TimeZone.getDefault());
        LinearLayout body=new LinearLayout(activity);body.setOrientation(LinearLayout.VERTICAL);body.setPadding(dp(8),dp(8),dp(8),dp(8));
        menuNote(body,tr("Replay library")+" · "+model.count+" · "+ReplayLibraryModel.size(model.totalBytes));
        menuNote(body,"Recorded scenes, terrain, synthesized sound and available objective state. Older recordings may lack terrain or objectives.");
        if(model.count==0)menuNote(body,"No saved replays");
        AlertDialog[] holder={null};
        menuRow(body,"Import replay file",()->{holder[0].dismiss();document.accept(null);},
            "Recover completed replays",()->{holder[0].dismiss();recover.run();});
        for(boolean favoriteGroup:new boolean[]{true,false}){
            java.util.List<ReplayStore.Entry> group=model.group(favoriteGroup);
            if(!group.isEmpty())menuNote(body,favoriteGroup?"Favorites":"Recent replays");
            for(ReplayStore.Entry e:group){
                menuNote(body,model.metadata(e));
                menuNote(body,tr(e.automatic?"Automatic run":"Manual fragment")+" · "+e.count+" "+tr("Scene samples")+" · "+tr("Missed sample intervals")+": "+e.missed);
                menuRow(body,"Watch replay",()->{holder[0].dismiss();watch.accept(e);},
                    "Export replay file",()->{holder[0].dismiss();document.accept(e.id);});
                menuRow(body,"Share replay file",()->{holder[0].dismiss();share.accept(e.id);},
                    "Export replay video",()->{holder[0].dismiss();video.accept(e);});
                menuRow(body,e.favorite?"Remove from favorites":"Add to favorites",()->{
                    boolean ok=favorite.test(e);if(!ok)Toast.makeText(activity,tr("Could not save replay"),Toast.LENGTH_SHORT).show();
                    holder[0].dismiss();refresh.run();
                },"Delete",()->new AlertDialog.Builder(activity).setMessage(tr(e.favorite?"Delete this favorite replay permanently?":"Delete this replay permanently?"))
                    .setPositiveButton(tr("Delete"),(d,w)->{if(!remove.test(e.id))Toast.makeText(activity,tr("Could not delete replay"),Toast.LENGTH_SHORT).show();holder[0].dismiss();refresh.run();})
                    .setNegativeButton(tr("Cancel"),null).show());
            }
        }
        ScrollView scroll=new ScrollView(activity);scroll.addView(body);
        holder[0]=new AlertDialog.Builder(activity).setTitle(tr("Replay library")).setView(scroll).setPositiveButton(tr("Close"),null).create();
        holder[0].show();
    }
    private Spinner videoChoice(LinearLayout body,String label,String[] values,int selected){
        menuNote(body,label);Spinner choice=new Spinner(activity);
        ArrayAdapter<String> adapter=new ArrayAdapter<>(activity,android.R.layout.simple_spinner_item,values);
        adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        choice.setAdapter(adapter);choice.setSelection(selected);body.addView(choice);return choice;
    }
    private CheckBox videoFlag(LinearLayout body,String label,boolean checked){
        CheckBox flag=new CheckBox(activity);flag.setText(tr(label));flag.setChecked(checked);body.addView(flag);return flag;
    }
    void video(ReplayStore.Entry entry,ReplayCameraPath cameraDraft,GraphicsSettings current,BooleanSupplier russian,BooleanSupplier allowed,VideoLaunch launch){
        LinearLayout body=new LinearLayout(activity);body.setOrientation(LinearLayout.VERTICAL);body.setPadding(dp(12),dp(8),dp(12),dp(8));
        menuNote(body,"Maximum clip: 120 seconds. Optional recorded objective HUD.");
        CheckBox includeHud=videoFlag(body,"Include recorded objective HUD",false);

        CheckBox useDirector=videoFlag(body,tr("Director camera path")+" ("+cameraDraft.size()+")",false);
        useDirector.setEnabled(cameraDraft.size()>0);
        Spinner container=videoChoice(body,"Video format",new String[]{"MP4 / H.264","MP4 / HEVC","WebM / VP8"},0);
        CheckBox includeAudio=videoFlag(body,"Include recorded sound (AAC / Opus)",true);
        menuNote(body,"HEVC and WebM with Opus require Android 10 or later.");
        container.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){
            @Override public void onItemSelected(android.widget.AdapterView<?> parent,View view,int position,long id){
                boolean unsupported=position==ReplayVideoPlan.WEBM&&android.os.Build.VERSION.SDK_INT<29;
                if(unsupported)includeAudio.setChecked(false);
                includeAudio.setEnabled(!unsupported);
                includeAudio.setText(tr(position==ReplayVideoPlan.WEBM?"Include recorded sound (Opus)":"Include recorded sound (AAC)"));
            }
            @Override public void onNothingSelected(android.widget.AdapterView<?> parent){}
        });
        Spinner resolution=videoChoice(body,"Resolution",new String[]{"640 × 360","1280 × 720","1920 × 1080"},1);
        Spinner rate=videoChoice(body,"Video FPS",new String[]{"24","30","60"},1);
        Spinner quality=videoChoice(body,"Video bitrate",new String[]{"2 Mbps","4 Mbps","8 Mbps"},1);
        menuNote(body,"Export graphics — independent of game settings");
        CheckBox models=videoFlag(body,"Detailed export models",current.models);
        CheckBox material=videoFlag(body,"Export material detail",current.material);
        CheckBox texture=videoFlag(body,"Export textures",current.texture);
        CheckBox coil=videoFlag(body,"Export coil springs",current.coil);
        CheckBox fxaa=videoFlag(body,"FXAA anti-aliasing",current.fxaa);
        Spinner msaa=videoChoice(body,"Export MSAA",new String[]{"Off","2×","4×"},current.msaa==4?2:current.msaa==2?1:0);
        menuNote(body,"Export brightness (80–120%)");
        SeekBar brightness=new SeekBar(activity);brightness.setMax(40);brightness.setProgress(current.brightness-80);body.addView(brightness);
        menuNote(body,"Start time (seconds)");EditText start=new EditText(activity);
        start.setSingleLine(true);start.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL);start.setText("0");body.addView(start);
        menuNote(body,"End time (seconds)");EditText end=new EditText(activity);
        end.setSingleLine(true);end.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL);
        end.setText(ReplayVideoPlan.seconds(Math.min(entry.duration,ReplayVideoPlan.MAX_DURATION)));body.addView(end);
        ScrollView scroll=new ScrollView(activity);scroll.addView(body);
        AlertDialog dialog=new AlertDialog.Builder(activity).setTitle(tr("Export replay video")).setView(scroll).setNegativeButton(tr("Cancel"),null).setPositiveButton(tr("Export"),null).create();
        dialog.setOnShowListener(d->dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            ReplayVideoPlan plan;
            try{plan=new ReplayVideoPlan(resolution.getSelectedItemPosition(),rate.getSelectedItemPosition(),quality.getSelectedItemPosition(),
                ReplayVideoPlan.parseSeconds(start.getText().toString()),ReplayVideoPlan.parseSeconds(end.getText().toString()),entry.duration,includeAudio.isChecked(),
                container.getSelectedItemPosition(),new int[]{0,2,4}[msaa.getSelectedItemPosition()],80+brightness.getProgress(),
                fxaa.isChecked(),material.isChecked(),texture.isChecked(),models.isChecked(),coil.isChecked(),useDirector.isChecked()?cameraDraft:ReplayCameraPath.EMPTY,includeHud.isChecked(),russian.getAsBoolean());}
            catch(RuntimeException ex){Toast.makeText(activity,tr("Invalid video range or settings"),Toast.LENGTH_LONG).show();return;}
            if(!allowed.getAsBoolean())return;
            if(ReplayVideoExporter.encoder(plan)==null){
                Toast.makeText(activity,tr("Selected video codec or settings are unavailable"),Toast.LENGTH_LONG).show();return;
            }
            if(plan.audio&&ReplayAudioExport.encoder(plan)==null){
                Toast.makeText(activity,tr("Selected audio codec unavailable. Disable sound or change format."),Toast.LENGTH_LONG).show();return;
            }
            launch.launch(plan,dialog);
        }));
        dialog.show();
    }
    void director(ReplayCameraPath snapshot,boolean directorPreview,Runnable capture,Runnable toggle,LongConsumer seek,
        BiConsumer<ReplayCameraPath,Runnable> save,Runnable reopen){
        LinearLayout body=new LinearLayout(activity);body.setOrientation(LinearLayout.VERTICAL);body.setPadding(dp(8),dp(8),dp(8),dp(8));
        menuNote(body,"Set free camera, seek, then capture keys. Paths are saved automatically for this replay.");
        AlertDialog[] holder={null};
        if(!directorPreview)menuAction(body,"Capture camera key",()->{holder[0].dismiss();capture.run();},true);
        if(snapshot.size()>0){
            menuAction(body,directorPreview?"Stop director preview":"Preview director path",()->{
                toggle.run();holder[0].dismiss();
            },true);
            for(int i=0;i<snapshot.size();i++){
                final int key=i;final long time=snapshot.time(i);
                menuRow(body,ReplayStatus.clock(time),()->{seek.accept(time);holder[0].dismiss();},
                    "Delete",()->{holder[0].dismiss();save.accept(snapshot.remove(key),reopen);});
            }
            menuAction(body,"Clear camera path",()->new AlertDialog.Builder(activity).setMessage(tr("Clear camera path?"))
                .setPositiveButton(tr("Delete"),(d,w)->{holder[0].dismiss();save.accept(ReplayCameraPath.EMPTY,null);})
                .setNegativeButton(tr("Cancel"),null).show(),false);
        }
        ScrollView scroll=new ScrollView(activity);scroll.addView(body);
        holder[0]=new AlertDialog.Builder(activity).setTitle(tr("Director camera path")).setView(scroll).setPositiveButton(tr("Close"),null).create();
        holder[0].show();
    }
}
