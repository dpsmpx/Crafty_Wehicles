package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import java.util.function.Function;
import java.util.function.IntConsumer;

// Selection and confirmation only: no benchmark state or native handles.
final class BenchmarkDialogs {
    private final Activity activity;
    private final Function<String,String> translate;
    BenchmarkDialogs(Activity activity,Function<String,String> translate){this.activity=activity;this.translate=translate;}
    private String tr(String s){return translate.apply(s);}
    void choose(IntConsumer confirm){
        new AlertDialog.Builder(activity).setTitle(tr("Automatic benchmark"))
            .setItems(new String[]{
                tr("Model comparison (ABBA) — 12 cases, about 2.5 minutes"),
                tr("Full graphics benchmark — 72 cases, about 15 minutes"),
                tr("Sustained models ABBA — 4 phases, about 12 minutes")
            },(d,which)->confirm.accept(which))
            .setNegativeButton(tr("Cancel"),null).show();
    }
    void confirm(int suite,Runnable launch){
        new AlertDialog.Builder(activity).setTitle(tr(suite==BenchmarkPlan.SUITE_SUSTAINED?"Sustained models ABBA":suite==BenchmarkPlan.SUITE_MODELS?"Model comparison (ABBA)":"Automatic benchmark"))
            .setMessage(tr("Your settings and saved vehicles are not changed. Exit multiplayer first. Allow extra time for setup.")+
                (suite==BenchmarkPlan.SUITE_SUSTAINED?"\n\n"+tr("Continuous stress test. Stop if the device gets too hot. Android critical thermal status stops the test when available."):""))
            .setNegativeButton(tr("Cancel"),null).setPositiveButton(tr("Start"),(d,w)->{
                launch.run();
            }).show();
    }
}
