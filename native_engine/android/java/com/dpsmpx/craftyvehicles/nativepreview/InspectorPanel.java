package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.graphics.Typeface;
import android.view.*;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import java.util.function.*;

// UI-thread owner of the selected-element inspector and its dock. Native
// commands, lifecycle guards, and the control-layout refresh stay in Activity.
final class InspectorPanel extends EditorDialogUi {
    private final Supplier<FrameLayout> hud;
    private final Supplier<LinearLayout> hudTop,editorPanel;
    private final Runnable refit,closeParts;
    private final Consumer<SelectionInspector> profile;
    private View inspectorDock;
    InspectorPanel(Activity host,Function<String,String> translate,Function<String[],String[]> labels,
        BooleanSupplier allowed,BiConsumer<String,String> command,Consumer<String> message,Runnable clearInput,Buttons buttons,
        Supplier<FrameLayout> hud,Supplier<LinearLayout> hudTop,Supplier<LinearLayout> editorPanel,
        Runnable refit,Runnable closeParts,Consumer<SelectionInspector> profile){
        super(host,translate,labels,allowed,command,message,clearInput,buttons);
        this.hud=hud;this.hudTop=hudTop;this.editorPanel=editorPanel;this.refit=refit;this.closeParts=closeParts;this.profile=profile;
    }
    boolean docked(){return inspectorDock!=null;}

    void closeInspector(){
        if(inspectorDock!=null&&hud.get()!=null)hud.get().removeView(inspectorDock);
        inspectorDock=null;refit.run();
    }

    private int inspectorWidth(){
        if(hud.get()==null||hudTop.get()==null||editorPanel.get()==null)return 0;
        int width=hud.get().getWidth()-hud.get().getPaddingLeft()-hud.get().getPaddingRight();
        int height=SelectionInspector.dockHeight(hud.get().getHeight()-hud.get().getPaddingTop()-hud.get().getPaddingBottom(),hudTop.get().getMeasuredHeight(),editorPanel.get().getMeasuredHeight(),dp(4));
        float density=host.getResources().getDisplayMetrics().density;
        return SelectionInspector.dockWidth((int)(width/density),(int)(height/density));
    }

    void layoutInspector(){
        if(inspectorDock==null)return;
        int width=inspectorWidth();if(width==0){closeInspector();return;}
        int top=hudTop.get().getMeasuredHeight()+dp(4);
        int height=SelectionInspector.dockHeight(hud.get().getHeight()-hud.get().getPaddingTop()-hud.get().getPaddingBottom(),hudTop.get().getMeasuredHeight(),editorPanel.get().getMeasuredHeight(),dp(4));
        if(height<=0){closeInspector();return;}
        FrameLayout.LayoutParams old=(FrameLayout.LayoutParams)inspectorDock.getLayoutParams();
        if(old.width!=dp(width)||old.height!=height||old.topMargin!=top){
            FrameLayout.LayoutParams p=new FrameLayout.LayoutParams(dp(width),height,Gravity.TOP|Gravity.RIGHT);p.topMargin=top;
            inspectorDock.setLayoutParams(p);
        }
    }

    void selectionPanel(){
        if(!allowed.getAsBoolean())return;
        if(inspectorDock!=null){closeInspector();return;}
        closeParts.run();clearInput();editCommand("editor_inspect","");
    }

    private void inspectorAction(LinearLayout body,String key,Runnable action,boolean primary,Runnable dismiss){
        Button button=menuButton(key,()->{if(!allowed.getAsBoolean())return;dismiss.run();action.run();},primary);
        button.setTextSize(14);button.setMinHeight(dp(48));button.setMinimumHeight(dp(48));button.setPadding(dp(6),dp(3),dp(6),dp(3));
        LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);lp.setMargins(dp(2),dp(1),dp(2),dp(1));body.addView(button,lp);
    }

    private String inspectorValue(String key,String value){
        try{
            if("Material".equals(key)){int i=Integer.parseInt(value);if(i>=0&&i<3)return tr(new String[]{"Steel","Aluminium","Composite"}[i]);}
            if("Section".equals(key)){int i=Integer.parseInt(value);if(i>=0&&i<3)return tr(new String[]{"Light","Standard","Heavy"}[i]);}
            if("Mass (kg)".equals(key)||"Free length (m)".equals(key)||"Stiffness".equals(key)||"Damping".equals(key)||"Force limit (N)".equals(key)||"Break force (N)".equals(key))
                return new java.text.DecimalFormat("0.##").format(Double.parseDouble(value));
        }catch(NumberFormatException ignored){}
        return value;
    }

    void showSelectionInspector(String raw){
        SelectionInspector info=SelectionInspector.parse(raw);
        if(info==null||!allowed.getAsBoolean())return;
        closeInspector();
        LinearLayout shell=new LinearLayout(host);shell.setOrientation(LinearLayout.VERTICAL);shell.setBackgroundColor(CvPalette.PANEL);shell.setPadding(dp(8),dp(6),dp(8),dp(6));shell.setClickable(true);
        boolean docked=inspectorWidth()>0;
        AlertDialog[] dialog=new AlertDialog[1];
        Runnable dismiss=()->{if(docked)closeInspector();else if(dialog[0]!=null)dialog[0].dismiss();};
        LinearLayout head=new LinearLayout(host);head.setGravity(Gravity.CENTER_VERTICAL);
        TextView title=new TextView(host);title.setText(tr("Properties"));title.setTextColor(CvPalette.TEXT);title.setTextSize(16);title.setTypeface(null,Typeface.BOLD);
        head.addView(title,new LinearLayout.LayoutParams(0,-2,1));
        Button close=menuButton("Close",dismiss,false);close.setTextSize(13);close.setMinimumHeight(dp(48));close.setMinHeight(dp(48));close.setPadding(dp(6),dp(2),dp(6),dp(2));head.addView(close);shell.addView(head);
        ScrollView scroll=new ScrollView(host);LinearLayout body=new LinearLayout(host);body.setOrientation(LinearLayout.VERTICAL);scroll.addView(body);
        shell.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));
        TextView name=new TextView(host);name.setText(tr(info.name)+(info.id>0?" #"+info.id:info.count>0?" · "+info.count:""));
        name.setTextColor(CvPalette.ACCENT);name.setTextSize(16);name.setPadding(dp(2),dp(2),dp(2),dp(3));body.addView(name);
        for(java.util.Map.Entry<String,String> field:info.properties.entrySet()){
            TextView detail=new TextView(host);detail.setText(tr(field.getKey())+": "+inspectorValue(field.getKey(),field.getValue()));
            detail.setTextColor(CvPalette.TEXT);detail.setTextSize(13);detail.setPadding(dp(2),dp(1),dp(2),dp(1));body.addView(detail);
        }
        if(info.kind!=SelectionInspector.Kind.NONE){
            if(info.has(SelectionInspector.POSITION))inspectorAction(body,"Edit selected position",()->editCommand("element_position",""),true,dismiss);
            if(info.has(SelectionInspector.BEAM_PROFILE)||info.has(SelectionInspector.FLEX_PROFILE))inspectorAction(body,"Connection profile",()->profile.accept(info),true,dismiss);
            if(info.has(SelectionInspector.LOGIC))inspectorAction(body,"Logic settings",()->editCommand("logic_get",""),false,dismiss);
            if(info.has(SelectionInspector.TUNING))inspectorAction(body,"Part tuning",()->editCommand("tune_get",""),false,dismiss);
            if(info.kind==SelectionInspector.Kind.PART||info.kind==SelectionInspector.Kind.GROUP)inspectorAction(body,"Paint parts",()->editCommand("paint_ui",""),false,dismiss);
            inspectorAction(body,"Transform selection",()->editCommand("group_scope_ui",""),false,dismiss);
            inspectorAction(body,"Delete selection",()->editCommand("erase_preview",""),false,dismiss);
            inspectorAction(body,"Clear selection",()->editCommand("group_clear",""),false,dismiss);
        }
        inspectorAction(body,"Select",()->editCommand("select",""),false,dismiss);
        inspectorAction(body,"Toggle group selection",()->editCommand("group",""),false,dismiss);
        inspectorAction(body,"Select entire design",()->editCommand("group_select_all",""),false,dismiss);
        inspectorAction(body,"Construction elements",()->editCommand("element_list",""),false,dismiss);
        inspectorAction(body,"Edit group selection",()->editCommand("group_list",""),false,dismiss);
        inspectorAction(body,"Check construction",()->editCommand("design_stats",""),false,dismiss);
        inspectorAction(body,"Toggle engineering overlay",()->editCommand("engineering_overlay",""),false,dismiss);
        if(docked){
            inspectorDock=shell;hud.get().addView(shell,new FrameLayout.LayoutParams(dp(inspectorWidth()),dp(180),Gravity.TOP|Gravity.RIGHT));layoutInspector();refit.run();
        }else{
            dialog[0]=new AlertDialog.Builder(host).setView(shell).create();dialog[0].show();
            if(dialog[0].getWindow()!=null)dialog[0].getWindow().setLayout(Math.min(hud.get().getWidth(),dp(480)),Math.max(dp(180),hud.get().getHeight()-dp(40)));
        }
    }
}
