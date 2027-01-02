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
        check(dense.pageForAction("shift_up","",latePage)==0,"repeated gear identity resolves to first page");
        check(dense.pageForAction(null,"1",2)==2&&dense.pageForAction("winch_in",null,2)==2,"null lookup uses fallback");
        StringBuilder trimmedWire=new StringBuilder("EQUIPMENT_UI1\nlocal\t2\n");
        for(int i=8;i<=512;i++)trimmedWire.append(i).append("\twinch\n");
        EquipmentPanelModel trimmed=EquipmentPanelModel.parse(trimmedWire.toString());
        check(trimmed!=null&&trimmed.pageForAction("winch_in","8",1)==0,"surviving module shifted to previous page");
        check(trimmed.preservePage(dense,1)==0,"preserve surviving action after first module removal");
        check(trimmed.preservePage(null,3)==0,"new inventory starts at first page");
        EquipmentPanelModel changedContext=EquipmentPanelModel.parse(trimmedWire.toString().replace("local\t","match\t"));
        check(changedContext!=null&&changedContext.preservePage(dense,3)==0,"context changes reset page");
        EquipmentPanelModel smallReorder=EquipmentPanelModel.parse("EQUIPMENT_UI1\nlocal\t7\n6\tpulse turret\n5\tpulse\n4\tpiston\n3\tservo\n2\tgripper\n1\twinch\n");
        check(smallReorder!=null&&smallReorder.directPage(0).size()==all.directPage(0).size(),"small inventory stable count");
        for(int i=0;i<all.directPage(0).size();i++){
            EquipmentPanelModel.Action expected=all.directPage(0).get(i),actual=smallReorder.directPage(0).get(i);
            check(expected.command.equals(actual.command)&&expected.id.equals(actual.id),"stable single-page control order");
        }
        check(EquipmentPanelModel.parse(denseWire.toString().trim())!=null,"512 modules accepted without terminal newline");
        check(EquipmentPanelModel.parse(denseWire.toString()+"513\twinch")==null,"513 modules rejected without terminal newline");
        check(EquipmentPanelModel.parse(denseWire.toString()+"513\twinch\n")==null,"513 modules rejected with terminal newline");
        try{dense.directPage(0).clear();throw new AssertionError("mutable direct page");}catch(UnsupportedOperationException expected){}
        try{all.modules.clear();throw new AssertionError("mutable module inventory");}catch(UnsupportedOperationException expected){}
        EquipmentPanelModel empty=EquipmentPanelModel.parse("EQUIPMENT_UI1\nlocal\t0\n");
        check(empty!=null&&empty.pageCount()==1&&empty.directPage(0).isEmpty(),"empty inventory has one empty page");
        check(empty.preservePage(dense,latePage)==0&&empty.pageForAction("winch_in","1",99)==0,"empty inventory clamps page and lookup");
        check(all.sameInventory(all)&&all.sameInventory(smallReorder)&&smallReorder.sameInventory(all),"equivalent inventory regardless of wire order");
        check(dense.sameInventory(reordered)&&reordered.sameInventory(dense),"equivalent maximum inventory");
        check(!all.sameInventory(null)&&!all.sameInventory(empty)&&!dense.sameInventory(trimmed),"inventory removal or absence is meaningful");
        check(!trimmed.sameInventory(changedContext),"context changes are meaningful");
        EquipmentPanelModel capsChanged=EquipmentPanelModel.parse("EQUIPMENT_UI1\nlocal\t6\n1\twinch\n2\tgripper\n3\tservo\n4\tpiston\n5\tpulse\n6\tpulse turret\n");
        check(capsChanged!=null&&!all.sameInventory(capsChanged),"capability changes are meaningful");
        EquipmentPanelModel kindChanged=EquipmentPanelModel.parse("EQUIPMENT_UI1\nlocal\t7\n1\tgripper\n2\tgripper\n3\tservo\n4\tpiston\n5\tpulse\n6\tpulse turret\n");
        check(kindChanged!=null&&!all.sameInventory(kindChanged),"kind changes with same id are meaningful");
        EquipmentPanelModel idChanged=EquipmentPanelModel.parse("EQUIPMENT_UI1\nlocal\t7\n1\twinch\n2\tgripper\n3\tservo\n4\tpiston\n5\tpulse\n7\tpulse turret\n");
        check(idChanged!=null&&!all.sameInventory(idChanged),"module identity changes are meaningful");
        check(empty.sameInventory(EquipmentPanelModel.parse("EQUIPMENT_UI1\nlocal\t0\n")),"empty reports equivalent");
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
        MatchRecord.Attempt attempt=MatchRecord.Attempt.parse("LOSS\t5400\t5\t4\t120\t25\t1\t1\t2",3);
        check(attempt!=null&&attempt.secured==1&&attempt.positions==2&&attempt.tip("survive").contains("circle"),"position review");
        check(MatchRecord.Attempt.parse("WIN\t5400\t5\t4\t120\t25\t1\t1\t2",3)==null,"no victory with missing positions");
        MatchRecord.Attempt clean=MatchRecord.Attempt.parse("WIN\t840\t5\t4\t120\t100\t0",1);
        check(clean!=null&&clean.accuracy().equals("80%")&&clean.tip("corner").startsWith("Clean win")&&clean.tip("duel").contains("marker"),"drill feedback");
        MatchRecord.Attempt idle=MatchRecord.Attempt.parse("LOSS\t900\t0\t0\t0\t0\t3",3);
        check(idle!=null&&idle.accuracy().equals("—")&&idle.tip("ffa").startsWith("Lock"),"no shots");
        check(MatchRecord.Attempt.parse("WIN\t400\t1\t2\t50\t100\t0",1)==null&&
              MatchRecord.Attempt.parse("LOSS\t400\t2\t1\t401\t0\t1",1)==null&&
              MatchRecord.Attempt.parse("DRAW\t14400\t0\t0\t0\t100\t3",1)==null,"reject impossible drill feedback");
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
