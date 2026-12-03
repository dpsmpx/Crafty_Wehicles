package com.dpsmpx.craftyvehicles.nativepreview;
import java.util.*;
public final class EditorInspectorTest {
    private static void check(boolean ok,String name){if(!ok)throw new AssertionError(name);}
    public static void main(String[] args){
        SelectionInspector part=SelectionInspector.parse("INSPECTOR1\nPART\t3\t1\t5\tCab\nPosition\t1, 2, 3");
        check(part!=null&&part.has(SelectionInspector.LOGIC)&&!part.has(SelectionInspector.TUNING),"part caps");
        check(SelectionInspector.parse("INSPECTOR1\nPORT\t2\t1\t1\tPort")==null,"port cannot move");
        check(SelectionInspector.parse("INSPECTOR1\nBEAM\t7\t1\t2\tBeam\nMaterial\t2\nSection\t1")!=null,"beam profile");
        check(SelectionInspector.parse("INSPECTOR1\nBEAM\t7\t1\t2\tBeam\nMaterial\t3\nSection\t1")==null,"invalid beam");
        check(SelectionInspector.parse("INSPECTOR1\nNONE\t1\t0\t0\tNone")==null,"invalid selection id");
        check(SelectionInspector.dockWidth(800,200)==320&&SelectionInspector.dockWidth(600,300)==0&&SelectionInspector.dockWidth(900,120)==0,"dock reserve");
        PartCatalog c=PartCatalog.parse("block\tBlock\tStructure and cab\t1x1x1\t10\nwheel\tWheel\tDrive and wheels\t1x1x1\t2\nblock\tDuplicate\tStructure and cab\t1x1x1\t1\nbad\tBad\tDrive and wheels\tx\tNaN");
        check(c.parts.size()==2,"duplicate and invalid rows");
        Set<String> f=c.validFavorites(new HashSet<>(Arrays.asList("block","old")));
        check(f.size()==1,"stale favorite removed");
        List<String> rec=c.recent("wheel,old,block,wheel");check(rec.equals(Arrays.asList("wheel","block")),"recent cleanup");
        check(c.remember(rec,"block").equals(Arrays.asList("block","wheel")),"recent order");
        check(c.filter(1,"БЛОК",f,rec,key->key.equals("Block")?"Блок":key).size()==1,"localized search");
        check(c.filter(2,"",f,rec,key->key).get(0).id.equals("wheel"),"recent ordering");
        check(c.filter(4,"",f,rec,key->key).size()==1,"category");
        check(c.filter(0,"wheel drive",f,rec,key->key,false,0).size()==1,"multi token mixed fields");
        check(c.filter(4,"",f,rec,key->key,true,0).isEmpty(),"favorite intersection");
        check(c.filter(3,"1x1",f,rec,key->key,true,0).size()==1,"dimensions and favorite intersection");
        check(c.filter(0,"",f,rec,key->key,false,2).get(0).id.equals("wheel"),"mass ascending");
        check(c.filter(0,"",f,rec,key->key,false,3).get(0).id.equals("block"),"mass descending");
        check(c.filter(2,"",f,rec,key->key,false,99).get(0).id.equals("wheel"),"invalid sort preserves recent order");
        check(c.filter(0,"легкое",f,rec,key->key.equals("Wheel")?"Лёгкое колесо":key,false,0).size()==1,"Russian yo normalization");
        check(c.filter(0,"absent wheel",f,rec,key->key,false,0).isEmpty(),"all tokens required");
        check(c.filter(0,"",f,rec,key->key.equals("Wheel")?"A":key.equals("Block")?"Z":key,false,1).get(0).id.equals("wheel"),"translated name sort");
        SelectionInspector link=SelectionInspector.parse("INSPECTOR1\nFLEX\t1\t1\t16\tSpring\nEndpoint nodes\t1 / 2\nFree length (m)\t3.125\nStiffness\t1234.56789\nDamping\t80\nForce limit (N)\t4000\nBreak force (N)\t8000");
        check(link!=null&&link.has(SelectionInspector.FLEX_PROFILE),"editable spring");
        check(link.flexPayload(new double[]{2,1500,100,5000,9000}).equals("[1,0,1,2,3.125,1234.56789,80.0,4000.0,8000.0,2.0,1500.0,100.0,5000.0,9000.0]"),"exact old values");
        check(SelectionInspector.validFlex(1,new double[]{1,0,0,10,20}),"rope");
        check(!SelectionInspector.validFlex(1,new double[]{1,0,1,10,20}),"rope no damping");
        check(SelectionInspector.validFlex(2,new double[]{1,0,1,10,20}),"damper");
        check(!SelectionInspector.validFlex(0,new double[]{1,1,0,20,10}),"force ordering");
        check(!SelectionInspector.validFlex(0,new double[]{Double.NaN,1,0,10,20}),"finite limits");
        check(SelectionInspector.parse("INSPECTOR1\nFLEX\t1\t1\t16\tSpring")==null,"incomplete flex rejected");
        SelectionInspector.Logic logic=SelectionInspector.Logic.parse("7\t0\t1\t16\t0.123456789012345");
        check(logic!=null&&logic.payload(1,2,3,0.75).equals("[7,0,1,16,0.123456789012345,1,2,3,0.75]"),"logic precise snapshot");
        check(SelectionInspector.Logic.parse("7\t0.5\t1\t16\t0.5")==null,"reject fractional channel");
        check(SelectionInspector.Logic.parse("7\t0\t1\t16\tNaN")==null,"reject nonfinite threshold");
        check(SelectionInspector.tuningValue("wheel_config","steering","-100")&&!SelectionInspector.tuningValue("wheel_config","steering","-101"),"signed steering bounds");
        check(SelectionInspector.tuningValue("wheel_config","spring","150")&&!SelectionInspector.tuningValue("wheel_config","spring","150.5"),"spring bounds");
        check(SelectionInspector.tuningValue("actuator_config","range","25")&&!SelectionInspector.tuningValue("actuator_config","range","24"),"actuator bounds");
        check(SelectionInspector.tuningValue("transmission","mode","manual")&&!SelectionInspector.tuningValue("transmission","mode","Manual"),"canonical enum");
        check(SelectionInspector.tuningValue("weapon_config","powered","true")&&!SelectionInspector.tuningValue("weapon_config","group","5"),"weapon settings");
        System.out.println("Editor inspector, connection profiles, tuning, logic, adaptive layout and part catalog passed");
    }
}
