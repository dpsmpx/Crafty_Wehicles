package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.view.View;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import com.dpsmpx.craftyvehicles.ui.CvUiStyle;
import java.util.function.Function;

// Builds UI controls and returns the draft capture callback. Applying,
// saving, navigation and lifecycle gates stay in NativeActivity.
final class SettingsPanels {
    interface Actions {void add(LinearLayout body,String key,Runnable action,boolean primary);}
    private final Activity host;
    private final Function<String,String> translate;
    private final Function<String[],String[]> labels;
    private final Actions actions;
    SettingsPanels(Activity host,Function<String,String> translate,Function<String[],String[]> labels,Actions actions){
        this.host=host;this.translate=translate;this.labels=labels;this.actions=actions;
    }
    private String tr(String value){return translate.apply(value);}
    private String[] tr(String[] value){return labels.apply(value);}
    private int dp(float v){return Math.round(v*host.getResources().getDisplayMetrics().density);}
    private void menuAction(LinearLayout body,String key,Runnable action,boolean primary){actions.add(body,key,action,primary);}
    Runnable settingsTouch(LinearLayout form,SettingsDraft transaction){
        TouchLayout original=transaction.touch;
        Spinner scheme=settingsSpinner(form,"Touch scheme",new String[]{"Two sticks","Movement stick and swipe","Classic buttons"},original.scheme);
        TextView help=new TextView(host);help.setTextColor(CvPalette.MUTED);form.addView(help);
        // Separate state lets the player try both fingers without sending input to the game.
        ControlState demo=new ControlState();
        FrameLayout sample=new FrameLayout(host);sample.setBackgroundColor(CvPalette.BACKGROUND);
        sample.setMotionEventSplittingEnabled(true);
        HudStick move=new HudStick(host,demo.movement,false),look=new HudStick(host,demo.look,true);
        move.setContentDescription(tr("Movement stick"));look.setContentDescription(tr("Camera stick"));
        sample.addView(move);sample.addView(look);form.addView(sample,new LinearLayout.LayoutParams(-1,dp(144)));
        TextView output=new TextView(host);output.setTextColor(CvPalette.TEXT);form.addView(output);
        Runnable showDrive=()->{
            ControlState.Drive d=demo.drive();
            output.setText(d.brake?tr("Brake"):tr("Drive power")+" "+Math.round(d.throttle*100)+"%     "+
                tr("Steering input")+" "+Math.round(-d.steer*100)+"%");
        };
        move.onPreview(showDrive);
        CheckBox fine=settingsCheck(form,"Precise movement stick",original.preciseDrive);
        CheckBox brake=settingsCheck(form,"Brake when you release or center the movement stick",original.brakeOnRelease);
        CheckBox mirror=settingsCheck(form,"Mirror touch layout",original.mirrored);
        class Preview implements Runnable {
            SeekBar size,opacity,zone,speed;
            TouchLayout draft(){
                return original.withStyle(size.getProgress()+85,opacity.getProgress()+35,mirror.isChecked())
                    .withInput(scheme.getSelectedItemPosition(),zone.getProgress(),speed.getProgress()+25)
                    .withDrive(fine.isChecked(),brake.isChecked());
            }
            public void run(){
                TouchLayout draft=draft();
                boolean buttons=draft.scheme==TouchLayout.BUTTONS;
                fine.setEnabled(!buttons);brake.setEnabled(!buttons);
                output.setVisibility(buttons?View.GONE:View.VISIBLE);
                zone.setEnabled(!buttons);sample.setVisibility(buttons?View.GONE:View.VISIBLE);
                look.setVisibility(draft.scheme==TouchLayout.DUAL?View.VISIBLE:View.GONE);
                help.setText(tr(buttons?"Use buttons to drive and swipe to look around.":
                    draft.scheme==TouchLayout.DUAL?"Try both sticks here. Blue drives, gold aims. Drag from Fire to adjust aim, release to shoot.":
                    "Try the blue stick here. Swipe to aim in play. Drag from Fire to adjust aim, release to shoot."));
                int side=Math.min(dp(144),ControlPlacement.stickBase(draft.preferredWidth(dp(56))));
                if(sample.getWidth()>0)side=Math.min(side,sample.getWidth()/2);
                for(HudStick stick:new HudStick[]{move,look}){
                    int edge=((stick==move)!=draft.mirrored)?android.view.Gravity.LEFT:android.view.Gravity.RIGHT;
                    stick.setLayoutParams(new FrameLayout.LayoutParams(side,side,android.view.Gravity.CENTER_VERTICAL|edge));
                    stick.style(draft,false);
                }
                showDrive.run();
            }
        }
        Preview refresh=new Preview();
        refresh.size=settingsSlider(form,"Touch target size",85,150,original.size,refresh);
        refresh.opacity=settingsSlider(form,"Touch opacity",35,100,original.opacity,refresh);
        refresh.zone=settingsSlider(form,"Stick dead zone",0,40,original.deadzone,refresh);
        refresh.speed=settingsSlider(form,"Touch camera sensitivity",25,200,original.sensitivity,refresh);
        menuNote(form,"Move and resize sticks and buttons with Edit control layout during a run.");
        sample.addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob)->{if(r-l!=or-ol)refresh.run();});
        scheme.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener(){
            public void onItemSelected(AdapterView<?> parent,View v,int position,long id){refresh.run();}
            public void onNothingSelected(AdapterView<?> parent){}
        });
        fine.setOnCheckedChangeListener((b,v)->refresh.run());
        brake.setOnCheckedChangeListener((b,v)->refresh.run());
        mirror.setOnCheckedChangeListener((b,v)->refresh.run());
        refresh.run();return ()->transaction.touch=refresh.draft();
    }

    Runnable settingsGraphics(LinearLayout form,SettingsDraft transaction,RenderActual actual){
        GraphicsSettings current=transaction.graphics;
        menuNote(form,"Last measured rendering configuration (applied settings)");
        if(actual==null)menuNote(form,"Waiting for game status");
        else{
            menuNote(form,tr("Render resolution")+": "+actual.width+" × "+actual.height+" | "+tr("Requested scale")+": "+actual.scale+"%");
            menuNote(form,"MSAA "+actual.samples+" / "+actual.requestedSamples+" | FXAA "+tr(actual.fxaa?"On":"Off")+" | "+tr("Surface texture")+" "+tr(actual.texture?"On":"Off"));
            menuNote(form,tr("Display refresh rate")+": "+(actual.displayHz>0?actual.displayHz+" Hz":"—")+" | "+tr("Scene brightness")+": "+actual.brightness+"%");
            menuNote(form,tr("VSync request")+": "+tr(actual.swapAccepted?"Accepted":"Unavailable")+" | "+tr(actual.fallback()?"Rendering fallback active":"No rendering fallback reported"));
        }
        final int[] caps={0,30,60,90,120,144};
        Spinner limit=settingsSpinner(form,"FPS limit",new String[]{"Unlimited","30","60","90","120","144"},indexOf(caps,transaction.fpsCap));
        CheckBox sync=settingsCheck(form,"Request VSync",transaction.vsync);
        String[] names={"Economy","Balanced","Base quality","High quality","Maximum quality","Custom quality"};
        Spinner preset=new Spinner(host);preset.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,tr(names)));
        int match=current.matchingPreset();preset.setSelection(match<0?GraphicsSettings.CUSTOM:match);form.addView(preset);
        TextView scaleLabel=new TextView(host);form.addView(scaleLabel);
        SeekBar scale=new SeekBar(host);scale.setMax(50);scale.setProgress(current.scale-50);form.addView(scale);
        CheckBox linear=new CheckBox(host);linear.setText(tr("Linear upscaling"));linear.setChecked(current.linear);form.addView(linear);
        CheckBox material=new CheckBox(host);material.setText(tr("Procedural material detail"));material.setChecked(current.material);form.addView(material);
        CheckBox spring=new CheckBox(host);spring.setText(tr("Detailed coil springs"));spring.setChecked(current.coil);form.addView(spring);
        CheckBox fxaa=new CheckBox(host);fxaa.setText(tr("FXAA anti-aliasing"));fxaa.setChecked(current.fxaa);form.addView(fxaa);
        CheckBox texture=new CheckBox(host);texture.setText(tr("Surface texture"));texture.setChecked(current.texture);form.addView(texture);
        TextView vegetationLabel=new TextView(host);vegetationLabel.setText(tr("Vegetation quality"));form.addView(vegetationLabel);
        Spinner vegetation=new Spinner(host);vegetation.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,
            tr(new String[]{"Vegetation off","Vegetation automatic","Vegetation full"})));
        vegetation.setSelection(current.vegetation);form.addView(vegetation);
        menuNote(form,"Map editor always shows vegetation. Video exports use automatic vegetation.");
        CheckBox models=settingsCheck(form,"Detailed part models (experimental)",current.models);
        menuNote(form,"Detailed models: local garage, driving, LAN and new replays. Old replays use legacy geometry.");
        TextView msaaLabel=new TextView(host);msaaLabel.setText(tr("Multisample anti-aliasing"));form.addView(msaaLabel);
        Spinner msaa=new Spinner(host);msaa.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,tr(new String[]{"MSAA off","MSAA 2x","MSAA 4x"})));
        msaa.setSelection(current.msaa==4?2:current.msaa==2?1:0);form.addView(msaa);
        TextView msaaHelp=new TextView(host);msaaHelp.setText(tr("MSAA depends on GPU support. Actual samples are shown in diagnostics."));form.addView(msaaHelp);
        final int[] samples={0,2,4};
        TextView brightnessLabel=new TextView(host);form.addView(brightnessLabel);
        SeekBar brightness=new SeekBar(host);brightness.setMax(40);brightness.setProgress(current.brightness-80);form.addView(brightness);
        brightnessLabel.setText(tr("Scene brightness")+": "+current.brightness+"%");
        brightness.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onProgressChanged(SeekBar bar,int progress,boolean user){brightnessLabel.setText(tr("Scene brightness")+": "+(progress+80)+"%");}
            public void onStartTrackingTouch(SeekBar bar){}
            public void onStopTrackingTouch(SeekBar bar){}
        });
        final boolean[] loading={false};
        Runnable refresh=()->{
            scaleLabel.setText(tr("3D resolution scale")+": "+(scale.getProgress()+50)+"%");
            if(!loading[0]){
                int m=new GraphicsSettings(scale.getProgress()+50,linear.isChecked(),material.isChecked(),spring.isChecked(),fxaa.isChecked(),texture.isChecked(),brightness.getProgress()+80,samples[msaa.getSelectedItemPosition()]).matchingPreset();
                preset.setSelection(m<0?GraphicsSettings.CUSTOM:m);
            }
        };
        scale.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onProgressChanged(SeekBar bar,int progress,boolean user){if(user)refresh.run();else scaleLabel.setText(tr("3D resolution scale")+": "+(progress+50)+"%");}
            public void onStartTrackingTouch(SeekBar bar){}
            public void onStopTrackingTouch(SeekBar bar){}
        });
        linear.setOnCheckedChangeListener((b,v)->refresh.run());material.setOnCheckedChangeListener((b,v)->refresh.run());spring.setOnCheckedChangeListener((b,v)->refresh.run());fxaa.setOnCheckedChangeListener((b,v)->refresh.run());texture.setOnCheckedChangeListener((b,v)->refresh.run());
        msaa.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){
            public void onItemSelected(android.widget.AdapterView<?> parent,View item,int position,long id){refresh.run();}
            public void onNothingSelected(android.widget.AdapterView<?> parent){}
        });
        // Preset selection is staged. Explicit load avoids overwriting manual controls.
        Button load=new Button(host);load.setText(tr("Load graphics preset"));CvUiStyle.button(load,dp(8),dp(1),255,false,false);
        form.addView(load);load.setOnClickListener(v->{
            int i=preset.getSelectedItemPosition();if(i<0||i>GraphicsSettings.MAXIMUM)return;
            Runnable applyPreset=()->{
                GraphicsSettings q=GraphicsSettings.preset(i);loading[0]=true;
                scale.setProgress(q.scale-50);linear.setChecked(q.linear);material.setChecked(q.material);spring.setChecked(q.coil);fxaa.setChecked(q.fxaa);texture.setChecked(q.texture);msaa.setSelection(q.msaa==4?2:q.msaa==2?1:0);
                loading[0]=false;refresh.run();
            };
            if(i==GraphicsSettings.MAXIMUM)new AlertDialog.Builder(host).setTitle(tr("Maximum quality")).setMessage(tr("Maximum quality adds GPU work and may reduce FPS. Load this preset?")).setPositiveButton(tr("Apply"),(d,w)->applyPreset.run()).setNegativeButton(tr("Cancel"),(d,w)->refresh.run()).show();
            else applyPreset.run();
        });
        TextView help=new TextView(host);help.setText(tr("Graphics changes affect the 3D view only; physics and touch UI stay unchanged. Choose a preset and load it, or adjust settings manually."));form.addView(help);
        refresh.run();
        return ()->{
            transaction.graphics=new GraphicsSettings(scale.getProgress()+50,linear.isChecked(),material.isChecked(),spring.isChecked(),fxaa.isChecked(),texture.isChecked(),brightness.getProgress()+80,samples[msaa.getSelectedItemPosition()],models.isChecked(),vegetation.getSelectedItemPosition());
            transaction.fpsCap=caps[limit.getSelectedItemPosition()];transaction.vsync=sync.isChecked();
        };
    }

    Runnable settingsControllers(LinearLayout body,SettingsDraft d,Runnable controllers){
        CheckBox external=settingsCheck(body,"Keyboard and gamepad",d.external),stick=settingsCheck(body,"Left stick controls throttle",d.stickThrottle);
        SeekBar dead=settingsSlider(body,"Gamepad dead zone",0,40,d.deadzone);
        String[] curves={"Linear response","Precise response","Strong response"};
        Spinner steering=settingsSpinner(body,"Steering response",curves,d.steeringCurve),throttle=settingsSpinner(body,"Throttle response",curves,d.throttleCurve);
        CheckBox invert=settingsCheck(body,"Invert analog steering",d.invertSteering);
        menuNote(body,"Response curves change analog inputs only. Digital controls retain full travel.");
        menuAction(body,"Connected controllers",controllers,false);
        CheckBox camera=settingsCheck(body,"Right stick camera",d.cameraStick);
        SeekBar sensitivity=settingsSlider(body,"Camera sensitivity",25,200,d.cameraSensitivity);
        Spinner axes=settingsSpinner(body,"Right stick axes",new String[]{"Automatic axis pair","Z / RZ","RX / RY"},d.cameraAxes);
        CheckBox ix=settingsCheck(body,"Invert camera horizontal",d.invertX),iy=settingsCheck(body,"Invert camera vertical",d.invertY);
        CheckBox signed=settingsCheck(body,"Signed trigger range (only if resting at minimum)",d.signedTriggers);
        menuNote(body,"Default keys: WASD / arrows, Space brake, F/R pulse, E/Q gears. Editor: R rotate, G grid, Page Up/Down layers, Delete erase, Ctrl+Z/Y undo/redo.");
        return ()->{
            d.external=external.isChecked();d.stickThrottle=stick.isChecked();d.deadzone=dead.getProgress();
            d.steeringCurve=AxisProfile.sanitizeCurve(steering.getSelectedItemPosition());d.throttleCurve=AxisProfile.sanitizeCurve(throttle.getSelectedItemPosition());d.invertSteering=invert.isChecked();
            d.cameraStick=camera.isChecked();d.cameraSensitivity=sensitivity.getProgress()+25;d.cameraAxes=AxisProfile.sanitize(axes.getSelectedItemPosition());
            d.invertX=ix.isChecked();d.invertY=iy.isChecked();d.signedTriggers=signed.isChecked();
        };
    }

    Runnable settingsAudio(LinearLayout body,SettingsDraft d){
        CheckBox sound=settingsCheck(body,"Game sound",d.sound);
        SeekBar volume=settingsSlider(body,"Sound volume",0,100,d.volume);
        String[] languages={"system","en","ru"};
        Spinner lang=settingsSpinner(body,"Language",new String[]{"System language","English","Русский"},"en".equals(d.language)?1:"ru".equals(d.language)?2:0);
        menuNote(body,"Language and sound change when settings are applied.");
        return ()->{d.sound=sound.isChecked();d.volume=volume.getProgress();d.language=languages[lang.getSelectedItemPosition()];};
    }

    Runnable settingsReplays(LinearLayout body,SettingsDraft d){
        CheckBox automatic=settingsCheck(body,"Automatically record local runs",d.replayAuto);
        CheckBox lanAutomatic=settingsCheck(body,"Automatically record LAN matches",d.replayLanAuto);
        menuNote(body,"LAN recordings are stored locally. One automatic fragment per round; unfinished fragments are retained.");
        TextView label=new TextView(host);body.addView(label);
        SeekBar count=new SeekBar(host);count.setMax(ReplayStore.MAX_LIMIT-1);count.setProgress(d.replayLimit-1);count.setMinimumHeight(dp(48));body.addView(count);
        label.setText(tr("Recent replay limit")+": "+d.replayLimit);
        count.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onProgressChanged(SeekBar bar,int v,boolean user){label.setText(tr("Recent replay limit")+": "+(v+1));}
            public void onStartTrackingTouch(SeekBar bar){}public void onStopTrackingTouch(SeekBar bar){}
        });
        menuNote(body,"A lower limit removes oldest ordinary recordings only after the next successful save. Favorites are protected.");
        menuNote(body,"Recorded scenes, terrain, synthesized sound and available objective state. Older recordings may lack terrain or objectives.");
        return ()->{d.replayAuto=automatic.isChecked();d.replayLanAuto=lanAutomatic.isChecked();d.replayLimit=count.getProgress()+1;};
    }

    Runnable settingsDiagnostics(LinearLayout body,SettingsDraft d,Runnable diagnostics){
        CheckBox detail=settingsCheck(body,"Extended diagnostics",d.extended);
        CheckBox counter=settingsCheck(body,"Show FPS overlay",d.showFps);
        menuNote(body,"Actual GPU samples and rendering fallback are shown in the diagnostic report.");
        menuNote(body,"Recording and game status remain visible when FPS is hidden.");
        menuAction(body,"Diagnostics and benchmark",diagnostics,false);
        return ()->{d.extended=detail.isChecked();d.showFps=counter.isChecked();};
    }

    private CheckBox settingsCheck(LinearLayout body,String key,boolean checked){
        CheckBox field=new CheckBox(host);field.setText(tr(key));field.setChecked(checked);field.setMinHeight(dp(48));body.addView(field);return field;
    }
    private Spinner settingsSpinner(LinearLayout body,String key,String[] labels,int selected){
        menuNote(body,key);Spinner field=new Spinner(host);field.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,tr(labels)));
        field.setMinimumHeight(dp(48));field.setSelection(Math.max(0,Math.min(selected,labels.length-1)));body.addView(field);return field;
    }
    private static int indexOf(int[] values,int target){for(int i=0;i<values.length;i++)if(values[i]==target)return i;return 0;}
    private SeekBar settingsSlider(LinearLayout body,String key,int min,int max,int value){
        return settingsSlider(body,key,min,max,value,null);
    }
    private SeekBar settingsSlider(LinearLayout body,String key,int min,int max,int value,Runnable changed){
        TextView label=new TextView(host);label.setTextColor(CvPalette.MUTED);body.addView(label);
        SeekBar field=new SeekBar(host);field.setMax(max-min);field.setProgress(value-min);field.setMinimumHeight(dp(48));body.addView(field);
        label.setText(tr(key)+": "+(field.getProgress()+min)+"%");
        field.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onProgressChanged(SeekBar b,int v,boolean user){label.setText(tr(key)+": "+(v+min)+"%");
                if(changed!=null)changed.run();
            }
            public void onStartTrackingTouch(SeekBar b){}
            public void onStopTrackingTouch(SeekBar b){}
        });return field;
    }

    private void menuNote(LinearLayout body,String key){
        TextView note=new TextView(host);note.setText(tr(key));note.setTextColor(CvPalette.MUTED);
        note.setTextSize(14);note.setPadding(dp(4),dp(6),dp(4),dp(6));body.addView(note);
    }
}
