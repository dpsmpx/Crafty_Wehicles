package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.graphics.Typeface;
import android.view.*;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import com.dpsmpx.craftyvehicles.ui.CvUiStyle;
import java.util.function.*;

// Owns equipment dialog presentation, never a native handle or run generation.
// The Activity supplies a live generation predicate and validates page changes.
final class EquipmentDialogs {
    interface Buttons {Button create(String key,Runnable action,boolean primary);}
    interface Actions {void add(LinearLayout body,String key,Runnable action,boolean primary);}
    private final Activity host;
    private final Function<String,String> translate;
    private final Supplier<FrameLayout> hud;
    private final Runnable clear;
    private final Consumer<String> apply;
    private final Buttons buttons;
    private final Actions actions;
    private final BiConsumer<LinearLayout,String> note;
    private AlertDialog equipmentPanel;
    EquipmentDialogs(Activity host,Function<String,String> translate,Supplier<FrameLayout> hud,
        Runnable clear,Consumer<String> apply,Buttons buttons,Actions actions,BiConsumer<LinearLayout,String> note){
        this.host=host;this.translate=translate;this.hud=hud;this.clear=clear;this.apply=apply;
        this.buttons=buttons;this.actions=actions;this.note=note;
    }
    private String tr(String s){return translate.apply(s);}
    private int dp(float v){return Math.round(v*host.getResources().getDisplayMetrics().density);}
    private Button menuButton(String key,Runnable action,boolean primary){return buttons.create(key,action,primary);}
    private void menuAction(LinearLayout body,String key,Runnable action,boolean primary){actions.add(body,key,action,primary);}
    private void menuNote(LinearLayout body,String key){note.accept(body,key);}
    void closeEquipmentPanel(){
        if(equipmentPanel!=null){AlertDialog old=equipmentPanel;equipmentPanel=null;old.dismiss();}
    }

    void show(EquipmentPanelModel data,BooleanSupplier allowed){
        closeEquipmentPanel();clear.run();
        LinearLayout shell=new LinearLayout(host);shell.setOrientation(LinearLayout.VERTICAL);shell.setPadding(dp(8),dp(6),dp(8),dp(6));
        shell.setBackgroundColor(CvPalette.BACKGROUND);
        LinearLayout header=new LinearLayout(host);header.setGravity(Gravity.CENTER_VERTICAL);
        TextView title=new TextView(host);title.setTextColor(CvPalette.TEXT);title.setTextSize(20);title.setTypeface(null,Typeface.BOLD);
        header.addView(title,new LinearLayout.LayoutParams(0,-2,1));
        ScrollView scroll=new ScrollView(host);LinearLayout body=new LinearLayout(host);body.setOrientation(LinearLayout.VERTICAL);scroll.addView(body);
        final Runnable[] overview=new Runnable[1];
        Button back=menuButton("Back",()->overview[0].run(),false);header.addView(back);shell.addView(header);
        shell.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));
        java.util.function.Consumer<EquipmentPanelModel.Action> execute=action->{
            if(!allowed.getAsBoolean())return;
            closeEquipmentPanel();apply.accept(data.payload(action));
        };
        java.util.function.Consumer<EquipmentPanelModel.Module> openModule=module->{
            if(!allowed.getAsBoolean())return;
            body.removeAllViews();title.setText(tr(module.kind.label)+" #"+module.id);back.setVisibility(View.VISIBLE);
            for(EquipmentPanelModel.Action action:module.actions())menuAction(body,action.label,()->execute.accept(action),false);
            scroll.scrollTo(0,0);
        };
        overview[0]=()->{
            body.removeAllViews();title.setText(tr("Vehicle equipment"));back.setVisibility(View.GONE);
            if(data.modules.isEmpty())menuNote(body,"No installed controllable modules");
            String[] categories={"Cargo equipment","Mechanisms","Armament","Vehicle systems"};
            EquipmentPanelModel.Group[] groups=EquipmentPanelModel.Group.values();
            for(int i=0;i<3;i++){
                java.util.List<EquipmentPanelModel.Module> list=data.group(groups[i]);
                if(list.isEmpty())continue;
                menuNote(body,tr(categories[i])+" · "+list.size());
                for(EquipmentPanelModel.Module module:list)menuAction(body,tr(module.kind.label)+" #"+module.id,()->openModule.accept(module),false);
            }
            java.util.List<EquipmentPanelModel.Action> auxiliary=data.auxiliary();
            if(!auxiliary.isEmpty()){
                menuNote(body,categories[3]);
                for(EquipmentPanelModel.Action action:auxiliary)menuAction(body,action.label,()->execute.accept(action),false);
            }
            scroll.scrollTo(0,0);
        };
        AlertDialog dialog=new AlertDialog.Builder(host).setView(shell).setNegativeButton(tr("Close"),null).create();
        equipmentPanel=dialog;
        dialog.setOnDismissListener(d->{if(equipmentPanel==dialog)equipmentPanel=null;});
        overview[0].run();dialog.show();
        if(dialog.getWindow()!=null){
            int width=hud.get().getWidth()-hud.get().getPaddingLeft()-hud.get().getPaddingRight(),height=hud.get().getHeight()-hud.get().getPaddingTop()-hud.get().getPaddingBottom();
            dialog.getWindow().setLayout(width>=dp(720)?dp(420):-1,Math.max(dp(180),height));
        }
    }

    void pages(EquipmentPanelModel model,int selected,IntConsumer select){
        String[] pages=new String[model.pageCount()];
        for(int i=0;i<pages.length;i++){String ids=model.pageModules(i);pages[i]=(i+1)+"/"+pages.length+(ids.isEmpty()?"":" · #"+ids);}
        new AlertDialog.Builder(host).setTitle(tr("Equipment pages")).setSingleChoiceItems(pages,selected,(d,i)->{
            d.dismiss();select.accept(i);
        }).setNegativeButton(tr("Cancel"),null).show();
    }
}
