package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import java.text.DateFormat;
import java.util.Date;
import java.util.function.BooleanSupplier;
import java.util.function.Consumer;
import java.util.function.Function;

// Presentation only. The Activity owns recovery locking, checkpoint
// verification and native import; opening/cancelling does not clone JSON.
final class RecoveryDraftDialog {
    private RecoveryDraftDialog(){}
    static void show(Activity host,boolean maps,NamedLibrary data,Function<String,String> tr,
        BooleanSupplier allowed,Consumer<NamedLibrary.Entry> restore,
        Consumer<NamedLibrary.Entry> discard,Runnable failure){
        if(!allowed.getAsBoolean())return;
        if(!data.matchesKind(maps)||data.entries().size()>1){failure.run();return;}
        String title=tr.apply(maps?"Recover map draft":"Recover draft");
        if(data.entries().isEmpty()){
            new AlertDialog.Builder(host).setTitle(title).setMessage(tr.apply("No recovery draft saved"))
                .setPositiveButton(tr.apply("OK"),null).show();return;
        }
        NamedLibrary.Entry entry=data.entries().get(0);
        String date=DateFormat.getDateTimeInstance().format(new Date(entry.modified));
        new AlertDialog.Builder(host).setTitle(title)
            .setMessage(date+" · "+entry.size()+" B\n"+tr.apply(maps?"Restore the map draft? Named maps are unchanged.":"Restore the recovery draft in the garage? Your named designs are unchanged."))
            .setPositiveButton(tr.apply("Restore"),(d,w)->{
                if(allowed.getAsBoolean())restore.accept(entry);
            })
            .setNeutralButton(tr.apply("Discard"),(d,w)->{
                if(!allowed.getAsBoolean())return;
                new AlertDialog.Builder(host).setMessage(tr.apply("Discard the recovery draft? Named designs are unchanged."))
                    .setPositiveButton(tr.apply("Discard"),(a,b)->{
                        if(allowed.getAsBoolean())discard.accept(entry);
                    }).setNegativeButton(tr.apply("Cancel"),null).show();
            }).setNegativeButton(tr.apply("Cancel"),null).show();
    }
}
