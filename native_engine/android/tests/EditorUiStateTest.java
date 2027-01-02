package com.dpsmpx.craftyvehicles.nativepreview;
import static com.dpsmpx.craftyvehicles.nativepreview.EditorUiState.*;
public final class EditorUiStateTest {
    private static void check(boolean ok,String name){if(!ok)throw new AssertionError(name);}
    public static void main(String[] args){
        check(toolbar(0).isEmpty(),"no driving editor controls");
        check(toolbar(EDIT).size()==14&&toolbar(EDIT).contains(Action.PARTS),"expanded vehicle toolbar");
        for(Action a:new Action[]{Action.SELECT,Action.NODE,Action.CONNECTION,Action.PLACEMENT,Action.GRID,Action.LAYER_UP,Action.LAYER_DOWN})check(enabled(EDIT,a)&&!enabled(EDIT|MAP,a),"direct vehicle tool");
        check(!enabled(EDIT,Action.ERASE)&&enabled(EDIT|SELECTION,Action.ERASE),"vehicle selection deletion guard");
        check(enabled(EDIT|PREVIEW,Action.ROTATE)&&!enabled(EDIT|PREVIEW|GROUP_PREVIEW,Action.ROTATE)&&!enabled(EDIT|MAP|PREVIEW,Action.ROTATE),"rotation only placement preview");
        check(!enabled(EDIT|PREVIEW|GROUP_PREVIEW,Action.NODE)&&!enabled(EDIT|PREVIEW|GROUP_PREVIEW,Action.GRID),"group transaction keeps tools blocked");
        check(!enabled(EDIT,Action.UNDO)&&enabled(EDIT|UNDO,Action.UNDO),"history enable");
        check(toolbar(EDIT|MAP).size()==14&&!toolbar(EDIT|MAP).contains(Action.PARTS),"expanded map only");
        for(Action tool:new Action[]{Action.MAP_SELECT,Action.MAP_RAISE,Action.MAP_LOWER,Action.MAP_LEVEL,Action.MAP_SURFACE,Action.MAP_GRID,Action.MAP_FIT,Action.MAP_SPAWN,Action.MAP_CHECKPOINT})check(enabled(EDIT|MAP,tool)&&!enabled(EDIT,tool)&&!enabled(EDIT|MAP|PREVIEW,tool),"map context guard");
        java.util.List<Action> order=parseOrder("GRID,PARTS,GRID,INVALID,CONFIRM");
        check(order.size()==2&&encodeOrder(order).equals("GRID,PARTS"),"sanitize persisted tool order");
        check(orderedToolbar(EDIT,order).get(0)==Action.GRID,"custom toolbar order");
        check(orderedToolbar(EDIT|PREVIEW,order).get(0)==Action.CONFIRM&&orderedToolbar(EDIT|PREVIEW,order).get(1)==Action.CANCEL,"confirmation priority");
        java.util.List<Action> moved=moveTool(EDIT,order,Action.GRID,1);
        check(orderedToolbar(EDIT,moved).get(0)==Action.PARTS&&orderedToolbar(EDIT,moved).get(1)==Action.GRID,"move selected tool");
        check(moveTool(EDIT,order,Action.GRID,-1).equals(order),"do not move beyond edge");
        check(!enabled(EDIT|MAP,Action.ERASE)&&enabled(EDIT|MAP|SELECTION,Action.ERASE),"map selection");
        check(toolbar(EDIT|PREVIEW).contains(Action.CANCEL)&&!enabled(EDIT|PREVIEW,Action.CONFIRM),"invalid preview");
        check(enabled(EDIT|PREVIEW|VALID,Action.CONFIRM)&&!toolbar(EDIT).contains(Action.CONFIRM),"valid preview only");
        check(toolbar(EDIT|PREVIEW|VALID|GROUP_PREVIEW|ERASE_PREVIEW).size()==2&&enabled(EDIT|PREVIEW|VALID|GROUP_PREVIEW|ERASE_PREVIEW,Action.CONFIRM),"erase preview confirmation only");
        check(toolbar(EDIT|PREVIEW|VALID|GROUP_PREVIEW).size()==2&&enabled(EDIT|PREVIEW|VALID|GROUP_PREVIEW,Action.CONFIRM)&&enabled(EDIT|PREVIEW|GROUP_PREVIEW,Action.CANCEL),"group preview actions");
        check(!enabled(EDIT|PREVIEW|GROUP_PREVIEW|UNDO,Action.UNDO)&&!enabled(EDIT|PREVIEW|GROUP_PREVIEW,Action.TOOLS),"group preview blocks conflicting toolbar actions");
        check(enabled(EDIT|MAP|PREVIEW|VALID,Action.CONFIRM)&&!enabled(EDIT|MAP|PREVIEW,Action.CONFIRM),"valid map preview only");
        check(enabled(EDIT|MAP|PREVIEW,Action.CANCEL)&&!enabled(EDIT|MAP|PREVIEW|UNDO,Action.UNDO)&&!enabled(EDIT|MAP|PREVIEW,Action.PARTS),"map preview actions");
        check(enabled(EDIT|MAP|SELECTION,Action.MAP_PROPERTIES)&&!enabled(EDIT|MAP,Action.MAP_PROPERTIES),"direct map properties");
        check(enabled(EDIT|MAP|PREVIEW,Action.MAP_COORDINATES)&&!enabled(EDIT|PREVIEW,Action.MAP_COORDINATES),"map coordinates context");
        check(enabled(EDIT|MAP|SELECTION|MAP_OBJECT,Action.MAP_TRANSFORM)&&!enabled(EDIT|MAP|SELECTION,Action.MAP_TRANSFORM),"object-only toolbar");
        check(!enabled(EDIT|MAP|SELECTION|MAP_OBJECT|PREVIEW,Action.MAP_TRANSFORM),"no transform during preview");
        MapTransform free=MapTransform.parse("MAP TRANSFORM1\t42\t1000\t15");
        check(free!=null&&free.enabled(0)&&free.enabled(1)&&free.enabled(2)&&free.enabled(3)&&free.payload(2).equals("[\"42\",1000,2]"),"context transform payload");
        MapTransform locked=MapTransform.parse("MAP TRANSFORM1\t43\t1001\t8");
        check(locked!=null&&!locked.enabled(0)&&!locked.enabled(1)&&!locked.enabled(2)&&locked.enabled(3),"linked transform capabilities");
        try{locked.payload(0);throw new AssertionError("locked transform accepted");}catch(IllegalArgumentException expected){}
        check(MapTransform.parse("MAP TRANSFORM1\t42\t1000\t7")==null&&MapTransform.parse("MAP TRANSFORM1\t42\t999\t15")==null,"reject malformed transform snapshot");
        check(MapTool.filter(0,"",x->x).size()==47,"complete map palette");
        int[] translations={0};
        MapTool.SearchIndex index=new MapTool.SearchIndex(x->{translations[0]++;return x.equals("Container")?"Контейнер":x;});
        check(translations[0]==47,"index translates each map tool once");
        check(index.matching(0,null).size()==47,"null map query");
        check(index.matching(0,"  КОНТЕЙНЕР ").size()==1,"case and whitespace localized query");
        check(index.matching(1,"container").size()==1&&index.matching(2,"container").isEmpty(),"category bounds search");
        check(index.matching(3,"plant_solid_tree").size()==1,"payload query");
        check(index.matching(-1,"").size()==47&&index.matching(99,"").isEmpty(),"category compatibility");
        check(index.matching(0,"not-a-tool").isEmpty(),"no results");
        check(index.matching(0,"").equals(MapTool.filter(0,"",x->x)),"stable original order");
        index.matching(0,"").clear();
        check(index.matching(0,"").size()==47&&translations[0]==47,"independent result lists and no retranslation");
        MapOperation op=MapOperation.parse("MAP OP1\tduplicate\t42\t1\t1100\t8\t2\t1\t0");
        check(op!=null&&op.bodies==8&&op.links==2&&op.payload(5,0,0).equals("[\"duplicate\",\"42\",1,1100,5.0,0.0,0.0]"),"copy operation");
        check(MapOperation.parse("MAP OP1\terase\t42\t2\t65\t0\t0\t0\t0")==null,"invalid goal operation");
        try{op.payload(0,0,0);throw new AssertionError("zero copy");}catch(IllegalArgumentException expected){}
        MapOperation erase=MapOperation.parse("MAP OP1\terase\t43\t0\t1000\t1\t1\t2\t0");
        check(erase!=null&&erase.payload(0,0,0).startsWith("[\"erase\",\"43\""),"erase confirmation");
        check(MapTool.filter(1,"",x->x).size()==6&&MapTool.filter(3,"",x->x).size()==13,"palette categories");
        check(MapTool.filter(3,"plant tree",x->x).size()==1&&MapTool.filter(3,"plant tree",x->x).get(0).active("plant_tree"),"plant brush routing");
        check(MapTool.filter(3,"plant solid tree",x->x).size()==1&&MapTool.filter(3,"plant solid tree",x->x).get(0).active("plant_solid_tree"),"solid tree brush routing");
        TankScenario scenario=TankScenario.parse("MAP TANKS1\t58\t60\t1\t3\t2\t8\t2");
        check(scenario!=null&&scenario.rivals==2&&scenario.patrol==8&&scenario.cover==2&&scenario.payload(90,0,2,1).equals("[\"58\",90,0,2,1]"),"scenario settings");
        check(TankScenario.parse("MAP TANKS1\t58\t121\t0\t0\t1\t1\t2")==null&&
              TankScenario.parse("MAP TANKS1\t58\t30\t1\t1\t4\t1\t2")==null&&
              TankScenario.parse("MAP TANKS1\t58\t30\t1\t1\t3\t9\t2")==null,"reject invalid scenario");
        for(String tool:new String[]{"tank_rival","tank_patrol","tank_cover"}){
            MapHud marker=MapHud.parse("MAP HUD1\t"+tool+"\t0\t3\tnone\t0\t0\t0\t0\t0\t0\t0\t0\t0\t0.5\t0");
            check(marker!=null&&MapTool.filter(4,marker.toolName(),x->x).get(0).active(tool),"scenario placement HUD");
        }
        MapHud tree=MapHud.parse("MAP HUD1\tplant_solid_tree\t0\t0\tnone\t0\t0\t0\t0\t4\t1\t3\t0\t0\t0.5\t0");
        check(tree!=null&&tree.toolName().equals("Plant solid tree"),"solid tree HUD");
        for(String tool:new String[]{"rock_outcrop","rock_ridge"}){
            String name=tool.equals("rock_outcrop")?"Rock outcrop":"Rock ridge";
            check(MapTool.filter(3,name,x->x).size()==1&&MapTool.filter(3,name,x->x).get(0).active(tool),"rock brush routing");
            MapHud rock=MapHud.parse("MAP HUD1\t"+tool+"\t0\t0\tnone\t0\t0\t0\t0\t4\t1\t3\t0\t0\t0.5\t0");
            check(rock!=null&&rock.toolName().equals(name),"rock brush HUD");
        }
        check(MapTool.filter(0,"контейнер",x->x.equals("Container")?"Контейнер":x).size()==1,"localized map search");
        check(MapTool.filter(0,"plank",x->x).get(0).active("plank"),"active tool marker");
        check(MapTool.filter(1,"fixed boulder",x->x).size()==1&&MapTool.filter(1,"fixed boulder",x->x).get(0).active("fixed_boulder"),"fixed rock palette");
        MapHud boulder=MapHud.parse("MAP HUD1\tboulder\t0\t0\tboulder\t1000\t0\t0\t0\t4\t1\t3\t0\t0\t0.5\t0");
        check(boulder!=null&&boulder.toolName().equals("Boulder"),"boulder HUD");
        check(MapTool.filter(0,"surface brush",x->x).get(0).active("paint"),"active paint marker");
        MapLinkSelection pickedLink=MapLinkSelection.parse("MAP LINK SELECTED1\n1\nMAP LINKS1\n42");
        check(pickedLink!=null&&pickedLink.index==1,"visual link selection");
        check(MapLinkSelection.parse("MAP LINK SELECTED1\n129\nMAP LINKS1\n42")==null,"visual link bounds");
        check(MapHud.parse("MAP HUD1\tlink_create\t0\t1\tnone\t0\t1\t0\t2\t4\t1\t3\t0\t0\t0.5\t0")!=null,"visual link stage");
        check(MapTool.filter(5,"place spring",x->x).size()==1&&MapTool.filter(5,"place spring",x->x).get(0).active("link_spring"),"spring palette routing");
        check(MapTool.filter(5,"place damper",x->x).size()==1&&MapTool.filter(5,"place damper",x->x).get(0).active("link_damper"),"damper palette routing");
        for(String tool:new String[]{"link_spring","link_damper"}){
            MapHud typed=MapHud.parse("MAP HUD1\t"+tool+"\t0\t1\tnone\t0\t1\t0\t2\t4\t1\t3\t0\t0\t0.5\t0");
            check(typed!=null&&MapHud.linkTool(typed.tool)&&typed.toolName().contains(tool.equals("link_spring")?"spring":"damper"),"typed link HUD");
        }
        check(!MapHud.linkTool("link_pick")&&!MapHud.linkTool(null),"nonplacement tools");
        check(MapTool.filter(5,"move object",x->x).size()==1&&MapTool.filter(5,"move object",x->x).get(0).active("move_object"),"visual move palette");
        for(int stage=1;stage<=3;stage++){
            MapHud move=MapHud.parse("MAP HUD1\tmove_object\t0\t"+stage+"\tnone\t0\t1\t0\t2\t4\t1\t3\t0\t0\t0.5\t0");
            check(move!=null&&move.stage==stage&&move.toolName().equals("Move object visually"),"visual move HUD");
        }
        check(MapTool.filter(5,"rotate object",x->x).size()==1&&MapTool.filter(5,"rotate object",x->x).get(0).active("rotate_object"),"visual rotation palette");
        for(int stage=1;stage<=3;stage++){
            MapHud turn=MapHud.parse("MAP HUD1\trotate_object\t0\t"+stage+"\tnone\t0\t1\t0\t2\t4\t1\t3\t0\t0\t0.5\t0");
            check(turn!=null&&turn.stage==stage&&turn.toolName().equals("Rotate object visually"),"visual rotation HUD");
        }
        check(MapTool.filter(5,"scale object",x->x).size()==1&&MapTool.filter(5,"scale object",x->x).get(0).active("scale_object"),"scale palette");
        check(MapTool.filter(5,"copy object",x->x).size()==1&&MapTool.filter(5,"copy object",x->x).get(0).active("copy_object"),"copy palette");
        for(String tool:new String[]{"scale_object","copy_object"})for(int stage=1;stage<=3;stage++){
            MapHud transform=MapHud.parse("MAP HUD1\t"+tool+"\t0\t"+stage+"\tnone\t0\t1\t0\t2\t4\t1\t3\t0\t0\t0.5\t0");
            check(transform!=null&&MapHud.transformTool(tool)&&transform.stage==stage,"scale/copy HUD");
            check(transform.transformSource().endsWith(tool.equals("scale_object")?"scale":"copy"),"transform source hint");
            check(transform.transformDestination().equals(tool.equals("scale_object")?"Choose map scale radius":"Choose copy destination (no external links)"),"transform destination hint");
        }
        MapSelection direct=MapSelection.parse("MAP SELECTED1\nobject\t1000\nMAP OBJECTS1\n42");
        check(direct!=null&&direct.id==1000&&direct.kind.equals("object"),"direct selected object envelope");
        check(MapSelection.parse("MAP SELECTED1\ngoal\t64\nMAP GOALS\n42\t0")!=null,"goal envelope");
        check(MapSelection.parse("MAP SELECTED1\nbridge\t1100\nMAP OBJECTS1\n42")==null&&MapSelection.parse("MAP SELECTED1\ngoal\t65\nMAP GOALS\n42\t0")==null,"reject invalid selection envelope");
        MapHud hud=MapHud.parse("MAP HUD1\tpaint\t1\t0\tnone\t0\t0\t0\t0\t4\t1\t3\t3\t2\t0.5\t0");
        check(hud!=null&&hud.grid&&hud.radius==2&&hud.material==3&&hud.toolName().equals("Surface brush"),"map HUD brush");
        MapHud sand=MapHud.parse("MAP HUD1\tpaint\t1\t0\tnone\t0\t0\t0\t0\t4\t1\t3\t5\t2\t0.5\t0");
        check(sand!=null&&sand.material==5,"sand brush HUD");
        check(MapHud.parse("MAP HUD1\tpaint\t1\t0\tnone\t0\t0\t0\t0\t4\t1\t3\t6\t2\t0.5\t0")==null,"reject unknown surface");
        MapHud selected=MapHud.parse("MAP HUD1\tselect\t0\t0\tbridge\t1100\t0\t0.14\t22\t4\t1\t3\t0\t0\t0.5\t0");
        check(selected!=null&&selected.id==1100&&selected.selectionName().equals("Bridge"),"map HUD selection");
        MapHud pending=MapHud.parse("MAP HUD1\tbridge\t0\t1\tnone\t0\t1\t0\t2\t4\t1\t3\t0\t0\t0.5\t0");
        check(pending!=null&&pending.stage==1,"map HUD pending");
        check(MapHud.parse("MAP HUD1\tcrate\t0\t1\tnone\t0\t1\t0\t2\t4\t1\t3\t0\t0\t0.5\t0")==null,"reject impossible bridge stage");
        check(MapHud.parse("MAP HUD1\tselect\t0\t0\tbridge\t1100\tNaN\t0\t22\t4\t1\t3\t0\t0\t0.5\t0")==null,"reject nonfinite map HUD");
        check(MapHud.parse("")==null,"no map HUD outside map");
        HeightBrush brush=HeightBrush.parse("2\t3\t0.5\t-4");
        check(brush!=null&&brush.mode==2&&brush.radius==3&&brush.level==-4,"height snapshot");
        check(HeightBrush.payload(2,1,1.25,3).equals("[2,1,1.25,3.0]"),"height payload");
        check(HeightBrush.parse("0\t4\t0.5\t0")==null&&HeightBrush.parse("0\t1\tNaN\t0")==null,"height bounds");
        Placement p=Placement.parse("23\t16\t1\t0\t1\t1\t1\t-16\t16\t16");
        check(p!=null&&p.orientation==23&&p.layer==16&&p.grid&&!p.mirror&&p.precise&&p.part&&p.pending&&p.x==-16,"placement snapshot");
        check(Placement.parse("0\t0\t1\t0\t0\t0\t1\t0\t0\t0")==null,"pending requires part");
        check(Placement.parse("24\t0\t1\t0\t0\t1\t0\t0\t0\t0")==null,"orientation bound");
        check(Placement.parse("0\t0\t2\t0\t0\t1\t0\t0\t0\t0")==null,"boolean bound");
        check(Placement.parse("0\t0\t1\t0\t0\t1\t0\t0\t-1\t0")==null,"coordinate bound");
        check(Placement.parse("0\t0")==null,"truncated snapshot");
        check(Placement.payload(23,16,true,false,true,true,-16,16,16).equals("[23,16,1,0,1,1,-16,16,16]"),"combined payload");
        try{Placement.payload(0,0,true,false,false,true,17,0,0);throw new AssertionError("invalid payload");}catch(IllegalArgumentException expected){}
        // Build every right-handed signed permutation, identity first.
        java.util.List<String> rows=new java.util.ArrayList<>();
        rows.add("1\t0\t0\t0\t1\t0\t0\t0\t1");
        int[][] axes={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
        for(int[] x:axes)for(int[] y:axes){
            if(x[0]*y[0]+x[1]*y[1]+x[2]*y[2]!=0)continue;
            int[] z={x[1]*y[2]-x[2]*y[1],x[2]*y[0]-x[0]*y[2],x[0]*y[1]-x[1]*y[0]};
            String row=x[0]+"\t"+x[1]+"\t"+x[2]+"\t"+y[0]+"\t"+y[1]+"\t"+y[2]+"\t"+z[0]+"\t"+z[1]+"\t"+z[2];
            if(!rows.contains(row))rows.add(row);
        }
        Orientations o=Orientations.parse(String.join("\n",rows));check(o!=null&&rows.size()==24,"valid rotation table");
        for(int i=0;i<24;i++)for(int axis=0;axis<3;axis++){
            int next=o.turn(i,axis,1);check(o.turn(next,axis,-1)==i,"inverse turn");
            int full=i;for(int j=0;j<4;j++)full=o.turn(full,axis,1);check(full==i,"four quarter turns");
        }
        check(java.util.Arrays.equals(o.basis(o.turn(0,1,1)),new int[]{0,0,-1,0,1,0,1,0,0}),"world Y rotation");
        int[] detached=o.basis(0);detached[0]=0;check(o.basis(0)[0]==1,"immutable basis");
        rows.set(1,rows.get(0));check(Orientations.parse(String.join("\n",rows))==null,"duplicate table");
        check(Orientations.parse("1\t0")==null,"incomplete table");
        check(transformCoordinates(0,-32,-16,32)&&transformCoordinates(1,32,16,-32)&&!transformCoordinates(0,33,0,0),"translation bounds");
        check(transformCoordinates(2,-16,0,16)&&!transformCoordinates(2,0,-1,0)&&!transformCoordinates(3,0,0,0),"pivot bounds");
        System.out.println("Editor UI capability, placement and orientation tests passed");
    }
}
