package com.dpsmpx.craftyvehicles.nativepreview;

import android.content.Context;
import android.graphics.*;
import android.os.Build;
import android.widget.Button;

// Remains a real Button (focus, enabled/pressed, accessibility and touch
// listeners), rather than a decorative ImageView. Style owns state colors.
final class HudIconButton extends Button {
    private HudGlyph glyph;
    private String labelKey="",translatedLabel="";
    private String badge="";
    void setBadge(String value){badge=value==null?"":value;invalidate();}
    private final Paint ink=new Paint(Paint.ANTI_ALIAS_FLAG);
    HudIconButton(Context context){super(context);}
    boolean label(String key,String translated){
        labelKey=key;translatedLabel=translated;glyph=HudGlyph.forKey(key);
        setTag(key);setText(glyph==null?translated:"");
        setContentDescription(translated);
        if(Build.VERSION.SDK_INT>=26)setTooltipText(translated);
        invalidate();return glyph!=null;
    }
    void copyPresentation(HudIconButton target){
        target.label(labelKey,translatedLabel);target.setBadge(badge);target.setContentDescription(getContentDescription());
        if(Build.VERSION.SDK_INT>=26)target.setTooltipText(getContentDescription());
    }
    @Override protected void onDraw(Canvas canvas){
        super.onDraw(canvas);
        float density=getResources().getDisplayMetrics().density;
        float side=Math.min(24*density,Math.min(getWidth(),getHeight())-4*density);
        if(glyph!=null&&side>0)drawGlyph(canvas,ink,glyph,getWidth()*0.5f,getHeight()*0.5f-(badge.isEmpty()?0:4*density),side,getCurrentTextColor());
        if(!badge.isEmpty()){
            ink.setStyle(Paint.Style.FILL);ink.setColor(getCurrentTextColor());ink.setTextSize(9*density);ink.setTextAlign(Paint.Align.CENTER);
            canvas.drawText(badge,getWidth()*0.5f,getHeight()-4*density,ink);
        }
    }
    static void drawGlyph(Canvas canvas,Paint paint,HudGlyph glyph,float x,float y,float side,int color){
        canvas.save();canvas.translate(x-side/2,y-side/2);canvas.scale(side/24,side/24);
        paint.setColor(color);paint.setStyle(Paint.Style.STROKE);paint.setStrokeWidth(1.9f);
        paint.setStrokeCap(Paint.Cap.ROUND);paint.setStrokeJoin(Paint.Join.ROUND);
        for(int[] line:glyph.strokes)for(int i=2;i<line.length;i+=2)
            canvas.drawLine(line[i-2],line[i-1],line[i],line[i+1],paint);
        paint.setStyle(Paint.Style.FILL);canvas.restore();
    }
}
