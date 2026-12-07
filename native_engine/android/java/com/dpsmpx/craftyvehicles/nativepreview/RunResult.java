package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.*;

// Internal local mailbox, never imported from a player or network packet.
final class RunResult {
    final long id;
    final String kind,row;
    private RunResult(long id,String kind,String row){this.id=id;this.kind=kind;this.row=row;}
    static RunResult line(String line){
        if(line==null||line.length()>280)return null;
        String[] f=line.split("\t",3);if(f.length!=3)return null;
        try{
            long id=Long.parseLong(f[0]);if(id<=0||!Long.toString(id).equals(f[0]))return null;
            boolean valid=f[1].equals("MATCH")?MatchRecord.parse(f[2])!=null:
                f[1].equals("OBJECTIVE")?CareerRecord.parse(f[2])!=null:
                f[1].equals("LESSON")&&CareerProgress.Lesson.byKey(f[2])!=null;
            return valid?new RunResult(id,f[1],f[2]):null;
        }catch(NumberFormatException ex){return null;}
    }
    static RunResult single(String raw){
        return raw!=null&&raw.startsWith("RUN_RESULT1\n")?line(raw.substring("RUN_RESULT1\n".length())):null;
    }
    // Stop at malformed/out-of-order entries; never acknowledge over them.
    static List<RunResult> batch(String raw){
        ArrayList<RunResult> list=new ArrayList<>();
        if(raw==null||raw.length()>40000||!raw.startsWith("RUN_RESULTS1\n"))return list;
        long last=0;
        for(String row:raw.substring("RUN_RESULTS1\n".length()).split("\n",-1)){
            if(list.size()>=128)break;
            RunResult value=line(row);
            if(value==null||value.id<=last)break;
            list.add(value);last=value.id;
        }
        return list;
    }
}
