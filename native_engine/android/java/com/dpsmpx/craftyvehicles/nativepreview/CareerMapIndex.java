package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.ArrayList;
import java.util.List;

// Bounded local-only record directory. No eviction or unbounded preference keys.
final class CareerMapIndex {
    static final int LIMIT=64;
    static final String KEY="map_records_index";
    static boolean validId(String id){return id!=null&&id.length()<=48&&id.matches("[a-z][a-z0-9_]{0,30}_[0-9a-f]{16}");}
    static boolean raceId(String id){
        if(!validId(id))return false;
        String label=id.substring(0,id.length()-17);
        return label.equals("race_sprint")||label.equals("race_slalom")||label.equals("race_endurance")||label.equals("race_dune_rally")||label.equals("race_desert_circuit");
    }
    static boolean convoyId(String id){
        if(!validId(id))return false;
        String label=id.substring(0,id.length()-17);
        return (label.equals("convoy_recovery")||label.equals("convoy_supply")||label.equals("convoy_route")||label.equals("convoy_peaceful")||label.equals("convoy_maintenance")||label.equals("convoy_overhaul")||label.equals("convoy_funded_repair")||label.equals("convoy_funded_workshop")||label.equals("convoy_relay"))
            &&id.endsWith("_0000000000000001");
    }
    static boolean officialCombinedId(String id){
        return validId(id)&&(id.startsWith("combined_patrol_")||id.startsWith("combined_freight_")||id.startsWith("combined_outpost_")||id.equals("combat_patrol_0000000000000001")||id.equals("combat_freight_0000000000000001"));
    }
    static boolean combinedId(String id){return officialCombinedId(id)||(validId(id)&&id.startsWith("custom_"));}
    static boolean validEntry(String entry){
        if(entry==null)return false;
        int split=entry.indexOf(':');if(split<0)return false;
        String category=entry.substring(0,split),id=entry.substring(split+1);
        if(category.equals("COMBINED"))return combinedId(id);
        if(officialCombinedId(id))return false;
        return validId(id)&&(category.equals("CONVOY")?convoyId(id):!convoyId(id)&&(category.equals("RACING")?raceId(id):!raceId(id)&&(category.equals("ENGINEERING")||category.equals("FREIGHT")||category.equals("TRAINING"))));
    }
    static String entry(CareerRecord r){return r.category+":"+r.mapId;}
    static String prefix(String entry){return "map_record_"+entry.replace(':','_')+"_";}
    static List<String> parse(String value){
        List<String> result=new ArrayList<>();
        if(value==null||value.length()>4096)return result;
        for(String entry:value.split(",",-1)){
            if(validEntry(entry)&&!result.contains(entry)){result.add(entry);if(result.size()==LIMIT)break;}
        }
        return result;
    }
    static String encode(List<String> entries){return String.join(",",entries);}
    static boolean admit(List<String> entries,String entry){
        if(!validEntry(entry))return false;
        if(entries.contains(entry))return true;
        if(entries.size()>=LIMIT)return false;
        entries.add(entry);return true;
    }
    static String label(String entry){
        String id=entry.substring(entry.indexOf(':')+1);
        return id.substring(0,id.length()-17);
    }
    static String fingerprint(String entry){return entry.substring(entry.length()-16);}
}
