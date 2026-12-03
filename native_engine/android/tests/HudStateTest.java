package com.dpsmpx.craftyvehicles.nativepreview;
import java.util.*;
public final class HudStateTest {
    static void check(boolean b,String label){if(!b)throw new AssertionError(label);}
    static boolean command(int flags,String name){
        for(HudState.Action a:HudState.actions(flags))if(a.command.equals(name))return true;
        return false;
    }
    public static void main(String[] args){
        HudState s=HudState.parse("HUD1\nFPS 120.0\n257\nHUD_PRIMARY\nMission 1/3\nHUD_GAME\nHeat 20%\nHUD_DIAG\nCPU 10%");
        check(s!=null&&s.flags==257&&s.fps.equals("FPS 120.0"),"valid snapshot");
        check(s.gameplay().equals("Mission 1/3\nHeat 20%")&&!s.gameplay().contains("CPU"),"separation");
        check(s.diagnostics.equals("CPU 10%"),"diagnostics preserved");
        check(HudState.parse("HUD1\nFPS NaN\n0\nHUD_PRIMARY\nHUD_GAME\nHUD_DIAG")==null,"invalid FPS");
        check(HudState.parse("HUD1\nFPS 1.0\n2\nHUD_PRIMARY\nHUD_GAME\nHUD_DIAG")==null,"invalid mode");
        check(HudState.quick(0).isEmpty(),"editor");
        int local=HudState.DRIVING|HudState.GUIDE;
        check(HudState.quick(local).size()==2&&command(local,"weapon_guide")&&!command(local,"weapon_select"),"unarmed sandbox");
        int convoy=HudState.DRIVING|HudState.FLEET|HudState.MISSION;
        check(HudState.quick(convoy).contains(HudState.Quick.FLEET)&&command(convoy,"mission_record"),"convoy");
        int client=HudState.DRIVING|HudState.LAN|HudState.COMPETITIVE|HudState.PULSE;
        check(command(client,"lan_ready")&&command(client,"lan_unready")&&command(client,"lan_results")&&command(client,"lan_history")&&!command(client,"lan_admin")&&!command(client,"weapon_guide"),"client");
        int host=client|HudState.HOST|HudState.SERVICE;
        check(command(host,"lan_admin")&&command(host,"lan_invitation")&&command(host,"match_service"),"host");
        check(HudState.quick(host).size()==3,"bounded actions");
        check(command(local|HudState.LESSON|HudState.MISSION,"lesson_record")&&!command(local|HudState.LESSON|HudState.MISSION,"mission_record"),"lesson record precedence");
        check(command(local|HudState.MATCH|HudState.MISSION,"match_result"),"match results");
        check(command(local|HudState.TRAINING,"training_record"),"training result");
        System.out.println("Structured HUD and context action routing passed");
    }
}
