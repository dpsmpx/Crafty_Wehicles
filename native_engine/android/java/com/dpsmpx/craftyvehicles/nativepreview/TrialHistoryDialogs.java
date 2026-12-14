package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import java.io.IOException;
import java.text.DateFormat;
import java.util.Date;
import java.util.List;
import java.util.Locale;
import java.util.function.*;

// UI-thread history presentation; Activity owns the fresh read/check/write
// transaction and native draft capture. Parsed rows belong to one dialog.
final class TrialHistoryDialogs {
    interface HistoryReader {NamedLibrary read() throws IOException;}
    private final Activity activity;
    private final Function<String,String> translate,designReport;
    private final BooleanSupplier allowed;
    private final HistoryReader reader;
    private final Consumer<Boolean> changeScope;
    private final BiConsumer<NamedLibrary.Entry,String> delete;
    private final Runnable failure;

    TrialHistoryDialogs(Activity activity,Function<String,String> translate,Function<String,String> designReport,
        BooleanSupplier allowed,HistoryReader reader,Consumer<Boolean> changeScope,
        BiConsumer<NamedLibrary.Entry,String> delete,Runnable failure){
        this.activity=activity;this.translate=translate;this.designReport=designReport;
        this.allowed=allowed;this.reader=reader;this.changeScope=changeScope;this.delete=delete;this.failure=failure;
    }
    private String tr(String text){return translate.apply(text);}
    private String label(NamedLibrary.TrialRow row,DateFormat dates){
        NamedLibrary.Trial trial=row.trial;
        return dates.format(new Date(row.entry.modified))+" · "+trial.digest.substring(0,12)+"\n"+
            tr(trial.standard?"Standard test":"Free drive")+(trial.standard?" · "+tr(trial.surface):"")+" · "+
            tr("Peak longitudinal speed (km/h)")+": "+String.format(Locale.ROOT,"%.2f",trial.metrics[2]);
    }
    private String[] labels(List<NamedLibrary.TrialRow> rows,DateFormat dates){
        String[] result=new String[rows.size()];
        for(int i=0;i<result.length;i++)result[i]=label(rows.get(i),dates);
        return result;
    }
    void show(String digest){
        if(!allowed.getAsBoolean())return;
        try{
            List<NamedLibrary.TrialRow> rows=reader.read().trialRows(digest,null);
            AlertDialog.Builder builder=new AlertDialog.Builder(activity).setTitle(tr("Draft test history")+" ("+rows.size()+")")
                .setNegativeButton(tr("Close"),null).setNeutralButton(tr(digest==null?"Current construction only":"All test results"),(x,y)->changeScope.accept(digest==null));
            if(rows.isEmpty())builder.setMessage(tr("No matching test results"));
            else builder.setItems(labels(rows,DateFormat.getDateTimeInstance()),(x,i)->{
                if(allowed.getAsBoolean()&&i>=0&&i<rows.size())detail(rows.get(i),digest);
            });
            builder.show();
        }catch(IOException ex){failure.run();}
    }
    private void detail(NamedLibrary.TrialRow row,String digest){
        if(!allowed.getAsBoolean())return;
        NamedLibrary.Trial trial=row.trial;
        new AlertDialog.Builder(activity).setTitle(tr("Draft test result"))
            .setMessage(label(row,DateFormat.getDateTimeInstance())+"\n\n"+designReport.apply(trial.report.substring("DRAFT TRIAL1\n".length())))
            .setPositiveButton(tr("Compare test results"),(x,y)->compare(row))
            .setNegativeButton(tr("Back"),(x,y)->show(digest))
            .setNeutralButton(tr("Delete"),(x,y)->{
                if(!allowed.getAsBoolean())return;
                new AlertDialog.Builder(activity).setMessage(tr("Delete this test result?"))
                    .setPositiveButton(tr("Delete"),(a,b)->{
                        if(allowed.getAsBoolean())delete.accept(row.entry,digest);
                    }).setNegativeButton(tr("Cancel"),null).show();
            }).show();
    }
    private void compare(NamedLibrary.TrialRow reference){
        if(!allowed.getAsBoolean())return;
        try{
            List<NamedLibrary.TrialRow> rows=reader.read().trialRows(null,reference);
            DateFormat dates=DateFormat.getDateTimeInstance();
            String[] names=labels(rows,dates);
            String firstLabel=label(reference,dates);
            NamedLibrary.Trial first=reference.trial;
            AlertDialog.Builder builder=new AlertDialog.Builder(activity).setTitle(tr("Compare test results")).setNegativeButton(tr("Cancel"),null);
            if(rows.isEmpty())builder.setMessage(tr("No other test results"));
            else builder.setItems(names,(x,i)->{
                if(!allowed.getAsBoolean()||i<0||i>=rows.size())return;
                NamedLibrary.Trial second=rows.get(i).trial;
                new AlertDialog.Builder(activity).setTitle(tr("Compare test results"))
                    .setMessage(tr(first.digest.equals(second.digest)?"Same construction":"Different constructions")+"\n"+
                        tr(first.standard?"Standard drive v1 complete":"Free-drive test, not a standardized performance benchmark")+"\n\n"+
                        firstLabel+"\n→ "+names[i]+"\n\n"+designReport.apply(first.compare(second)))
                    .setPositiveButton(tr("OK"),null).show();
            });
            builder.show();
        }catch(IOException ex){failure.run();}
    }
}
