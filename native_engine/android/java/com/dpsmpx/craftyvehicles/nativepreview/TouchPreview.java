package com.dpsmpx.craftyvehicles.nativepreview;

import android.content.Context;
import android.graphics.*;
import android.view.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;

final class TouchPreview extends View {
    interface Translate {String label(String key);}
    interface Change {void update(TouchLayout layout);}
    private final Translate tr;
    private final Change change;
    private final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
    private TouchLayout draft;
    private TouchLayout.Geometry geometry;
    private int drag=-1,pointer=-1,originalInset,originalRaise;
    private float downX,downY;
    private int dp(float v){return Math.round(v*getResources().getDisplayMetrics().density);}
    TouchPreview(Context context,Translate tr,TouchLayout initial,Change change){
        super(context);this.tr=tr;this.draft=initial;this.change=change;setBackgroundColor(CvPalette.PANEL);setContentDescription(tr.label("Control layout preview"));
    }
    void setLayoutDraft(TouchLayout value){draft=value;invalidate();}
    private TouchLayout.Geometry layout(){return draft.geometry(getWidth(),dp(64),dp(50),dp(48),dp(2),Math.min(dp(48),getHeight()/4));}
    @Override protected void onDraw(Canvas c){
        super.onDraw(c);geometry=layout();int top=Math.max(0,getHeight()-geometry.totalHeight),gap=dp(2);
        drawBank(c,geometry.steerX,top+geometry.steerY,new String[]{"LEFT","RIGHT"},drag==0,gap);
        drawBank(c,geometry.pedalX,top+geometry.pedalY,new String[]{"REV","BRAKE","DRIVE"},drag==1,gap);
    }
    private void drawBank(Canvas c,int x,int y,String[] keys,boolean selected,int gap){
        for(int i=0;i<keys.length;i++){
            int left=x+i*(geometry.width+2*gap)+gap;
            RectF rect=new RectF(left,y+gap,left+geometry.width,y+gap+geometry.height);
            p.setColor(selected?CvPalette.ACTIVE:CvPalette.RAISED);p.setAlpha(draft.alpha());c.drawRoundRect(rect,dp(8),dp(8),p);
            HudGlyph glyph=HudGlyph.forKey(keys[i]);
            float side=Math.min(dp(24),Math.min(rect.width(),rect.height())-dp(4));
            if(glyph!=null&&side>0)HudIconButton.drawGlyph(c,p,glyph,rect.centerX(),rect.centerY(),side,CvPalette.TEXT);
        }
    }
    @Override public boolean onTouchEvent(android.view.MotionEvent e){
        int action=e.getActionMasked();
        if(action==MotionEvent.ACTION_DOWN){
            geometry=layout();if(geometry.stacked)return false;
            float x=e.getX(),y=e.getY();int top=Math.max(0,getHeight()-geometry.totalHeight);
            if(x>=geometry.steerX&&x<geometry.steerX+geometry.steerWidth&&y>=top+geometry.steerY&&y<top+geometry.steerY+geometry.height+dp(4))drag=0;
            else if(x>=geometry.pedalX&&x<geometry.pedalX+geometry.pedalWidth&&y>=top+geometry.pedalY&&y<top+geometry.pedalY+geometry.height+dp(4))drag=1;
            else return false;
            pointer=e.getPointerId(0);downX=x;downY=y;originalInset=drag==0?draft.steerInset:draft.pedalInset;originalRaise=drag==0?draft.steerRaise:draft.pedalRaise;
            getParent().requestDisallowInterceptTouchEvent(true);invalidate();return true;
        }
        if(drag<0)return false;
        int i=e.findPointerIndex(pointer);
        if(action==MotionEvent.ACTION_CANCEL||action==MotionEvent.ACTION_UP||(action==MotionEvent.ACTION_POINTER_UP&&e.getPointerId(e.getActionIndex())==pointer)||i<0){
            if(action==MotionEvent.ACTION_CANCEL){draft=draft.withPosition(drag==0,originalInset,originalRaise);change.update(draft);}
            drag=-1;pointer=-1;getParent().requestDisallowInterceptTouchEvent(false);invalidate();return true;
        }
        if(action==MotionEvent.ACTION_MOVE){
            boolean fromLeft=drag==0?!draft.mirrored:draft.mirrored;
            int inset=geometry.travel==0?originalInset:originalInset+Math.round((e.getX(i)-downX)*(fromLeft?1:-1)*100/geometry.travel);
            int raise=geometry.raise==0?originalRaise:originalRaise+Math.round((downY-e.getY(i))*100/geometry.raise);
            draft=draft.withPosition(drag==0,inset,raise);change.update(draft);invalidate();
        }
        return true;
    }
}
