package com.dpsmpx.craftyvehicles.nativepreview;

import android.content.Context;
import android.view.MotionEvent;
import android.view.View;
import android.widget.FrameLayout;
import java.util.function.IntConsumer;

// Reserved HUD row. Horizontal drag moves within the row; vertical drag
// commits a top/bottom dock change only after the pointer is released.
final class HudDockRow extends FrameLayout {
    private final View item;
    private final IntConsumer moved;
    private int anchor,pointer=-1,original;
    private float startX,startY;
    private boolean bottom;
    private java.util.function.Consumer<Boolean> dockMoved;
    private boolean editing;
    HudDockRow(Context context,View item,IntConsumer moved){
        super(context);this.item=item;this.moved=moved;
        addView(item,new FrameLayout.LayoutParams(-2,-2));
    }
    void setAnchor(int value){
        value=HudMetrics.anchor(value);
        if(anchor!=value){anchor=value;requestLayout();}
    }
    void setEditing(boolean value){editing=value;pointer=-1;}
    void setDock(boolean value,java.util.function.Consumer<Boolean> callback){bottom=value;dockMoved=callback;}
    @Override protected void onLayout(boolean changed,int l,int t,int r,int b){
        super.onLayout(changed,l,t,r,b);
        if(item.getVisibility()!=GONE){
            int x=HudMetrics.dockOffset(getWidth(),item.getMeasuredWidth(),anchor);
            item.offsetLeftAndRight(x-item.getLeft());
        }
    }
    @Override public boolean onInterceptTouchEvent(MotionEvent event){
        if(!editing||item.getVisibility()!=VISIBLE)return false;
        if(event.getActionMasked()==MotionEvent.ACTION_DOWN){
            float x=event.getX(),y=event.getY();
            return x>=item.getLeft()&&x<item.getRight()&&y>=item.getTop()&&y<item.getBottom();
        }
        return pointer!=-1;
    }
    @Override public boolean onTouchEvent(MotionEvent event){
        if(!editing)return false;
        switch(event.getActionMasked()){
            case MotionEvent.ACTION_DOWN:
                if(item.getVisibility()!=VISIBLE||event.getX()<item.getLeft()||event.getX()>=item.getRight()||event.getY()<item.getTop()||event.getY()>=item.getBottom())return false;
                pointer=event.getPointerId(0);startX=event.getRawX();startY=event.getRawY();original=anchor;return true;
            case MotionEvent.ACTION_MOVE:
                int i=event.findPointerIndex(pointer);if(i!=0)return true;
                int x=HudMetrics.dockOffset(getWidth(),item.getMeasuredWidth(),original)+Math.round(event.getRawX()-startX);
                setAnchor(HudMetrics.dockAnchor(getWidth(),item.getMeasuredWidth(),x,original));moved.accept(anchor);return true;
            case MotionEvent.ACTION_CANCEL:
                if(pointer!=-1){setAnchor(original);moved.accept(anchor);}pointer=-1;return true;
            case MotionEvent.ACTION_POINTER_UP:
                if(event.getPointerId(event.getActionIndex())!=pointer)return true;
                // The tracked finger ended; commit exactly as on ACTION_UP.
            case MotionEvent.ACTION_UP:
                if(pointer==event.getPointerId(event.getActionIndex())){
                    boolean next=HudMetrics.bottomDock(bottom,Math.round(event.getY(event.getActionIndex())-event.getY(0)+event.getRawY()-startY),Math.round(40*getResources().getDisplayMetrics().density));
                    pointer=-1;
                    if(next!=bottom&&dockMoved!=null){bottom=next;post(()->{if(editing&&dockMoved!=null)dockMoved.accept(next);});}
                }else pointer=-1;
                performClick();return true;
            default:return pointer!=-1;
        }
    }
    @Override public boolean performClick(){super.performClick();return true;}
}
