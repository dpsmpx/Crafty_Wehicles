package com.dpsmpx.craftyvehicles.ui;
import static com.dpsmpx.craftyvehicles.ui.CvPalette.*;
import android.content.res.ColorStateList;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.StateListDrawable;
import android.widget.Button;

// Shared component styles for game and server.
public final class CvUiStyle {
    private CvUiStyle(){}
    private static int withAlpha(int c,int a){return (c&0xffffff)|(Math.max(0,Math.min(255,a))<<24);}
    private static GradientDrawable shape(int color,int border,int radius,int stroke,int alpha){
        GradientDrawable d=new GradientDrawable();d.setColor(withAlpha(color,alpha));d.setCornerRadius(radius);d.setStroke(stroke,border);return d;
    }
    public static void button(Button button,int radius,int stroke,int alpha,boolean primary,boolean danger){
        StateListDrawable background=new StateListDrawable();
        background.addState(new int[]{-android.R.attr.state_enabled},shape(DISABLED,BORDER,radius,stroke,alpha));
        background.addState(new int[]{android.R.attr.state_pressed},shape(ACTIVE,ACCENT,radius,stroke,255));
        background.addState(new int[]{android.R.attr.state_focused},shape(ACTIVE,ACCENT,radius,stroke,255));
        background.addState(new int[]{},shape(danger?DANGER:primary?ACCENT:PANEL,primary?ACCENT:BORDER,radius,stroke,alpha));
        button.setBackgroundTintList(null);
        button.setBackground(background);
        int normal=primary&&!danger?BACKGROUND:TEXT;
        button.setTextColor(new ColorStateList(new int[][]{{-android.R.attr.state_enabled},{android.R.attr.state_pressed},{android.R.attr.state_focused},{}},new int[]{MUTED,TEXT,TEXT,normal}));
        button.setTypeface(null,Typeface.BOLD);button.setAllCaps(false);
        button.setStateListAnimator(null);
    }
}
