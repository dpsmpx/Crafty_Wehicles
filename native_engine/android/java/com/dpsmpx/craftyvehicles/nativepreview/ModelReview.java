package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.*;

// Bounded local human-review journal. One latest observation per stable
// part ID, not a certificate that all orientations/states were inspected.
final class ModelReview {
    static final int LIMIT=128, MAX_TEXT=131072, NOTE_LIMIT=512;
    static final String[] STATUS={"unreviewed","pass","issue"};
    static final class Entry {
        final String id,build,note;
        final boolean detailed,texture;
        final int orientation,health,state,status;
        Entry(String id,String build,boolean detailed,boolean texture,int orientation,int health,int state,int status,String note){
            this.id=id;this.build=clean(build,256);this.detailed=detailed;this.texture=texture;
            this.orientation=orientation;this.health=health;this.state=state;this.status=status;this.note=clean(note,NOTE_LIMIT);
        }
        boolean valid(){
            return id!=null&&id.matches("[a-zA-Z0-9_]{1,64}")&&!build.isEmpty()&&orientation>=0&&orientation<24
                &&health>=0&&health<=100&&state>=-1&&state<=100&&status>=1&&status<=2&&(status!=2||!note.isEmpty());
        }
        boolean current(String stamp){return build.equals(clean(stamp,256));}
        String line(){return id+"\t"+build+"\t"+(detailed?1:0)+"\t"+(texture?1:0)+"\t"+orientation+"\t"+health+"\t"+state+"\t"+STATUS[status]+"\t"+note;}
    }
    private final Map<String,Entry> entries=new LinkedHashMap<>();
    static String clean(String s,int limit){
        if(s==null)return "";
        StringBuilder b=new StringBuilder();
        for(int i=0;i<s.length()&&b.length()<limit;i++){
            char c=s.charAt(i);
            b.append(Character.isISOControl(c)||c=='\u2028'||c=='\u2029'?' ':c);
        }
        return b.toString().trim();
    }
    boolean put(Entry e){
        if(e==null||!e.valid()||(!entries.containsKey(e.id)&&entries.size()>=LIMIT))return false;
        entries.put(e.id,e);return true;
    }
    void remove(String id){entries.remove(id);}
    Entry get(String id){return entries.get(id);}
    String encode(){
        StringBuilder b=new StringBuilder("CV_MODEL_REVIEW1\n");
        for(Entry e:entries.values())b.append(e.line()).append('\n');
        return b.toString();
    }
    static ModelReview parse(String raw){
        ModelReview journal=new ModelReview();
        if(raw==null||raw.length()>MAX_TEXT||!raw.startsWith("CV_MODEL_REVIEW1\n"))return journal;
        for(String row:raw.substring("CV_MODEL_REVIEW1\n".length()).split("\n")){
            String[] p=row.split("\t",-1);
            if(p.length!=9||!p[2].matches("[01]")||!p[3].matches("[01]"))continue;
            try{
                int status="pass".equals(p[7])?1:"issue".equals(p[7])?2:0;
                Entry e=new Entry(p[0],p[1],"1".equals(p[2]),"1".equals(p[3]),Integer.parseInt(p[4]),Integer.parseInt(p[5]),Integer.parseInt(p[6]),status,p[8]);
                if(!journal.entries.containsKey(e.id))journal.put(e);
            }catch(NumberFormatException ignored){}
        }
        return journal;
    }
    // Status counts only known catalog IDs and current-build detailed
    // observations. Legacy or stale observations remain in the report.
    int[] counts(PartCatalog catalog,String build){
        int[] counts=new int[4]; // pass, issue, unreviewed, stale/legacy
        for(PartCatalog.Part p:catalog.parts){
            Entry e=get(p.id);
            if(e==null)counts[2]++;
            else if(!e.current(build)||!e.detailed)counts[3]++;
            else counts[e.status-1]++;
        }
        return counts;
    }
    String report(PartCatalog catalog,String build){
        int[] c=counts(catalog,build);
        StringBuilder b=new StringBuilder("CV_MODEL_REVIEW_REPORT1\nbuild="+clean(build,256)+"\n");
        b.append("total=").append(catalog.parts.size()).append(" pass=").append(c[0]).append(" issue=").append(c[1])
            .append(" unreviewed=").append(c[2]).append(" stale_or_legacy=").append(c[3]).append('\n');
        b.append("Manual observations only; no automatic visual or device acceptance. One latest observation per ID.\n");
        b.append("id\tbuild\tdetailed\ttexture\torientation_0_based\thealth_pct\tstate_pct\tstatus\tnote\n");
        for(PartCatalog.Part p:catalog.parts){
            Entry e=get(p.id);
            if(e==null)b.append(p.id).append("\t-\t-\t-\t-\t-\t-\tunreviewed\t\n");
            else b.append(e.line()).append('\n');
        }
        return b.toString();
    }
}
