package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.*;
public final class EquipmentResultTest {
    private static void check(boolean ok,String name){if(!ok)throw new AssertionError(name);}
    public static void main(String[] args){
        EquipmentPanelModel all=EquipmentPanelModel.parse("EQUIPMENT_UI1\nlocal\t7\n1\twinch\n2\tgripper\n3\tservo\n4\tpiston\n5\tpulse\n6\tpulse turret\n");
        check(all!=null&&all.modules.size()==6&&all.auxiliary().size()==5,"all local equipment");
        check(all.primaryActions().size()==20,"direct equipment controls exclude duplicate selected-group fire/reload and diagnostics");
        check(all.pageCount()==1&&all.directPage(0).size()==20,"ordinary vehicles have no pagination");
        check(all.clampPage(-2)==0&&all.stepPage(0,1)==0,"single page safe");
        StringBuilder denseWire=new StringBuilder("EQUIPMENT_UI1\nlocal\t2\n");
        for(int i=1;i<=512;i++)denseWire.append(i).append("\twinch\n");
        EquipmentPanelModel dense=EquipmentPanelModel.parse(denseWire.toString());
        check(dense!=null&&dense.pageCount()>1,"maximum equipment inventory paged");
        Set<String> covered=new HashSet<>();
        for(int page=0;page<dense.pageCount();page++){
            List<EquipmentPanelModel.Action> items=dense.directPage(page);
            check(items.size()<=EquipmentPanelModel.DIRECT_PAGE_LIMIT,"bounded views");
            check(items.get(0).command.equals("shift_up")&&items.get(1).command.equals("shift_down"),"gears on every page");
            Map<String,Integer> moduleCounts=new HashMap<>();
            for(EquipmentPanelModel.Action action:items)if(!action.id.isEmpty()){
                check(covered.add(action.command+":"+action.id),"no duplicate module action across pages");
                moduleCounts.merge(action.id,1,Integer::sum);
            }
            for(int moduleCount:moduleCounts.values())check(moduleCount==5,"whole winch on one page");
        }
        check(covered.size()==512*5,"no lost actions at maximum inventory");
        check(dense.stepPage(0,-1)==dense.pageCount()-1&&dense.stepPage(dense.pageCount()-1,1)==0,"cyclic page controls");
        check(dense.clampPage(Integer.MAX_VALUE)==dense.pageCount()-1,"page clamps on inventory reduction");
        StringBuilder reverseWire=new StringBuilder("EQUIPMENT_UI1\nlocal\t2\n");for(int i=512;i>=1;i--)reverseWire.append(i).append("\twinch\n");
        EquipmentPanelModel reordered=EquipmentPanelModel.parse(reverseWire.toString());
        check(reordered.pageCount()==dense.pageCount(),"stable page count");
        for(int i=0;i<dense.pageCount();i++)check(reordered.pageModules(i).equals(dense.pageModules(i)),"stable page order after wire reorder");
        int latePage=dense.pageForAction("winch_release","512",0);
        check(latePage==dense.pageCount()-1&&reordered.preservePage(dense,latePage)==latePage,"preserve active module page");
        check(dense.pageForAction("missing","512",2)==2,"missing anchor fallback");
        check(all.preservePage(dense,latePage)==0,"reduced inventory clamps page");
        EquipmentPanelModel sameId=EquipmentPanelModel.parse("EQUIPMENT_UI1\nlocal\t0\n1\tservo\n1\tpiston\n");
        check(sameId!=null&&sameId.directPage(0).size()==4,"deduplicate identical native action identities");
        check(all.group(EquipmentPanelModel.Group.CARGO).size()==2&&all.group(EquipmentPanelModel.Group.MECHANISMS).size()==2&&all.group(EquipmentPanelModel.Group.ARMAMENT).size()==2,"grouping");
        Set<String> actions=new HashSet<>();int count=0;
        for(EquipmentPanelModel.Module m:all.modules)for(EquipmentPanelModel.Action a:m.actions()){
            count++;check(all.payload(a).equals("local\t"+a.command+"\t"+m.id),"bound module");
            actions.add(a.command);
        }
        check(count==22&&actions.size()==16,"original module command coverage");
        EquipmentPanelModel lan=EquipmentPanelModel.parse("EQUIPMENT_UI1\nlan:2\t2\n");
        check(lan!=null&&lan.auxiliary().size()==2&&lan.modules.isEmpty(),"network only gears");
        EquipmentPanelModel convoy=EquipmentPanelModel.parse("EQUIPMENT_UI1\nconvoy:3\t6\n5\twinch\n");
        check(convoy!=null&&convoy.payload(convoy.modules.get(0).actions().get(0)).equals("convoy:3\twinch_attach\t5"),"vehicle context");
        check(EquipmentPanelModel.parse("EQUIPMENT_UI1\nconvoy:4\t6\n")==null,"invalid vehicle");
        check(EquipmentPanelModel.parse("EQUIPMENT_UI1\nlocal\t8\n")==null,"invalid caps");
        check(EquipmentPanelModel.parse("EQUIPMENT_UI1\nlocal\t7\n1\tunknown\n")==null,"unknown kind rejected");
        check(EquipmentPanelModel.parse("EQUIPMENT_UI1\nlocal\t7\n1\twinch\n1\twinch\n")==null,"duplicate module rejected");
        MatchRecord win=MatchRecord.parse("WIN\t120\t4\t2\t1");
        check(win!=null&&win.ticks==120&&win.contacts==2&&win.services==1,"result parser");
        check(MatchRecord.parse("running\t0\t0\t0\t0")==null&&MatchRecord.parse("LOSS\t72001\t0\t0\t0")==null&&MatchRecord.parse("DRAW\t120\t-1\t0\t0")==null,"invalid results");
        MatchRecord sprint=MatchRecord.parse("RACE1\tsprint\tWIN\t840\t3\t2\t840\t0");
        check(sprint!=null&&sprint.racing()&&sprint.gates==3&&sprint.finish==840&&sprint.rivalFinish==0&&sprint.racePrefix().equals("ai_race_sprint_"),"sprint completed");
        MatchRecord slalom=MatchRecord.parse("RACE1\tslalom\tLOSS\t1200\t4\t5\t0\t1200");
        check(slalom!=null&&slalom.gates==5&&slalom.finish==0&&slalom.racePrefix().equals("ai_race_slalom_"),"slalom rival finished");
        check(MatchRecord.parse("RACE1\tsprint\tDRAW\t21600\t2\t2\t0\t0")!=null,"deadline draw");
        check(MatchRecord.parse("RACE1\tsprint\tWIN\t21600\t2\t1\t0\t0")!=null,"deadline win without finish");
        check(MatchRecord.parse("RACE1\tslalom\tDRAW\t1200\t5\t5\t1200\t1200")!=null,"same tick finish");
        MatchRecord mixed=MatchRecord.parse("RACE1\tmixed\tWIN\t2400\t5\t4\t2400\t0");
        check(mixed!=null&&mixed.gates==5&&mixed.racePrefix().equals("ai_race_mixed_")&&mixed.finish==2400,"mixed course separate records");
        check(MatchRecord.parse("RACE1\tmixed\tWIN\t2400\t6\t4\t2400\t0")==null,"mixed course gate count");
        check(MatchRecord.raceLabel("mixed").equals("Mixed-surface race vs AI"),"mixed result label");
        MatchRecord circuit=MatchRecord.parse("RACE1\tcircuit\tWIN\t7200\t12\t7\t7200\t0");
        check(circuit!=null&&circuit.circuit()&&circuit.laps()==3&&circuit.rivalLaps()==1&&circuit.racePrefix().equals("ai_race_circuit_"),"circuit separate lap record");
        check(MatchRecord.parse("RACE1\tcircuit\tWIN\t7200\t11\t7\t7200\t0")==null,"incomplete circuit finish rejected");
        check(MatchRecord.parse("RACE1\tcircuit\tWIN\t7200\t13\t7\t7200\t0")==null,"circuit overflow rejected");
        check(!win.racing()&&win.racePrefix().isEmpty(),"legacy combat parser unchanged");
        for(String bad:new String[]{
            "RACE1\tunknown\tWIN\t120\t3\t2\t120\t0",
            "RACE1\tsprint\tWIN\t0\t0\t0\t0\t0",
            "RACE1\tsprint\tWIN\t21601\t3\t2\t21601\t0",
            "RACE1\tsprint\tWIN\t120\t4\t2\t120\t0",
            "RACE1\tsprint\tWIN\t120\t3\t2\t0\t0",
            "RACE1\tsprint\tWIN\t120\t2\t1\t120\t0",
            "RACE1\tsprint\tWIN\t120\t3\t2\t121\t0",
            "RACE1\tsprint\tLOSS\t120\t3\t2\t120\t0",
            "RACE1\tsprint\tWIN\t120\t3\t2\t119\t0",
            "RACE1\tslalom\tDRAW\t120\t5\t5\t120\t119",
            "RACE1\tsprint\tWIN\t120\t3\t-1\t120\t0"})
            check(MatchRecord.parse(bad)==null,"invalid race: "+bad);
        check(CareerProgress.bestTime(0,sprint.finish,sprint.finish>0)==840&&CareerProgress.bestTime(840,slalom.finish,slalom.finish>0)==840,"only actual finish sets record");
        System.out.println("Equipment action inventory, context and result validation passed");
    }
}
