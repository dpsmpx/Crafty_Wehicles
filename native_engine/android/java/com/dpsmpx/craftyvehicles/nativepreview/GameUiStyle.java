package com.dpsmpx.craftyvehicles.nativepreview;
import android.content.res.ColorStateList;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.StateListDrawable;
import android.widget.Button;

// Initial engineering-themed palette. Rendering materials are separate.
final class GameUiStyle {
    static final int BACKGROUND=0xff101b24,PANEL=0xff20313e,TEXT=0xfff1f5f8,MUTED=0xffb5c5ce;
    static final int BORDER=0xff617c8b,ACCENT=0xff58a6f0,ACTIVE=0xff38596a,DANGER=0xff8b3939,DISABLED=0xff37444e;
    private static int withAlpha(int c,int a){return (c&0xffffff)|(Math.max(0,Math.min(255,a))<<24);}
    private static GradientDrawable shape(int color,int border,int radius,int stroke,int alpha){
        GradientDrawable d=new GradientDrawable();d.setColor(withAlpha(color,alpha));d.setCornerRadius(radius);d.setStroke(stroke,border);return d;
    }
    static void button(Button button,int radius,int stroke,int alpha,boolean primary,boolean danger){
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
