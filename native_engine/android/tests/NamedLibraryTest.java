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
        System.out.println("Named library migration, storage and corruption tests passed");
    }
}
