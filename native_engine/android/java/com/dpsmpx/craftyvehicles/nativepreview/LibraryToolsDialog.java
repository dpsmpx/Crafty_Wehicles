package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import java.util.function.BooleanSupplier;
import java.util.function.Function;

// Keep ordered labels and actions paired; Activity owns storage and native dispatch.
final class LibraryToolsDialog {
    private LibraryToolsDialog(){}
    static void show(Activity host,boolean maps,Function<String,String> translate,BooleanSupplier allowed,
        Runnable templates,Runnable importJson,Runnable exportJson,Runnable migrate,
        Runnable exportBackup,Runnable mergeBackup,Runnable recover,Runnable back){
        if(!allowed.getAsBoolean())return;
        String[] names=maps?new String[]{"Import map JSON","Export map JSON","Migrate old saves",
            "Export library backup","Merge library backup","Recover map draft"}:
            new String[]{"Vehicle templates","Import blueprint JSON","Export blueprint JSON",
                "Migrate old saves","Export library backup","Merge library backup"};
        Runnable[] actions=maps?new Runnable[]{importJson,exportJson,migrate,exportBackup,mergeBackup,recover}:
            new Runnable[]{templates,importJson,exportJson,migrate,exportBackup,mergeBackup};
        for(int i=0;i<names.length;i++)names[i]=translate.apply(names[i]);
        new AlertDialog.Builder(host).setTitle(translate.apply("Library tools")).setItems(names,(d,i)->{
            if(allowed.getAsBoolean()&&i>=0&&i<actions.length)actions[i].run();
        }).setNegativeButton(translate.apply("Back"),(d,w)->{
            if(allowed.getAsBoolean())back.run();
        }).show();
    }
}
