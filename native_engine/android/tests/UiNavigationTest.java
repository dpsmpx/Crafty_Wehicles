package com.dpsmpx.craftyvehicles.nativepreview;

import com.dpsmpx.craftyvehicles.ui.CvPalette;
import java.util.HashSet;
import java.util.Set;

public final class UiNavigationTest {
    private static void check(boolean ok,String name){if(!ok)throw new AssertionError(name);}
    public static void main(String[] args){
        UiNavigation nav=new UiNavigation();
        check(nav.current()==UiNavigation.Page.HOME&&nav.depth()==1,"home");
        nav.push(UiNavigation.Page.PLAY);nav.push(UiNavigation.Page.RACE);nav.push(UiNavigation.Page.RACE);
        check(nav.depth()==3&&nav.back()&&nav.current()==UiNavigation.Page.PLAY,"child back");
        check(nav.back()&&nav.current()==UiNavigation.Page.HOME&&!nav.back(),"home back closes overlay");
        nav.reset(UiNavigation.Page.MAP_STUDIO);
        check(!nav.back()&&nav.depth()==1,"HUD root back");
        Set<String> ids=new HashSet<>();
        for(UiActionCatalog.Group group:UiActionCatalog.Group.values()){
            for(UiActionCatalog.Action a:UiActionCatalog.in(group)){
                check(a.group==group&&ids.add(a.id),"unique ownership "+a.id);
                check(a==UiActionCatalog.byId(a.id),"stable lookup");
                check(!UiLanguage.text(a.label,true).equals(a.label),"Russian label "+a.id);
            }
        }
        // Independent expected action signatures: retain every command and argument.
        String[] expected={
            "map_demo|SANDBOX|COMMAND|map_demo||-1",
            "map_proving|SANDBOX|COMMAND|map_proving||-1",
            "map_edit|MAP_STUDIO|COMMAND|map_edit||-1",
            "map_exit|MAP_STUDIO|COMMAND|map_exit||-1",
            "map_new|MAP_STUDIO|COMMAND|map_new||-1",
            "map_tank_template:flank|MAP_STUDIO|COMMAND|map_tank_template|flank|-1",
            "map_tank_template:crossroads|MAP_STUDIO|COMMAND|map_tank_template|crossroads|-1",
            "map_import|MAP_STUDIO|PASTE|map_import||-1",
            "map_export|MAP_STUDIO|COMMAND|map_export||-1",
            "blueprint_import|VEHICLE_LIBRARY|PASTE|blueprint_import||-1",
            "blueprint_export|VEHICLE_LIBRARY|COMMAND|blueprint_export||-1",
            "map_delivery|ENGINEERING|COMMAND|map_delivery||-1",
            "map_crane|ENGINEERING|COMMAND|map_crane||-1",
            "map_moving|SANDBOX|COMMAND|map_moving||-1",
            "map_stress|SANDBOX|COMMAND|map_stress||-1",
            "match_tanks|COMBAT|COMMAND|match_tanks||-1",
            "map_pulse|COMBAT|COMMAND|map_pulse||-1",
            "match_duel|COMBAT|COMMAND|match_duel||-1",
            "match_teams|COMBAT|COMMAND|match_teams||-1",
            "match_highland_duel|COMBAT|COMMAND|match_highland_duel||-1",
            "match_highland_teams|COMBAT|COMMAND|match_highland_teams||-1",
            "match_highland_capture|COMBAT|COMMAND|match_highland_capture||-1",
            "match_free|COMBAT|COMMAND|match_free||-1",
            "match_capture|COMBAT|COMMAND|match_capture||-1",
            "match_service_duel|COMBAT|COMMAND|match_service_duel||-1",
            "match_resource|COMBAT|COMMAND|match_resource||-1",
            "map_rules_get|MAP_STUDIO|COMMAND|map_rules_get||-1",
            "save_map|MAP_STUDIO|SAVE_MAP|||-1",
            "load_map|MAP_STUDIO|LOAD_MAP|||-1",
            "convoy_start|CONVOY|COMMAND|convoy_start||-1",
            "host:0|HOST|HOST|||0",
            "join|NETWORK|JOIN|||0",
            "host:-1|HOST|HOST|||-1",
            "discover|NETWORK|DISCOVER|||-1",
            "host:1|HOST|HOST|||1",
            "host:2|HOST|HOST|||2",
            "host:3|HOST|HOST|||3",
            "host:4|HOST|HOST|||4",
            "host:5|HOST|HOST|||5",
            "host:6|HOST|HOST|||6",
            "map_contract:mixed_surface|ENGINEERING|COMMAND|map_contract|mixed_surface|-1",
            "map_contract:parking|ENGINEERING|COMMAND|map_contract|parking|-1",
            "map_contract:ridge_crossing|ENGINEERING|COMMAND|map_contract|ridge_crossing|-1",
            "map_contract:switchback_yard|ENGINEERING|COMMAND|map_contract|switchback_yard|-1",
            "map_contract:two_cargo|ENGINEERING|COMMAND|map_contract|two_cargo|-1",
            "map_race_trial:sprint|RACE|COMMAND|map_race_trial|sprint|-1",
            "map_race_trial:slalom|RACE|COMMAND|map_race_trial|slalom|-1",
            "match_race_sprint|RACE|COMMAND|match_race_sprint||-1",
            "match_race_slalom|RACE|COMMAND|match_race_slalom||-1",
            "match_race_mixed|RACE|COMMAND|match_race_mixed||-1",
            "match_race_circuit|RACE|COMMAND|match_race_circuit||-1",
            "map_race_trial:endurance|RACE|COMMAND|map_race_trial|endurance|-1",
            "map_contract:hill_haul|ENGINEERING|COMMAND|map_contract|hill_haul|-1",
            "map_contract:recovery|ENGINEERING|COMMAND|map_contract|recovery|-1",
            "map_contract:bridge_freight|ENGINEERING|COMMAND|map_contract|bridge_freight|-1",
            "map_contract:high_transfer|ENGINEERING|COMMAND|map_contract|high_transfer|-1",
            "map_briefing|MAP_STUDIO|COMMAND|map_briefing||-1",
            "convoy_route|CONVOY|COMMAND|convoy_route||-1",
            "convoy_supply|CONVOY|COMMAND|convoy_supply||-1",
            "convoy_recovery|CONVOY|COMMAND|convoy_recovery||-1",
            "map_contract:combined_patrol|ENGINEERING|COMMAND|map_contract|combined_patrol|-1",
            "map_contract:combined_freight|ENGINEERING|COMMAND|map_contract|combined_freight|-1",
            "map_contract:highland_basin|SANDBOX|COMMAND|map_contract|highland_basin|-1",
            "map_contract:water_proving_ground|SANDBOX|COMMAND|map_contract|water_proving_ground|-1",
            "map_contract:forest_expedition|SANDBOX|COMMAND|map_contract|forest_expedition|-1",
            "map_contract:woodland_trail|SANDBOX|COMMAND|map_contract|woodland_trail|-1",
            "map_contract:rock_pass|SANDBOX|COMMAND|map_contract|rock_pass|-1",
            "map_contract:boulder_yard|SANDBOX|COMMAND|map_contract|boulder_yard|-1",
            "map_contract:forest_course|SANDBOX|COMMAND|map_contract|forest_course|-1",
            "map_contract:forest_range|COMBAT|COMMAND|map_contract|forest_range|-1",
            "map_contract:forest_patrol|ENGINEERING|COMMAND|map_contract|forest_patrol|-1",
            "map_contract:crossing_basin|SANDBOX|COMMAND|map_contract|crossing_basin|-1",
            "map_contract:crossing_trial|ENGINEERING|COMMAND|map_contract|crossing_trial|-1",
            "map_contract:quarry_terraces|SANDBOX|COMMAND|map_contract|quarry_terraces|-1",
            "map_contract:quarry_haul|ENGINEERING|COMMAND|map_contract|quarry_haul|-1",
            "map_contract:desert_basin|SANDBOX|COMMAND|map_contract|desert_basin|-1",
            "map_contract:alpine_pass|SANDBOX|COMMAND|map_contract|alpine_pass|-1",
            "map_contract:alpine_ascent|ENGINEERING|COMMAND|map_contract|alpine_ascent|-1",
            "map_contract:river_valley|SANDBOX|COMMAND|map_contract|river_valley|-1",
            "map_contract:river_valley_freight|ENGINEERING|COMMAND|map_contract|river_valley_freight|-1",
            "map_contract:ridge_expedition|ENGINEERING|COMMAND|map_contract|ridge_expedition|-1",
            "map_race_trial:desert_circuit|RACE|COMMAND|map_race_trial|desert_circuit|-1",
            "map_race_trial:dune_rally|RACE|COMMAND|map_race_trial|dune_rally|-1",
            "map_contract:ravine_freight|ENGINEERING|COMMAND|map_contract|ravine_freight|-1",
            "map_contract:quarry_range|COMBAT|COMMAND|map_contract|quarry_range|-1",
            "map_contract:combined_outpost|ENGINEERING|COMMAND|map_contract|combined_outpost|-1",
            "match_patrol|COMBAT|COMMAND|match_patrol||-1",
            "match_freight|COMBAT|COMMAND|match_freight||-1",
            "convoy_maintenance|CONVOY|COMMAND|convoy_maintenance||-1",
            "convoy_workshop|CONVOY|COMMAND|convoy_workshop||-1",
            "convoy_funded_repair|CONVOY|COMMAND|convoy_funded_repair||-1",
            "convoy_funded_workshop|CONVOY|COMMAND|convoy_funded_workshop||-1",
            "convoy_relay|CONVOY|COMMAND|convoy_relay||-1",
        };
        Set<String> expectedIds=new HashSet<>();
        for(String row:expected){
            String[] f=row.split("\\|",-1);
            check(expectedIds.add(f[0]),"duplicate expected action "+f[0]);
            check(ids.contains(f[0]),"missing action "+f[0]);
            UiActionCatalog.Action a=UiActionCatalog.byId(f[0]);
            check(a.group.name().equals(f[1])&&a.kind.name().equals(f[2])&&a.command.equals(f[3])&&a.payload.equals(f[4])&&a.hostMode==Integer.parseInt(f[5]),"action signature "+a.id);
        }
        check(ids.equals(expectedIds),"exact action registry membership");
        check(UiActionCatalog.BotProfile.STANDARD.payload("60").equals("60")&&
            UiActionCatalog.BotProfile.PRESSURE.payload("").equals(":pressure")&&
            UiActionCatalog.BotProfile.LEARNER.payload("corner").equals("corner:learner")&&
            UiActionCatalog.BotProfile.DISTANCE.payload("duel").equals("duel:distance"),"bot profile commands");
        check(UiActionCatalog.BotProfile.initial("flank")==UiActionCatalog.BotProfile.LEARNER&&
            UiActionCatalog.BotProfile.initial("crossroads")==UiActionCatalog.BotProfile.STANDARD&&
            UiActionCatalog.BotProfile.STANDARD.payload("flank").equals("flank:standard")&&
            UiActionCatalog.BotProfile.PRESSURE.payload("crossroads").equals("crossroads:pressure"),"scenario bot choices");
        check(UiActionCatalog.BotProfile.MIXED.available(true)&&!UiActionCatalog.BotProfile.MIXED.available(false)&&
            UiActionCatalog.BotProfile.MIXED.payload("180").equals("180:mixed"),"mixed roster only for free matches");
        check(UiActionCatalog.byId("match_tanks").startsRun()&&!UiActionCatalog.byId("match_tanks").selectsMap(),"tank drill launch");
        check(UiActionCatalog.byId("map_edit").available(false)&&!UiActionCatalog.byId("map_edit").available(true),"map edit visibility");
        check(UiActionCatalog.byId("map_exit").available(true)&&!UiActionCatalog.byId("map_exit").available(false),"map exit visibility");
        check(UiActionCatalog.byId("convoy_start").startsRun()&&UiActionCatalog.byId("match_duel").startsRun()&&UiActionCatalog.byId("match_free").startsRun()&&UiActionCatalog.byId("match_capture").startsRun(),"run actions");
        check(UiActionCatalog.byId("map_race_trial:sprint").selectsMap()&&!UiActionCatalog.byId("map_edit").selectsMap(),"map selection separate from launch");
        check(CvPalette.contrast(CvPalette.TEXT,CvPalette.PANEL)>=4.5,"text contrast");
        check(CvPalette.contrast(CvPalette.MUTED,CvPalette.RAISED)>=4.5,"secondary contrast");
        check(CvPalette.contrast(CvPalette.BACKGROUND,CvPalette.ACCENT)>=4.5,"primary button contrast");
        check(CvPalette.contrast(CvPalette.BORDER,CvPalette.PANEL)>=3.0,"control border contrast");
        check(CvPalette.TOUCH_DP>=48,"touch target");
        System.out.println("UI navigation, palette and "+ids.size()+" actions passed");
    }
}
