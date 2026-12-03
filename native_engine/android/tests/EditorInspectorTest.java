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
        System.out.println("Editor inspector, adaptive layout and part catalog passed");
    }
}
