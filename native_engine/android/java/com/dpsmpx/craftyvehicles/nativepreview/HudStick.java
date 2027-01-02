package com.dpsmpx.craftyvehicles.nativepreview;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.view.MotionEvent;
import android.widget.Button;
import com.dpsmpx.craftyvehicles.ui.CvPalette;

// A normal HUD control for sizing and dragging. The stick keeps pointer
// ownership in ControlState, including when a finger travels beyond its rim.
final class HudStick extends Button {
    private final ControlState.Stick axis;
    private final boolean aim;
    private final Paint ink=new Paint(Paint.ANTI_ALIAS_FLAG);
    private int zone=TouchLayout.DEFAULT_DEADZONE;
    private float thumbX,thumbY;
    private Runnable preview;
    void onPreview(Runnable action){preview=action;}
    HudStick(Context host,ControlState.Stick axis,boolean aim){
        super(host);
        this.axis=axis;this.aim=aim;
        if(!aim)axis.onDriveChanged(()->{
            invalidate();
            if(preview!=null)preview.run();
        });
        setBackground(null);setStateListAnimator(null);
        setPadding(0,0,0,0);setMinimumWidth(0);setMinimumHeight(0);
        ink.setStrokeCap(Paint.Cap.ROUND);
    }
    void style(TouchLayout layout,boolean selected){
        if(!aim)axis.configureDrive(layout.preciseDrive,layout.brakeOnRelease);
        zone=layout.deadzone;setAlpha(layout.opacity/100f);setSelected(selected);invalidate();
    }
    void release(){finish(false);}
    private void finish(boolean lifted){
        if(lifted)axis.end(axis.pointer());else axis.cancel();
        thumbX=thumbY=0;setPressed(false);invalidate();
    }
    @Override protected void onDetachedFromWindow(){release();super.onDetachedFromWindow();}
    @Override protected void onSizeChanged(int w,int h,int oldW,int oldH){
        super.onSizeChanged(w,h,oldW,oldH);
        if(axis!=null&&axis.pointer()>=0)release();
    }
    @Override public boolean onTouchEvent(MotionEvent event){
        int action=event.getActionMasked();
        if(action==MotionEvent.ACTION_DOWN){
            // Permit camera swipes in the transparent corners.
            if(Math.hypot(event.getX()-getWidth()*.5f,event.getY()-getHeight()*.5f)>getWidth()*.5f)return false;
            getParent().requestDisallowInterceptTouchEvent(true);
            sample(event,0,true);setPressed(true);
        }else if(action==MotionEvent.ACTION_CANCEL){
            release();
        }else if(action==MotionEvent.ACTION_UP||action==MotionEvent.ACTION_POINTER_UP){
            if(event.getPointerId(event.getActionIndex())==axis.pointer())finish(true);
        }else if(action==MotionEvent.ACTION_MOVE&&axis.pointer()>=0){
            int index=event.findPointerIndex(axis.pointer());
            if(index<0)release();else sample(event,index,false);
        }
        return true;
    }
    private void sample(MotionEvent e,int index,boolean start){
        float travel=Math.max(1,getWidth()*.32f);
        float dx=(e.getX(index)-getWidth()*.5f)/travel,dy=(e.getY(index)-getHeight()*.5f)/travel;
        float limit=Math.max(1,(float)Math.hypot(dx,dy));
        thumbX=dx/limit;thumbY=dy/limit;
        int id=e.getPointerId(index);
        if(start)axis.start(id,dx,dy,zone);else axis.move(id,dx,dy,zone);
        invalidate();
    }
    private void paint(int color,float width){
        ink.setColor(color);
        ink.setStyle(width==0?Paint.Style.FILL:Paint.Style.STROKE);
        ink.setStrokeWidth(width);
    }
    @Override protected void onDraw(Canvas c){
        int save=c.save();
        float radius=Math.min(getWidth(),getHeight())*.5f;
        c.translate(getWidth()*.5f,getHeight()*.5f);c.scale(radius/100f,radius/100f);
        int color=aim?CvPalette.WARNING:CvPalette.ACCENT;
        boolean stopped=axis.braking();
        boolean active=axis.x()!=0||axis.y()!=0;
        paint(0x92101b24,0);c.drawCircle(0,0,97,ink);
        paint(isSelected()?CvPalette.SUCCESS:active?color:CvPalette.BORDER,isSelected()?5:2);
        c.drawCircle(0,0,96,ink);
        paint(0x65b5c5ce,1.5f);c.drawCircle(0,0,64,ink);
        for(int i=0;i<4;i++){
            paint(color,4);
            if(aim)c.drawLine(0,-86,0,-74,ink);
            else{
                c.drawLine(-9,-75,0,-83,ink);c.drawLine(0,-83,9,-75,ink);
            }
            paint(0x86b5c5ce,2);c.drawLine(59,-59,63,-63,ink);
            c.rotate(90);
        }
        float x=64*thumbX,y=64*thumbY;
        if(active){
            paint(color,5);c.drawLine(0,0,x,y,ink);
            c.drawCircle(0,0,5,ink);
        }
        c.translate(x,y);
        paint(CvPalette.BACKGROUND,0);c.drawCircle(0,0,32,ink);
        paint(active?color:CvPalette.RAISED,0);c.drawCircle(0,0,29,ink);
        paint(color,2);c.drawCircle(0,0,29,ink);
        paint(active?CvPalette.BACKGROUND:CvPalette.TEXT,3);
        if(stopped){
            paint(CvPalette.WARNING,4);
            c.drawCircle(0,0,16,ink);
            c.drawRect(-6,-6,6,6,ink);
        }else if(aim){
            c.drawCircle(0,0,11,ink);
            for(int i=0;i<4;i++){c.drawLine(0,-17,0,-8,ink);c.rotate(90);}
        }else{
            for(int i=-1;i<=1;i++)c.drawLine(-10,i*7,10,i*7,ink);
        }
        c.restoreToCount(save);
    }
}
