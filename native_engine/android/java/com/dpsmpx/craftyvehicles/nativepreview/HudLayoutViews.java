package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.*;
import java.util.function.IntUnaryOperator;

// Layout-only primitives shared by the Activity and panels.
final class HudLayoutViews {
    private HudLayoutViews(){}
    static LinearLayout.LayoutParams compactHudParams(String key,IntUnaryOperator dp){
        LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(HudGlyph.forKey(key)==null?-2:dp.applyAsInt(HudGlyph.TARGET_DP),-2);
        // Icon-only buttons have a guaranteed exact touch height. Text
        // fallbacks can grow with font scale and translation.
        if(HudGlyph.forKey(key)!=null)lp.height=dp.applyAsInt(HudGlyph.TARGET_DP);
        lp.setMargins(dp.applyAsInt(HudGlyph.GAP_DP),dp.applyAsInt(HudGlyph.GAP_DP),dp.applyAsInt(HudGlyph.GAP_DP),dp.applyAsInt(HudGlyph.GAP_DP));return lp;
    }
    static HorizontalScrollView compactHudScroll(LinearLayout row,Activity host){
        HorizontalScrollView scroll=new HorizontalScrollView(host);
        scroll.setHorizontalScrollBarEnabled(false);scroll.setFillViewport(false);
        scroll.addView(row,new HorizontalScrollView.LayoutParams(-2,-2));return scroll;
    }

    static void moveInfoDock(HudDockRow row,LinearLayout target,LinearLayout hudTop,boolean first){
        if(row.getParent()==target)return;
        if(row.getParent() instanceof android.view.ViewGroup)((android.view.ViewGroup)row.getParent()).removeView(row);
        int index=first?(target==hudTop?1:0):target.getChildCount();
        target.addView(row,Math.min(index,target.getChildCount()),new LinearLayout.LayoutParams(-1,-2));
    }
}
