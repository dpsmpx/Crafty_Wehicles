package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.widget.*;
import android.view.InputDevice;
import android.view.MotionEvent;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import java.util.function.*;

// Presentation only. Activity rechecks generation and mode before actions.
final class HudDetailsDialogs {
    private final Activity activity;
    private final Function<String,String> translate;
    private final Function<String[],String[]> labels;
    HudDetailsDialogs(Activity activity,Function<String,String> translate,Function<String[],String[]> labels){this.activity=activity;this.translate=translate;this.labels=labels;}
    private String tr(String s){return translate.apply(s);}
    private String[] tr(String[] s){return labels.apply(s);}
    private int dp(float v){return Math.round(v*activity.getResources().getDisplayMetrics().density);}
    void details(HudState snapshot,String fallback,boolean editing,boolean overflowAvailable,boolean liveReportHidden,
                 BooleanSupplier detailsAllowed,BooleanSupplier russian,Runnable overflow,Runnable toggle){
        if(snapshot==null){
            String report=fallback;
            new AlertDialog.Builder(activity).setMessage(report.isEmpty()?tr("Waiting for game status"):report).setPositiveButton(tr("OK"),null).show();return;
        }
        String[] detailItems=overflowAvailable?new String[]{"Game information","Diagnostics","Additional direct controls"}:new String[]{"Game information","Diagnostics"};
        AlertDialog.Builder detailMenu=new AlertDialog.Builder(activity).setTitle(tr("Details"))
            .setItems(tr(detailItems),(d,i)->{
                if(!detailsAllowed.getAsBoolean())return;
                if(i==2){overflow.run();return;}
                String value=i==0?snapshot.gameplay():snapshot.diagnostics;
                if(value.isEmpty())value=tr(i==0?"No game information":"Enable extended diagnostics in Settings for more metrics");
                String report=UiLanguage.hud(value,russian.getAsBoolean());
                ScrollView scroll=new ScrollView(activity);TextView text=new TextView(activity);
                text.setText(report);text.setTextColor(CvPalette.TEXT);text.setTextSize(14);text.setTextIsSelectable(true);
                text.setPadding(dp(16),dp(8),dp(16),dp(8));scroll.addView(text);
                new AlertDialog.Builder(activity).setTitle(tr(i==0?"Game information":"Diagnostics")).setView(scroll)
                    .setPositiveButton(tr("Close"),null).setNeutralButton(tr("Copy"),(x,w)->{
                        activity.getSystemService(ClipboardManager.class).setPrimaryClip(ClipData.newPlainText("Crafty Vehicles HUD",report));
                    }).show();
            }).setNegativeButton(tr("Cancel"),null);
        if(!editing)detailMenu.setNeutralButton(tr(liveReportHidden?"Show live report":"Hide live report"),(d,w)->{
            toggle.run();
        });
        detailMenu.show();
    }
    void hidden(java.util.List<Button> available,Consumer<Button> activate){
        String[] names=new String[available.size()];for(int i=0;i<names.length;i++)names[i]=available.get(i).getContentDescription().toString();
        new AlertDialog.Builder(activity).setTitle(tr("Additional direct controls")).setItems(names,(d,i)->{
            if(i<0||i>=available.size())return;
            activate.accept(available.get(i));
        }).setNegativeButton(tr("Cancel"),null).show();
    }

    void camera(Runnable zoomIn,Runnable zoomOut){
        new AlertDialog.Builder(activity).setTitle(tr("Camera"))
            .setMessage(tr("Drag to orbit and pinch to zoom. Buttons are available as an alternative."))
            .setPositiveButton(tr("Zoom in"),(d,w)->zoomIn.run())
            .setNeutralButton(tr("Zoom out"),(d,w)->zoomOut.run())
            .setNegativeButton(tr("Close"),null).show();
    }
    void controllers(Runnable refresh){
        StringBuilder report=new StringBuilder();int count=0;
        for(int id:InputDevice.getDeviceIds()){
            InputDevice device=InputDevice.getDevice(id);
            if(device==null||device.isVirtual())continue;
            int sources=device.getSources();
            boolean joystick=(sources&InputDevice.SOURCE_JOYSTICK)==InputDevice.SOURCE_JOYSTICK;
            boolean pad=(sources&InputDevice.SOURCE_GAMEPAD)==InputDevice.SOURCE_GAMEPAD;
            boolean keys=(sources&InputDevice.SOURCE_KEYBOARD)==InputDevice.SOURCE_KEYBOARD&&device.getKeyboardType()==InputDevice.KEYBOARD_TYPE_ALPHABETIC;
            if(!joystick&&!pad&&!keys)continue;
            if(++count>32)break;
            if(report.length()>0)report.append("\n\n");
            report.append(device.getName());
            if(pad||joystick)report.append(" · ").append(tr("Gamepad"));
            if(keys)report.append(" · ").append(tr("Keyboard"));
            if(joystick)for(InputDevice.MotionRange range:device.getMotionRanges()){
                if((range.getSource()&InputDevice.SOURCE_JOYSTICK)!=InputDevice.SOURCE_JOYSTICK)continue;
                report.append("\n").append(MotionEvent.axisToString(range.getAxis())).append(": ").append(range.getMin()).append(" … ").append(range.getMax())
                    .append(" · ").append(tr("Hardware dead zone")).append(" ").append(range.getFlat());
            }
        }
        if(report.length()==0)report.append(tr("No physical keyboard or gamepad detected"));
        TextView info=new TextView(activity);info.setText(report.toString());info.setTextColor(CvPalette.TEXT);info.setTextSize(14);info.setPadding(dp(16),dp(8),dp(16),dp(8));
        ScrollView scroll=new ScrollView(activity);scroll.addView(info);
        new AlertDialog.Builder(activity).setTitle(tr("Connected controllers")).setView(scroll).setPositiveButton(tr("Close"),null)
            .setNeutralButton(tr("Refresh"),(dialog,which)->{refresh.run();}).show();
    }
}
