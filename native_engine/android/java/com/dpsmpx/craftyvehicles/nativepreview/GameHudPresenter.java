package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.graphics.Typeface;
import android.view.*;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import com.dpsmpx.craftyvehicles.ui.CvUiStyle;
import java.util.function.*;

// View rendering only. Mode snapshots, report ordering, input and replay
// state remain in NativeActivity.
final class GameHudPresenter {
    private final Function<String,String> translate;
    private final BiConsumer<Button,String> labelButton;
    GameHudPresenter(Function<String,String> translate,BiConsumer<Button,String> labelButton){this.translate=translate;this.labelButton=labelButton;}
    private String tr(String s){return translate.apply(s);}
    void chrome(TextView fps,Button modeButton,HudState currentHud,ReplayStatus replayStatus,boolean editing,boolean mapEditing,String latestFps,boolean showFps,String draftStatus,boolean draftBackedUp){
        if(fps==null)return;
        int flags=currentHud==null?0:currentHud.flags;
        ReplayStatus recording=replayStatus;
        String rec=recording!=null&&recording.active()?ReplayStatus.clock(recording.duration):"";
        String label=HudState.header(tr(HudState.workspace(editing,mapEditing,flags)),latestFps,showFps,rec);
        if(editing){
            label+="\n"+tr(draftStatus);
            if(draftBackedUp)label+=" · "+tr("Recovery current");
        }
        if(!label.contentEquals(fps.getText()))fps.setText(label);
        if(modeButton!=null){
            String key=HudState.modeAction(editing,mapEditing);
            if(!key.equals(modeButton.getTag()))labelButton.accept(modeButton,key);
        }
    }

    void game(HudState state,GameMetricStrip metricStrip,HudDetailScroll detailsScroll,TextView status,HudTextCache hudText,boolean editing,boolean russian,boolean liveReportHidden){
        if(metricStrip!=null)metricStrip.render(editing?null:state.metrics,this::tr);
        detailsScroll.setCompact(!editing);
        detailsScroll.setDocked(true);
        String game=hudText.render(state,russian);
        if(!game.contentEquals(status.getText()))status.setText(game);
        int visibility=game.isEmpty()||(!editing&&liveReportHidden)?View.GONE:View.VISIBLE;
        if(detailsScroll.getVisibility()!=visibility)detailsScroll.setVisibility(visibility);
    }

    void map(TextView mapStatus,EditorUiState.MapHud m,boolean editing,boolean mapEditing){
        if(mapStatus==null)return;
        if(!editing||!mapEditing||m==null){mapStatus.setVisibility(View.GONE);return;}
        StringBuilder label=new StringBuilder(tr("Active tool")).append(": ").append(tr(m.toolName()));
        if(m.tool.equals("paint")){
            label.append(" · ").append(tr(new String[]{"Asphalt","Grass","Gravel","Mud","Ice","Sand"}[m.material]));
        }
        if(m.tool.equals("paint")||m.tool.equals("raise")||m.tool.equals("lower")||m.tool.equals("level")){
            int diameter=m.radius*2+1;
            label.append(" · ").append(diameter).append("×").append(diameter);
            if(!m.tool.equals("paint"))label.append(" · ").append(ReportText.briefNumber(Double.toString(m.tool.equals("level")?m.level:m.step))).append(" m");
        }
        label.append(" · ").append(tr(m.grid?"Grid on":"Grid off"));
        if(m.stage!=0){
            label.append("\n").append(tr(m.stage==3?"Placement ready":m.stage==1?(EditorUiState.MapHud.linkTool(m.tool)?"Tap second body or terrain anchor":EditorUiState.MapHud.transformTool(m.tool)?m.transformDestination():"Choose or adjust bridge endpoint"):"Invalid placement"));
        }else if(EditorUiState.MapHud.transformTool(m.tool)){
            label.append("\n").append(tr(m.transformSource()));
        }else if(m.id!=0){
            label.append("\n").append(tr(m.selectionName())).append(" #").append(m.id);
        }else{
            label.append("\n").append(tr("Objects")).append(": ").append(m.objects).append(" · ").append(tr("Bridges")).append(": ").append(m.bridges)
                .append(" · ").append(tr("Checkpoints")).append(": ").append(m.goals);
        }
        if(m.stage!=0||m.id!=0)label.append(" · X ").append(ReportText.briefNumber(Double.toString(m.x)))
            .append(" / Y ").append(ReportText.briefNumber(Double.toString(m.y))).append(" / Z ").append(ReportText.briefNumber(Double.toString(m.z)));
        String text=label.toString();
        if(!text.contentEquals(mapStatus.getText()))mapStatus.setText(text);
        mapStatus.setTextColor(m.stage==2?0xffffa3a3:m.stage==3?0xffa4efbb:CvPalette.TEXT);
        mapStatus.setVisibility(View.VISIBLE);
    }
}
