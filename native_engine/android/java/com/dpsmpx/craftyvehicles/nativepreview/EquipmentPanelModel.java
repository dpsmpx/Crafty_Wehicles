package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.*;

// A bounded, typed view of the current native equipment list.
final class EquipmentPanelModel {
    static final int LOGIC=1,GEARS=2,WHEELS=4;
    static final int DIRECT_PAGE_LIMIT=32;
    enum Group {CARGO,MECHANISMS,ARMAMENT,VEHICLE}
    enum Kind {
        WINCH("winch","Winch",Group.CARGO),GRIPPER("gripper","Gripper",Group.CARGO),
        SERVO("servo","Servo",Group.MECHANISMS),PISTON("piston","Piston",Group.MECHANISMS),
        PULSE("pulse","Pulse",Group.ARMAMENT),TURRET("pulse turret","Pulse turret",Group.ARMAMENT);
        final String wire,label;final Group group;
        Kind(String wire,String label,Group group){this.wire=wire;this.label=label;this.group=group;}
        static Kind parse(String wire){for(Kind k:values())if(k.wire.equals(wire))return k;return null;}
    }
    static final class Action {
        final String label,command,id;
        Action(String label,String command,String id){this.label=label;this.command=command;this.id=id;}
    }
    static final class Module {
        final int id;final Kind kind;
        Module(int id,Kind kind){this.id=id;this.kind=kind;}
        List<Action> actions(){
            String[] labels,keys;
            switch(kind){
                case WINCH:labels=new String[]{"Attach nearest cargo","Reel in 1 m","Pay out 1 m","Stop","Release cargo"};keys=new String[]{"winch_attach","winch_in","winch_out","winch_stop","winch_release"};break;
                case GRIPPER:labels=new String[]{"Close on cargo","Release cargo"};keys=new String[]{"grip_close","grip_open"};break;
                case PULSE:labels=new String[]{"Activate group","Reload group"};keys=new String[]{"weapon_fire","weapon_reload"};break;
                case TURRET:labels=new String[]{"Activate group","Reload group","Aim left","Aim right","Center aim"};keys=new String[]{"weapon_fire","weapon_reload","weapon_left","weapon_right","weapon_center"};break;
                default:labels=new String[]{"Minimum","Middle","Maximum","Hold position"};keys=new String[]{"mechanism_min","mechanism_mid","mechanism_max","mechanism_hold"};
            }
            ArrayList<Action> rows=new ArrayList<>();
            for(int i=0;i<keys.length;i++)rows.add(new Action(labels[i],keys[i],Integer.toString(id)));
            return rows;
        }
    }
    final String context;final int caps;final List<Module> modules;
    private EquipmentPanelModel(String context,int caps,List<Module> modules){
        this.context=context;this.caps=caps;this.modules=Collections.unmodifiableList(new ArrayList<>(modules));
    }
    static EquipmentPanelModel parse(String text){
        if(text==null||text.length()>32768||!text.startsWith("EQUIPMENT_UI1\n"))return null;
        String[] rows=text.split("\n",-1);
        if(rows.length<3||rows.length>515)return null;
        String[] h=rows[1].split("\t",-1);
        if(h.length!=2||!h[0].matches("local|match|convoy:[1-3]|lan:[0-9]{1,10}"))return null;
        try{
            int caps=Integer.parseInt(h[1]);if(caps<0||(caps&~7)!=0)return null;
            ArrayList<Module> modules=new ArrayList<>();Set<String> seen=new HashSet<>();
            for(int i=2;i<rows.length;i++){
                if(rows[i].isEmpty()&&i==rows.length-1)continue;
                String[] row=rows[i].split("\t",-1);if(row.length!=2)return null;
                int id=Integer.parseInt(row[0]);Kind kind=Kind.parse(row[1]);
                if(id<1||id>100000000||kind==null||!seen.add(id+":"+kind.name()))return null;
                modules.add(new Module(id,kind));
            }
            return new EquipmentPanelModel(h[0],caps,modules);
        }catch(NumberFormatException ex){return null;}
    }
    List<Module> group(Group group){
        ArrayList<Module> rows=new ArrayList<>();
        for(Module m:modules)if(m.kind.group==group)rows.add(m);
        return rows;
    }
    List<Action> auxiliary(){
        ArrayList<Action> rows=new ArrayList<>();
        if((caps&LOGIC)!=0)rows.add(new Action("Logic signals","logic_list",""));
        if((caps&GEARS)!=0){rows.add(new Action("Gear +","shift_up",""));rows.add(new Action("Gear -","shift_down",""));}
        if((caps&WHEELS)!=0){rows.add(new Action("Wheel diagnostics","wheel_diagnostics",""));rows.add(new Action("Individual wheels","wheel_details",""));}
        return rows;
    }
    List<Action> primaryActions(){
        ArrayList<Action> rows=new ArrayList<>();
        if((caps&GEARS)!=0){rows.add(new Action("Gear +","shift_up",""));rows.add(new Action("Gear -","shift_down",""));}
        // Round-robin across modules gives each installed type an early slot.
        ArrayList<List<Action>> cached=new ArrayList<>();for(Module m:modules)cached.add(m.actions());
        Set<String> seen=new HashSet<>();
        for(int pass=0;pass<5;pass++)for(List<Action> actions:cached){
            if(pass>=actions.size())continue;
            Action a=actions.get(pass);if(a.command.equals("weapon_fire")||a.command.equals("weapon_reload"))continue;
            if(seen.add(a.command+":"+a.id))rows.add(a);
        }
        return rows;
    }
    private List<List<Action>> directPages;
    private List<List<Action>> buildDirectPages(){
        List<Action> primary=primaryActions();
        if(primary.size()<=DIRECT_PAGE_LIMIT)return Collections.singletonList(Collections.unmodifiableList(primary));
        ArrayList<Action> fixed=new ArrayList<>();
        if((caps&GEARS)!=0){fixed.add(new Action("Gear +","shift_up",""));fixed.add(new Action("Gear -","shift_down",""));}
        ArrayList<List<Action>> pages=new ArrayList<>();ArrayList<Action> page=new ArrayList<>(fixed);
        Set<String> seen=new HashSet<>();
        // Keep all actions of one module together. Global selected-group fire/reload
        // remain in the game HUD, so do not allocate duplicates here.
        ArrayList<Module> stableModules=new ArrayList<>(modules);
        stableModules.sort(Comparator.comparingInt((Module m)->m.id).thenComparing(m->m.kind.name()));
        for(Module module:stableModules){
            ArrayList<Action> group=new ArrayList<>();
            for(Action action:module.actions())if(!action.command.equals("weapon_fire")&&!action.command.equals("weapon_reload")&&seen.add(action.command+":"+action.id))group.add(action);
            if(group.isEmpty())continue;
            if(page.size()+group.size()>DIRECT_PAGE_LIMIT){pages.add(Collections.unmodifiableList(page));page=new ArrayList<>(fixed);}
            page.addAll(group);
        }
        if(page.size()>fixed.size()||pages.isEmpty())pages.add(Collections.unmodifiableList(page));
        return Collections.unmodifiableList(pages);
    }
    private List<List<Action>> directPages(){if(directPages==null)directPages=buildDirectPages();return directPages;}
    int pageCount(){return directPages().size();}
    int clampPage(int page){return Math.max(0,Math.min(pageCount()-1,page));}
    int stepPage(int page,int direction){int count=pageCount();return Math.floorMod(clampPage(page)+Integer.signum(direction),count);}
    List<Action> directPage(int page){return directPages().get(clampPage(page));}
    String pageModules(int page){
        LinkedHashSet<String> ids=new LinkedHashSet<>();
        for(Action a:directPage(page))if(!a.id.isEmpty())ids.add(a.id);
        return String.join(", #",ids);
    }
    int pageForAction(String command,String id,int fallback){
        for(int i=0;i<pageCount();i++)for(Action a:directPage(i))if(a.command.equals(command)&&a.id.equals(id))return i;
        return clampPage(fallback);
    }
    int preservePage(EquipmentPanelModel previous,int page){
        if(previous==null||!context.equals(previous.context))return 0;
        for(Action action:previous.directPage(page))if(!action.id.isEmpty())return pageForAction(action.command,action.id,page);
        return clampPage(page);
    }
    String payload(Action action){return context+"\t"+action.command+"\t"+action.id;}
}
