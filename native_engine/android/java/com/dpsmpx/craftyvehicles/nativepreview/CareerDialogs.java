package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.SharedPreferences;
import android.graphics.Typeface;
import android.view.*;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import java.util.function.*;

// UI-thread career presentation. Result receipts and recording remain
// with NativeActivity. Explicit personal map-record deletion keeps its
// fresh preference read and checked synchronous commit.
final class CareerDialogs {
    interface Actions {void add(LinearLayout body,String key,Runnable action,boolean primary);}
    interface Rows {void add(LinearLayout body,String left,Runnable first,String right,Runnable second);}
    private final Activity activity;
    private final Function<String,String> translate;
    private final Function<String[],String[]> labels;
    private final BooleanSupplier resultAllowed,editorAllowed;
    private final Runnable clear,openBranch,replays,refreshMenu;
    private final Consumer<Runnable> garage;
    private final Consumer<String> startLesson,selectChallenge;
    private final BiConsumer<LinearLayout,String> note;
    private final Actions actions;
    private final Rows rows;
    private CareerBranch.Kind careerBranch=CareerBranch.Kind.COMBAT;
    CareerDialogs(Activity activity,Function<String,String> translate,Function<String[],String[]> labels,
        BooleanSupplier resultAllowed,BooleanSupplier editorAllowed,Runnable clear,Consumer<Runnable> garage,
        Consumer<String> startLesson,Consumer<String> selectChallenge,BiConsumer<LinearLayout,String> note,
        Actions actions,Rows rows,Runnable openBranch,Runnable replays,Runnable refreshMenu){
        this.activity=activity;this.translate=translate;this.labels=labels;
        this.resultAllowed=resultAllowed;this.editorAllowed=editorAllowed;this.clear=clear;this.garage=garage;
        this.startLesson=startLesson;this.selectChallenge=selectChallenge;this.note=note;this.actions=actions;this.rows=rows;
        this.openBranch=openBranch;this.replays=replays;this.refreshMenu=refreshMenu;
    }
    String branchName(){return careerBranch.name();}
    private String tr(String s){return translate.apply(s);}
    private String[] tr(String[] s){return labels.apply(s);}
    private int dp(float v){return Math.round(v*activity.getResources().getDisplayMetrics().density);}
    private void clearInput(){clear.run();}
    private void menuNote(LinearLayout body,String key){note.accept(body,key);}
    private void menuAction(LinearLayout body,String key,Runnable action,boolean primary){actions.add(body,key,action,primary);}
    private void menuRow(LinearLayout body,String left,Runnable first,String right,Runnable second){rows.add(body,left,first,right,second);}

    void showRunResult(String title,String outcome,int color,String[] labels,String[] values,String saveStatus,boolean saved,int done,int total){
        if(!resultAllowed.getAsBoolean()||labels.length!=values.length)return;
        clearInput();
        LinearLayout body=new LinearLayout(activity);body.setOrientation(LinearLayout.VERTICAL);body.setPadding(dp(16),dp(8),dp(16),dp(12));
        TextView heading=new TextView(activity);heading.setText(tr(outcome));heading.setTextSize(26);heading.setTextColor(color);heading.setTypeface(null,Typeface.BOLD);body.addView(heading);
        if(total>0){
            android.widget.ProgressBar bar=new android.widget.ProgressBar(activity,null,android.R.attr.progressBarStyleHorizontal);
            bar.setMax(total);bar.setProgress(done);bar.setProgressTintList(android.content.res.ColorStateList.valueOf(CvPalette.ACCENT));
            body.addView(bar,new LinearLayout.LayoutParams(-1,dp(8)));
        }
        StringBuilder report=new StringBuilder(tr(title)).append("\n").append(tr(outcome));
        for(int i=0;i<labels.length;i++){
            LinearLayout row=new LinearLayout(activity);row.setGravity(Gravity.CENTER_VERTICAL);row.setPadding(0,dp(6),0,dp(6));
            TextView label=new TextView(activity);label.setText(tr(labels[i]));label.setTextColor(CvPalette.MUTED);label.setTextSize(14);
            TextView value=new TextView(activity);value.setText(values[i]);value.setTextColor(CvPalette.TEXT);value.setTextSize(16);value.setTypeface(null,Typeface.BOLD);
            row.addView(label,new LinearLayout.LayoutParams(0,-2,1));row.addView(value);body.addView(row);
            report.append("\n").append(tr(labels[i])).append(": ").append(values[i]);
        }
        TextView savedText=new TextView(activity);savedText.setText(saveStatus);savedText.setTextColor(saved?CvPalette.SUCCESS:CvPalette.WARNING);savedText.setPadding(0,dp(8),0,0);body.addView(savedText);
        report.append("\n").append(saveStatus);
        ScrollView scroll=new ScrollView(activity);scroll.addView(body);
        new AlertDialog.Builder(activity).setTitle(tr(title)).setView(scroll).setPositiveButton(tr("Continue"),null)
            .setNegativeButton(tr("Garage"),(d,w)->garage.accept(()->{}))
            .setNeutralButton(tr("Copy"),(d,w)->activity.getSystemService(ClipboardManager.class).setPrimaryClip(ClipData.newPlainText("Crafty Vehicles result",report.toString()))).show();
    }

    void showMatchResult(MatchRecord record,String status,boolean saved){
        String outcome=record.outcome.equals("WIN")?"Victory":record.outcome.equals("LOSS")?"Defeat":"Draw";
        if(record.racing()){
            if(record.circuit()){
                showRunResult("Race result",outcome,record.outcome.equals("WIN")?CvPalette.SUCCESS:record.outcome.equals("LOSS")?CvPalette.ERROR:CvPalette.WARNING,
                    new String[]{"Mode","Time","Your laps","Rival laps","Your checkpoints","Rival checkpoints","Your finish time","Rival finish time"},
                    new String[]{tr(MatchRecord.raceLabel(record.race)),CareerProgress.time(record.ticks),record.laps()+" / 3",record.rivalLaps()+" / 3",
                        record.checkpoints+" / "+record.gates,record.rivalCheckpoints+" / "+record.gates,
                        CareerProgress.time(record.finish),CareerProgress.time(record.rivalFinish)},status,saved,record.checkpoints,record.gates);
                return;
            }
            showRunResult("Race result",outcome,record.outcome.equals("WIN")?CvPalette.SUCCESS:record.outcome.equals("LOSS")?CvPalette.ERROR:CvPalette.WARNING,
                new String[]{"Mode","Time","Your checkpoints","Rival checkpoints","Your finish time","Rival finish time"},
                new String[]{tr(MatchRecord.raceLabel(record.race)),CareerProgress.time(record.ticks),
                    record.checkpoints+" / "+record.gates,record.rivalCheckpoints+" / "+record.gates,
                    CareerProgress.time(record.finish),CareerProgress.time(record.rivalFinish)},status,saved,record.checkpoints,record.gates);
            return;
        }
        showRunResult("Match result",outcome,record.outcome.equals("WIN")?CvPalette.SUCCESS:record.outcome.equals("LOSS")?CvPalette.ERROR:CvPalette.WARNING,
            new String[]{"Time","Activations","Contacts","Service actions"},
            new String[]{CareerProgress.time(record.ticks),Long.toString(record.activations),Long.toString(record.contacts),Long.toString(record.services)},status,saved,0,0);
    }

    void showObjectiveResult(CareerRecord record,String status,boolean saved){
        boolean success=record.outcome.equals("SUCCESS"),training=record.category.equals("TRAINING");
        String outcome=success?"Complete":record.outcome.equals("TIMEOUT")?"Timeout":"Failed";
        String[] medals={"None","Bronze","Silver","Gold"};
        showRunResult("Objective result",outcome,success?CvPalette.SUCCESS:record.outcome.equals("TIMEOUT")?CvPalette.WARNING:CvPalette.ERROR,
            new String[]{"Mode","Time","Objectives",training?"Score":"Medal"},
            new String[]{tr(record.category),CareerProgress.time(record.ticks),record.done+" / "+record.total,training?Long.toString(record.score):tr(medals[record.medal])},
            status,saved,record.done,record.total);
    }

    void lessonMenu(){
        if(!editorAllowed.getAsBoolean()){Toast.makeText(activity,tr("Open vehicle editor first"),Toast.LENGTH_SHORT).show();return;}
        SharedPreferences lessons=activity.getSharedPreferences("native_lessons",android.content.Context.MODE_PRIVATE);
        CareerProgress.Lesson[] specs=CareerProgress.Lesson.values();
        String[] labels=new String[specs.length];
        for(int i=0;i<specs.length;i++)labels[i]=tr(specs[i].label)+tr(lessons.getBoolean(specs[i].key,false)?" — completed":" — not completed");
        new AlertDialog.Builder(activity).setTitle(tr("Interactive lessons")).setItems(labels,(d,i)->lessonBriefing(specs[i]))
            .setNegativeButton(tr("Close"),null).show();
    }

    void lessonBriefing(CareerProgress.Lesson spec){
        if(!editorAllowed.getAsBoolean())return;
        new AlertDialog.Builder(activity).setTitle(tr(spec.label)).setMessage(tr(spec.instructions)+"\n\n"+tr("A temporary training vehicle is supplied. Your draft and selected map are kept. Successful lessons are recorded automatically."))
            .setPositiveButton(tr("Start"),(a,b)->{
                if(!editorAllowed.getAsBoolean())return;
                startLesson.accept(spec.key);
            }).setNegativeButton(tr("Cancel"),null).show();
    }

    private String careerProgress(long completed,boolean challenge){
        int level=CareerProgress.level(completed);
        String rank=level==3?tr("Max rank"):Math.max(0,completed)+"/"+(level==2?10:level==1?3:1)+" "+tr("to next rank");
        return challenge?rank+" | "+tr(CareerProgress.challengeUnlocked(completed)?"Challenge available":"Challenge unlock: 3"):rank;
    }

    private String careerCount(String label,long count){return tr(label)+": "+Math.max(0,count);}

    private String careerTime(String label,long ticks){return tr(label)+": "+CareerProgress.time(ticks);}

    private CareerBranch careerSnapshot(CareerBranch.Kind kind){
        SharedPreferences c=activity.getSharedPreferences("native_career",android.content.Context.MODE_PRIVATE);
        return new CareerBranch(kind,key->c.getLong(key,0));
    }

    private void careerMetric(LinearLayout body,String key,String value){
        LinearLayout row=new LinearLayout(activity);row.setGravity(Gravity.CENTER_VERTICAL);row.setPadding(dp(6),dp(6),dp(6),dp(6));
        TextView label=new TextView(activity);label.setText(tr(key));label.setTextColor(CvPalette.MUTED);label.setTextSize(15);
        TextView number=new TextView(activity);number.setText(value);number.setTextColor(CvPalette.TEXT);number.setTextSize(16);number.setTypeface(null,Typeface.BOLD);
        row.addView(label,new LinearLayout.LayoutParams(0,-2,1));row.addView(number);body.addView(row);
    }

    private void careerRankBar(LinearLayout body,CareerBranch branch){
        menuNote(body,tr(CareerProgress.rank(branch.success))+" · "+careerProgress(branch.success,branch.challenge()));
        android.widget.ProgressBar bar=new android.widget.ProgressBar(activity,null,android.R.attr.progressBarStyleHorizontal);
        bar.setMax(branch.target());bar.setProgress(branch.progress());bar.setProgressTintList(android.content.res.ColorStateList.valueOf(CvPalette.ACCENT));
        body.addView(bar,new LinearLayout.LayoutParams(-1,dp(8)));
    }

    void careerOverview(LinearLayout body){
        menuNote(body,"Personal results across maps; not a leaderboard. Best times and scores start with new recorded results.");
        SharedPreferences lessons=activity.getSharedPreferences("native_lessons",android.content.Context.MODE_PRIVATE);
        int completed=CareerProgress.Lesson.completed(key->lessons.getBoolean(key,false));
        menuAction(body,tr("Interactive lessons")+" · "+completed+"/"+CareerProgress.Lesson.values().length,()->garage.accept(()->lessonMenu()),true);
        CareerProgress.Lesson next=CareerProgress.Lesson.next(key->lessons.getBoolean(key,false));
        if(next!=null)menuAction(body,tr("Recommended lesson")+": "+tr(next.label),()->garage.accept(()->lessonBriefing(next)),false);
        else menuNote(body,"All interactive lessons completed");
        menuRow(body,"Challenges",()->garage.accept(()->careerChallenges()),"Map records",()->mapRecords());
        menuAction(body,"Replay library",()->replays.run(),false);
        CareerProgress.Milestones milestones=careerMilestones();
        menuAction(body,tr("Local achievements")+" · "+milestones.earned()+"/"+CareerProgress.Milestone.values().length,()->showCareerMilestones(),false);
        for(CareerBranch.Kind kind:CareerBranch.Kind.values()){
            CareerBranch branch=careerSnapshot(kind);
            LinearLayout panel=new LinearLayout(activity);panel.setOrientation(LinearLayout.VERTICAL);panel.setPadding(dp(10),dp(6),dp(10),dp(8));
            panel.setBackgroundColor(CvPalette.PANEL);
            menuAction(panel,kind.name(),()->{careerBranch=kind;openBranch.run();},false);
            careerRankBar(panel,branch);
            careerMetric(panel,kind==CareerBranch.Kind.COMBAT?"Wins":"Complete",branch.success+" / "+branch.attempts());
            careerMetric(panel,kind==CareerBranch.Kind.COMBAT?"Fastest win":"Fastest completion",CareerProgress.time(branch.bestTicks));
            LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);lp.setMargins(dp(4),dp(4),dp(4),dp(4));body.addView(panel,lp);
        }
    }

    private CareerProgress.Milestones careerMilestones(){
        SharedPreferences c=activity.getSharedPreferences("native_career",android.content.Context.MODE_PRIVATE),l=activity.getSharedPreferences("native_lessons",android.content.Context.MODE_PRIVATE);
        return new CareerProgress.Milestones(key->c.getLong(key,0),CareerMapIndex.parse(c.getString(CareerMapIndex.KEY,"")),
            CareerProgress.Lesson.completed(key->l.getBoolean(key,false)));
    }

    void showCareerMilestones(){
        CareerProgress.Milestones snapshot=careerMilestones();
        StringBuilder text=new StringBuilder(tr("Recognition only. No gameplay or multiplayer advantage. Map achievements follow current saved map records."));
        for(CareerProgress.Milestone m:CareerProgress.Milestone.values()){
            int progress=snapshot.progress(m);
            text.append("\n\n").append(progress==m.target?"✓ ":"○ ").append(tr(m.label)).append(" · ").append(progress).append("/").append(m.target);
        }
        new AlertDialog.Builder(activity).setTitle(tr("Local achievements")+" ("+snapshot.earned()+"/"+CareerProgress.Milestone.values().length+")")
            .setMessage(text.toString()).setPositiveButton(tr("Close"),null).show();
    }

    void careerBranchDetails(LinearLayout body){
        CareerBranch b=careerSnapshot(careerBranch);
        careerRankBar(body,b);careerMetric(body,"Attempts",Long.toString(b.attempts()));
        boolean combat=b.kind==CareerBranch.Kind.COMBAT;
        careerMetric(body,combat?"Wins":"Complete",Long.toString(b.success));
        careerMetric(body,combat?"Losses":"Failed",Long.toString(b.failed));
        careerMetric(body,combat?"Draws":"Timeout",Long.toString(b.other));
        careerMetric(body,combat?"Fastest win":"Fastest completion",CareerProgress.time(b.bestTicks));
        careerMetric(body,combat?"Play time":"Time",CareerProgress.time(b.ticks));
        if(combat){
            careerMetric(body,"Activations",Long.toString(b.activations));careerMetric(body,"Contacts",Long.toString(b.contacts));careerMetric(body,"Service actions",Long.toString(b.services));
        }else if(b.kind==CareerBranch.Kind.TRAINING){
            careerMetric(body,"Score",Long.toString(b.score));careerMetric(body,"Best successful score",Long.toString(b.bestScore));
        }else{
            careerMetric(body,"Best medal",tr(new String[]{"—","Bronze","Silver","Gold"}[b.medal()]));
            careerMetric(body,"Gold",Long.toString(b.gold));careerMetric(body,"Silver",Long.toString(b.silver));careerMetric(body,"Bronze",Long.toString(b.bronze));
        }
        if(b.challenge())menuAction(body,"Challenges",()->garage.accept(()->careerChallenges()),false);
        if(!combat)menuAction(body,"Map records",()->mapRecords(),false);
        menuAction(body,"Refresh",()->refreshMenu.run(),false);
    }

    private String mapRecordName(String entry){
        String key=CareerMapIndex.label(entry);
        String label;
        switch(key){
            case "bridge":label="Official bridge proving ground";break;
            case "delivery":label="Cargo delivery yard";break;
            case "crane":label="Crane loading yard";break;
            case "pulse":label="Pulse training yard";break;
            case "mixed_surface":label="Mixed-surface contract";break;
            case "parking":label="Precision parking contract";break;
            case "ridge_crossing":label="Uneven ridge crossing";break;
            case "switchback_yard":label="Switchback obstacle yard";break;
            case "two_cargo":label="Two-cargo delivery contract";break;
            case "hill_haul":label="Hill freight contract";break;
            case "recovery":label="Lowland cargo recovery";break;
            case "bridge_freight":label="Bridge freight contract";break;
            case "high_transfer":label="Elevated cargo transfer";break;
            case "combined_patrol":label="Combined patrol exercise";break;
            case "combined_freight":label="Combined freight exercise";break;
            case "combat_patrol":label="Combat patrol";break;
            case "combat_freight":label="Contested freight";break;
            case "challenge_engineering":label="Bridge precision";break;
            case "challenge_freight":label="Crane integrity";break;
            case "challenge_training":label="Target endurance";break;
            case "challenge_engineering_precision":label="Precision engineering";break;
            case "challenge_freight_precision":label="Mixed-grip freight";break;
            case "challenge_training_precision":label="Protected target course";break;
            case "race_sprint":label="Sprint time trial";break;
            case "race_slalom":label="Slalom time trial";break;
            case "race_endurance":label="Mixed-surface endurance trial";break;
            case "highland_basin":label="Highland basin — free exploration";break;
            case "forest_course":label="Forest course — free exploration";break;
            case "forest_range":label="Forest target range";break;
            case "forest_patrol":label="Forest patrol — combined mission";break;
            case "crossing_basin":label="Crossing basin — free exploration";break;
            case "crossing_trial":label="Bridge and ford expedition";break;
            case "quarry_terraces":label="Quarry terraces — free exploration";break;
            case "quarry_haul":label="Quarry uphill freight";break;
            case "desert_basin":label="Desert basin — free exploration";break;
            case "race_desert_circuit":label="Desert circuit — long course";break;
            case "alpine_pass":label="Alpine pass — free exploration";break;
            case "alpine_ascent":label="Alpine ascent challenge";break;
            case "river_valley":label="River valley — free exploration";break;
            case "river_valley_freight":label="River valley freight";break;
            case "ridge_expedition":label="Mountain ridge expedition";break;
            case "race_dune_rally":label="Dune rally — long course";break;
            case "ravine_freight":label="Ravine freight expedition";break;
            case "quarry_range":label="Quarry target range";break;
            case "combined_outpost":label="Outpost patrol — combined mission";break;
            case "convoy_peaceful":label="Peaceful convoy";break;
            case "convoy_route":label="Convoy freight and service route";break;
            case "convoy_supply":label="Convoy supply route";break;
            case "convoy_recovery":label="Disabled vehicle recovery";break;
            case "convoy_maintenance":label="Repair and freight convoy";break;
            case "convoy_overhaul":label="Workshop reconstruction convoy";break;
            case "convoy_funded_repair":label="Supply-funded repair convoy";break;
            case "convoy_funded_workshop":label="Supply-funded workshop convoy";break;
            case "convoy_relay":label="Two-vehicle cargo relay";break;
            default:label="Custom map";break;
        }
        return tr(label)+" ["+CareerMapIndex.fingerprint(entry)+"]";
    }

    void showRaceRecords(){
        SharedPreferences c=activity.getSharedPreferences("native_career",android.content.Context.MODE_PRIVATE);
        StringBuilder report=new StringBuilder();
        for(String mode:new String[]{"sprint","slalom","mixed","circuit"}){
            String prefix="ai_race_"+mode+"_";
            if(report.length()>0)report.append("\n\n");
            long wins=c.getLong(prefix+"WIN",0),losses=c.getLong(prefix+"LOSS",0),draws=c.getLong(prefix+"DRAW",0);
            report.append(tr(MatchRecord.raceLabel(mode))).append("\n")
                .append(careerCount("Attempts",CareerProgress.attempts(wins,losses,draws))).append("\n")
                .append(careerCount("Victory",wins)).append(" | ").append(careerCount("Defeat",losses)).append(" | ").append(careerCount("Draw",draws)).append("\n")
                .append(careerCount("Complete",c.getLong(prefix+"completed",0))).append("\n")
                .append(careerTime("Fastest completion",c.getLong(prefix+"best_ticks",0)));
        }
        new AlertDialog.Builder(activity).setTitle(tr("AI race records")).setMessage(report.toString()).setPositiveButton(tr("Close"),null).show();
    }

    void mapRecords(){
        SharedPreferences c=activity.getSharedPreferences("native_career",android.content.Context.MODE_PRIVATE);
        java.util.List<String> index=CareerMapIndex.parse(c.getString(CareerMapIndex.KEY,""));
        String[] names=new String[index.size()];
        for(int i=0;i<names.length;i++)names[i]=mapRecordName(index.get(i));
        AlertDialog.Builder dialog=new AlertDialog.Builder(activity).setTitle(tr("Map records")+" ("+index.size()+"/"+CareerMapIndex.LIMIT+")")
            .setNegativeButton(tr("Close"),null);
        if(index.isEmpty())dialog.setMessage(tr("No recorded maps yet"));
        else dialog.setItems(names,(d,i)->{
            String entry=index.get(i),mp=CareerMapIndex.prefix(entry);
            long wins=c.getLong(mp+"SUCCESS",0),failed=c.getLong(mp+"FAILED",0),timeout=c.getLong(mp+"TIMEOUT",0);
            String message=careerCount("Attempts",CareerProgress.attempts(wins,failed,timeout))+"\n"+careerCount("Complete",wins)+"\n"+careerCount("Failed",failed)+"\n"+careerCount("Timeout",timeout)
                +"\n"+careerTime("Fastest completion",c.getLong(mp+"best_ticks",0));
            if(entry.startsWith("TRAINING:"))message+="\n"+careerCount("Best successful score",c.getLong(mp+"best_score",0));
            else message+="\n"+careerCount("Gold",c.getLong(mp+"medal_3",0))+" | "+careerCount("Silver",c.getLong(mp+"medal_2",0))+" | "+careerCount("Bronze",c.getLong(mp+"medal_1",0));
            new AlertDialog.Builder(activity).setTitle(mapRecordName(entry)).setMessage(message).setPositiveButton(tr("OK"),null)
                .setNeutralButton(tr("Delete map record"),(x,y)->new AlertDialog.Builder(activity).setMessage(tr("Delete this map's personal record? Branch totals are retained."))
                    .setPositiveButton(tr("Delete"),(z,q)->{
                        java.util.List<String> fresh=CareerMapIndex.parse(c.getString(CareerMapIndex.KEY,""));
                        if(!fresh.remove(entry))return;
                        SharedPreferences.Editor edit=c.edit().putString(CareerMapIndex.KEY,CareerMapIndex.encode(fresh));
                        for(String key:new String[]{"SUCCESS","FAILED","TIMEOUT","best_ticks","best_score","medal_1","medal_2","medal_3"})edit.remove(mp+key);
                        if(!edit.commit())Toast.makeText(activity,tr("Could not save result"),Toast.LENGTH_SHORT).show();
                    }).setNegativeButton(tr("Cancel"),null).show()).show();
        });
        dialog.show();
    }

    void careerChallenges(){
        if(!editorAllowed.getAsBoolean()){Toast.makeText(activity,tr("Open vehicle editor first"),Toast.LENGTH_SHORT).show();return;}
        SharedPreferences c=activity.getSharedPreferences("native_career",android.content.Context.MODE_PRIVATE);
        String[] categories={"ENGINEERING","ENGINEERING","FREIGHT","FREIGHT","TRAINING","TRAINING","RACING"};
        String[] keys={"engineering","engineering_precision","freight","freight_precision","training","training_precision","racing"};
        String[] names={"Bridge precision","Precision engineering","Crane integrity","Mixed-grip freight","Target endurance","Protected target course","Mixed-surface endurance trial"};
        String[] labels=new String[categories.length];
        for(int i=0;i<categories.length;i++){
            long completed=c.getLong("objective_"+categories[i]+"_SUCCESS",0);
            labels[i]=tr(names[i])+(CareerProgress.challengeUnlocked(completed)?tr(" — available"):" — "+Math.max(0,Math.min(completed,3))+"/3"+tr(" completions"));
        }
        new AlertDialog.Builder(activity).setTitle(tr("Optional career challenges")).setItems(tr(labels),(d,i)->{
            long completed=c.getLong("objective_"+categories[i]+"_SUCCESS",0);
            if(!CareerProgress.challengeUnlocked(completed)){Toast.makeText(activity,tr("Complete three local objectives in this branch"),Toast.LENGTH_SHORT).show();return;}
            new AlertDialog.Builder(activity).setMessage(tr("Select challenge map? Your vehicle draft is kept. Ordinary maps and parts remain available.")).setPositiveButton(tr("Select"),(a,b)->selectChallenge.accept(keys[i])).setNegativeButton(tr("Cancel"),null).show();
        }).setNegativeButton(tr("Close"),null).show();
    }
}
