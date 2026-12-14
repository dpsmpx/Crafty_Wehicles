package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.graphics.Typeface;
import android.view.*;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import com.dpsmpx.craftyvehicles.ui.CvUiStyle;
import java.util.function.*;

// UI-only overflow rail. Source buttons keep their original generation
// and touch ownership; copied buttons delegate back to the Activity.
final class HudOverflowPanel {
    private final Activity host;
    private final Function<String,String> translate;
    private HorizontalScrollView rail;
    private LinearLayout actions;
    private final java.util.List<Button> sources=new java.util.ArrayList<>();
    HudOverflowPanel(Activity host,Function<String,String> translate){this.host=host;this.translate=translate;}
    private int dp(float v){return Math.round(v*host.getResources().getDisplayMetrics().density);}
    private String tr(String s){return translate.apply(s);}
    HorizontalScrollView create(){
        actions=new LinearLayout(host);actions.setMotionEventSplittingEnabled(true);
        rail=HudLayoutViews.compactHudScroll(actions,host);
        rail.setHorizontalScrollBarEnabled(true);rail.setVisibility(View.GONE);
        sources.clear();return rail;
    }
    void render(java.util.List<Button> missing,int alpha,Consumer<Button> click,Predicate<Button> longClick){
        if(rail==null)return;
        rail.setVisibility(missing.isEmpty()?View.GONE:View.VISIBLE);
        if(sources.equals(missing))return;
        sources.clear();sources.addAll(missing);actions.removeAllViews();
        for(Button original:missing){
            HudIconButton copy=new HudIconButton(host);((HudIconButton)original).copyPresentation(copy);
            copy.setMinimumWidth(dp(48));copy.setMinWidth(0);copy.setMinimumHeight(dp(48));copy.setTextSize(11);copy.setMaxLines(2);copy.setPadding(dp(2),0,dp(2),0);
            CvUiStyle.button(copy,dp(24),dp(1),alpha,false,false);
            copy.setOnClickListener(v->{click.accept(original);});
            if(original.isLongClickable())copy.setOnLongClickListener(v->longClick.test(original));
            LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(dp(64),dp(48));lp.setMargins(dp(2),dp(2),dp(2),dp(2));actions.addView(copy,lp);
        }
        rail.setContentDescription(tr("Additional direct controls")+" · "+missing.size());
    }
}
