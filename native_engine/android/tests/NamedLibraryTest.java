package com.dpsmpx.craftyvehicles.nativepreview;

import java.io.*;
import java.util.Arrays;

public final class NamedLibraryTest {
    private static void check(boolean ok,String name){if(!ok)throw new AssertionError(name);}
    private static void rejects(byte[] bytes,boolean maps)throws Exception{
        try{NamedLibrary.decode(bytes,maps);throw new AssertionError("accepted corrupt library");}catch(IOException expected){}
    }
    public static void main(String[] args)throws Exception{
        byte[] payload={1,2,3},other={4,5};
        NamedLibrary data=new NamedLibrary(false);
        data=data.migrate(0,"Старая машина",payload,1);
        data=data.migrate(0,"Duplicate migration",other,2);
        check(data.entries().size()==1&&data.migrated(0),"idempotent migration");
        data=data.add("  Test rover  ",other,3).favorite(2,4).rename(2,"Ровер",5);
        check(data.search("РОВЕР",true).size()==1,"case independent search");
        check(data.payloadBytes()==5,"payload accounting");
        String report="DRAFT TRIAL1\nSimulation time (s): 1.00\nPhysics ticks: 120\nPeak longitudinal speed (km/h): 12.00\nPeak normalized heat: 0.10\nRemaining integrity (%): 100.00\nCab operational: yes\nNote: Free-drive test, not a standardized performance benchmark";
        byte[] record=NamedLibrary.Trial.encode(payload,report);
        NamedLibrary.Trial firstTrial=NamedLibrary.Trial.parse(record);
        check(firstTrial!=null&&firstTrial.digest.equals(NamedLibrary.trialDigest(payload))&&firstTrial.metrics[2]==12,"canonical trial record");
        check(!firstTrial.digest.equals(NamedLibrary.trialDigest(other)),"distinct blueprint identity");
        byte[] record2=NamedLibrary.Trial.encode(other,report.replace("12.00","16.00"));
        check(firstTrial.compare(NamedLibrary.Trial.parse(record2)).contains("(+4.00)"),"trial comparison delta");
        NamedLibrary history=new NamedLibrary(false).addTrial("run-1",record,10);
        check(history.addTrial("run-1",record,20)==history,"idempotent archive retry");
        check(NamedLibrary.Trial.parse(NamedLibrary.decode(history.encode(),false).find(1).bytes())!=null,"persistent trial history");
        try{history.addTrial("run-1",record2,20);throw new AssertionError("conflicting archive");}catch(IllegalArgumentException expected){}
        check(NamedLibrary.Trial.parse(new byte[]{1,2})==null,"invalid trial record");
        String standard=report.replace("1.00","6.00").replace("Physics ticks: 120","Physics ticks: 720").replace("Note: Free-drive test, not a standardized performance benchmark","Requested electrical energy (game units): 5.00\nDelivered electrical energy (game units): 4.00\nNote: Standard drive v1 complete");
        NamedLibrary.Trial automated=NamedLibrary.Trial.parse(NamedLibrary.Trial.encode(payload,standard));
        check(automated!=null&&automated.standard&&automated.metrics[6]==4,"standard archive parse");
        String extended=standard.replace("Note: Standard drive v1 complete","Horizontal path (m): 10.00\nMean acceleration-phase speed change (m/s2): -0.50\nBrake entry speed (km/h): 8.00\nBrake exit speed (km/h): 2.00\nOne-second brake path (m): 3.00\nPeak turn tilt (deg): 15.00\nNote: Standard drive v1 complete");
        NamedLibrary.Trial motion=NamedLibrary.Trial.parse(NamedLibrary.Trial.encode(payload,extended));
        check(motion!=null&&motion.metrics.length==13&&motion.metrics[8]==-0.5,"extended signed metric record");
        check(motion.surface.equals("Asphalt")&&automated.surface.equals("Asphalt"),"legacy asphalt profile");
        String tagged=extended.replace("Note: Standard drive v1 complete","Test surface: Ice\nNote: Standard drive v1 complete");
        NamedLibrary.Trial ice=NamedLibrary.Trial.parse(NamedLibrary.Trial.encode(payload,tagged));
        NamedLibrary.Trial otherIce=NamedLibrary.Trial.parse(NamedLibrary.Trial.encode(other,tagged));
        check(ice!=null&&ice.surface.equals("Ice")&&motion.comparable(ice)&&ice.comparable(otherIce),"same vehicle or same surface comparison");
        check(!motion.comparable(otherIce)&&motion.compare(ice).contains("Test surface: Asphalt -> Ice"),"confounded comparison rejected");
        try{motion.compare(otherIce);throw new AssertionError("different vehicle and surface");}catch(IllegalArgumentException expected){}
        try{NamedLibrary.Trial.encode(payload,tagged.replace("Ice","Unknown"));throw new AssertionError("invalid surface");}catch(IllegalArgumentException expected){}
        check(motion.compare(motion).contains("Peak turn tilt (deg): 15.00 -> 15.00")&&automated.compare(motion).contains("Motion metrics unavailable"),"extended and legacy comparisons");
        try{NamedLibrary.Trial.encode(payload,extended.replace("15.00","181.00"));throw new AssertionError("invalid tilt");}catch(IllegalArgumentException expected){}
        try{NamedLibrary.Trial.encode(payload,extended.replace("3.00","11.00"));throw new AssertionError("invalid brake path");}catch(IllegalArgumentException expected){}
        try{automated.compare(firstTrial);throw new AssertionError("mixed profiles");}catch(IllegalArgumentException expected){}
        try{NamedLibrary.Trial.encode(payload,standard.replace("720","719"));throw new AssertionError("incomplete standard");}catch(IllegalArgumentException expected){}
        NamedLibrary variants=new NamedLibrary(false).add("Rover",payload,1).add("rover (2)",other,2);
        check(variants.variantName(1).equals("Rover (3)"),"case insensitive variant name");
        NamedLibrary fork=variants.add(variants.variantName(1),other,3);
        check(Arrays.equals(fork.find(1).bytes(),payload)&&Arrays.equals(fork.find(3).bytes(),other)&&variants.entries().size()==2,"variant preserves source");
        String longName=String.join("",java.util.Collections.nCopies(43,"a"))+"🚙";
        NamedLibrary unicode=new NamedLibrary(false).add(longName,payload,1);
        check(NamedLibrary.cleanName(unicode.variantName(1))!=null&&unicode.variantName(1).length()<=48,"bounded Unicode variant name");
        check(data.search("",false,NamedLibrary.Sort.NEWEST).get(0).id==2,"newest sort");
        check(data.search("",false,NamedLibrary.Sort.OLDEST).get(0).id==1,"oldest sort");
        check(data.search("",false,NamedLibrary.Sort.NAME).get(0).id==2,"name sort");
        check(data.search("",false,NamedLibrary.Sort.SIZE).get(0).id==1,"size sort");
        check(data.search("РОВЕР",true,NamedLibrary.Sort.SIZE).get(0).id==2,"filters survive sorting");
        check(NamedLibrary.exportName("../Rover🚙",false).equals("_Rover_.cvvehicle.json")||NamedLibrary.exportName("../Rover🚙",false).equals("_Rover__.cvvehicle.json"),"safe suggested filename");
        check(NamedLibrary.exportName("...",true).equals("map.cvmap.json"),"empty filename fallback");
        data=data.duplicate(2,"Copy",6).replace(3,payload,7).remove(1);
        check(data.entries().size()==2&&data.migrated(0)&&data.find(1)==null,"deletion retains migration marker");
        data=data.migrate(0,"Do not resurrect",payload,8);
        check(data.entries().size()==2,"no resurrection");
        byte[] encoded=data.encode();
        NamedLibrary round=NamedLibrary.decode(encoded,false);
        check(round.migrated(0)&&round.find(2).favorite&&Arrays.equals(round.find(3).bytes(),payload),"round trip");
        byte[] copy=round.find(3).bytes();copy[0]=99;
        check(round.find(3).bytes()[0]==1,"immutable payload");
        rejects(encoded,true);byte[] damaged=encoded.clone();damaged[10]^=1;rejects(damaged,false);
        rejects(Arrays.copyOf(encoded,encoded.length-1),false);
        check(NamedLibrary.cleanName("  ")==null&&NamedLibrary.cleanName("A\nB")==null&&NamedLibrary.cleanName("A\u202eB")==null,"reject unsafe names");
        check(NamedLibrary.cleanName("Rover 🚙")!=null,"Unicode name");
        try{new NamedLibrary(true).add("oversize",new byte[NamedLibrary.MAX_PAYLOAD+1],0);throw new AssertionError("oversize");}catch(IllegalArgumentException expected){}
        NamedLibrary full=new NamedLibrary(true);
        for(int i=0;i<NamedLibrary.MAX_ENTRIES;i++)full=full.add("Map "+i,payload,i);
        try{full.add("extra",payload,0);throw new AssertionError("count limit");}catch(IllegalArgumentException expected){}
        try{NamedLibrary.readBounded(new ByteArrayInputStream(new byte[5]),4);throw new AssertionError("read bound");}catch(IOException expected){}
        NamedLibrary local=new NamedLibrary(false).add("Same",payload,10).migrate(1,"Local",other,11);
        NamedLibrary backup=new NamedLibrary(false).migrate(0,"Same",payload,20).favorite(1,21)
            .add("Same",other,22).favorite(2,23).add("New",payload,24);
        NamedLibrary merged=local.mergeBackup(NamedLibrary.decode(backup.encode(),false));
        check(merged.entries().size()==4&&local.entries().size()==2,"non destructive merge");
        check(merged.find(1).modified==10&&!merged.find(1).favorite,"duplicate preserves local metadata");
        check(merged.find(3).name.equals("Same")&&merged.find(3).favorite&&merged.find(3).modified==23,"same name distinct payload and preserved incoming metadata");
        check(merged.find(4).name.equals("New")&&merged.migrated(1)&&!merged.migrated(0),"foreign IDs and migration markers not trusted");
        check(Arrays.equals(merged.encode(),merged.mergeBackup(backup).encode()),"idempotent backup merge");
        try{local.mergeBackup(new NamedLibrary(true));throw new AssertionError("wrong merge kind");}catch(IllegalArgumentException expected){}
        try{full.mergeBackup(new NamedLibrary(true).add("New",payload,0));throw new AssertionError("merge count limit");}catch(IllegalArgumentException expected){}
        check(full.entries().size()==NamedLibrary.MAX_ENTRIES,"failed merge retains local");
        NamedLibrary big=new NamedLibrary(false);
        byte[] large=new byte[NamedLibrary.MAX_PAYLOAD];
        for(int i=0;i<31;i++)big=big.add("Large "+i,large,i);
        try{big.mergeBackup(new NamedLibrary(false).add("Overflow",large,0));throw new AssertionError("merge byte limit");}catch(IllegalArgumentException expected){}
        check(big.entries().size()==31,"failed byte limit retains local");
        NamedLibrary empty=new NamedLibrary(false),recovery=NamedLibrary.recovery(payload,1);
        check(!NamedLibrary.mayCheckpoint(payload,payload,empty,null),"default draft not checkpointed");
        check(NamedLibrary.mayCheckpoint(payload,other,empty,null),"changed draft checkpoint");
        check(!NamedLibrary.mayCheckpoint(other,payload,recovery,null),"prior process recovery protected");
        check(NamedLibrary.mayCheckpoint(null,other,recovery,payload),"owned recovery may advance");
        check(!NamedLibrary.mayCheckpoint(null,payload,recovery,payload),"unchanged recovery not rewritten");
        check(!NamedLibrary.mayCheckpoint(null,null,recovery,payload),"invalid snapshot refused");
        check(!NamedLibrary.mayCheckpoint(null,other,new NamedLibrary(true),null),"map store not a recovery");
        check(NamedLibrary.sameSavedPayload(recovery.find(1),payload)&&!NamedLibrary.sameSavedPayload(recovery.find(1),other)&&!NamedLibrary.sameSavedPayload(null,payload),"quick save guards exact saved payload");
        check(Arrays.equals(NamedLibrary.decode(recovery.encode(),false).find(1).bytes(),payload),"recovery envelope roundtrip");
        NamedLibrary mapRecovery=NamedLibrary.recovery(true,other,30);
        check(NamedLibrary.decode(mapRecovery.encode(),true).entries().size()==1,"map recovery roundtrip");
        rejects(mapRecovery.encode(),false);
        check(NamedLibrary.mayCheckpoint(true,null,payload,mapRecovery,other,null),"owned map recovery advances");
        check(!NamedLibrary.mayCheckpoint(true,null,payload,mapRecovery,null,null),"prior process map protected");
        check(!NamedLibrary.mayCheckpoint(false,null,payload,mapRecovery,other,null),"map and vehicle isolation");
        check(!NamedLibrary.mayCheckpoint(true,null,other,new NamedLibrary(true),null,other),"discarded unchanged map stays discarded");
        check(NamedLibrary.mayCheckpoint(true,null,payload,new NamedLibrary(true),null,other),"changed map after discard checkpoint");
        check(NamedLibrary.draftState(payload,payload,true).equals("Saved"),"canonical saved");
        check(NamedLibrary.draftState(payload,other,true).equals("Unsaved changes"),"changed draft");
        check(NamedLibrary.draftState(payload,payload,false).equals("Not linked to a save"),"unlinked draft");
        check(NamedLibrary.draftState(null,payload,true).equals("Draft status unavailable"),"unavailable draft");
        check(NamedLibrary.draftState(payload,null,true).equals("Checking draft"),"missing baseline");
        check(NamedLibrary.recoveryMatches(payload,payload.clone())&&!NamedLibrary.recoveryMatches(payload,other)&&!NamedLibrary.recoveryMatches(null,null),"durable recovery match");
        for(String command:new String[]{"map_demo","map_new","map_import","map_contract","map_race_trial","map_career_challenge","map_pulse","map_stress","map_moving","map_proving","map_delivery","map_crane"})
            check(NamedLibrary.replacesMap(command),"map replacement "+command);
        for(String command:new String[]{"map_edit","map_exit","map_export","map_paint_config","map_goal_set","undo","redo"})
            check(!NamedLibrary.replacesMap(command),"retained map binding "+command);
        check(!NamedLibrary.replacementNeedsWarning(payload,payload,other,true),"linked canonical draft clean");
        check(NamedLibrary.replacementNeedsWarning(payload,other,payload,true),"linked baseline overrides initial");
        check(!NamedLibrary.replacementNeedsWarning(payload,null,payload,false),"unlinked initial clean");
        check(NamedLibrary.replacementNeedsWarning(other,null,payload,false),"unlinked modified draft warning");
        check(NamedLibrary.replacementNeedsWarning(null,payload,payload,true),"unavailable draft warns");
        check(NamedLibrary.replacementNeedsWarning(payload,null,payload,true),"missing linked baseline warns");
        check(NamedLibrary.replacementNeedsWarning(payload,null,null,false),"missing initial warns");
        check(NamedLibrary.replacesVehicle("clear")&&NamedLibrary.replacesVehicle("preset")&&NamedLibrary.replacesVehicle("blueprint_import"),"vehicle replacement classification");
        check(!NamedLibrary.replacesVehicle("undo")&&!NamedLibrary.replacesVehicle("shared_status"),"nonreplacement vehicle commands");
        System.out.println("Named library migration, backup merge, recovery, draft status and replacement tests passed");
    }
}
