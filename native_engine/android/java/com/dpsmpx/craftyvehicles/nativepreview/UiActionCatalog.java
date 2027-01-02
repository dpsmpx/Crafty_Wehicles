package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

// Canonical navigation registry for the former MAP aggregate. Native validation
// remains authoritative. Stable IDs are not translated and never depend on row order.
final class UiActionCatalog {
    enum Group {SANDBOX,RACE,COMBAT,ENGINEERING,CONVOY,MAP_STUDIO,VEHICLE_LIBRARY,NETWORK,HOST}
    enum Kind {COMMAND,PASTE,SAVE_MAP,LOAD_MAP,HOST,JOIN,DISCOVER}
    enum BotProfile {
        STANDARD("", "Standard bots"),
        LEARNER("learner", "Learner • slow response"),
        PRESSURE("pressure", "Brawler • closes in"),
        DISTANCE("distance", "Ranged • keeps distance"),
        MIXED("mixed", "Mixed • one of each style");
        final String key,label;
        BotProfile(String key,String label){this.key=key;this.label=label;}
        boolean available(boolean melee){return this!=MIXED||melee;}
        static BotProfile initial(String base){return "flank".equals(base)?LEARNER:STANDARD;}
        String payload(String base){
            // A bare Flank command defaults to Learner in the engine.
            if(this==STANDARD)return "flank".equals(base)?"flank:standard":base;
            return base+":"+key;
        }
    }
    static final class Action {
        final String id,label,command,payload;
        final Group group;
        final Kind kind;
        // -1 = cooperative host; 0 = sandbox; 1..6 = competitive modes.
        final int hostMode;
        Action(String id,String label,Group group,Kind kind,String command,String payload,int hostMode){
            this.id=id;this.label=label;this.group=group;this.kind=kind;
            this.command=command;this.payload=payload;this.hostMode=hostMode;
        }
        boolean startsRun(){return kind==Kind.COMMAND&&(command.startsWith("match_")||command.startsWith("convoy_"));}
        boolean selectsMap(){return group!=Group.MAP_STUDIO&&kind==Kind.COMMAND&&command.startsWith("map_");}
        boolean available(boolean mapEditing){
            if(group==Group.MAP_STUDIO){
                if(command.equals("map_exit"))return mapEditing;
                if(command.equals("map_edit"))return !mapEditing;
            }
            return true;
        }
    }
    private static final Action[] ACTIONS={
        new Action("map_demo","Demo sandbox",Group.SANDBOX,Kind.COMMAND,"map_demo","",-1),
        new Action("map_proving","Official bridge proving ground",Group.SANDBOX,Kind.COMMAND,"map_proving","",-1),
        new Action("map_edit","Edit selected map",Group.MAP_STUDIO,Kind.COMMAND,"map_edit","",-1),
        new Action("map_exit","Return to vehicle editor",Group.MAP_STUDIO,Kind.COMMAND,"map_exit","",-1),
        new Action("map_new","New flat map",Group.MAP_STUDIO,Kind.COMMAND,"map_new","",-1),
        new Action("map_tank_template:flank","Edit scenario • Flank",Group.MAP_STUDIO,Kind.COMMAND,"map_tank_template","flank",-1),
        new Action("map_tank_template:crossroads","Edit scenario • Crossroads",Group.MAP_STUDIO,Kind.COMMAND,"map_tank_template","crossroads",-1),
        new Action("map_import","Import map JSON",Group.MAP_STUDIO,Kind.PASTE,"map_import","",-1),
        new Action("map_export","Export map JSON",Group.MAP_STUDIO,Kind.COMMAND,"map_export","",-1),
        new Action("blueprint_import","Import blueprint JSON",Group.VEHICLE_LIBRARY,Kind.PASTE,"blueprint_import","",-1),
        new Action("blueprint_export","Export blueprint JSON",Group.VEHICLE_LIBRARY,Kind.COMMAND,"blueprint_export","",-1),
        new Action("map_delivery","Cargo delivery yard",Group.ENGINEERING,Kind.COMMAND,"map_delivery","",-1),
        new Action("map_crane","Crane loading yard",Group.ENGINEERING,Kind.COMMAND,"map_crane","",-1),
        new Action("map_moving","Moving platform yard",Group.SANDBOX,Kind.COMMAND,"map_moving","",-1),
        new Action("map_stress","Physics stress yard",Group.SANDBOX,Kind.COMMAND,"map_stress","",-1),
        new Action("match_tanks","Tank training",Group.COMBAT,Kind.COMMAND,"match_tanks","",-1),
        new Action("map_pulse","Pulse training yard",Group.COMBAT,Kind.COMMAND,"map_pulse","",-1),
        new Action("match_duel","Arcade duel",Group.COMBAT,Kind.COMMAND,"match_duel","",-1),
        new Action("match_teams","Team match 2 vs 2",Group.COMBAT,Kind.COMMAND,"match_teams","",-1),
        new Action("match_highland_duel","Highland duel",Group.COMBAT,Kind.COMMAND,"match_highland_duel","",-1),
        new Action("match_highland_teams","Highland battle 2 vs 2",Group.COMBAT,Kind.COMMAND,"match_highland_teams","",-1),
        new Action("match_highland_capture","Highland capture 2 vs 2",Group.COMBAT,Kind.COMMAND,"match_highland_capture","",-1),
        new Action("match_free","Free for all",Group.COMBAT,Kind.COMMAND,"match_free","",-1),
        new Action("match_capture","Zone capture 2 vs 2",Group.COMBAT,Kind.COMMAND,"match_capture","",-1),
        new Action("match_service_duel","Service duel",Group.COMBAT,Kind.COMMAND,"match_service_duel","",-1),
        new Action("match_resource","Resource duel",Group.COMBAT,Kind.COMMAND,"match_resource","",-1),
        new Action("map_rules_get","Contract rules",Group.MAP_STUDIO,Kind.COMMAND,"map_rules_get","",-1),
        new Action("save_map","Save map as",Group.MAP_STUDIO,Kind.SAVE_MAP,"","",-1),
        new Action("load_map","Map library",Group.MAP_STUDIO,Kind.LOAD_MAP,"","",-1),
        new Action("convoy_start","Peaceful convoy",Group.CONVOY,Kind.COMMAND,"convoy_start","",-1),
        new Action("host:0","Host LAN",Group.HOST,Kind.HOST,"","",0),
        new Action("join","Join LAN",Group.NETWORK,Kind.JOIN,"","",0),
        new Action("host:-1","Host LAN cargo co-op",Group.HOST,Kind.HOST,"","",-1),
        new Action("discover","Find LAN rooms",Group.NETWORK,Kind.DISCOVER,"","",-1),
        new Action("host:1","Host LAN duel",Group.HOST,Kind.HOST,"","",1),
        new Action("host:2","Host LAN teams 2x2",Group.HOST,Kind.HOST,"","",2),
        new Action("host:3","Host LAN service duel",Group.HOST,Kind.HOST,"","",3),
        new Action("host:4","Host LAN sprint race",Group.HOST,Kind.HOST,"","",4),
        new Action("host:5","Host LAN capture 2x2",Group.HOST,Kind.HOST,"","",5),
        new Action("host:6","Host LAN slalom race",Group.HOST,Kind.HOST,"","",6),
        new Action("map_contract:mixed_surface","Mixed-surface contract",Group.ENGINEERING,Kind.COMMAND,"map_contract","mixed_surface",-1),
        new Action("map_contract:parking","Precision parking contract",Group.ENGINEERING,Kind.COMMAND,"map_contract","parking",-1),
        new Action("map_contract:ridge_crossing","Uneven ridge crossing",Group.ENGINEERING,Kind.COMMAND,"map_contract","ridge_crossing",-1),
        new Action("map_contract:switchback_yard","Switchback obstacle yard",Group.ENGINEERING,Kind.COMMAND,"map_contract","switchback_yard",-1),
        new Action("map_contract:two_cargo","Two-cargo delivery contract",Group.ENGINEERING,Kind.COMMAND,"map_contract","two_cargo",-1),
        new Action("map_race_trial:sprint","Sprint time trial",Group.RACE,Kind.COMMAND,"map_race_trial","sprint",-1),
        new Action("map_race_trial:slalom","Slalom time trial",Group.RACE,Kind.COMMAND,"map_race_trial","slalom",-1),
        new Action("match_race_sprint","Sprint race vs AI",Group.RACE,Kind.COMMAND,"match_race_sprint","",-1),
        new Action("match_race_slalom","Slalom race vs AI",Group.RACE,Kind.COMMAND,"match_race_slalom","",-1),
        new Action("match_race_mixed","Mixed-surface race vs AI",Group.RACE,Kind.COMMAND,"match_race_mixed","",-1),
        new Action("match_race_circuit","Circuit race vs AI",Group.RACE,Kind.COMMAND,"match_race_circuit","",-1),
        new Action("map_race_trial:endurance","Mixed-surface endurance trial",Group.RACE,Kind.COMMAND,"map_race_trial","endurance",-1),
        new Action("map_contract:hill_haul","Hill freight contract",Group.ENGINEERING,Kind.COMMAND,"map_contract","hill_haul",-1),
        new Action("map_contract:recovery","Lowland cargo recovery",Group.ENGINEERING,Kind.COMMAND,"map_contract","recovery",-1),
        new Action("map_contract:bridge_freight","Bridge freight contract",Group.ENGINEERING,Kind.COMMAND,"map_contract","bridge_freight",-1),
        new Action("map_contract:high_transfer","Elevated cargo transfer",Group.ENGINEERING,Kind.COMMAND,"map_contract","high_transfer",-1),
        new Action("map_briefing","Mission briefing",Group.MAP_STUDIO,Kind.COMMAND,"map_briefing","",-1),
        new Action("convoy_route","Convoy freight and service route",Group.CONVOY,Kind.COMMAND,"convoy_route","",-1),
        new Action("convoy_supply","Convoy supply route",Group.CONVOY,Kind.COMMAND,"convoy_supply","",-1),
        new Action("convoy_recovery","Disabled vehicle recovery",Group.CONVOY,Kind.COMMAND,"convoy_recovery","",-1),
        new Action("map_contract:combined_patrol","Combined patrol exercise",Group.ENGINEERING,Kind.COMMAND,"map_contract","combined_patrol",-1),
        new Action("map_contract:combined_freight","Combined freight exercise",Group.ENGINEERING,Kind.COMMAND,"map_contract","combined_freight",-1),
        new Action("map_contract:highland_basin","Highland basin — free exploration",Group.SANDBOX,Kind.COMMAND,"map_contract","highland_basin",-1),
        new Action("map_contract:water_proving_ground","Water proving ground",Group.SANDBOX,Kind.COMMAND,"map_contract","water_proving_ground",-1),
        new Action("map_contract:forest_expedition","Forest expedition",Group.SANDBOX,Kind.COMMAND,"map_contract","forest_expedition",-1),
        new Action("map_contract:woodland_trail","Woodland trail",Group.SANDBOX,Kind.COMMAND,"map_contract","woodland_trail",-1),
        new Action("map_contract:rock_pass","Rock pass",Group.SANDBOX,Kind.COMMAND,"map_contract","rock_pass",-1),
        new Action("map_contract:boulder_yard","Boulder yard",Group.SANDBOX,Kind.COMMAND,"map_contract","boulder_yard",-1),
        new Action("map_contract:forest_course","Forest course — free exploration",Group.SANDBOX,Kind.COMMAND,"map_contract","forest_course",-1),
        new Action("map_contract:forest_range","Forest target range",Group.COMBAT,Kind.COMMAND,"map_contract","forest_range",-1),
        new Action("map_contract:forest_patrol","Forest patrol — combined mission",Group.ENGINEERING,Kind.COMMAND,"map_contract","forest_patrol",-1),
        new Action("map_contract:crossing_basin","Crossing basin — free exploration",Group.SANDBOX,Kind.COMMAND,"map_contract","crossing_basin",-1),
        new Action("map_contract:crossing_trial","Bridge and ford expedition",Group.ENGINEERING,Kind.COMMAND,"map_contract","crossing_trial",-1),
        new Action("map_contract:quarry_terraces","Quarry terraces — free exploration",Group.SANDBOX,Kind.COMMAND,"map_contract","quarry_terraces",-1),
        new Action("map_contract:quarry_haul","Quarry uphill freight",Group.ENGINEERING,Kind.COMMAND,"map_contract","quarry_haul",-1),
        new Action("map_contract:desert_basin","Desert basin — free exploration",Group.SANDBOX,Kind.COMMAND,"map_contract","desert_basin",-1),
        new Action("map_contract:alpine_pass","Alpine pass — free exploration",Group.SANDBOX,Kind.COMMAND,"map_contract","alpine_pass",-1),
        new Action("map_contract:alpine_ascent","Alpine ascent challenge",Group.ENGINEERING,Kind.COMMAND,"map_contract","alpine_ascent",-1),
        new Action("map_contract:river_valley","River valley — free exploration",Group.SANDBOX,Kind.COMMAND,"map_contract","river_valley",-1),
        new Action("map_contract:river_valley_freight","River valley freight",Group.ENGINEERING,Kind.COMMAND,"map_contract","river_valley_freight",-1),
        new Action("map_contract:ridge_expedition","Mountain ridge expedition",Group.ENGINEERING,Kind.COMMAND,"map_contract","ridge_expedition",-1),
        new Action("map_race_trial:desert_circuit","Desert circuit — long course",Group.RACE,Kind.COMMAND,"map_race_trial","desert_circuit",-1),
        new Action("map_race_trial:dune_rally","Dune rally — long course",Group.RACE,Kind.COMMAND,"map_race_trial","dune_rally",-1),
        new Action("map_contract:ravine_freight","Ravine freight expedition",Group.ENGINEERING,Kind.COMMAND,"map_contract","ravine_freight",-1),
        new Action("map_contract:quarry_range","Quarry target range",Group.COMBAT,Kind.COMMAND,"map_contract","quarry_range",-1),
        new Action("map_contract:combined_outpost","Outpost patrol — combined mission",Group.ENGINEERING,Kind.COMMAND,"map_contract","combined_outpost",-1),
        new Action("match_patrol","Combat patrol",Group.COMBAT,Kind.COMMAND,"match_patrol","",-1),
        new Action("match_freight","Contested freight",Group.COMBAT,Kind.COMMAND,"match_freight","",-1),
        new Action("convoy_maintenance","Repair and freight convoy",Group.CONVOY,Kind.COMMAND,"convoy_maintenance","",-1),
        new Action("convoy_workshop","Workshop reconstruction convoy",Group.CONVOY,Kind.COMMAND,"convoy_workshop","",-1),
        new Action("convoy_funded_repair","Supply-funded repair convoy",Group.CONVOY,Kind.COMMAND,"convoy_funded_repair","",-1),
        new Action("convoy_funded_workshop","Supply-funded workshop convoy",Group.CONVOY,Kind.COMMAND,"convoy_funded_workshop","",-1),
        new Action("convoy_relay","Two-vehicle cargo relay",Group.CONVOY,Kind.COMMAND,"convoy_relay","",-1),
    };
    static List<Action> in(Group group){
        ArrayList<Action> rows=new ArrayList<>();
        for(Action a:ACTIONS)if(a.group==group)rows.add(a);
        return Collections.unmodifiableList(rows);
    }
    static Action byId(String id){
        for(Action a:ACTIONS)if(a.id.equals(id))return a;
        throw new IllegalArgumentException("Unknown UI action");
    }
}
