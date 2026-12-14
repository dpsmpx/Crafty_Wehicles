package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.view.*;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import java.util.function.*;

final class WheelReportDialogs {
    private final Activity host;
    private final Function<String,String> translate;
    WheelReportDialogs(Activity host,Function<String,String> translate){this.host=host;this.translate=translate;}
    private String tr(String value){return translate.apply(value);}

    void wheelDetails(String raw){
        java.text.DecimalFormat number=new java.text.DecimalFormat("0.##");
        StringBuilder out=new StringBuilder();
        String[] surfaces={"Asphalt","Grass","Gravel","Mud","Ice"};
        try{
            for(String line:raw.split("\n")){
                String[] p=line.split("\t",-1);if(p.length!=11&&p.length!=15)return;
                int surface=Integer.parseInt(p[10]);if(surface<0||surface>=surfaces.length)return;
                boolean contact=p[2].equals("1");if(!contact&&!p[2].equals("0"))return;
                double[] values=new double[7];
                for(int i=0;i<values.length;i++){values[i]=Double.parseDouble(p[i+3]);if(!Double.isFinite(values[i]))return;}
                long support=0;boolean sideContact=false;double sideDepth=0,sideLoad=0;
                if(p.length==15){
                    support=Long.parseLong(p[11]);if(support<0||support>0xffffffffL||(!contact&&support!=0))return;
                    sideContact=p[12].equals("1");if(!sideContact&&!p[12].equals("0"))return;
                    sideDepth=Double.parseDouble(p[13]);sideLoad=Double.parseDouble(p[14]);
                    if(!Double.isFinite(sideDepth)||!Double.isFinite(sideLoad)||sideDepth<0||sideLoad<0||
                            (!sideContact&&(sideDepth!=0||sideLoad!=0)))return;
                }
                out.append(tr("Wheel")).append(" #").append(p[0]).append(" · ").append(tr("Physical group")).append(" #").append(p[1]).append("\n");
                out.append(contact?tr(surfaces[surface]):tr("Airborne")).append(" · ").append(number.format(values[0])).append(" ").append(tr("rpm")).append("\n");
                out.append(tr("Requested drive")).append(": ").append(number.format(values[4])).append(" N\n");
                if(contact){
                    out.append(tr("Slip speed")).append(": ").append(number.format(values[1])).append(" m/s · ").append(number.format(values[2]*100)).append("%\n");
                    out.append(tr("Wheel load")).append(": ").append(number.format(values[3])).append(" N\n");
                    out.append(tr("Longitudinal contact force")).append(": ").append(number.format(values[5])).append(" N · ").append(tr("Grip utilization")).append(": ").append(number.format(values[6]*100)).append("%\n");
                }
                if(support!=0)out.append(tr("Dynamic support")).append(" #").append(support).append("\n");
                if(sideContact)out.append(tr("Side contact depth")).append(": ").append(number.format(sideDepth)).append(" m · ")
                        .append(tr("Side contact load")).append(": ").append(number.format(sideLoad)).append(" N\n");
                out.append("\n");
            }
        }catch(NumberFormatException e){return;}
        new AlertDialog.Builder(host).setTitle(tr("Individual wheels")).setMessage(out.toString()).setPositiveButton(tr("OK"),null).show();
    }

    void wheelDiagnostics(String raw){
        StringBuilder out=new StringBuilder();java.text.DecimalFormat number=new java.text.DecimalFormat("0.##");
        try{
            for(String line:raw.split("\n")){
                String[] p=line.split("\t",-1);if(p.length!=10)return;
                out.append(tr("Physical group")).append(" #").append(p[0]).append(" · Z=").append(number.format(Double.parseDouble(p[1]))).append("\n");
                out.append(tr("Axle load")).append(": ").append(number.format(Double.parseDouble(p[2]))).append(" N\n");
                out.append(tr("Left / right / center")).append(": ").append(number.format(Double.parseDouble(p[3]))).append(" / ").append(number.format(Double.parseDouble(p[4]))).append(" / ").append(number.format(Double.parseDouble(p[5]))).append(" N\n");
                out.append(tr("Grounded wheels")).append(": ").append(p[6]).append("/").append(p[7]).append("\n");
                out.append(tr("At suspension limit")).append(": ").append(p[8]).append(" · ").append(tr("Grip limited")).append(": ").append(p[9]).append("\n\n");
            }
        }catch(NumberFormatException e){return;}
        new AlertDialog.Builder(host).setTitle(tr("Wheel diagnostics")).setMessage(out.toString()).setPositiveButton(tr("OK"),null).show();
    }
}
