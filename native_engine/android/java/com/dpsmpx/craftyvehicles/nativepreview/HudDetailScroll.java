package com.dpsmpx.craftyvehicles.nativepreview;

import android.content.Context;
import android.widget.ScrollView;
import android.widget.TextView;

// Wrap short reports instead of reserving a fixed opaque strip. The full
// report remains scrollable and is also available via Details.
final class HudDetailScroll extends ScrollView {
    private final TextView report;
    private int available=Integer.MAX_VALUE;
    private boolean compact;
    HudDetailScroll(Context context,TextView report){
        super(context);
        this.report=report;
        setFillViewport(false);
        addView(report,new ScrollView.LayoutParams(-1,-2));
    }
    void setCompact(boolean value){
        if(compact!=value){compact=value;scrollTo(0,0);requestLayout();}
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
        super.onMeasure(widthSpec,MeasureSpec.makeMeasureSpec(limit,MeasureSpec.AT_MOST));
    }
}
