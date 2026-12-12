package com.dpsmpx.craftyvehicles.nativepreview;

import android.content.Context;
import android.widget.ScrollView;
import android.widget.TextView;

// Wrap short reports instead of reserving a fixed opaque strip. The full
// report remains scrollable and is also available via Details.
final class HudDetailScroll extends ScrollView {
    private final TextView report;
    private int available=Integer.MAX_VALUE;
    private boolean compact,docked;
    HudDetailScroll(Context context,TextView report){
        super(context);
        this.report=report;
        setFillViewport(false);
        setVerticalScrollBarEnabled(true);
        addView(report,new ScrollView.LayoutParams(-1,-2));
    }
    void setCompact(boolean value){
        if(compact!=value){compact=value;scrollTo(0,0);requestLayout();}
    }
    void setDocked(boolean value){
        if(docked!=value){docked=value;requestLayout();}
    }
    void setAvailableHeight(int value){
        value=Math.max(0,value);
        if(available!=value){available=value;requestLayout();}
    }
    @Override protected void onMeasure(int widthSpec,int heightSpec){
        int normal=Math.round(84*getResources().getDisplayMetrics().density);
        int limit=HudMetrics.detailHeight(available,normal,report.getLineHeight(),
                report.getCompoundPaddingTop()+report.getCompoundPaddingBottom()+getPaddingTop()+getPaddingBottom(),compact);
        if(MeasureSpec.getMode(heightSpec)!=MeasureSpec.UNSPECIFIED)
            limit=Math.min(limit,MeasureSpec.getSize(heightSpec));
        if(docked&&MeasureSpec.getMode(widthSpec)!=MeasureSpec.UNSPECIFIED){
            int safe=MeasureSpec.getSize(widthSpec);
            int width=HudMetrics.reportWidth(safe,Math.round(600*getResources().getDisplayMetrics().density));
            widthSpec=MeasureSpec.makeMeasureSpec(width,MeasureSpec.AT_MOST);
        }
        super.onMeasure(widthSpec,MeasureSpec.makeMeasureSpec(limit,MeasureSpec.AT_MOST));
    }
}
