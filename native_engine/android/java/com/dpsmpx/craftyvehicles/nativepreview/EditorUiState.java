package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.Arrays;
import java.util.Collections;
import java.util.List;

// Presentation capabilities only. The native workbench is authoritative.
final class EditorUiState {
    static final int EDIT=1,MAP=2,PREVIEW=4,VALID=8,SELECTION=16,BEAM=32,PART=64,UNDO=128,REDO=256,GROUP=512,PRECISE=1024,MAP_OBJECT=2048,GROUP_PREVIEW=4096,ERASE_PREVIEW=8192;
    enum Action {PARTS,TOOLS,SELECTION,WORKSPACE,MAP_TOOLS,MAP_STUDIO,MAP_PROPERTIES,MAP_TRANSFORM,MAP_COORDINATES,ERASE,UNDO,REDO,CONFIRM,CANCEL,SELECT,NODE,CONNECTION,PLACEMENT,ROTATE,GRID,LAYER_UP,LAYER_DOWN,MAP_SELECT,MAP_RAISE,MAP_LOWER,MAP_LEVEL,MAP_SURFACE,MAP_GRID,MAP_FIT,MAP_SPAWN,MAP_CHECKPOINT}
    static List<Action> toolbar(int state){
        if(!has(state,EDIT))return Collections.emptyList();
        if(has(state,MAP)){
            if(has(state,PREVIEW))return Arrays.asList(Action.CONFIRM,Action.CANCEL,Action.MAP_COORDINATES,Action.MAP_TOOLS,Action.MAP_STUDIO);
            java.util.ArrayList<Action> rows=new java.util.ArrayList<>(Arrays.asList(Action.MAP_TOOLS,Action.MAP_SELECT));
            if(has(state,SELECTION)){rows.add(Action.MAP_PROPERTIES);if(has(state,MAP_OBJECT))rows.add(Action.MAP_TRANSFORM);}
            rows.addAll(Arrays.asList(Action.ERASE,Action.UNDO,Action.REDO,Action.MAP_RAISE,Action.MAP_LOWER,Action.MAP_LEVEL,Action.MAP_SURFACE,Action.MAP_GRID,Action.MAP_FIT,Action.MAP_SPAWN,Action.MAP_CHECKPOINT,Action.MAP_STUDIO));
            return rows;
        }
        if(has(state,PREVIEW)&&has(state,GROUP_PREVIEW))return Arrays.asList(Action.CONFIRM,Action.CANCEL);
        if(has(state,PREVIEW))return Arrays.asList(Action.CONFIRM,Action.CANCEL,Action.ROTATE,Action.PLACEMENT,Action.GRID,Action.LAYER_UP,Action.LAYER_DOWN,Action.TOOLS,Action.UNDO,Action.REDO);
        return Arrays.asList(Action.PARTS,Action.SELECT,Action.NODE,Action.CONNECTION,Action.SELECTION,Action.PLACEMENT,Action.ERASE,Action.UNDO,Action.REDO,Action.GRID,Action.LAYER_UP,Action.LAYER_DOWN,Action.WORKSPACE,Action.TOOLS);
    }
    // Persist stable action names, not localized labels or transient positions.
    static List<Action> parseOrder(String value){
        java.util.ArrayList<Action> out=new java.util.ArrayList<>();
        if(value==null||value.length()>4096)return out;
        for(String token:value.split(","))try{Action a=Action.valueOf(token);if(movable(a)&&!out.contains(a))out.add(a);}catch(IllegalArgumentException ignored){}
        return out;
    }
    static boolean movable(Action a){return a!=Action.CONFIRM&&a!=Action.CANCEL;}
    static String encodeOrder(List<Action> order){
        StringBuilder out=new StringBuilder();for(Action a:order)if(movable(a)){if(out.length()>0)out.append(',');out.append(a.name());}return out.toString();
    }
    static List<Action> orderedToolbar(int bits,List<Action> order){
        List<Action> active=toolbar(bits);
        java.util.ArrayList<Action> result=new java.util.ArrayList<>();
        for(Action a:active)if(!movable(a))result.add(a);
        for(Action a:order)if(movable(a)&&active.contains(a)&&!result.contains(a))result.add(a);
        for(Action a:active)if(!result.contains(a))result.add(a);
        return result;
    }
    static List<Action> moveTool(int bits,List<Action> order,Action selected,int step){
        java.util.ArrayList<Action> active=new java.util.ArrayList<>(orderedToolbar(bits,order));active.removeIf(a->!movable(a));
        int from=active.indexOf(selected),to=from+Integer.signum(step);
        if(from<0||to<0||to>=active.size()||from==to)return new java.util.ArrayList<>(order);
        java.util.Collections.swap(active,from,to);
        java.util.ArrayList<Action> result=new java.util.ArrayList<>(active);
        for(Action a:order)if(movable(a)&&!result.contains(a))result.add(a);
        return result;
    }
    static boolean has(int state,int flag){return (state&flag)!=0;}
    // Native table order is authoritative, not Java's enumeration order.
    static final class Orientations {
        private final int[][] bases;
        private Orientations(int[][] bases){this.bases=bases;}
        int[] basis(int index){return bases[index].clone();}
        static Orientations parse(String raw){
            if(raw==null||raw.length()>2048)return null;
            String[] lines=raw.split("\\n",-1);if(lines.length!=24)return null;
            int[][] rows=new int[24][9];
            try{
                for(int i=0;i<24;i++){
                    String[] values=lines[i].split("\\t",-1);if(values.length!=9)return null;
                    for(int j=0;j<9;j++){rows[i][j]=Integer.parseInt(values[j]);if(Math.abs(rows[i][j])>1)return null;}
                    int[] a=rows[i];
                    for(int j=0;j<9;j+=3)if(a[j]*a[j]+a[j+1]*a[j+1]+a[j+2]*a[j+2]!=1)return null;
                    if(a[1]*a[5]-a[2]*a[4]!=a[6]||a[2]*a[3]-a[0]*a[5]!=a[7]||a[0]*a[4]-a[1]*a[3]!=a[8])return null;
                    for(int j=0;j<i;j++)if(Arrays.equals(rows[j],a))return null;
                }
            }catch(NumberFormatException ex){return null;}
            if(!Arrays.equals(rows[0],new int[]{1,0,0,0,1,0,0,0,1}))return null;
            return new Orientations(rows);
        }
        int turn(int index,int axis,int direction){
            if(index<0||index>=24||axis<0||axis>2||(direction!=1&&direction!=-1))throw new IllegalArgumentException("Invalid orientation turn");
            int[] a=basis(index);
            for(int k=0;k<9;k+=3){
                int x=a[k],y=a[k+1],z=a[k+2];
                if(axis==0){a[k+1]=-direction*z;a[k+2]=direction*y;}
                else if(axis==1){a[k]=direction*z;a[k+2]=-direction*x;}
                else{a[k]=-direction*y;a[k+1]=direction*x;}
            }
            for(int i=0;i<24;i++)if(Arrays.equals(a,bases[i]))return i;
            throw new IllegalStateException("Missing orientation");
        }
    }
    static boolean transformCoordinates(int mode,int x,int y,int z){
        if(mode==2)return x>=-16&&x<=16&&y>=0&&y<=16&&z>=-16&&z<=16;
        return (mode==0||mode==1)&&x>=-32&&x<=32&&y>=-16&&y<=16&&z>=-32&&z<=32;
    }
    static final class MapTransform {
        private static final String[] LABELS={"Move object visually","Rotate object visually","Scale object visually","Copy object visually"};
        final String revision;final int id,mask;
        MapTransform(String revision,int id,int mask){this.revision=revision;this.id=id;this.mask=mask;}
        static MapTransform parse(String raw){
            if(raw==null||raw.length()>128)return null;
            String[] p=raw.split("\\t",-1);
            if(p.length!=4||!"MAP TRANSFORM1".equals(p[0])||!p[1].matches("[0-9]{1,20}"))return null;
            try{
                int id=Integer.parseInt(p[2]),mask=Integer.parseInt(p[3]);
                if(id<1000||id>1000000||(mask!=8&&mask!=15))return null;
                return new MapTransform(p[1],id,mask);
            }catch(NumberFormatException e){return null;}
        }
        boolean enabled(int mode){return mode>=0&&mode<4&&(mask&(1<<mode))!=0;}
        String label(int mode){return LABELS[mode];}
        String payload(int mode){
            if(!enabled(mode))throw new IllegalArgumentException("Invalid map transform");
            return "[\""+revision+"\","+id+","+mode+"]";
        }
    }
    static final class MapOperation {
        final String operation,revision;final int kind,id,bodies,links,goals,targets;
        MapOperation(String operation,String revision,int kind,int id,int bodies,int links,int goals,int targets){
            this.operation=operation;this.revision=revision;this.kind=kind;this.id=id;this.bodies=bodies;this.links=links;this.goals=goals;this.targets=targets;
        }
        static MapOperation parse(String raw){
            if(raw==null||raw.length()>256)return null;
            String[] p=raw.split("\\t",-1);
            if(p.length!=9||!p[0].equals("MAP OP1")||!(p[1].equals("duplicate")||p[1].equals("erase"))||!p[2].matches("[0-9]{1,20}"))return null;
            try{
                int k=Integer.parseInt(p[3]),id=Integer.parseInt(p[4]),b=Integer.parseInt(p[5]),l=Integer.parseInt(p[6]),g=Integer.parseInt(p[7]),t=Integer.parseInt(p[8]);
                if(k<0||k>2||id<(k==2?1:1000)||id>(k==2?64:1000000)||b<0||b>32||
                    (k==0&&b!=1)||(k==1&&b<2)||(k==2&&b!=0)||l<0||l>128||g<0||g>64||t<0||t>32)return null;
                return new MapOperation(p[1],p[2],k,id,b,l,g,t);
            }catch(NumberFormatException e){return null;}
        }
        String payload(double x,double y,double z){
            if(!Double.isFinite(x)||!Double.isFinite(y)||!Double.isFinite(z)||Math.abs(x)>1000||Math.abs(y)>100||Math.abs(z)>1000||
                (operation.equals("erase")?(x!=0||y!=0||z!=0):Math.hypot(Math.hypot(x,y),z)<1e-8))throw new IllegalArgumentException("Invalid map operation");
            return "[\""+operation+"\",\""+revision+"\","+kind+","+id+","+x+","+y+","+z+"]";
        }
    }
    static final class MapLinkSelection {
        final int index;final String snapshot;
        MapLinkSelection(int index,String snapshot){this.index=index;this.snapshot=snapshot;}
        static MapLinkSelection parse(String raw){
            String header="MAP LINK SELECTED1\n";
            if(raw==null||raw.length()>65536||!raw.startsWith(header))return null;
            int end=raw.indexOf('\n',header.length());if(end<0)return null;
            String snapshot=raw.substring(end+1);
            if(!snapshot.startsWith("MAP LINKS1\n"))return null;
            try{
                int index=Integer.parseInt(raw.substring(header.length(),end));
                return index>=1&&index<=128?new MapLinkSelection(index,snapshot):null;
            }catch(NumberFormatException e){return null;}
        }
    }
    static final class MapSelection {
        final String kind,snapshot;final int id;
        MapSelection(String kind,int id,String snapshot){this.kind=kind;this.id=id;this.snapshot=snapshot;}
        static MapSelection parse(String raw){
            if(raw==null||raw.length()>65536||!raw.startsWith("MAP SELECTED1\n"))return null;
            int end=raw.indexOf('\n',"MAP SELECTED1\n".length());if(end<0)return null;
            String[] header=raw.substring("MAP SELECTED1\n".length(),end).split("\\t",-1);
            if(header.length!=2)return null;
            String snapshot=raw.substring(end+1);
            String expected=header[0].equals("object")?"MAP OBJECTS1\n":header[0].equals("bridge")?"MAP BRIDGES1\n":header[0].equals("goal")?"MAP GOALS\n":"";
            if(expected.isEmpty()||!snapshot.startsWith(expected))return null;
            try{
                int id=Integer.parseInt(header[1]);boolean goal=header[0].equals("goal");
                if(id<(goal?1:1000)||id>(goal?64:1000000))return null;
                return new MapSelection(header[0],id,snapshot);
            }catch(NumberFormatException e){return null;}
        }
    }
    static final class MapTool {
        static final String[] CATEGORIES={"All map tools","Cargo objects","Platforms and bridges","Terrain and surfaces","Map objectives","Inspect and view"};
        final int category;final String label,command,payload;
        MapTool(int category,String label,String command,String payload){this.category=category;this.label=label;this.command=command;this.payload=payload;}
        static MapTool tool(int c,String label,String payload){return new MapTool(c,label,"map_tool",payload);}
        static MapTool action(int c,String label,String command){return new MapTool(c,label,command,"");}
        private static final List<MapTool> ALL=Arrays.asList(
            tool(5,"Select","select"),tool(5,"Move object visually","move_object"),tool(5,"Rotate object visually","rotate_object"),tool(5,"Scale object visually","scale_object"),tool(5,"Copy object visually","copy_object"),tool(1,"Crate","crate"),tool(1,"Barrel","barrel"),tool(1,"Boulder","boulder"),tool(1,"Fixed boulder","fixed_boulder"),tool(1,"Container","container"),tool(1,"Plank","plank"),
            tool(2,"Static platform","platform"),tool(2,"Moving lift","lift"),tool(2,"Moving shuttle","shuttle"),tool(2,"Suspended bridge (two taps)","bridge"),
            tool(3,"Raise terrain","raise"),tool(3,"Lower terrain","lower"),tool(3,"Level terrain","level"),
            tool(3,"Rock outcrop","rock_outcrop"),tool(3,"Rock ridge","rock_ridge"),
            tool(3,"Plant tree","plant_tree"),tool(3,"Plant solid tree","plant_solid_tree"),tool(3,"Plant bush","plant_bush"),tool(3,"Plant grass","plant_grass"),tool(3,"Erase plant","plant_erase"),
            action(3,"Height brush settings","map_height_get"),action(3,"Surface brush","map_paint_get"),action(3,"Brush coordinates","brush_coordinates"),
            action(4,"Tank scenario","map_tanks_ui"),tool(4,"Rival start","tank_rival"),tool(4,"Patrol point","tank_patrol"),tool(4,"Cover position","tank_cover"),
            tool(4,"Training target","target"),tool(4,"Checkpoint","goal"),tool(4,"Vehicle spawn","spawn"),
            action(4,"Edit checkpoints","map_goals_get"),action(4,"Contract rules","map_rules_ui"),
            action(5,"Object inspector","map_objects_ui"),action(5,"Bridge inspector","map_bridges_ui"),
            new MapTool(5,"Duplicate map element","map_operation_ui","duplicate"),action(5,"Map link inspector","map_links_ui"),tool(5,"Place rope visually","link_create"),tool(5,"Place spring visually","link_spring"),tool(5,"Place damper visually","link_damper"),tool(5,"Select map link","link_pick"),
            action(5,"Placement coordinates","coordinates"),action(5,"Map camera and grid","view"));
        boolean active(String tool){return command.equals("map_tool")&&payload.equals(tool)||command.equals("map_paint_get")&&"paint".equals(tool);}
        static final class SearchIndex {
            private final String[] english=new String[ALL.size()],localized=new String[ALL.size()],payloads=new String[ALL.size()];
            SearchIndex(java.util.function.Function<String,String> translate){
                for(int i=0;i<ALL.size();i++){
                    MapTool tool=ALL.get(i);
                    english[i]=tool.label.toLowerCase(java.util.Locale.ROOT);
                    localized[i]=translate.apply(tool.label).toLowerCase(java.util.Locale.ROOT);
                    payloads[i]=tool.payload.toLowerCase(java.util.Locale.ROOT);
                }
            }
            List<MapTool> matching(int category,String search){
                String q=search==null?"":search.trim().toLowerCase(java.util.Locale.ROOT);
                java.util.ArrayList<MapTool> result=new java.util.ArrayList<>();
                for(int i=0;i<ALL.size();i++){
                    MapTool tool=ALL.get(i);
                    if((category<=0||category==tool.category)&&(english[i].contains(q)||localized[i].contains(q)||payloads[i].contains(q)))result.add(tool);
                }
                return result;
            }
        }
        static List<MapTool> filter(int category,String search,java.util.function.Function<String,String> translate){
            return new SearchIndex(translate).matching(category,search);
        }
    }
    static final class TankScenario {
        final String revision;
        final int seconds,rule,profile,rivals,patrol,cover;
        private TankScenario(String[] p){
            revision=p[1];seconds=Integer.parseInt(p[2]);rule=Integer.parseInt(p[3]);
            profile=Integer.parseInt(p[4]);rivals=Integer.parseInt(p[5]);patrol=Integer.parseInt(p[6]);cover=Integer.parseInt(p[7]);
        }
        static TankScenario parse(String raw){
            if(raw==null||raw.length()>128)return null;
            String[] p=raw.split("\t",-1);
            if(p.length!=8||!p[0].equals("MAP TANKS1")||!p[1].matches("[0-9]{1,20}"))return null;
            try{
                TankScenario s=new TankScenario(p);
                return s.seconds>=30&&s.seconds<=120&&s.rule>=0&&s.rule<=1&&s.profile>=0&&s.profile<=3&&
                    s.rivals>=0&&s.rivals<=3&&s.patrol>=0&&s.patrol<=8&&s.cover>=0&&s.cover<=6?s:null;
            }catch(NumberFormatException e){return null;}
        }
        String payload(int time,int goal,int style,int operation){
            return "[\""+revision+"\","+time+","+goal+","+style+","+operation+"]";
        }
    }
    static final class MapHud {
        private static final String[] TOOLS={"select","crate","container","plank","barrel","platform","lift","shuttle","target","goal","spawn","bridge","paint","raise","lower","level","link_create","link_spring","link_damper","link_pick","move_object","rotate_object","scale_object","copy_object","plant_tree","plant_bush","plant_grass","plant_erase","plant_solid_tree","rock_outcrop","rock_ridge","boulder","fixed_boulder","tank_rival","tank_patrol","tank_cover"};
        private static final String[] TOOL_NAMES={"Select","Crate","Container","Plank","Barrel","Static platform","Moving lift","Moving shuttle","Training target","Checkpoint","Vehicle spawn","Bridge","Surface brush","Raise terrain","Lower terrain","Level terrain","Place rope visually","Place spring visually","Place damper visually","Select map link","Move object visually","Rotate object visually","Scale object visually","Copy object visually","Plant tree","Plant bush","Plant grass","Erase plant","Plant solid tree","Rock outcrop","Rock ridge","Boulder","Fixed boulder","Rival start","Patrol point","Cover position"};
        private static final String[] KINDS={"none","crate","container","plank","barrel","platform","target","moving","bridge","goal","boulder"};
        private static final String[] KIND_NAMES={"None","Crate","Container","Plank","Barrel","Platform","Training target","Moving platform","Bridge","Checkpoint","Boulder"};
        final String tool,kind;final boolean grid;
        final int stage,id,objects,bridges,goals,material,radius;
        final double x,y,z,step,level;
        MapHud(String tool,String kind,boolean grid,int stage,int id,int objects,int bridges,int goals,int material,int radius,double x,double y,double z,double step,double level){
            this.tool=tool;this.kind=kind;this.grid=grid;this.stage=stage;this.id=id;this.objects=objects;this.bridges=bridges;this.goals=goals;
            this.material=material;this.radius=radius;this.x=x;this.y=y;this.z=z;this.step=step;this.level=level;
        }
        static boolean linkTool(String tool){return "link_create".equals(tool)||"link_spring".equals(tool)||"link_damper".equals(tool);}
        static boolean transformTool(String tool){return "move_object".equals(tool)||"rotate_object".equals(tool)||"scale_object".equals(tool)||"copy_object".equals(tool);}
        String transformSource(){
            switch(tool){
                case "rotate_object":return "Tap a map object to rotate";
                case "scale_object":return "Tap a map object to scale";
                case "copy_object":return "Tap a map object to copy";
                default:return "Tap a map object to move";
            }
        }
        String transformDestination(){
            switch(tool){
                case "rotate_object":return "Choose map rotation direction";
                case "scale_object":return "Choose map scale radius";
                case "copy_object":return "Choose copy destination (no external links)";
                default:return "Choose map move destination";
            }
        }
        String toolName(){return TOOL_NAMES[Arrays.asList(TOOLS).indexOf(tool)];}
        String selectionName(){return KIND_NAMES[Arrays.asList(KINDS).indexOf(kind)];}
        static MapHud parse(String raw){
            if(raw==null||raw.length()>1024)return null;
            String[] p=raw.split("\\t",-1);
            if(p.length!=16||!"MAP HUD1".equals(p[0])||!Arrays.asList(TOOLS).contains(p[1])||!Arrays.asList(KINDS).contains(p[4]))return null;
            try{
                int grid=Integer.parseInt(p[2]),stage=Integer.parseInt(p[3]),id=Integer.parseInt(p[5]);
                double x=Double.parseDouble(p[6]),y=Double.parseDouble(p[7]),z=Double.parseDouble(p[8]);
                int objects=Integer.parseInt(p[9]),bridges=Integer.parseInt(p[10]),goals=Integer.parseInt(p[11]),material=Integer.parseInt(p[12]),radius=Integer.parseInt(p[13]);
                double step=Double.parseDouble(p[14]),level=Double.parseDouble(p[15]);
                if(grid<0||grid>1||stage<0||stage>3||id<0||id>1000000||("none".equals(p[4])!=(id==0))||
                    id!=0&&stage!=0||"goal".equals(p[4])&&id>goals||id!=0&&!"goal".equals(p[4])&&id<1000||
                    stage==1&&!"bridge".equals(p[1])&&!transformTool(p[1])&&!linkTool(p[1])||!Double.isFinite(x)||!Double.isFinite(y)||!Double.isFinite(z)||
                    objects<0||objects>128||bridges<0||bridges>8||goals<0||goals>64||material<0||material>5||
                    !HeightBrush.valid(0,radius,step,level))return null;
                return new MapHud(p[1],p[4],grid!=0,stage,id,objects,bridges,goals,material,radius,x,y,z,step,level);
            }catch(NumberFormatException e){return null;}
        }
    }
    static final class HeightBrush {
        final int mode,radius;final double step,level;
        HeightBrush(int mode,int radius,double step,double level){this.mode=mode;this.radius=radius;this.step=step;this.level=level;}
        static boolean valid(int mode,int radius,double step,double level){
            return mode>=0&&mode<=2&&radius>=0&&radius<=3&&Double.isFinite(step)&&step>=0.1&&step<=2&&Double.isFinite(level)&&level>=-20&&level<=20;
        }
        static HeightBrush parse(String raw){
            if(raw==null||raw.length()>128)return null;
            String[] p=raw.split("\\t",-1);if(p.length!=4)return null;
            try{
                int mode=Integer.parseInt(p[0]),radius=Integer.parseInt(p[1]);double step=Double.parseDouble(p[2]),level=Double.parseDouble(p[3]);
                return valid(mode,radius,step,level)?new HeightBrush(mode,radius,step,level):null;
            }catch(NumberFormatException e){return null;}
        }
        static String payload(int mode,int radius,double step,double level){
            if(!valid(mode,radius,step,level))throw new IllegalArgumentException("Invalid height brush");
            return "["+mode+","+radius+","+step+","+level+"]";
        }
    }
    static final class Placement {
        final int orientation,layer,x,y,z;
        final boolean grid,mirror,precise,part,pending;
        Placement(int[] a){
            orientation=a[0];layer=a[1];grid=a[2]!=0;mirror=a[3]!=0;precise=a[4]!=0;
            part=a[5]!=0;pending=a[6]!=0;x=a[7];y=a[8];z=a[9];
        }
        static Placement parse(String raw){
            if(raw==null||raw.length()>128)return null;
            String[] fields=raw.split("\\t",-1);if(fields.length!=10)return null;
            int[] a=new int[10];
            try{for(int i=0;i<a.length;i++)a[i]=Integer.parseInt(fields[i]);}
            catch(NumberFormatException ex){return null;}
            if(!valid(a[0],a[1],a[7],a[8],a[9]))return null;
            for(int i=2;i<=6;i++)if(a[i]!=0&&a[i]!=1)return null;
            if(a[6]!=0&&a[5]==0)return null;
            return new Placement(a);
        }
        static boolean valid(int orientation,int layer,int x,int y,int z){
            return orientation>=0&&orientation<=23&&layer>=0&&layer<=16&&x>=-16&&x<=16&&y>=0&&y<=16&&z>=-16&&z<=16;
        }
        static String payload(int orientation,int layer,boolean grid,boolean mirror,boolean precise,boolean stage,int x,int y,int z){
            if(!valid(orientation,layer,x,y,z))throw new IllegalArgumentException("Invalid placement settings");
            return "["+orientation+","+layer+","+(grid?1:0)+","+(mirror?1:0)+","+(precise?1:0)+","+(stage?1:0)+","+x+","+y+","+z+"]";
        }
    }
    static boolean enabled(int state,Action action){
        if(!toolbar(state).contains(action))return false;
        switch(action){
            case MAP_TRANSFORM:return has(state,MAP_OBJECT)&&has(state,SELECTION);
            case MAP_PROPERTIES:
            case ERASE:return has(state,SELECTION);
            case UNDO:return has(state,UNDO);
            case REDO:return has(state,REDO);
            case CONFIRM:return has(state,VALID);
            default:return true;
        }
    }
}
