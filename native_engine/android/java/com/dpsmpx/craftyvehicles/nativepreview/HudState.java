package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.*;

final class HudState {
    static final int DRIVING=1,LAN=2,HOST=4,COMPETITIVE=8,PULSE=16,FLEET=32,MATCH=64,SERVICE=128,MISSION=256,TRAINING=512,LESSON=1024,GUIDE=2048;
    static final int ALL_FLAGS=4095;
    enum Quick {EQUIPMENT,FIRE,FLEET,ACTIONS}
    static final class Action {
        final String label,command,payload;
        Action(String label,String command,String payload){this.label=label;this.command=command;this.payload=payload;}
    }
    final String fps,primary,game,diagnostics;
    final int flags;
    final HudMetrics metrics;
    final RenderActual render;
    HudState(String fps,int flags,HudMetrics metrics,RenderActual render,String primary,String game,String diagnostics){
        this.fps=fps;this.flags=flags;this.metrics=metrics;this.render=render;this.primary=primary;this.game=game;this.diagnostics=diagnostics;
    }
    static HudState parse(String text){
        if(text==null||text.length()>262144||!text.startsWith("HUD3\nFPS "))return null;
        final String p="\nHUD_PRIMARY",g="\nHUD_GAME",d="\nHUD_DIAG";
        int fEnd=text.indexOf('\n',5),flagEnd=text.indexOf('\n',fEnd+1),metricEnd=text.indexOf('\n',flagEnd+1),pStart=text.indexOf(p,metricEnd+1),gStart=text.indexOf(g,pStart+p.length()),dStart=text.indexOf(d,gStart+g.length());
        if(fEnd<0||flagEnd<=fEnd||metricEnd<=flagEnd||pStart<=metricEnd||gStart<0||dStart<0)return null;
        try{
            String fps=text.substring(5,fEnd);
            double number=Double.parseDouble(fps.substring(4));
            if(!Double.isFinite(number)||number<0)return null;
            int bits=Integer.parseInt(text.substring(fEnd+1,flagEnd));
            if(bits<0||(bits&~ALL_FLAGS)!=0||((bits&DRIVING)==0&&bits!=0))return null;
            HudMetrics metrics=HudMetrics.parse(text.substring(flagEnd+1,metricEnd));
            RenderActual render=RenderActual.parse(text.substring(metricEnd+1,pStart));
            if(metrics==null||render==null)return null;
            return new HudState(fps,bits,metrics,render,text.substring(pStart+p.length(),gStart).trim(),text.substring(gStart+g.length(),dStart).trim(),text.substring(dStart+d.length()).trim());
        }catch(IllegalArgumentException ex){return null;}
    }
    String gameplay(){
        if(primary.isEmpty())return game;
        if(game.isEmpty())return primary;
        return primary+"\n"+game;
    }
    static boolean has(int flags,int bit){return (flags&bit)!=0;}
    static List<Quick> quick(int flags){
        if(!has(flags,DRIVING))return Collections.emptyList();
        List<Quick> rows=new ArrayList<>();
        rows.add(Quick.EQUIPMENT);
        if(has(flags,FLEET))rows.add(Quick.FLEET);
        else if(has(flags,PULSE))rows.add(Quick.FIRE);
        if(!actions(flags).isEmpty())rows.add(Quick.ACTIONS);
        return rows;
    }
    private static void add(List<Action> list,String label,String command){list.add(new Action(label,command,""));}
    static List<Action> actions(int flags){
        List<Action> rows=new ArrayList<>();
        if(!has(flags,DRIVING))return rows;
        if(has(flags,PULSE)){
            for(int i=1;i<=4;i++)rows.add(new Action("Group "+i,"weapon_select",Integer.toString(i)));
            add(rows,"Reload selected group","weapon_reload_selected");
        }
        if(has(flags,GUIDE))add(rows,"Toggle direction guide","weapon_guide");
        if(has(flags,SERVICE))add(rows,"Service vehicle","match_service");
        if(has(flags,LAN)){
            if(has(flags,COMPETITIVE)){
                add(rows,"LAN ready / rematch","lan_ready");add(rows,"LAN cancel ready","lan_unready");
                add(rows,"LAN scoreboard","lan_results");add(rows,"LAN match history","lan_history");
            }
            if(has(flags,HOST)){
                add(rows,"LAN room administration","lan_admin");add(rows,"Share LAN invitation","lan_invitation");
            }
            return rows;
        }
        if(has(flags,MATCH))add(rows,"Record / show match","match_result");
        if(has(flags,LESSON))add(rows,"Record lesson completion","lesson_record");
        else{
            if(has(flags,MISSION))add(rows,"Record mission result","mission_record");
            if(has(flags,TRAINING))add(rows,"Record training result","training_record");
        }
        return rows;
    }
}
