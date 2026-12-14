package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.graphics.Typeface;
import android.view.*;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import java.util.function.Function;

// Discrete world-axis rotations: the diagram and buttons use the native
// orientation table. The numeric picker remains an accessible fallback.
final class OrientationControl extends LinearLayout {
    interface Buttons {Button create(String key,Runnable action,boolean primary);}
    private final Function<String,String> translate;
    private final Buttons buttons;
    private final NumberPicker index;
    private String tr(String s){return translate.apply(s);}
    private int dp(float v){return Math.round(v*getResources().getDisplayMetrics().density);}
    private Button menuButton(String key,Runnable action,boolean primary){return buttons.create(key,action,primary);}
    OrientationControl(Activity activity,int initial,EditorUiState.Orientations orientationTable,Function<String,String> translate,Buttons buttons){
        super(activity);this.translate=translate;this.buttons=buttons;setOrientation(VERTICAL);
        TextView label=new TextView(activity);label.setText(tr("Spatial orientation"));label.setTextColor(CvPalette.TEXT);addView(label);
        index=new NumberPicker(activity);index.setMinValue(0);index.setMaxValue(23);index.setValue(initial);
        index.setContentDescription(tr("Spatial orientation"));
        if(orientationTable==null){addView(index);return;}
        final EditorUiState.Orientations table=orientationTable;
        LinearLayout preview=new LinearLayout(activity);preview.setGravity(Gravity.CENTER_VERTICAL);
        View axes=new View(activity){
            private final android.graphics.Paint paint=new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG);
            @Override protected void onDraw(android.graphics.Canvas canvas){
                super.onDraw(canvas);
                int[] basis=table.basis(index.getValue());
                float cx=getWidth()*0.5f,cy=getHeight()*0.5f,scale=Math.min(getWidth(),getHeight())*0.30f;
                int[] colors={0xfff0786e,0xff75d49a,0xff72b6ff};
                String[] names={"X","Y","Z"};
                paint.setStrokeWidth(dp(3));paint.setTextSize(dp(14));paint.setTypeface(Typeface.DEFAULT_BOLD);
                for(int i=0;i<3;i++){
                    int x=basis[i*3],y=basis[i*3+1],z=basis[i*3+2];
                    float ex=cx+scale*(0.866f*x-0.866f*z),ey=cy+scale*(0.5f*x-y+0.5f*z);
                    paint.setColor(colors[i]);canvas.drawLine(cx,cy,ex,ey,paint);
                    canvas.drawCircle(ex,ey,dp(3),paint);canvas.drawText(names[i],ex+dp(4),ey-dp(3),paint);
                }
            }
        };
        TextView description=new TextView(activity);description.setTextColor(CvPalette.MUTED);
        Runnable refresh=()->{
            int[] basis=table.basis(index.getValue());StringBuilder text=new StringBuilder();
            String[] names={"X","Y","Z"};
            for(int i=0;i<3;i++){
                if(i>0)text.append(" · ");
                for(int j=0;j<3;j++)if(basis[i*3+j]!=0)text.append(names[i]).append("→").append(basis[i*3+j]>0?"+":"−").append(names[j]);
            }
            description.setText(text);axes.setContentDescription(text);axes.invalidate();
        };
        preview.addView(axes,new LinearLayout.LayoutParams(0,dp(128),1));preview.addView(index,new LinearLayout.LayoutParams(-2,-2));addView(preview);addView(description);
        index.setOnValueChangedListener((picker,old,value)->refresh.run());
        for(int i=0;i<3;i++){
            final int axis=i;LinearLayout axisButtons=new LinearLayout(activity);
            for(int dir:new int[]{-1,1}){
                final int direction=dir;String caption=new String[]{"X","Y","Z"}[i]+(dir<0?" −90°":" +90°");
                Button button=menuButton(caption,()->{index.clearFocus();index.setValue(table.turn(index.getValue(),axis,direction));refresh.run();},false);
                axisButtons.addView(button,new LinearLayout.LayoutParams(0,-2,1));
            }
            addView(axisButtons);
        }
        addView(menuButton("Reset orientation",()->{index.clearFocus();index.setValue(0);refresh.run();},false));refresh.run();
    }
    int getValue(){index.clearFocus();return index.getValue();}
}
