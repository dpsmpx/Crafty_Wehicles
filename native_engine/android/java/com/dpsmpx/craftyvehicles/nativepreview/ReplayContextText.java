package com.dpsmpx.craftyvehicles.nativepreview;

// Pure presentation of validated recorded context, independent of Android UI.
final class ReplayContextText {
    static String format(long[] v,boolean russian){
        java.util.function.Function<String,String> tr=value->UiLanguage.text(value,russian);
        if(v!=null&&(v.length==8||((v.length==27||v.length==32)&&v[1]==4))&&v[0]==-2&&v[1]>=0&&v[1]<=4&&v[2]>=0&&v[2]<=3&&v[7]>=0&&v[7]<=3){
            String[] kinds={"Engineering objectives","Freight objectives","Training","Combined objectives","Convoy"},results={"Running","Success","Timeout","Failed"},medals={"","Bronze","Silver","Gold"};
            String info=tr.apply(kinds[(int)v[1]])+": "+v[3]+"/"+v[4]+" · "+tr.apply(results[(int)v[2]])+" · "+ReplayStatus.clock(v[5]*1000000/120);
            if(v[1]==2)info+=" · "+tr.apply("Score")+": "+v[6];
            if(v[7]>0)info+=" · "+tr.apply("Medal")+": "+tr.apply(medals[(int)v[7]]);
            if(v.length==27||v.length==32){
                String[] states={"Disabled","Under tow","Recovery tow","Manual","Cargo hold","Waiting for clear service pad","At service pad","To service pad","At staging area","To staging area","At waypoint","To waypoint","Follow","Hold"};
                for(int i=0;i<3;i++){
                    int state=(int)(v[17]>>(4*i)&15);if(state>=states.length)return "";
                    info+="\n"+tr.apply("Vehicle")+" "+(i+1)+(v[9]==i+1?" *":"")+": "+tr.apply(states[state]);
                    if(v[18+3*i]!=0)info+=" ("+v[19+3*i]+", "+v[20+3*i]+")";
                    if(v.length==32)info+=" · "+tr.apply("Integrity")+": "+v[27+i]+"%";
                }
                info+="\n"+tr.apply("Credits")+": "+v[10]+" · "+tr.apply("Service actions")+": "+v[11]+" · "+tr.apply("Automatic switches")+": "+v[12];
                if((v[8]&4)!=0)info+="\n"+tr.apply("Supply")+": "+tr.apply((v[8]&8)!=0?"Delivered":"Pending");
                if((v[8]&16)!=0)info+="\n"+tr.apply("Maintenance")+": "+tr.apply((v[8]&32)==0?"Repaired":(v[8]&512)!=0&&(v[8]&8)==0?"Deliver supplies first":(v[8]&256)!=0?"Overhaul required":"Pending");
                if(v[16]>0)info+=" · "+tr.apply("Cargo owner")+": "+v[16];
                if(v[15]>0)info+=" · "+tr.apply("Relay vehicle")+": "+v[15];
                if(v.length==32&&(v[8]&16)!=0)info+="\n"+tr.apply("Repairable damage")+": "+v[30];
                if(v.length==32&&v[31]>0)info+=" · "+tr.apply("Overhaul price")+": "+v[31];
            }
            return info;
        }
        if(v!=null&&(v.length==19||v.length==20)&&v[0]==-3&&v[1]>=0&&v[1]<=11&&v[2]>=0&&v[2]<=3){
            String[] modes={"Duel","Team match","Service duel","Combat patrol","Contested freight","Free for all","Zone capture 2 vs 2","Resource duel","Sprint race vs AI","Slalom race vs AI","Mixed-surface race vs AI","Circuit race vs AI"};
            String[] outcomes={"Running","Victory","Defeat","Draw"};
            long layout=v.length==20?v[19]:0;
            if(v.length==20&&(layout<1||layout>2||(v[1]!=0&&v[1]!=1&&v[1]!=6)))return "";
            String modeName=layout==2?(v[1]==0?"Highland duel":v[1]==1?"Highland battle 2 vs 2":"Highland capture 2 vs 2"):modes[(int)v[1]];
            String info=tr.apply(modeName)+" · "+tr.apply(outcomes[(int)v[2]])+" · "+ReplayStatus.clock(v[3]*1000000/120);
            info+="\n"+tr.apply("Friendly vehicles")+": "+v[4]+" · "+tr.apply("Opponents")+": "+v[5];
            if(v[8]>0){info+="\n"+tr.apply("Checkpoints")+": "+v[6]+"/"+v[8]+" : "+v[7]+"/"+v[8];
                if(v[9]>0||v[10]>0)info+=" · "+(v[9]>0?ReplayStatus.clock(v[9]*1000000/120):"—")+" : "+(v[10]>0?ReplayStatus.clock(v[10]*1000000/120):"—");
                if(v[11]>0)info+=" · "+tr.apply("Countdown")+": "+(v[11]+119)/120;}
            if(v[1]==11)info+="\n"+tr.apply("Laps")+": "+Math.min(v[6]/4,3)+"/3 : "+Math.min(v[7]/4,3)+"/3";
            if(v[1]==6){
                info+="\n"+tr.apply("Capture score")+": "+v[12]+" : "+v[13];
                String[] zones={"Center","West","East"},ownership={"Empty","Team 1","Team 2","Contested"};
                for(int k=0;k<3;k++)info+=" · "+tr.apply(zones[k])+": "+tr.apply(ownership[(int)(v[14]>>(2*k)&3)]);
            }
            if(v[16]>0)info+="\n"+tr.apply("Combined objectives")+": "+v[15]+"/"+v[16];
            if(v[1]==2||v[1]==7)info+="\n"+tr.apply("Credits")+": "+v[17]+" · "+tr.apply("Service actions")+": "+v[18];
            return info;
        }
        if(v==null||v.length<13||v[11]<0||v[11]>4||v.length!=13+5*v[11])return "";
        StringBuilder text=new StringBuilder();
        if(v[0]>0&&v[0]<=7&&v[1]>=0&&v[1]<=5){
            String[] modes={"Sandbox","Duel","Teams 2x2","Service duel","Sprint race","Capture 2x2","Slalom race","Highland capture 2x2"};
            String[] phases={"Waiting","Waiting","Running","Team 1 wins","Team 2 wins","Draw"};
            text.append(tr.apply(modes[(int)v[0]])).append(" · ").append(tr.apply("Round")).append(' ').append(v[2]).append(" · ").append(tr.apply(phases[(int)v[1]])).append(" · ").append(ReplayStatus.clock(v[3]*1000000/120));
            if(v[0]==5||v[0]==7){text.append("\n").append(tr.apply("Capture score")).append(": ").append(v[4]).append(" : ").append(v[5]);
                String[] zones={"Center","West","East"},ownership={"Empty","Team 1","Team 2","Contested"};
                for(int k=0;k<3;k++)text.append(" · ").append(tr.apply(zones[k])).append(": ").append(tr.apply(ownership[(int)(v[6]>>(2*k)&3)]));
            }
            if(v[7]>0)text.append(" · ").append(tr.apply("Countdown")).append(": ").append((v[7]+119)/120);
            for(int i=13;i<v.length;i+=5){
                text.append("\n").append(tr.apply(v[12]!=0&&v[12]==v[i]?"Recording player":"Player")).append(' ').append(v[i]).append(" · ").append(tr.apply("Team")).append(' ').append(v[i+1]).append(" · ").append(tr.apply(v[i+2]!=0?"Active":"Disabled"));
                if(v[0]==4||v[0]==6)text.append(" · ").append(tr.apply("Checkpoints")).append(' ').append(v[i+3]).append('/').append(v[0]==6?5:3);
                if(v[i+4]>0)text.append(" · ").append(ReplayStatus.clock(v[i+4]*1000000/120));
            }
        }
        if(v[9]>0){if(text.length()>0)text.append('\n');text.append(tr.apply("Cargo objectives")).append(": ").append(v[8]).append('/').append(v[9]);
            String[] results={"Running","Success","Timeout","Failed"};if(v[10]>=0&&v[10]<results.length)text.append(" · ").append(tr.apply(results[(int)v[10]]));}
        return text.toString();
    }
}
