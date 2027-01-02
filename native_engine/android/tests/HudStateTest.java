package com.dpsmpx.craftyvehicles.nativepreview;
import java.util.*;
public final class HudStateTest {
    static void check(boolean b,String label){if(!b)throw new AssertionError(label);}
    static boolean command(int flags,String name){
        for(HudState.Action a:HudState.actions(flags))if(a.command.equals(name))return true;
        return false;
    }
    public static void main(String[] args){
        HudState s=HudState.parse("HUD3\nFPS 120.0\n257\n12.50\t20.00\t0\t1\t1\t3\t1\t35.00\t90.00\t-1\t-1\t-1\n1080\t480\t75\t4\t2\t0\t1\t0\t1\t1\t100\t120.0\t1\nHUD_PRIMARY\nMission 1/3\nHUD_GAME\nHeat 20%\nHUD_DIAG\nCPU 10%");
        check(s!=null&&s.flags==257&&s.fps.equals("FPS 120.0"),"valid snapshot");
        check(s.gameplay().equals("Mission 1/3\nHeat 20%")&&!s.gameplay().contains("CPU"),"separation");
        check(s.diagnostics.equals("CPU 10%"),"diagnostics preserved");
        check(s.metrics.speed==12.5&&s.metrics.objectiveProgress()==333&&s.metrics.integrity==90,"typed metrics");
        check(s.render.width==1080&&s.render.samples==2&&s.render.requestedSamples==4&&s.render.fallback()&&s.render.displayHz==120,"actual rendering snapshot");
        check(RenderActual.parse("0\t480\t75\t4\t2\t0\t1\t0\t1\t1\t100\t120\t1")==null,"invalid dimensions");
        check(HudMetrics.clock(59.01,true).equals("1:00")&&HudMetrics.clock(59.99,false).equals("0:59"),"timer semantics");
        check(HudMetrics.parse("-1\t-1\t-1\t0\t-1\t-1\t0\t-1\t-1\t-1\t-1\t-1")!=null,"missing metrics");
        check(HudMetrics.parse("NaN\t0\t0\t0\t-1\t-1\t0\t-1\t-1\t-1\t-1\t-1")==null,"reject nonfinite metric");
        check(HudMetrics.parse("0\t0\t0\t1\t4\t3\t1\t0\t100\t1\t0\t10")==null,"invalid progress");
        check(HudMetrics.progress(1.7)==1000&&HudMetrics.progress(-0.2)==0,"safe bars");
        check(HudMetrics.MIN_TILE_DP<124,"compact minimum metric width");
        check(HudMetrics.headerWidth(5)==400&&HudMetrics.headerWidth(7)==504,"header uses visible button count");
        check(HudMetrics.bottomDock(false,40,40)&&!HudMetrics.bottomDock(true,-40,40),"vertical edge switch");
        check(HudMetrics.bottomDock(true,-39,40)&&!HudMetrics.bottomDock(false,39,40),"small drag preserves edge");
        check(HudMetrics.controlHeight(360,80,40)==240&&HudMetrics.controlHeight(100,80,40)==0,"independent top/bottom budgets");
        check(HudMetrics.controlHeight(360,-1,-1)==360,"negative measurements clamped");
        check(HudMetrics.dockOffset(800,200,0)==0&&HudMetrics.dockOffset(800,200,100)==600&&HudMetrics.dockOffset(800,200,50)==300,"left center right docks");
        check(HudMetrics.dockAnchor(800,200,300,0)==50&&HudMetrics.dockAnchor(800,800,400,73)==73,"drag roundtrip and full width preservation");
        check(HudMetrics.dockOffset(200,800,100)==0&&HudMetrics.dockAnchor(800,200,900,0)==100&&HudMetrics.anchor(-7)==0,"dock clamp");
        check(HudMetrics.partWidth(900,200,420,150,720,false)==600,"docked catalog");
        check(HudMetrics.partWidth(900,200,420,150,720,true)==900,"transient expanded catalog");
        check(HudMetrics.partWidth(900,149,420,150,720,true)==0,"dialog fallback on short display");
        check(HudMetrics.reportWidth(599,600)==599,"narrow report width unchanged");
        check(HudMetrics.reportWidth(600,600)==330&&HudMetrics.reportWidth(800,600)==440,"wide report dock");
        check(HudMetrics.reportWidth(2400,1800)==1320,"density scaled threshold");
        check(HudMetrics.reportWidth(-1,600)==0,"invalid width");
        check(HudMetrics.reportBudget(360,120,8)==52,"reserve half of safe height");
        check(HudMetrics.reportBudget(240,130,8)==0,"fixed controls take precedence");
        check(HudMetrics.reportBudget(361,120,8)==53,"odd pixel budget");
        check(HudMetrics.reportBudget(-1,0,8)==0,"empty safe height");
        check(HudMetrics.reportBudget(360,-1,-1)==180,"clamp malformed chrome");
        check(HudMetrics.detailHeight(300,84,14,4,true)==32,"two normal text lines");
        check(HudMetrics.detailHeight(300,84,28,8,true)==64,"large font keeps two lines");
        check(HudMetrics.detailHeight(20,84,28,8,true)==20,"safe area cap");
        check(HudMetrics.detailHeight(-1,84,14,4,true)==0,"exhausted safe area");
        check(HudMetrics.detailHeight(300,84,14,4,false)==84,"editor and error report cap");
        check(HudMetrics.detailHeight(30,84,14,4,false)==30,"editor safe area cap");
        check(HudState.parse("HUD3\nFPS NaN\n0\n-1\t-1\t-1\t0\t-1\t-1\t0\t-1\t-1\t-1\t-1\t-1\n1080\t480\t75\t4\t2\t0\t1\t0\t1\t1\t100\t120.0\t1\nHUD_PRIMARY\nHUD_GAME\nHUD_DIAG")==null,"invalid FPS");
        check(HudState.parse("HUD3\nFPS 1.0\n2\n-1\t-1\t-1\t0\t-1\t-1\t0\t-1\t-1\t-1\t-1\t-1\n1080\t480\t75\t4\t2\t0\t1\t0\t1\t1\t100\t120.0\t1\nHUD_PRIMARY\nHUD_GAME\nHUD_DIAG")==null,"invalid mode");
        check(HudState.quick(0).isEmpty(),"editor");
        check(HudState.direct(0).isEmpty()&&HudState.direct(HudState.DRIVING|HudState.AUTO_TRIAL).isEmpty(),"direct controls disabled outside normal play");
        check(HudState.direct(HudState.DRIVING|HudState.PULSE).size()==5,"weapon groups and reload available directly");
        check(HudState.direct(HudState.DRIVING|HudState.FLEET).size()==5,"convoy primary actions direct");
        check(HudState.modeAction(true,true).equals("Vehicle editor")&&HudState.modeAction(true,false).equals("Start run")&&HudState.modeAction(false,false).equals("Garage"),"mode-aware navigation");
        check(HudState.workspace(true,true,0).equals("Map studio")&&HudState.workspace(false,false,HudState.DRIVING|HudState.LAN).equals("LAN session"),"workspace labels");
        check(HudState.header("Garage","FPS 120",false,"0:05").equals("Garage · REC 0:05"),"recording remains visible without FPS");
        check(HudState.header("Driving","FPS 120",true,"").equals("Driving · FPS 120"),"optional FPS");
        check(HudState.Quick.ACTIONS.label.equals("Game actions")&&HudState.Quick.EQUIPMENT.label.equals("Equipment"),"context action labels");
        check(HudState.mapSelectionSucceeded("map_contract","Official contract selected; choose PLAY")&&!HudState.mapSelectionSucceeded("map_contract","Invalid map")&&!HudState.mapSelectionSucceeded("map_demo",null),"briefing requires confirmed selection");
        int local=HudState.DRIVING|HudState.GUIDE;
        check(HudState.quick(local).size()==2&&command(local,"weapon_guide")&&!command(local,"weapon_select"),"unarmed sandbox");
        int convoy=HudState.DRIVING|HudState.FLEET|HudState.MISSION;
        check(HudState.quick(convoy).contains(HudState.Quick.FLEET)&&command(convoy,"mission_record"),"convoy");
        int client=HudState.DRIVING|HudState.LAN|HudState.COMPETITIVE|HudState.PULSE;
        check(command(client,"lan_room_ui")&&command(client,"replay_menu")&&!command(client,"lan_admin")&&!command(client,"weapon_guide")&&!command(client,"match_result"),"client room panel and manual replay");
        int host=client|HudState.HOST|HudState.SERVICE;
        check(command(host,"lan_room_ui")&&command(host,"replay_menu")&&command(host,"match_service")&&!command(host,"lan_admin"),"host room panel and manual replay");
        check(HudState.quick(host).size()==3,"bounded actions");
        check(command(local|HudState.LESSON|HudState.MISSION,"lesson_record")&&!command(local|HudState.LESSON|HudState.MISSION,"mission_record"),"lesson record precedence");
        check(command(local|HudState.MATCH|HudState.MISSION,"match_result"),"match results");
        int tanks=HudState.DRIVING|HudState.MATCH|HudState.PULSE|HudState.GUIDE|HudState.TANKS|HudState.TURRET|HudState.CAMERA_AIM;
        check(command(tanks,"weapon_lock")&&!command(tanks,"weapon_camera")&&!command(tanks,"weapon_unlock"),"drill aim controls");
        check(command(tanks,"weapon_scope")&&!command(tanks,"weapon_unscope"),"scope button");
        int scoped=tanks|HudState.SCOPE;
        check(!command(scoped,"weapon_scope")&&command(scoped,"weapon_unscope")&&!command(scoped,"weapon_guide"),"scope exit");
        check(!command(tanks|HudState.LAN,"weapon_scope")&&!command(tanks&~HudState.TURRET,"weapon_scope"),"local turret scope only");
        check(command(tanks,"match_minimap")&&!command(scoped,"match_minimap")&&
            !command(tanks&~HudState.GUIDE,"match_minimap"),"combat map outside scope");
        check(HudState.direct(tanks).get(1).controlId().equals(HudState.direct(scoped).get(1).controlId()),"scope keeps HUD position");
        int locked=tanks|HudState.TARGET_LOCK;
        check(!command(locked,"weapon_lock")&&HudState.direct(locked).get(0).command.equals("weapon_unlock"),"release on HUD");
        int turret=HudState.DRIVING|HudState.PULSE|HudState.TURRET;
        check(command(turret,"weapon_camera")&&!command(turret,"weapon_lock")&&command(turret|HudState.MATCH,"weapon_lock"),"local turret only");
        check(!command(turret|HudState.LAN,"weapon_camera")&&!command(turret&~HudState.TURRET,"weapon_camera"),"no remote or fixed turret actions");
        check(HudState.parse("HUD3\nFPS 120.0\n"+scoped+"\n12.50\t20.00\t0\t4\t0\t3\t2\t119.0\t75.00\t1\t9\t40\n1080\t480\t75\t4\t2\t0\t1\t0\t1\t1\t100\t120.0\t1\nHUD_PRIMARY\nTanks\nHUD_GAME\nHUD_DIAG")!=null,"tank HUD wire");
        int finished=tanks|HudState.TANK_REVIEW;
        check(!command(tanks,"match_tanks_review")&&command(finished,"match_tanks_review")&&command(finished,"match_tanks_retry")&&
            !command(finished,"weapon_scope")&&!command(local|HudState.MATCH,"match_tanks_review"),"review only after tank drill");
        check(command(tanks,"match_tanks_retry")&&!command(tanks,"weapon_select")&&command(tanks,"weapon_reload_selected")&&
            !command(local|HudState.MATCH,"match_tanks_retry")&&command(tanks,"match_result"),"tank-only retry and fixed group");
        check(command(local|HudState.TRAINING,"training_record"),"training result");
        int trial=local|HudState.DRAFT_TRIAL;
        check(HudState.workspace(false,false,trial).equals("Draft test drive")&&command(trial,"draft_trial_result")&&!command(trial,"replay_menu")&&!command(trial,"mission_record"),"isolated test drive actions");
        int standard=HudState.DRIVING|HudState.DRAFT_TRIAL|HudState.AUTO_TRIAL;
        check(HudState.quick(standard).equals(Collections.singletonList(HudState.Quick.ACTIONS))&&command(standard,"draft_trial_result")&&HudState.workspace(false,false,standard).equals("Standard draft test"),"standard test HUD");
        int sandbox=local|HudState.SANDBOX;
        check(command(sandbox,"sandbox_menu")&&HudState.workspace(false,false,sandbox).equals("Sandbox"),"sandbox tools");
        for(int restricted:new int[]{HudState.LAN,HudState.FLEET,HudState.MATCH,HudState.MISSION,HudState.TRAINING,HudState.LESSON,HudState.DRAFT_TRIAL})
            check(!command(sandbox|restricted,"sandbox_menu"),"sandbox tools excluded from other modes");
        check(!command(local,"sandbox_menu"),"explicit sandbox capability required");
        System.out.println("Structured HUD and context action routing passed");
    }
}
