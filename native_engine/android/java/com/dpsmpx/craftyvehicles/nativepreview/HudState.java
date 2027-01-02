package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.*;

final class HudState {
    static final int DRIVING=1,LAN=2,HOST=4,COMPETITIVE=8,PULSE=16,FLEET=32,MATCH=64,SERVICE=128,MISSION=256,TRAINING=512,LESSON=1024,GUIDE=2048,DRAFT_TRIAL=4096,AUTO_TRIAL=8192,SANDBOX=16384,TANKS=32768,
        TURRET=65536,CAMERA_AIM=131072,TARGET_LOCK=262144,SCOPE=524288,TANK_REVIEW=1048576;
    static final int ALL_FLAGS=2097151;
    enum Quick {
        EQUIPMENT("Equipment"),FIRE("Fire pulse"),FLEET("Fleet"),ACTIONS("Game actions");
        final String label;
        Quick(String label){this.label=label;}
    }
    static String workspace(boolean editing,boolean map,int flags){
        if(editing)return map?"Map studio":"Garage";
        if(has(flags,TANKS))return "Tank training";
        return has(flags,AUTO_TRIAL)?"Standard draft test":has(flags,DRAFT_TRIAL)?"Draft test drive":has(flags,LAN)?"LAN session":has(flags,FLEET)?"Convoy":has(flags,LESSON)?"Interactive lesson":has(flags,MATCH)?"Combat":has(flags,MISSION)?"Mission":has(flags,TRAINING)?"Training":has(flags,SANDBOX)?"Sandbox":"Driving";
    }
    static String modeAction(boolean editing,boolean map){return editing?(map?"Vehicle editor":"Start run"):"Garage";}
    static String header(String workspace,String fps,boolean showFps,String recording){
        String out=workspace;
        if(showFps&&!fps.isEmpty())out+=" · "+fps;
        if(!recording.isEmpty())out+=" · REC "+recording;
        return out;
    }
    static final class Action {
        final String label,command,payload;
        Action(String label,String command,String payload){this.label=label;this.command=command;this.payload=payload;}
        String controlId(){
            // A toggle keeps its user-positioned slot after its label changes.
            String slot=command.equals("weapon_unscope")?"weapon_scope":command.equals("weapon_unlock")?"weapon_lock":command;
            return "game:"+slot+":"+payload;
        }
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
    static boolean mapSelectionSucceeded(String command,String result){
        if(result==null)return false;
        switch(command){
            case "map_demo":return result.equals("OK EDIT");
            case "map_proving":return result.equals("Proving ground selected");
            case "map_stress":return result.equals("Physics stress yard selected");
            case "map_moving":return result.equals("Moving platform yard selected");
            case "map_pulse":return result.equals("Pulse training yard selected");
            case "map_delivery":case "map_crane":return result.equals("Engineering mission selected");
            case "map_contract":return result.equals("Official contract selected; choose PLAY");
            case "map_race_trial":return result.equals("Time trial selected; choose PLAY");
            default:return false;
        }
    }
    static boolean has(int flags,int bit){return (flags&bit)!=0;}
    static List<Quick> quick(int flags){
        if(!has(flags,DRIVING))return Collections.emptyList();
        List<Quick> rows=new ArrayList<>();
        if(has(flags,AUTO_TRIAL)){rows.add(Quick.ACTIONS);return rows;}
        rows.add(Quick.EQUIPMENT);
        if(has(flags,FLEET))rows.add(Quick.FLEET);
        else if(has(flags,PULSE))rows.add(Quick.FIRE);
        if(!actions(flags).isEmpty())rows.add(Quick.ACTIONS);
        return rows;
    }
    private static void add(List<Action> list,String label,String command){list.add(new Action(label,command,""));}
    static List<Action> direct(int flags){
        ArrayList<Action> rows=new ArrayList<>();
        if(!has(flags,DRIVING)||has(flags,AUTO_TRIAL))return rows;
        for(Action a:actions(flags)){
            switch(a.command){
                case "weapon_scope":case "weapon_unscope":case "weapon_lock":case "weapon_unlock":
                case "weapon_camera":case "weapon_reload_selected":case "weapon_select":
                case "weapon_guide":case "match_service":rows.add(a);break;
            }
        }
        if(has(flags,FLEET)){
            rows.add(new Action("Custom vehicle","convoy_select","1"));rows.add(new Action("Tow truck","convoy_select","2"));rows.add(new Action("Support vehicle","convoy_select","3"));
            add(rows,"Follow selected","convoy_follow");add(rows,"Hold other vehicles","convoy_hold");
        }
        return rows;
    }
    static List<Action> actions(int flags){
        List<Action> rows=new ArrayList<>();
        if(!has(flags,DRIVING))return rows;
        if(has(flags,TANKS)&&has(flags,MATCH)){
            if(has(flags,TANK_REVIEW))add(rows,"Drill review","match_tanks_review");
            add(rows,"Retry tank drill","match_tanks_retry");
            if(has(flags,TANK_REVIEW)){
                add(rows,"Replay recording","replay_menu");
                add(rows,"View match result","match_result");
                return rows;
            }
        }
        if(has(flags,PULSE)&&has(flags,TURRET)&&!has(flags,LAN|FLEET|AUTO_TRIAL)){
            if(has(flags,MATCH)){
                if(has(flags,TARGET_LOCK))add(rows,"Release target","weapon_unlock");
                else add(rows,"Lock target","weapon_lock");
            }
            if(has(flags,SCOPE))add(rows,"Exit scope","weapon_unscope");
            else add(rows,"Gunner sight","weapon_scope");
            if(!has(flags,TANKS))add(rows,has(flags,CAMERA_AIM)?"Use manual aim":"Aim with camera","weapon_camera");
        }
        if(has(flags,PULSE)){
            if(!has(flags,TANKS))for(int i=1;i<=4;i++)rows.add(new Action("Group "+i,"weapon_select",Integer.toString(i)));
            add(rows,"Reload selected group","weapon_reload_selected");
        }
        if(has(flags,GUIDE)&&!has(flags,SCOPE))add(rows,"Toggle direction guide","weapon_guide");
        if(has(flags,MATCH)&&has(flags,GUIDE)&&!has(flags,SCOPE|LAN))add(rows,"Toggle minimap","match_minimap");
        if(has(flags,SERVICE))add(rows,"Service vehicle","match_service");
        if(has(flags,LAN)){
            add(rows,"Current room","lan_room_ui");
            add(rows,"Replay recording","replay_menu");
            return rows;
        }
        if(has(flags,DRAFT_TRIAL)){add(rows,"View draft test result","draft_trial_result");return rows;}
        if(has(flags,SANDBOX)&&!has(flags,MATCH|FLEET|MISSION|TRAINING|LESSON))add(rows,"Temporary world objects","sandbox_menu");
        add(rows,"Replay recording","replay_menu");
        if(has(flags,MATCH))add(rows,"View match result","match_result");
        if(has(flags,LESSON))add(rows,"View lesson result","lesson_record");
        else{
            if(has(flags,MISSION))add(rows,"View mission result","mission_record");
            if(has(flags,TRAINING))add(rows,"View training result","training_record");
        }
        return rows;
    }
}
