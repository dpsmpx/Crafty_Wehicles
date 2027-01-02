package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.widget.*;
import java.util.function.*;

// UI-thread mission and convoy presentation. NativeActivity retains command,
// current HUD, mode predicates, lifecycle and JNI ownership.
final class GameplayDialogs {
    private final Activity activity;
    private final Function<String,String> translate;
    private final Function<String[],String[]> labels;
    private final BooleanSupplier gameAllowed,convoyAllowed,mapMode,startAllowed,previewAllowed;
    private final Supplier<HudState> hud;
    private final Runnable clear,start,replays,sandbox;
    private final BiConsumer<String,String> command;

    GameplayDialogs(Activity activity,Function<String,String> translate,Function<String[],String[]> labels,
        BooleanSupplier gameAllowed,BooleanSupplier convoyAllowed,BooleanSupplier mapMode,
        BooleanSupplier startAllowed,BooleanSupplier previewAllowed,Supplier<HudState> hud,
        Runnable clear,BiConsumer<String,String> command,Runnable start,Runnable replays,Runnable sandbox){
        this.activity=activity;this.translate=translate;this.labels=labels;
        this.gameAllowed=gameAllowed;this.convoyAllowed=convoyAllowed;this.mapMode=mapMode;
        this.startAllowed=startAllowed;this.previewAllowed=previewAllowed;this.hud=hud;
        this.clear=clear;this.command=command;this.start=start;this.replays=replays;this.sandbox=sandbox;
    }
    private String tr(String s){return translate.apply(s);}
    private String[] tr(String[] s){return labels.apply(s);}

    void tankTraining(Consumer<String> launch){
        if(!startAllowed.getAsBoolean())return;
        String[] keys={"corner","duel","ffa","flank","crossroads","map"};
        String[] titles=tr(new String[]{"Tanks / Peek from cover","Tanks / Close duel","Tanks / Last survivor","Flank","Crossroads","Scenario on current map"});
        String[] goals=tr(new String[]{"Drive forward past the wall, fire and reverse into cover.",
            "Outmaneuver a pursuing rival at close range.","Three independent rivals. Be the last vehicle standing.",
            "Defeat the patrol and secure the position beyond the central wall in 90 seconds.",
            "Secure both positions in order and survive against three rivals for 45 seconds.",
            "Use starts, rules and patrol points saved in Map tools → Map objectives → Tank scenario."});
        new AlertDialog.Builder(activity).setTitle(tr("Tank training")).setItems(titles,(dialog,index)->{
            if(!startAllowed.getAsBoolean())return;
            if(keys[index].equals("map")||keys[index].equals("flank")||keys[index].equals("crossroads")){
                String briefing=goals[index]+"\n\n"+tr("Stay unseen in each marked circle for 0.75 s. Orange means spotted. A hollow square marks a rival’s last known position.");
                if(!keys[index].equals("map")){
                    battleSetup(titles[index],keys[index],briefing,launch);
                    return;
                }
                new AlertDialog.Builder(activity).setTitle(titles[index])
                    .setMessage(briefing)
                    .setPositiveButton(tr("Play scenario"),(d,w)->{if(startAllowed.getAsBoolean())launch.accept(keys[index]);})
                    .setNegativeButton(tr("Cancel"),null).show();return;
            }
            String hint=goals[index]+"\n\n"+tr("Rotate the camera to aim. Fire when the guide turns green. Amber means the turret is not ready.")+
                "\n\n"+tr("Tap Lock target to track a visible rival. The yellow marker shows the target. You still fire manually.")+
                "\n\n"+tr("Use Gunner sight for fine aim. Swipe vertically to adjust the barrel and pinch to zoom (2–5×).")+
                "\n\n"+tr("Four hits to win a duel. Two minutes. Loaner vehicles only. Your draft stays in the garage.");
            battleSetup(titles[index],keys[index],hint,launch);
        }).setNegativeButton(tr("Cancel"),null).show();
    }

    void battleSetup(String title,String base,String hint,Consumer<String> launch){
        if(!startAllowed.getAsBoolean())return;
        final boolean timed=base.equals("free"),corner=base.equals("corner");
        final int[] seconds={60,180,300};
        LinearLayout form=new LinearLayout(activity);
        form.setOrientation(LinearLayout.VERTICAL);
        int pad=Math.round(20*activity.getResources().getDisplayMetrics().density);
        form.setPadding(pad,pad/2,pad,pad/2);
        Spinner duration=new Spinner(activity);
        if(timed){
            duration.setAdapter(new ArrayAdapter<String>(activity,android.R.layout.simple_spinner_dropdown_item,
                tr(new String[]{"1 minute","3 minutes","5 minutes"})));
            duration.setSelection(1);
            form.addView(duration);
        }
        TextView heading=new TextView(activity);
        heading.setText(tr(corner?"Stationary guard • reaction time":"Bot behavior"));
        form.addView(heading);
        RadioGroup choices=new RadioGroup(activity);
        for(UiActionCatalog.BotProfile profile:UiActionCatalog.BotProfile.values()){
            if(!profile.available(timed||base.equals("ffa")))continue;
            RadioButton row=new RadioButton(activity);
            row.setId(android.view.View.generateViewId());
            row.setTag(profile);
            String label=profile.label;
            if(corner){
                switch(profile){
                    case STANDARD:label="Standard • 0.8 s";break;
                    case LEARNER:label="Slow • 1.2 s";break;
                    case PRESSURE:label="Fast • 0.25 s";break;
                    case DISTANCE:label="Medium • 0.5 s";break;
                    default:break;
                }
            }
            row.setText(tr(label));
            choices.addView(row);
            if(profile==UiActionCatalog.BotProfile.initial(base))choices.check(row.getId());
        }
        form.addView(choices);
        TextView description=new TextView(activity);
        String memory=tr(corner?
            "The guard remembers your last position for 4 seconds. Try a quick second peek, then a delayed one.":
            "Bots remember your last position for 4 seconds. A visible shot can prompt a push.");
        description.setText(hint.isEmpty()?memory:hint+"\n\n"+memory);
        description.setPadding(0,pad/2,0,0);
        form.addView(description);
        ScrollView scroll=new ScrollView(activity);
        scroll.addView(form);
        new AlertDialog.Builder(activity).setTitle(title).setView(scroll)
            .setNegativeButton(tr("Cancel"),null)
            .setPositiveButton(tr("Start run"),(d,which)->{
                if(!startAllowed.getAsBoolean())return;
                RadioButton checked=choices.findViewById(choices.getCheckedRadioButtonId());
                if(checked==null)return;
                int index=duration.getSelectedItemPosition();
                if(timed&&(index<0||index>=seconds.length))return;
                String value=timed?Integer.toString(seconds[index]):base;
                launch.accept(((UiActionCatalog.BotProfile)checked.getTag()).payload(value));
            }).show();
    }

    private String attemptText(MatchRecord.Attempt a,boolean melee){
        String outcome=a.outcome.equals("WIN")?"Victory":a.outcome.equals("LOSS")?"Defeat":"Draw";
        return tr(outcome)+"  ·  "+CareerProgress.time(a.ticks)+"  ·  "+tr("Hull integrity")+" "+a.health+"%"+
            "\n"+tr("Hits / shots")+"  "+a.hits+" / "+a.shots+"  ·  "+tr("Accuracy")+" "+a.accuracy()+
            "\n"+tr("First hit")+"  "+CareerProgress.time(a.firstHit)+(melee?"  ·  "+tr("Rivals left")+" "+a.rivals:"")+
            (a.positions>0?"\n"+tr("Cover positions")+"  "+a.secured+" / "+a.positions:"");
    }
    void tankReview(String message){
        if(!gameAllowed.getAsBoolean()||message.length()>256)return;
        String[] lines=message.split("\n",-1);
        if(lines.length<2||lines.length>3)return;
        String drill=lines[0].substring("TANK_REVIEW1\t".length());
        boolean custom=drill.equals("survive")||drill.equals("eliminate");
        boolean melee=drill.equals("ffa")||custom;
        if(!melee&&!drill.equals("corner")&&!drill.equals("duel"))return;
        MatchRecord.Attempt now=MatchRecord.Attempt.parse(lines[1],melee?3:1);
        MatchRecord.Attempt prior=lines.length==3?MatchRecord.Attempt.parse(lines[2],melee?3:1):null;
        if(now==null||(lines.length==3&&prior==null))return;
        clear.run();
        String title=custom?(drill.equals("survive")?"Tanks / Survive":"Tanks / Elimination"):
            melee?"Tanks / Last survivor":drill.equals("corner")?"Tanks / Peek from cover":"Tanks / Close duel";
        String summary=attemptText(now,melee)+"\n\n"+tr(now.tip(drill));
        if(prior!=null)summary+="\n\n"+tr("Previous attempt")+"\n"+attemptText(prior,melee);
        new AlertDialog.Builder(activity).setTitle(tr(title)).setMessage(summary)
            .setPositiveButton(tr("Retry tank drill"),(d,w)->{
                HudState latest=hud.get();
                if(gameAllowed.getAsBoolean()&&latest!=null&&HudState.has(latest.flags,HudState.TANK_REVIEW))
                    command.accept("match_tanks_retry","");
            }).setNegativeButton(tr("Close"),null).show();
    }

    void gameActionsMenu(){
        if(!gameAllowed.getAsBoolean())return;
        clear.run();
        HudState currentHud=hud.get();
        java.util.List<HudState.Action> actions=HudState.actions(currentHud==null?HudState.DRIVING:currentHud.flags);
        if(actions.isEmpty()){
            Toast.makeText(activity,tr(currentHud==null?"Waiting for game status":"No contextual actions"),Toast.LENGTH_SHORT).show();return;
        }
        String[] names=new String[actions.size()];
        for(int i=0;i<names.length;i++)names[i]=tr(actions.get(i).label);
        new AlertDialog.Builder(activity).setTitle(tr("Game actions")).setItems(names,(d,i)->{
            HudState latest=hud.get();
            if(!gameAllowed.getAsBoolean()||latest==null)return;
            HudState.Action chosen=actions.get(i);
            for(HudState.Action available:HudState.actions(latest.flags)){
                if(available.command.equals(chosen.command)&&available.payload.equals(chosen.payload)){
                    if(chosen.command.equals("replay_menu"))replays.run();else if(chosen.command.equals("sandbox_menu"))sandbox.run();else command.accept(chosen.command,chosen.payload);return;
                }
            }
        }).setNegativeButton(tr("Cancel"),null).show();
    }

    void fleetMenu(){
        if(!convoyAllowed.getAsBoolean())return;
        clear.run();
        String[] names={"Custom vehicle","Tow truck","Support vehicle","Follow selected","Hold other vehicles","Individual follow order","Individual hold order","Convoy status","Service vehicle","Workshop overhaul","Send vehicle to service pad","Service quote","Repair dispatched vehicle","Send serviced vehicle to staging area","Rebuild dispatched tow truck","Reconstruct civilian vehicle","Tow disabled vehicle","Repair individual component","Send vehicle to waypoint"};
        String[] sections={"Choose vehicle","Movement orders","Maintenance and recovery"};
        int[][] groups={{0,1,2},{3,4,5,6,7,18},{8,9,10,11,12,13,14,15,16,17}};
        new AlertDialog.Builder(activity).setTitle(tr("Convoy")).setItems(tr(sections),(d,category)->{
            if(!convoyAllowed.getAsBoolean())return;
            int[] indices=groups[category];String[] labels=new String[indices.length];
            for(int n=0;n<indices.length;n++)labels[n]=names[indices[n]];
            new AlertDialog.Builder(activity).setTitle(tr(sections[category])).setItems(tr(labels),(categoryDialog,choice)->{
            if(!convoyAllowed.getAsBoolean())return;
            int i=indices[choice];
            clear.run();
            if(i<3)command.accept("convoy_select",Integer.toString(i+1));
            else if(i<5)command.accept(i==3?"convoy_follow":"convoy_hold","");
            else if(i<7)new AlertDialog.Builder(activity).setTitle(tr(names[i])).setItems(tr(new String[]{"Custom vehicle","Tow truck","Support vehicle"}),(x,j)->command.accept(i==5?"convoy_follow_one":"convoy_hold_one",Integer.toString(j+1))).show();
            else if(i==9)new AlertDialog.Builder(activity).setMessage(tr("Rebuild damaged tow truck for 80 credits? All its fragments will be replaced by the original vehicle.")).setPositiveButton(tr("OK"),(x,y)->command.accept("convoy_overhaul","")).setNegativeButton(tr("Cancel"),null).show();
            else if(i==10)new AlertDialog.Builder(activity).setTitle(tr(names[i])).setItems(tr(new String[]{"Custom vehicle","Tow truck","Support vehicle"}),(x,j)->command.accept("convoy_service_order",Integer.toString(j+1))).show();
            else if(i==11)command.accept("convoy_service_quote","");
            else if(i==12)new AlertDialog.Builder(activity).setMessage(tr("Repair the dispatched vehicle for up to 25 credits?")).setPositiveButton(tr("OK"),(x,y)->command.accept("convoy_remote_service","")).setNegativeButton(tr("Cancel"),null).show();
            else if(i==13)command.accept("convoy_stage_order","");
            else if(i==14)new AlertDialog.Builder(activity).setMessage(tr("Rebuild damaged tow truck for 80 credits? All its fragments will be replaced by the original vehicle.")).setPositiveButton(tr("OK"),(x,y)->command.accept("convoy_remote_overhaul","")).setNegativeButton(tr("Cancel"),null).show();
            else if(i==15)new AlertDialog.Builder(activity).setTitle(tr(names[i])).setItems(tr(new String[]{"Custom vehicle","Tow truck","Support vehicle"}),(x,j)->command.accept("convoy_workshop_quote",Integer.toString(j+1))).show();
            else if(i==16)new AlertDialog.Builder(activity).setTitle(tr(names[i])).setItems(tr(new String[]{"Custom vehicle","Tow truck","Support vehicle"}),(x,j)->command.accept("convoy_recover_vehicle",Integer.toString(j+1))).show();
            else if(i==17)new AlertDialog.Builder(activity).setTitle(tr(names[i])).setItems(tr(new String[]{"Custom vehicle","Tow truck","Support vehicle"}),(x,j)->command.accept("convoy_component_list",Integer.toString(j+1))).show();
            else if(i==18)convoyWaypointDialog();
            else command.accept(i==7?"convoy_status":"match_service","");
            }).setNegativeButton(tr("Back"),(x,y)->fleetMenu()).show();
        }).setNegativeButton(tr("Cancel"),null).show();
    }

    void convoyWaypointDialog(){
        if(!convoyAllowed.getAsBoolean())return;
        LinearLayout form=new LinearLayout(activity);form.setOrientation(LinearLayout.VERTICAL);
        Spinner vehicle=new Spinner(activity);vehicle.setAdapter(new ArrayAdapter<String>(activity,android.R.layout.simple_spinner_dropdown_item,tr(new String[]{"Custom vehicle","Tow truck","Support vehicle"})));form.addView(vehicle);
        EditText x=new EditText(activity),z=new EditText(activity);
        for(EditText field:new EditText[]{x,z}){
            field.setSingleLine(true);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);form.addView(field);
        }
        x.setHint("X (-28..28)");z.setHint("Z (-28..28)");
        new AlertDialog.Builder(activity).setTitle(tr("Send vehicle to waypoint")).setView(form)
            .setPositiveButton(tr("OK"),(d,w)->{
                if(!convoyAllowed.getAsBoolean())return;
                String payload;
                try{
                    int px=Integer.parseInt(x.getText().toString()),pz=Integer.parseInt(z.getText().toString());
                    if(px< -28||px>28||pz< -28||pz>28)throw new NumberFormatException();
                    payload="["+ (vehicle.getSelectedItemPosition()+1)+","+px+","+pz+"]";
                }catch(NumberFormatException e){payload="[]";}
                command.accept("convoy_waypoint",payload);
            }).setNegativeButton(tr("Cancel"),null).show();
    }

    void mapBriefing(String raw){
        String[] rows=raw.split("\\n",-1);
        String[] h=rows[0].split("\\t",-1);
        if(h.length!=8&&h.length!=10)return;
        final String suggested=h.length==10?h[8]:"";
        final int suggestedIndex=VehicleTemplates.index(suggested);
        try{
            int goals=Integer.parseInt(h[6]),targets=Integer.parseInt(h[7]);
            if(goals<0||goals>64||targets<0||targets>32||rows.length!=goals+2)return;
            StringBuilder details=new StringBuilder(tr("Time limit")).append(": ").append(ReportText.briefNumber(h[0])).append(" s")
                .append("\n").append(tr("Component limit")).append(": ").append(h[1])
                .append("\n").append(tr("Mass limit")).append(": ").append(ReportText.briefNumber(h[2])).append(" kg")
                .append("\n").append(tr("Minimum block integrity")).append(": ").append(ReportText.briefNumber(h[3]))
                .append("\n").append(tr("Gold time")).append(": ").append(ReportText.briefNumber(h[4])).append(" s | ").append(tr("Silver time")).append(": ").append(ReportText.briefNumber(h[5])).append(" s")
                .append("\n").append(tr("Zero means no limit or no timed medal."))
                .append("\n").append(tr("Design contract limits")).append(": ").append(tr(rows[rows.length-1]))
                .append("\n").append(tr("Training targets")).append(": ").append(targets);
            if(suggestedIndex>=0){
                details.append("\n\n").append(tr("Recommended vehicle")).append(": ").append(tr(VehicleTemplates.TEMPLATE_NAMES[suggestedIndex]));
                if(!h[9].isEmpty())details.append("\n").append(tr(h[9]));
                details.append("\n").append(tr("Your own vehicle is still allowed."));
            }
            for(int i=0;i<goals;i++){
                String[] g=rows[i+1].split("\\t",-1);if(g.length!=9)return;
                long body=Long.parseLong(g[0]);int condition=Integer.parseInt(g[8]);if(body<0||condition<0||condition>2)return;
                details.append("\n\n").append(i+1).append("/").append(goals).append(" — ").append(body==0?tr("Vehicle"):tr("Cargo / object")+" #"+body);
                if(condition!=0)details.append(" — ").append(tr(condition==1?"Must be attached":"Must be released"));
                details.append("\nXYZ: ").append(ReportText.briefNumber(g[1])).append(", ").append(ReportText.briefNumber(g[2])).append(", ").append(ReportText.briefNumber(g[3]))
                    .append("\n").append(tr("Goal radius")).append(": ").append(ReportText.briefNumber(g[4])).append(" m | ").append(tr("Vertical tolerance")).append(": ").append(ReportText.briefNumber(g[5])).append(" m")
                    .append("\n").append(tr("Maximum goal speed")).append(": ").append(ReportText.briefNumber(g[6])).append(" m/s | ").append(tr("Hold duration")).append(": ").append(ReportText.briefNumber(g[7])).append(" s");
            }
            final boolean admitted=rows[rows.length-1].equals("OK");
            AlertDialog.Builder dialog=new AlertDialog.Builder(activity).setTitle(tr("Mission briefing")).setMessage(details.toString())
                .setNegativeButton(tr("Close"),null);
            if(!mapMode.getAsBoolean()&&admitted)dialog.setPositiveButton(tr("Start run"),(d,w)->{
                if(startAllowed.getAsBoolean())start.run();
            });
            if(!mapMode.getAsBoolean()&&suggestedIndex>=0)
                dialog.setNeutralButton(tr("Preview recommended vehicle"),(d,w)->{
                    if(previewAllowed.getAsBoolean())command.accept("preset_inspect",suggested);
                });
            else if(!mapMode.getAsBoolean()&&!admitted)dialog.setNeutralButton(tr("Check vehicle"),null);
            dialog.show();
        }catch(NumberFormatException ignored){}
    }

    void convoyWorkshopQuote(String raw){
        String[] parts=raw.split("\\t",-1);if(parts.length!=4)return;
        int id,count,cost;try{id=Integer.parseInt(parts[0]);count=Integer.parseInt(parts[1]);cost=Integer.parseInt(parts[2]);}catch(NumberFormatException e){return;}
        String[] roles={"Custom vehicle","Tow truck","Support vehicle"};if(id<1||id>roles.length||count<0||cost<0)return;
        String message=tr(roles[id-1])+"\n"+tr("Destroyed parts")+": "+count+"\n"+tr("Workshop overhaul cost")+": "+cost+"\n"+tr(parts[3]);
        AlertDialog.Builder dialog=new AlertDialog.Builder(activity).setTitle(tr("Reconstruct civilian vehicle"));
        if(cost==80&&"Ready".equals(parts[3]))dialog.setMessage(message+"\n\n"+tr("Replace all fragments with the original blueprint?")).setPositiveButton(tr("OK"),(x,y)->command.accept("convoy_workshop_purchase",Integer.toString(id))).setNegativeButton(tr("Cancel"),null);
        else dialog.setMessage(message).setPositiveButton(tr("OK"),null);
        dialog.show();
    }

    void convoyComponentList(String raw){
        String[] rows=raw.split("\\n",-1);if(rows.length<2||rows.length>513)return;
        int vehicle;try{vehicle=Integer.parseInt(rows[0]);}catch(NumberFormatException e){return;}
        if(vehicle<1||vehicle>3)return;
        java.util.ArrayList<String> labels=new java.util.ArrayList<>(),payloads=new java.util.ArrayList<>();
        for(int i=1;i<rows.length;i++){
            String[] p=rows[i].split("\\t",-1);if(p.length!=4)return;
            int id,damage,price;try{id=Integer.parseInt(p[0]);damage=Integer.parseInt(p[2]);price=Integer.parseInt(p[3]);}catch(NumberFormatException e){return;}
            if(id<1||damage<1||price<1||price>25)return;
            labels.add("#"+id+" "+tr(p[1])+" — "+tr("Repair points remaining")+": "+damage+", "+tr("Maximum repair charge")+": "+price);
            payloads.add("["+vehicle+","+id+","+price+"]");
        }
        new AlertDialog.Builder(activity).setTitle(tr("Repair individual component")).setItems(labels.toArray(new String[0]),(d,i)->new AlertDialog.Builder(activity).setMessage(labels.get(i)).setPositiveButton(tr("OK"),(x,y)->command.accept("convoy_component_purchase",payloads.get(i))).setNegativeButton(tr("Cancel"),null).show()).show();
    }

    void convoyServiceQuote(String raw){
        String[] parts=raw.split("\\t",-1);if(parts.length!=4)return;
        int id;try{id=Integer.parseInt(parts[0]);}catch(NumberFormatException e){return;}
        String[] roles={"Custom vehicle","Tow truck","Support vehicle"};if(id<1||id>roles.length)return;
        String message=tr(roles[id-1])+"\n"+tr("Repair points remaining")+": "+parts[1]+"\n"+tr("Maximum repair charge")+": "+parts[2]+"\n"+tr(parts[3]);
        new AlertDialog.Builder(activity).setTitle(tr("Service quote")).setMessage(message).setPositiveButton(tr("OK"),null).show();
    }

    void convoyStatus(String raw){
        String[] rows=raw.split("\\n",-1);if(rows.length!=4)return;
        StringBuilder text=new StringBuilder();String[] roles={"Custom vehicle","Tow truck","Support vehicle"};
        for(int i=0;i<3;i++){
            String[] row=rows[i].split("\\t",-1);if((row.length!=2&&row.length!=4)||!row[0].equals(Integer.toString(i+1)))return;
            text.append(tr(roles[i])).append(": ").append(tr(row[1]));
            if(row.length==4)text.append(" (X ").append(row[2]).append(", Z ").append(row[3]).append(")");
            text.append("\n");
        }
        String[] stats=rows[3].split("\\t",-1);if(stats.length!=6&&stats.length!=7&&stats.length!=8&&stats.length!=9)return;
        text.append("\n").append(tr("Active cargo")).append(": ").append(stats[0])
            .append("\n").append(tr("Cargo owner")).append(": ").append("0".equals(stats[1])?tr("Free"):stats[1])
            .append("\n").append(tr("Service credits")).append(": ").append(stats[2])
            .append("\n").append(tr("Service actions")).append(": ").append(stats[3])
            .append("\n").append(tr("Supply delivery")).append(": ").append(tr(stats[4]))
            .append("\n").append(tr("Emergency cab switches")).append(": ").append(stats[5]);
        if(stats.length==7){int assigned;try{assigned=Integer.parseInt(stats[6]);}catch(NumberFormatException e){return;}if(assigned!=0&&assigned!=2&&assigned!=3)return;
            text.append("\n").append(tr("Assigned relay vehicle")).append(": ").append(assigned==0?tr("N/A"):tr(roles[assigned-1]));}
        if(stats.length>=8)text.append("\n").append(tr("Required repair")).append(": ").append(tr(stats[6])).append("\n").append(tr("Repair points remaining")).append(": ").append(stats[7]);
        if(stats.length==9)text.append("\n").append(tr("Workshop overhaul cost")).append(": ").append(stats[8]);
        new AlertDialog.Builder(activity).setTitle(tr("Convoy status")).setMessage(text.toString()).setPositiveButton(tr("OK"),null).show();
    }
}
