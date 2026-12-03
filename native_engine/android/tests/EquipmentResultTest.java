package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.*;
public final class EquipmentResultTest {
    private static void check(boolean ok,String name){if(!ok)throw new AssertionError(name);}
    public static void main(String[] args){
        EquipmentPanelModel all=EquipmentPanelModel.parse("EQUIPMENT_UI1\nlocal\t7\n1\twinch\n2\tgripper\n3\tservo\n4\tpiston\n5\tpulse\n6\tpulse turret\n");
        check(all!=null&&all.modules.size()==6&&all.auxiliary().size()==5,"all local equipment");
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
        System.out.println("Equipment action inventory, context and result validation passed");
    }
}
