package com.dpsmpx.craftyvehicles.nativepreview;

import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.Typeface;
import android.view.Gravity;
import android.view.View;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;

// The tiles are created once. Reports change text and bar values, not the
// view hierarchy. Unknown metrics hide their tile rather than show zero.
final class GameMetricStrip extends HorizontalScrollView {
    interface Translate {String label(String key);}
    private final LinearLayout row;
    private final Tile speed,heat,integrity,objective,clock,ammo;
    private final java.text.DecimalFormat number=new java.text.DecimalFormat("0.#");
    private int dp(float v){return Math.round(v*getResources().getDisplayMetrics().density);}
    private final class Tile extends LinearLayout {
        final TextView label,value;
        final ProgressBar bar;
        Tile(boolean progress){
            super(GameMetricStrip.this.getContext());setOrientation(VERTICAL);setPadding(dp(4),dp(1),dp(4),dp(1));setBackgroundColor(CvPalette.PANEL);setMinimumWidth(dp(HudMetrics.MIN_TILE_DP));
            label=new TextView(getContext());label.setTextSize(11);label.setTextColor(CvPalette.MUTED);label.setSingleLine(true);label.setIncludeFontPadding(false);addView(label,new LinearLayout.LayoutParams(-2,-2));
            value=new TextView(getContext());value.setTextSize(14);value.setTypeface(null,Typeface.BOLD);value.setSingleLine(true);value.setIncludeFontPadding(false);value.setTextColor(CvPalette.TEXT);addView(value,new LinearLayout.LayoutParams(-2,-2));
            bar=new ProgressBar(getContext(),null,android.R.attr.progressBarStyleHorizontal);
            bar.setMax(1000);bar.setProgressBackgroundTintList(ColorStateList.valueOf(CvPalette.DISABLED));bar.setProgressTintList(ColorStateList.valueOf(CvPalette.ACCENT));
            if(progress)addView(bar,new LinearLayout.LayoutParams(-1,dp(3)));
            LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-2,-2);lp.setMargins(dp(1),dp(1),dp(1),dp(1));row.addView(this,lp);
            setVisibility(GONE);
        }
        void update(String caption,String text,int color,int progress){
            if(!caption.contentEquals(label.getText()))label.setText(caption);
            if(!text.contentEquals(value.getText()))value.setText(text);
            if(value.getCurrentTextColor()!=color)value.setTextColor(color);
            if(bar.getParent()!=null){if(bar.getProgress()!=progress)bar.setProgress(progress);int tint=color==CvPalette.TEXT?CvPalette.ACCENT:color;ColorStateList old=bar.getProgressTintList();if(old==null||old.getDefaultColor()!=tint)bar.setProgressTintList(ColorStateList.valueOf(tint));}
            if(getVisibility()!=VISIBLE)setVisibility(VISIBLE);
        }
        void hide(){if(getVisibility()!=GONE)setVisibility(GONE);}
    }
    GameMetricStrip(Context context){
        super(context);setHorizontalScrollBarEnabled(false);setFillViewport(false);setClipToPadding(true);
        row=new LinearLayout(context);row.setGravity(Gravity.TOP);addView(row,new HorizontalScrollView.LayoutParams(-2,-2));
        speed=new Tile(false);heat=new Tile(true);integrity=new Tile(true);objective=new Tile(true);clock=new Tile(false);ammo=new Tile(false);
        setVisibility(GONE);
    }
    void clear(){for(Tile t:new Tile[]{speed,heat,integrity,objective,clock,ammo})t.hide();setVisibility(GONE);}
    void render(HudMetrics m,Translate tr){
        if(m==null){clear();return;}
        if(m.speed>=0)speed.update(tr.label("Speed"),number.format(m.speed*3.6)+" "+tr.label("km/h"),CvPalette.TEXT,0);else speed.hide();
        if(m.heat>=0)heat.update(tr.label("Heat"),number.format(m.heat)+"%"+(m.overheated>0?" !"+m.overheated:""),m.overheated>0?CvPalette.ERROR:m.heat>=75?CvPalette.WARNING:CvPalette.TEXT,HudMetrics.progress(m.heat/100));else heat.hide();
        if(m.integrity>=0)integrity.update(tr.label("Integrity"),number.format(m.integrity)+"%",m.integrity<50?CvPalette.WARNING:CvPalette.SUCCESS,HudMetrics.progress(m.integrity/100));else integrity.hide();
        if(m.total>0)objective.update(tr.label(m.objectiveLabel()),m.done+" / "+m.total,CvPalette.TEXT,m.objectiveProgress());else objective.hide();
        if(m.timer!=0)clock.update(tr.label(m.timer==HudMetrics.REMAINING?"Time remaining":"Elapsed time"),HudMetrics.clock(m.seconds,m.timer==HudMetrics.REMAINING),m.timer==HudMetrics.REMAINING&&m.seconds<=15?CvPalette.WARNING:CvPalette.TEXT,0);else clock.hide();
        if(m.group>=1)ammo.update(tr.label("Ammo")+" · "+tr.label("Group "+m.group),m.loaded+" / "+m.reserve,m.loaded==0?CvPalette.WARNING:CvPalette.TEXT,0);else ammo.hide();
        boolean visible=false;for(int i=0;i<row.getChildCount();i++)if(row.getChildAt(i).getVisibility()==VISIBLE){visible=true;break;}
        int next=visible?VISIBLE:GONE;if(getVisibility()!=next)setVisibility(next);
    }
}
