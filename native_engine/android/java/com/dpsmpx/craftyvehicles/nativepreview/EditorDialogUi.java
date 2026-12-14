package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.view.*;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import java.util.function.*;

// UI-thread presentation only. All edits, lifecycle checks and native access
// remain with the Activity; the predicate is evaluated at the time of action.
abstract class EditorDialogUi {
    interface Buttons {Button create(String key,Runnable action,boolean primary);}
    final Activity host;
    final BooleanSupplier allowed;
    private final Function<String,String> translate;
    private final Function<String[],String[]> labels;
    private final BiConsumer<String,String> command;
    private final Consumer<String> message;
    private final Runnable clear;
    private final Buttons buttons;
    EditorDialogUi(Activity host,Function<String,String> translate,Function<String[],String[]> labels,BooleanSupplier allowed,BiConsumer<String,String> command,Consumer<String> message,Runnable clear,Buttons buttons){
        this.host=host;this.translate=translate;this.labels=labels;this.allowed=allowed;this.command=command;this.message=message;this.clear=clear;this.buttons=buttons;
    }
    final String tr(String value){return translate.apply(value);}
    final String[] tr(String[] value){return labels.apply(value);}
    final int dp(float v){return Math.round(v*host.getResources().getDisplayMetrics().density);}
    final void editCommand(String name,String payload){command.accept(name,payload);}
    final void editorMessage(String value){message.accept(value);}
    final void clearInput(){clear.run();}
    final Button menuButton(String key,Runnable action,boolean primary){return buttons.create(key,action,primary);}
    final void menuNote(LinearLayout body,String key){
        TextView note=new TextView(host);note.setText(tr(key));note.setTextColor(CvPalette.MUTED);
        note.setTextSize(14);note.setPadding(dp(4),dp(6),dp(4),dp(6));body.addView(note);
    }
}
