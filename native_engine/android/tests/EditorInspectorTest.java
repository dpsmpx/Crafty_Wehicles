package com.dpsmpx.craftyvehicles.nativepreview;
import java.util.*;
public final class EditorInspectorTest {
    private static void check(boolean ok,String name){if(!ok)throw new AssertionError(name);}
    public static void main(String[] args){
        SelectionInspector.ElementList elements=SelectionInspector.ElementList.parse("0\t1\tCab\t0\t0\t0\n0\t10\tWheel\t1\t0\t0\n1\t2\tFree node\t-4\t2\t0\n2\t3\tBeam\t2\t4\t0\n3\t4\tSpring\t2\t4\t0");
        check(elements!=null&&elements.items.size()==5,"element browser model");
        check(elements.filter(0,"#1",x->x).size()==1&&elements.filter(0,"#1",x->x).get(0).payload().equals("[0,1]"),"exact ID filter");
        check(elements.filter(1,"wheel",x->x).size()==1&&elements.filter(2,"wheel",x->x).isEmpty(),"combined category search");
        check(elements.filter(4,"пружина",x->x.equals("Spring")?"Пружина":x).size()==1,"localized search");
        check(elements.filter(3,"2 4",x->x).size()==1&&elements.filter(0,"missing",x->x).isEmpty(),"endpoint multi-term and no match");
        check(SelectionInspector.ElementList.parse("0\t1\tCab\t0\t0\t0\n0\t1\tCab\t0\t0\t0")==null,"duplicate element rejected");
        check(SelectionInspector.ElementList.parse("3\t4\tSpring\t2\t2\t0")==null&&SelectionInspector.ElementList.parse("1\t2\tNode\tNaN\t0\t0")==null,"malformed element rejected");
        SelectionInspector.ElementGroup group=SelectionInspector.ElementGroup.parse("ELEMENT GROUP1\n0:1,3:4\n0\t1\tCab\t0\t0\t0\n0\t10\tWheel\t1\t0\t0\n1\t2\tFree node\t-4\t2\t0\n3\t4\tSpring\t2\t4\t0");
        check(group!=null&&group.count()==2&&group.payload().equals("[[0,1],[3,4]]"),"initial group membership");
        group.setVisible(group.list.filter(1,"wheel",x->x),true);
        check(group.count()==3&&group.payload().equals("[[0,1],[0,10],[3,4]]"),"matching selection preserves hidden elements");
        group.setVisible(group.list.filter(1,"#1",x->x),false);
        check(group.count()==2&&group.payload().equals("[[0,10],[3,4]]"),"matching deselection");
        group.toggle(group.list.items.get(2));check(group.count()==3,"toggle node");
        group.clear();check(group.payload().equals("[]"),"clear group");
        check(SelectionInspector.ElementGroup.parse("ELEMENT GROUP1\n0:99\n0\t1\tCab\t0\t0\t0")==null,"unknown initial selection");
        check(SelectionInspector.ElementGroup.parse("ELEMENT GROUP1\n0:1,0:1\n0\t1\tCab\t0\t0\t0")==null,"duplicate initial selection");
        SelectionInspector.GroupScope scope=SelectionInspector.GroupScope.parse("GROUP SCOPE1\t1\t2\t3\t1\t0\t1\t0\t0");
        check(scope!=null&&!scope.canMove()&&scope.canCopy()&&scope.parts==2,"boundary scope");
        SelectionInspector.GroupScope cabScope=SelectionInspector.GroupScope.parse("GROUP SCOPE1\t2\t2\t3\t1\t1\t0\t0\t1");
        check(cabScope!=null&&cabScope.canMove()&&!cabScope.canCopy(),"cab copy restriction");
        check(SelectionInspector.GroupScope.parse("GROUP SCOPE1\t0\t0\t0\t0\t0\t0\t0\t0")==null&&SelectionInspector.GroupScope.parse("GROUP SCOPE1\t1\t1\t0\t0\t0\t0\t0\t2")==null,"malformed scope");
        SelectionInspector.ErasePreview erase=SelectionInspector.ErasePreview.parse("GROUP ERASE1\t1\t2\t3\t4\t1");
        check(erase!=null&&erase.cab&&erase.parts==1&&erase.nodes==2&&erase.beams==3&&erase.flex==4,"erase dependency counts");
        check(SelectionInspector.ErasePreview.parse("GROUP ERASE1\t0\t0\t0\t0\t0")==null&&SelectionInspector.ErasePreview.parse("GROUP ERASE1\t0\t1\t0\t0\t1")==null,"reject impossible erase");
        SelectionInspector.Paint paint=SelectionInspector.Paint.parse("PAINT UI1\t-1\t1:0,2:3");
        check(paint!=null&&paint.count==2&&paint.common==-1&&paint.payload(4).equals("[4,\"1:0,2:3\"]"),"mixed paint payload");
        check(SelectionInspector.Paint.parse("PAINT UI1\t0\t1:0")!=null&&SelectionInspector.Paint.parse("PAINT UI1\t0\t2:0,1:0")==null,"canonical paint IDs");
        check(SelectionInspector.Paint.parse("PAINT UI1\t1\t1:0")==null&&paint.payload(9)==null,"invalid paint");
        SelectionInspector part=SelectionInspector.parse("INSPECTOR1\nPART\t3\t1\t5\tCab\nPosition\t1, 2, 3");
        check(part!=null&&part.has(SelectionInspector.LOGIC)&&!part.has(SelectionInspector.TUNING),"part caps");
        check(SelectionInspector.parse("INSPECTOR1\nPORT\t2\t1\t1\tPort")==null,"port cannot move");
        check(SelectionInspector.parse("INSPECTOR1\nBEAM\t7\t1\t2\tBeam\nMaterial\t2\nSection\t1")!=null,"beam profile");
        check(SelectionInspector.parse("INSPECTOR1\nBEAM\t7\t1\t2\tBeam\nMaterial\t3\nSection\t1")==null,"invalid beam");
        check(SelectionInspector.parse("INSPECTOR1\nNONE\t1\t0\t0\tNone")==null,"invalid selection id");
        check(SelectionInspector.dockWidth(800,200)==240&&SelectionInspector.dockWidth(799,300)==0&&SelectionInspector.dockWidth(900,179)==0,"compact dock threshold");
        check(SelectionInspector.dockWidth(1000,300)==300&&SelectionInspector.dockWidth(2000,300)==300,"dock max");
        for(int w=800;w<=2400;w++)for(int h:new int[]{180,360,720}){
            int d=SelectionInspector.dockWidth(w,h);
            check(d>=240&&d<=300&&d<=w*30/100&&w-d>=480,"dock viewport reserve");
        }
        check(SelectionInspector.dockHeight(400,60,55,4)==277,"dock available height");
        check(SelectionInspector.dockHeight(100,60,55,4)==0,"dock exhausted height");
        for(int category:new int[]{0,1})for(int sort:new int[]{0,1})for(boolean favorites:new boolean[]{false,true})
            check(SelectionInspector.filterCount(category,sort,favorites)==category+sort+(favorites?1:0),"filter badge count");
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
        check(SelectionInspector.tuningValue("suspension_joint","angle_deg","5")&&SelectionInspector.tuningValue("suspension_joint","angle_deg","60")&&!SelectionInspector.tuningValue("suspension_joint","angle_deg","61"),"passive angle bounds");
        check(SelectionInspector.tuningValue("suspension_joint","joint_strength","200")&&!SelectionInspector.tuningValue("suspension_joint","joint_strength","24"),"passive strength bounds");
        check(SelectionInspector.tuningValue("wheel_config","steering","-100")&&!SelectionInspector.tuningValue("wheel_config","steering","-101"),"signed steering bounds");
        check(SelectionInspector.tuningValue("wheel_config","spring","150")&&!SelectionInspector.tuningValue("wheel_config","spring","150.5"),"spring bounds");
        check(SelectionInspector.tuningValue("actuator_config","range","25")&&!SelectionInspector.tuningValue("actuator_config","range","24"),"actuator bounds");
        check(SelectionInspector.tuningValue("transmission","steering_mode","tracked")&&
            !SelectionInspector.tuningValue("transmission","steering_mode","tracks"),"tracked steering setting");
        check(SelectionInspector.tuningValue("transmission","mode","manual")&&!SelectionInspector.tuningValue("transmission","mode","Manual"),"canonical enum");
        check(SelectionInspector.tuningValue("weapon_config","powered","true")&&!SelectionInspector.tuningValue("weapon_config","group","5"),"weapon settings");
        SelectionInspector.LogicGraph graph=SelectionInspector.LogicGraph.parse("LOGIC GRAPH1\n1\tInput controller\t12\t1\t1\t0\t3\t0.5\n2\tAND gate\t7\t1\t3\t3\t4\t0.5\n3\tPosition sensor\t20\t1\t3\t0\t5\t0.5\n4\tLamp\t1\t0\t0\t0\t0\t0.5");
        check(graph!=null&&graph.configured()==3&&graph.nodes.size()==4,"graph snapshot");
        check(Arrays.equals(graph.counts(3),new int[]{1,1,0,1}),"distinct consumers and position binding");
        check(Arrays.equals(graph.counts(1),new int[]{0,0,1,0}),"manual slot not signal consumer");
        check(Arrays.equals(graph.counts(0),new int[]{0,0,0,0}),"zero disconnected");
        check(graph.filter(17,"",key->key).size()==1,"unconfigured filter");
        check(graph.filter(3,"позиция",key->key.equals("Position sensor")?"Позиция":key).size()==1,"localized channel filter");
        check(SelectionInspector.LogicGraph.parse("LOGIC GRAPH1\n1\tLamp\t1\t0\t1\t0\t0\t0.5")==null,"reject inconsistent unconfigured node");
        check(SelectionInspector.LogicGraph.parse("LOGIC GRAPH1\n1\tLamp\t1\t1\t17\t0\t0\t0.5")==null,"invalid graph channel");
        check(SelectionInspector.LogicGraph.parse("LOGIC GRAPH1").nodes.isEmpty(),"empty valid graph");
        SelectionInspector.MapObjects objects=SelectionInspector.MapObjects.parse("MAP OBJECTS1\n42\n1000\t0\t8\t1\t2\t3\t0.5\t0.5\t0.5\t25\t0\t0\t0\t0\t0\t0");
        check(objects!=null&&objects.items.size()==1,"map object snapshot");
        SelectionInspector.MapObjects.Item obj=objects.items.get(0);
        check(!obj.editable(0)&&obj.editable(6)&&objects.selection(obj).equals("[\"42\",1000]"),"linked position lock and selection");
        double[] edited=obj.values.clone();edited[6]=35;
        check(objects.payload(obj,edited).startsWith("[\"42\",1000,1.0,2.0,3.0"),"checked object payload");
        check(objects.payload(obj,edited,new double[3]).endsWith(",0.0,0.0,0.0]"),"linked zero rotation accepted");
        try{objects.payload(obj,edited,new double[]{0,90,0});throw new AssertionError("linked rotation accepted");}catch(IllegalArgumentException expected){}
        SelectionInspector.MapObjects freeObjects=SelectionInspector.MapObjects.parse("MAP OBJECTS1\n42\n1000\t0\t0\t1\t2\t3\t0.5\t0.5\t0.5\t25\t0\t0\t0\t0\t0\t0");
        SelectionInspector.MapObjects.Item freeObj=freeObjects.items.get(0);
        check(freeObjects.payload(freeObj,freeObj.values,new double[]{-45,90,180}).endsWith(",-45.0,90.0,180.0]"),"relative rotation payload");
        for(double invalid:new double[]{181,-181,Double.NaN,Double.POSITIVE_INFINITY}){
            try{freeObjects.payload(freeObj,freeObj.values,new double[]{0,invalid,0});throw new AssertionError("invalid rotation accepted");}catch(IllegalArgumentException expected){}
        }
        edited[0]=4;check(!obj.valid(edited),"linked position refusal");
        check(SelectionInspector.MapObjects.parse("MAP OBJECTS1\n42\n1000\t0\t0\tNaN\t2\t3\t0.5\t0.5\t0.5\t25\t0\t0\t0\t0\t0\t0")==null,"reject malformed object");
        check(SelectionInspector.MapObjects.parse("MAP OBJECTS1\n42").items.isEmpty(),"empty object list");
        SelectionInspector.MapObjects rocks=SelectionInspector.MapObjects.parse("MAP OBJECTS1\n42\n1000\t5\t0\t1\t2\t3\t0.6\t0.45\t0.6\t2400\t0\t0\t0\t0\t0\t0");
        check(rocks!=null&&rocks.items.get(0).kind==5,"boulder inspector");
        double[] rock=rocks.items.get(0).values.clone();rock[5]=0.7;
        check(!rocks.items.get(0).valid(rock),"boulder round radius validation");
        SelectionInspector.MapBridges bridge=SelectionInspector.MapBridges.parse("MAP BRIDGES1\n42\n1100\t1\t0\t0.14\t14\t0\t0.14\t30\t8\t6\t0.25\t180\t1000000\t2\t1.03\t1000000");
        check(bridge!=null&&bridge.items.size()==1,"bridge snapshot");
        SelectionInspector.MapBridges.Item bi=bridge.items.get(0);
        check(!bi.editable(6)&&bi.editable(9)&&bridge.selection(bi).equals("[\"42\",1100]"),"bridge reference lock");
        double[] nextBridge=bi.values.clone();nextBridge[9]=220;
        check(bridge.payload(bi,nextBridge).startsWith("[\"42\",1100,0.0,0.14,14.0"),"bridge checked payload");
        nextBridge[6]=9;check(!bi.valid(nextBridge),"bridge reference protects identity");
        nextBridge[6]=8;nextBridge[12]=0.5;check(!bi.valid(nextBridge),"bridge slack bound");
        check(SelectionInspector.MapBridges.parse("MAP BRIDGES1\n42").items.isEmpty(),"empty bridge list");
        check(SelectionInspector.MapBridges.parse("MAP BRIDGES1\n42\n1100\t0\t0")==null,"truncated bridge");
        SelectionInspector.MapLinks links=SelectionInspector.MapLinks.parse("MAP LINKS1\n42\nB\t1000\t0\t1\t0\nB\t1002\t0\t1\t4\nL\t1000\t1002\t1\t0\t1\t0\t0\t1\t4\t4\t0\t0\t4000\t8000");
        check(links!=null&&links.items.size()==1&&links.body(1002)!=null,"map link snapshot");
        SelectionInspector.MapLinks.Item mapLink=links.items.get(0);
        check(links.payload(1,mapLink.a,mapLink.b,mapLink.kind,mapLink.anchors,mapLink.profile).startsWith("[\"42\",1,1000,1002,1,"),"map link checked payload");
        check(links.deletion(mapLink).equals("[\"42\",1]"),"link deletion payload");
        try{links.payload(0,1000,1000,1,mapLink.anchors,mapLink.profile);throw new AssertionError("self link");}catch(IllegalArgumentException expected){}
        check(SelectionInspector.MapLinks.parse("MAP LINKS1\n42\nB\t1000\tNaN\t0\t0")==null,"nonfinite link body");
        check(SelectionInspector.MapLinks.parse("MAP LINKS1\n42").items.isEmpty(),"empty link map");
        System.out.println("Editor inspector, connection profiles, tuning, logic graph, map objects, bridges and links, adaptive layout and part catalog passed");
    }
}
