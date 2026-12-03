package com.dpsmpx.craftyvehicles.nativepreview;
import java.util.*;

// Bound receipt history; old aggregate keys are unchanged. Identifiers are
// independent of result values: identical completed runs count separately.
final class CareerReceipts {
    static final String KEY="career_result_receipts_v1";
    static final int LIMIT=256;
    static boolean valid(String id){return id!=null&&id.matches("[0-9a-f]{32}:[1-9][0-9]{0,18}");}
    static List<String> parse(String value){
        ArrayList<String> ids=new ArrayList<>();
        if(value==null||value.length()>16384)return ids;
        for(String id:value.split(",",-1))if(valid(id)&&!ids.contains(id)&&ids.size()<LIMIT)ids.add(id);
        return ids;
    }
    static String append(String value,String id){
        List<String> ids=parse(value);if(!valid(id)||ids.contains(id))return String.join(",",ids);
        if(ids.size()>=LIMIT)ids.remove(0);ids.add(id);return String.join(",",ids);
    }
    static boolean contains(String value,String id){return parse(value).contains(id);}
}
