package com.dpsmpx.craftyvehicles.nativepreview;

import java.io.*;
import java.util.*;
import java.util.zip.CRC32;
import java.util.zip.CheckedOutputStream;
import java.util.zip.CheckedInputStream;

// Versioned private collection. The payload is the original native JSON,
// not a new blueprint/map schema. A damaged collection is never reset.
final class NamedLibrary {
    static final int MAX_ENTRIES=64,MAX_PAYLOAD=256*1024,MAX_BYTES=8*1024*1024;
    private static final int MAGIC=0x43564c31;
    static final class Entry {
        final int id; final String name; final boolean favorite; final long modified;
        private final byte[] payload;
        private final String searchName;
        Entry(int id,String name,boolean favorite,long modified,byte[] bytes){this(id,name,favorite,modified,bytes,true);}
        private Entry(int id,String name,boolean favorite,long modified,byte[] bytes,boolean copy){
            this.id=id;this.name=name;this.favorite=favorite;this.modified=modified;
            this.payload=copy?bytes.clone():bytes;
            this.searchName=name.toLowerCase(Locale.ROOT);
        }
        // Only share an already-owned immutable payload. External inputs
        // and bytes() retain defensive copying.
        private Entry metadata(String name,boolean favorite,long modified){return new Entry(id,name,favorite,modified,payload,false);}
        byte[] bytes(){return payload.clone();}
        int size(){return payload.length;}
        // Trusted JDK readers can access the owned array without exposing it.
        String jsonText()throws java.nio.charset.CharacterCodingException{
            return java.nio.charset.StandardCharsets.UTF_8.newDecoder()
                .decode(java.nio.ByteBuffer.wrap(payload)).toString();
        }
        String blueprintDigest(){return NamedLibrary.trialDigest(payload);}
        // External providers are not trusted to leave a write buffer intact.
        // Copy bounded blocks rather than the whole immutable entry.
        void writePayload(OutputStream target)throws IOException{
            if(target==null)throw new IOException("Missing design output");
            byte[] scratch=new byte[Math.min(4096,payload.length)];
            for(int offset=0;offset<payload.length;){
                int n=Math.min(scratch.length,payload.length-offset);
                System.arraycopy(payload,offset,scratch,0,n);
                target.write(scratch,0,n);offset+=n;
            }
        }
    }
    private final boolean maps;
    private final int migrated,nextId;
    private final List<Entry> entries;
    private final long payloadTotal;
    NamedLibrary(boolean maps){this(maps,0,1,Collections.emptyList());}
    private NamedLibrary(boolean maps,int migrated,int nextId,List<Entry> rows){
        this.maps=maps;this.migrated=migrated;this.nextId=nextId;
        this.entries=Collections.unmodifiableList(new ArrayList<>(rows));
        long total=0;for(Entry e:this.entries)total+=e.size();
        this.payloadTotal=total;
    }
    static String cleanName(String name){
        if(name==null)return null;
        String n=name.trim();
        if(n.isEmpty()||n.length()>48)return null;
        for(int i=0;i<n.length();i++){
            char ch=n.charAt(i);
            if(Character.isISOControl(ch)||Character.getType(ch)==Character.FORMAT)return null;
            if(Character.isHighSurrogate(ch)){
                if(i+1==n.length()||!Character.isLowSurrogate(n.charAt(++i)))return null;
            }else if(Character.isLowSurrogate(ch))return null;
        }
        return n;
    }
    List<Entry> entries(){return entries;}
    boolean matchesKind(boolean expectedMaps){return maps==expectedMaps;}
    // Equality of every field written by the canonical CVL1 encoder, without
    // allocating an encoded envelope or using a collision-prone digest.
    boolean sameSnapshot(NamedLibrary other){
        if(this==other)return true;
        if(other==null||maps!=other.maps||migrated!=other.migrated||nextId!=other.nextId
            ||entries.size()!=other.entries.size()||payloadTotal!=other.payloadTotal)return false;
        for(int i=0;i<entries.size();i++)if(!sameEntry(entries.get(i),other.entries.get(i)))return false;
        return true;
    }
    static boolean sameEntry(Entry first,Entry second){
        return first!=null&&second!=null&&(first==second||
            (first.id==second.id&&first.favorite==second.favorite&&first.modified==second.modified
            &&first.name.equals(second.name)&&Arrays.equals(first.payload,second.payload)));
    }
    Entry find(int id){for(Entry e:entries)if(e.id==id)return e;return null;}
    boolean migrated(int slot){checkSlot(slot);return (migrated&(1<<slot))!=0;}
    private void checkSlot(int slot){if(slot<0||slot>3)throw new IllegalArgumentException("Invalid legacy slot");}
    private static String requireName(String n){String clean=cleanName(n);if(clean==null)throw new IllegalArgumentException("Invalid name");return clean;}
    private static void requirePayload(byte[] bytes){if(bytes==null||bytes.length==0||bytes.length>MAX_PAYLOAD)throw new IllegalArgumentException("Invalid payload size");}
    private NamedLibrary checked(int mask,int next,List<Entry> rows){
        validateLimits(next,rows);
        return new NamedLibrary(maps,mask,next,rows);
    }
    private static void validateLimits(int next,List<Entry> rows){
        if(rows.size()>MAX_ENTRIES||next<=0||next>100000001)throw new IllegalArgumentException("Library limit");
        if(encodedSizeUpperBound(rows)>MAX_BYTES)throw new IllegalArgumentException("Library storage limit");
    }
    // Modified UTF-8 needs at most three bytes per UTF-16 code unit.
    // Keep the existing conservative storage limit for admission.
    private static long encodedSizeUpperBound(List<Entry> rows){
        long size=17+4;
        for(Entry e:rows)size+=4+2+3L*e.name.length()+1+8+4+e.size();
        return size;
    }
    NamedLibrary add(String name,byte[] bytes,long now){return addOwned(name,bytes,now,true);}
    private NamedLibrary addOwned(String name,byte[] bytes,long now,boolean copy){
        requirePayload(bytes);name=requireName(name);
        if(nextId>100000000||now<0)throw new IllegalArgumentException("Library limit");
        List<Entry> rows=new ArrayList<>(entries);
        rows.add(new Entry(nextId,name,false,now,bytes,copy));
        return checked(migrated,nextId+1,rows);
    }
    NamedLibrary migrate(int slot,String name,byte[] bytes,long now){
        checkSlot(slot);if(migrated(slot))return this;
        NamedLibrary added=add(name,bytes,now);
        return added.checked(migrated|(1<<slot),added.nextId,added.entries);
    }
    NamedLibrary replace(int id,byte[] bytes,long now){
        requirePayload(bytes);Entry e=require(id);return update(new Entry(id,e.name,e.favorite,now,bytes));
    }
    NamedLibrary rename(int id,String name,long now){
        Entry e=require(id);return update(e.metadata(requireName(name),e.favorite,now));
    }
    NamedLibrary favorite(int id,long now){
        Entry e=require(id);return update(e.metadata(e.name,!e.favorite,now));
    }
    NamedLibrary duplicate(int id,String name,long now){return addOwned(name,require(id).payload,now,false);}
    // Variants are separate immutable entries, not mutable links to a parent.
    // Suggest a unique bounded name; preserve surrogate pairs at the cutoff.
    String variantName(int id){
        String original=require(id).name;
        for(int i=2;i<=MAX_ENTRIES+2;i++){
            String suffix=" ("+i+")";
            int end=Math.min(original.length(),48-suffix.length());
            if(end>0&&Character.isHighSurrogate(original.charAt(end-1)))--end;
            String candidate=original.substring(0,end).trim()+suffix;
            boolean found=false;
            for(Entry entry:entries)if(entry.name.equalsIgnoreCase(candidate)){found=true;break;}
            if(!found)return candidate;
        }
        throw new IllegalArgumentException("Library limit");
    }
    NamedLibrary remove(int id){
        require(id);List<Entry> rows=new ArrayList<>(entries);rows.removeIf(e->e.id==id);return checked(migrated,nextId,rows);
    }
    private Entry require(int id){Entry e=find(id);if(e==null)throw new IllegalArgumentException("Missing entry");return e;}
    private NamedLibrary update(Entry replacement){
        if(replacement.modified<0)throw new IllegalArgumentException("Invalid timestamp");
        List<Entry> rows=new ArrayList<>(entries);
        for(int i=0;i<rows.size();i++)if(rows.get(i).id==replacement.id){rows.set(i,replacement);return checked(migrated,nextId,rows);}
        throw new IllegalArgumentException("Missing entry");
    }
    // Collection backups merge without trusting foreign IDs or legacy migration markers.
    // Identical name+payload pairs retain the existing entry and its metadata.
    NamedLibrary mergeBackup(NamedLibrary backup){
        if(backup==null||maps!=backup.maps)throw new IllegalArgumentException("Library kind");
        List<Entry> rows=new ArrayList<>(entries);
        int next=nextId;
        for(Entry incoming:backup.entries){
            boolean duplicate=false;
            for(Entry existing:rows){
                if(existing.name.equals(incoming.name)&&Arrays.equals(existing.payload,incoming.payload)){
                    duplicate=true;break;
                }
            }
            if(duplicate)continue;
            if(rows.size()>=MAX_ENTRIES||next>100000000)throw new IllegalArgumentException("Library limit");
            // The incoming collection already owns immutable payloads.
            rows.add(new Entry(next++,incoming.name,incoming.favorite,incoming.modified,incoming.payload,false));
        }
        return checked(migrated,next,rows);
    }
    // Recovery has its own single-entry store, never a named design or legacy slot.
    static NamedLibrary recovery(byte[] payload,long now){
        return recovery(false,payload,now);
    }
    static NamedLibrary recovery(boolean maps,byte[] payload,long now){
        return new NamedLibrary(maps).add("Recovery draft",payload,now);
    }
    static boolean mayCheckpoint(byte[] initial,byte[] snapshot,NamedLibrary recovery,byte[] owned){
        return mayCheckpoint(false,initial,snapshot,recovery,owned,null);
    }
    // Cheap rejection before opening a recovery file or starting a worker.
    static boolean checkpointCandidate(byte[] initial,byte[] snapshot,byte[] discarded){
        return snapshot!=null&&snapshot.length>0&&snapshot.length<=MAX_PAYLOAD
            &&!Arrays.equals(initial,snapshot)&&!Arrays.equals(discarded,snapshot);
    }
    static boolean mayCheckpoint(boolean maps,byte[] initial,byte[] snapshot,NamedLibrary recovery,byte[] owned,byte[] discarded){
        if(!checkpointCandidate(initial,snapshot,discarded))return false;
        if(recovery==null||recovery.maps!=maps||recovery.entries.size()>1)return false;
        if(recovery.entries.isEmpty())return true;
        byte[] previous=recovery.entries.get(0).payload;
        return owned!=null&&Arrays.equals(previous,owned)&&!Arrays.equals(previous,snapshot);
    }
    // A recovery dialog refers to exactly one checkpoint of the selected kind.
    // Compare metadata as well as payload: a newly written identical draft is
    // not the checkpoint that the user originally confirmed.
    boolean matchesRecoveryEntry(boolean expectedMaps,Entry expected){
        return maps==expectedMaps&&entries.size()==1&&sameEntry(entries.get(0),expected);
    }
    static boolean sameSavedPayload(Entry entry,byte[] expected){
        return entry!=null&&expected!=null&&Arrays.equals(entry.payload,expected);
    }
    static boolean sameEntryPayload(Entry entry,Entry expected){
        return entry!=null&&expected!=null&&Arrays.equals(entry.payload,expected.payload);
    }
    NamedLibrary removeUnchanged(Entry expected){
        if(expected==null||!sameEntry(find(expected.id),expected))throw new IllegalArgumentException("Changed entry");
        return remove(expected.id);
    }
    // A named save is distinct from a recovery checkpoint. Canonical live
    // payload is captured after loading, since older JSON may normalize.
    static String draftState(byte[] live,byte[] baseline,boolean linked){
        if(live==null)return "Draft status unavailable";
        if(!linked)return "Not linked to a save";
        if(baseline==null)return "Checking draft";
        return Arrays.equals(live,baseline)?"Saved":"Unsaved changes";
    }
    static boolean recoveryMatches(byte[] live,byte[] durable){
        return live!=null&&durable!=null&&Arrays.equals(live,durable);
    }
    static boolean replacementNeedsWarning(byte[] live,byte[] baseline,byte[] initial,boolean linked){
        byte[] reference=linked?baseline:initial;
        return live==null||reference==null||!Arrays.equals(live,reference);
    }
    static boolean replacesVehicle(String command){
        return "clear".equals(command)||"preset".equals(command)||"blueprint_import".equals(command);
    }
    static boolean replacesMap(String command){
        switch(command){
            case "map_demo":case "map_new":case "map_tank_template":case "map_import":case "map_contract":
            case "map_race_trial":case "map_career_challenge":case "map_pulse":
            case "map_stress":case "map_moving":case "map_proving":case "map_delivery":case "map_crane":
                return true;
            default:return false;
        }
    }
    // Separate trial store reuses the bounded, checksum-protected collection.
    // SHA-256 is over the actual canonical blueprint bytes, not its name/ID.
    static String trialDigest(byte[] bytes){
        requirePayload(bytes);
        try{
            byte[] digest=java.security.MessageDigest.getInstance("SHA-256").digest(bytes);
            StringBuilder hex=new StringBuilder(64);
            for(byte v:digest){int i=v&255;hex.append("0123456789abcdef".charAt(i>>>4)).append("0123456789abcdef".charAt(i&15));}
            return hex.toString();
        }catch(java.security.NoSuchAlgorithmException ex){throw new IllegalStateException(ex);}
    }
    static final class Trial {
        static final String[] FIELDS={"Simulation time (s)","Physics ticks","Peak longitudinal speed (km/h)","Peak normalized heat","Remaining integrity (%)"};
        static final String[] MOTION={"Horizontal path (m)","Mean acceleration-phase speed change (m/s2)","Brake entry speed (km/h)","Brake exit speed (km/h)","One-second brake path (m)","Peak turn tilt (deg)"};
        final String digest,report;final double[] metrics;
        final boolean cab,standard;
        final String surface;
        private Trial(String digest,String report,double[] metrics,boolean cab,boolean standard,String surface){this.digest=digest;this.report=report;this.metrics=metrics;this.cab=cab;this.standard=standard;this.surface=surface;}
        boolean comparable(Trial other){
            return standard==other.standard&&(!standard||surface.equals(other.surface)||digest.equals(other.digest));
        }
        static Trial parse(byte[] bytes){
            if(bytes==null||bytes.length>4096)return null;
            String value=new String(bytes,java.nio.charset.StandardCharsets.UTF_8);
            String[] rows=value.split("\\n",-1);
            boolean tagged=rows.length==19;
            boolean extended=rows.length==18||tagged;
            boolean standard=rows.length==12||extended;
            if((rows.length!=10&&!standard)||!rows[0].equals("DRAFT HISTORY1")||!rows[1].matches("[0-9a-f]{64}")||!rows[2].equals("DRAFT TRIAL1"))return null;
            double[] metrics=new double[extended?FIELDS.length+2+MOTION.length:standard?FIELDS.length+2:FIELDS.length];
            try{
                for(int i=0;i<FIELDS.length;i++){
                    String prefix=FIELDS[i]+": ";
                    if(!rows[i+3].startsWith(prefix))return null;
                    String raw=rows[i+3].substring(prefix.length());
                    if(!raw.matches(i==1?"[0-9]+":"[0-9]+\\.[0-9]{2}"))return null;
                    metrics[i]=Double.parseDouble(raw);
                    if(!Double.isFinite(metrics[i])||metrics[i]<0)return null;
                }
                if(metrics[1]<=0||metrics[4]>100)return null;
                if(standard){
                    if(metrics[1]!=720||metrics[0]!=6.0)return null;
                    String[] energy={"Requested electrical energy (game units): ","Delivered electrical energy (game units): "};
                    for(int i=0;i<2;i++){
                        if(!rows[9+i].startsWith(energy[i]))return null;
                        String raw=rows[9+i].substring(energy[i].length());
                        if(!raw.matches("[0-9]+\\.[0-9]{2}"))return null;
                        metrics[5+i]=Double.parseDouble(raw);if(!Double.isFinite(metrics[5+i])||metrics[5+i]<0)return null;
                    }
                    if(metrics[6]>metrics[5])return null;
                    if(extended){
                        for(int i=0;i<MOTION.length;i++){
                            String prefix=MOTION[i]+": ";
                            if(!rows[11+i].startsWith(prefix))return null;
                            String raw=rows[11+i].substring(prefix.length());
                            if(!raw.matches(i==1?"-?[0-9]+\\.[0-9]{2}":"[0-9]+\\.[0-9]{2}"))return null;
                            double v=Double.parseDouble(raw);
                            if(!Double.isFinite(v)||(i!=1&&v<0))return null;
                            metrics[7+i]=v;
                        }
                        if(metrics[11]>metrics[7]||metrics[12]>180)return null;
                    }
                }
            }catch(NumberFormatException ex){return null;}
            boolean cab=rows[8].equals("Cab operational: yes");
            if(!cab&&!rows[8].equals("Cab operational: no"))return null;
            if(!rows[rows.length-1].equals(standard?"Note: Standard drive v1 complete":"Note: Free-drive test, not a standardized performance benchmark"))return null;
            String surface=standard?"Asphalt":"";
            if(tagged){
                String prefix="Test surface: ";
                if(!rows[17].startsWith(prefix))return null;
                surface=rows[17].substring(prefix.length());
                if(!Arrays.asList("Asphalt","Grass","Gravel","Mud","Ice").contains(surface))return null;
            }
            return new Trial(rows[1],String.join("\n",Arrays.copyOfRange(rows,2,rows.length)),metrics,cab,standard,surface);
        }
        static byte[] encode(byte[] blueprint,String report){
            byte[] out=("DRAFT HISTORY1\n"+trialDigest(blueprint)+"\n"+report).getBytes(java.nio.charset.StandardCharsets.UTF_8);
            if(parse(out)==null)throw new IllegalArgumentException("Invalid trial");
            return out;
        }
        String compare(Trial newer){
            if(!comparable(newer))throw new IllegalArgumentException("Different test profiles");
            StringBuilder out=new StringBuilder("First to second (delta = second minus first)");
            if(standard)out.append("\nTest surface: ").append(surface).append(" -> ").append(newer.surface);
            for(int i=0;i<FIELDS.length;i++)out.append('\n').append(FIELDS[i]).append(": ")
                .append(String.format(Locale.ROOT,"%.2f -> %.2f (%+.2f)",metrics[i],newer.metrics[i],newer.metrics[i]-metrics[i]));
            if(standard){
                String[] labels={"Requested electrical energy (game units)","Delivered electrical energy (game units)"};
                for(int i=0;i<2;i++)out.append('\n').append(labels[i]).append(": ").append(String.format(Locale.ROOT,"%.2f -> %.2f (%+.2f)",metrics[5+i],newer.metrics[5+i],newer.metrics[5+i]-metrics[5+i]));
            }
            if(standard){
                if(metrics.length==13&&newer.metrics.length==13){
                    for(int i=0;i<MOTION.length;i++)out.append('\n').append(MOTION[i]).append(": ")
                        .append(String.format(Locale.ROOT,"%.2f -> %.2f (%+.2f)",metrics[7+i],newer.metrics[7+i],newer.metrics[7+i]-metrics[7+i]));
                }else if(metrics.length!=newer.metrics.length)
                    out.append("\nNote: Motion metrics unavailable in older test record");
            }
            out.append("\nCab operational: ").append(cab?"yes":"no").append(" -> ").append(newer.cab?"yes":"no");
            return out.toString();
        }
    }
    // Dialog-scoped parsed rows retain immutable entry identity without copying its payload.
    static final class TrialRow {
        final Entry entry;
        final Trial trial;
        private TrialRow(Entry entry,Trial trial){this.entry=entry;this.trial=trial;}
    }
    List<TrialRow> trialRows(String digest,TrialRow reference)throws IOException{
        if(maps)throw new IOException("Invalid trial history kind");
        ArrayList<TrialRow> rows=new ArrayList<>();
        for(Entry entry:search("",false)){
            if(reference!=null&&entry.id==reference.entry.id)continue;
            Trial trial=Trial.parse(entry.payload);
            if(trial==null)throw new IOException("Invalid trial history");
            if(digest!=null&&!digest.equals(trial.digest))continue;
            if(reference!=null&&!reference.trial.comparable(trial))continue;
            rows.add(new TrialRow(entry,trial));
        }
        return Collections.unmodifiableList(rows);
    }
    NamedLibrary addTrial(String token,byte[] record,long now){
        if(maps||Trial.parse(record)==null)throw new IllegalArgumentException("Invalid trial");
        for(Entry entry:entries)if(entry.name.equals(token)){
            if(!Arrays.equals(entry.payload,record))throw new IllegalArgumentException("Conflicting trial");
            return this;
        }
        return add(token,record,now);
    }
    enum Sort {NEWEST,OLDEST,NAME,SIZE}
    long payloadBytes(){return payloadTotal;}
    List<Entry> search(String query,boolean favorites){return search(query,favorites,Sort.NEWEST);}
    List<Entry> search(String query,boolean favorites,Sort sort){
        String q=query==null?"":query.trim().toLowerCase(Locale.ROOT);
        List<Entry> rows=new ArrayList<>();
        for(Entry e:entries)if((!favorites||e.favorite)&&e.searchName.contains(q))rows.add(e);
        Comparator<Entry> order;
        switch(sort){
            case OLDEST:order=Comparator.comparingLong(e->e.modified);break;
            case NAME:order=Comparator.comparing((Entry e)->e.searchName);break;
            case SIZE:order=Comparator.comparingInt(Entry::size).reversed();break;
            default:order=Comparator.comparingLong((Entry e)->e.modified).reversed();break;
        }
        rows.sort(order.thenComparingInt(e->e.id));
        return rows;
    }
    // A suggested document name, not a local filesystem path.
    static String exportName(String name,boolean maps){
        String clean=requireName(name).replaceAll("[^\\p{L}\\p{N} _.-]","_").replaceAll("^[. ]+|[. ]+$","");
        if(clean.isEmpty())clean=maps?"map":"vehicle";
        return clean+(maps?".cvmap.json":".cvvehicle.json");
    }
    // DataOutputStream.writeUTF uses modified UTF-8 (including separate
    // surrogate code units). Exact sizing is for allocation only; admission
    // still uses the original conservative upper bound.
    private static int modifiedUtfSize(String value){
        int size=0;
        for(int i=0;i<value.length();i++){
            char ch=value.charAt(i);
            size+=ch>=1&&ch<=127?1:ch<=2047?2:3;
        }
        return size;
    }
    private static final class ExactOutput extends OutputStream {
        final byte[] bytes;
        int offset;
        ExactOutput(int size){bytes=new byte[size];}
        @Override public void write(int value)throws IOException{
            if(offset==bytes.length)throw new IOException("Library encoding overflow");
            bytes[offset++]=(byte)value;
        }
        @Override public void write(byte[] source,int start,int length)throws IOException{
            if(length<0||length>bytes.length-offset)throw new IOException("Library encoding overflow");
            System.arraycopy(source,start,bytes,offset,length);offset+=length;
        }
        byte[] finish()throws IOException{
            if(offset!=bytes.length)throw new IOException("Library encoding length");
            return bytes;
        }
    }
    int encodedLength()throws IOException{
        if(encodedSizeUpperBound(entries)>MAX_BYTES)throw new IOException("Library storage limit");
        int exact=21;
        for(Entry e:entries)exact+=19+modifiedUtfSize(e.name)+e.size();
        return exact;
    }
    byte[] encode()throws IOException{
        ExactOutput bytes=new ExactOutput(encodedLength());
        writeEnvelope(bytes,null);
        return bytes.finish();
    }
    // The caller owns the stream. Copy payload chunks before handing them
    // to an external OutputStream so private immutable arrays never escape.
    void writeEncoded(OutputStream target)throws IOException{
        if(target==null)throw new IOException("Missing library output");
        encodedLength();
        writeEnvelope(target,new byte[4096]);
    }
    private void writeEnvelope(OutputStream target,byte[] scratch)throws IOException{
        CRC32 crc=new CRC32();
        DataOutputStream out=new DataOutputStream(new CheckedOutputStream(target,crc));
        out.writeInt(MAGIC);out.writeBoolean(maps);out.writeInt(migrated);out.writeInt(nextId);out.writeInt(entries.size());
        for(Entry e:entries){
            out.writeInt(e.id);out.writeUTF(e.name);out.writeBoolean(e.favorite);out.writeLong(e.modified);
            out.writeInt(e.size());
            if(scratch==null)out.write(e.payload);
            else for(int offset=0;offset<e.size();){
                int n=Math.min(scratch.length,e.size()-offset);
                System.arraycopy(e.payload,offset,scratch,0,n);
                out.write(scratch,0,n);offset+=n;
            }
        }
        // DataOutputStream is unbuffered; the footer bypasses the checksum.
        DataOutputStream footer=new DataOutputStream(target);
        footer.writeInt((int)crc.getValue());footer.flush();
    }
    static NamedLibrary decode(byte[] bytes,boolean maps)throws IOException{
        if(bytes==null||bytes.length<21||bytes.length>MAX_BYTES)throw new IOException("Invalid library length");
        CRC32 crc=new CRC32();crc.update(bytes,0,bytes.length-4);
        DataInputStream footer=new DataInputStream(new ByteArrayInputStream(bytes,bytes.length-4,4));
        if((int)crc.getValue()!=footer.readInt())throw new IOException("Library checksum");
        return readBody(new DataInputStream(new ByteArrayInputStream(bytes,0,bytes.length-4)),maps);
    }
    private static int checkedByte(InputStream source)throws IOException{
        int value=source.read();
        if(value< -1||value>255)throw new IOException("Invalid read byte");
        return value;
    }
    private static int readSome(InputStream source,byte[] buffer,int length)throws IOException{
        int n=source.read(buffer,0,length);
        if(n< -1||n>length)throw new IOException("Invalid read length");
        if(n==0){
            int value=checkedByte(source);
            if(value==-1)return -1;
            buffer[0]=(byte)value;return 1;
        }
        return n;
    }
    // Exact body boundary, independent of provider available(). The private
    // scratch also prevents an InputStream from retaining owned payload arrays.
    private static final class LimitedBody extends InputStream {
        private final InputStream source;
        private final byte[] scratch=new byte[4096];
        private int remaining;
        LimitedBody(InputStream source,int remaining){this.source=source;this.remaining=remaining;}
        @Override public int available(){return remaining;}
        @Override public int read()throws IOException{
            if(remaining==0)return -1;
            int value=checkedByte(source);
            if(value==-1)throw new EOFException("Truncated library");
            --remaining;return value;
        }
        @Override public int read(byte[] b,int offset,int length)throws IOException{
            if(length==0)return 0;
            if(remaining==0)return -1;
            int n=readSome(source,scratch,Math.min(Math.min(length,remaining),scratch.length));
            if(n==-1)throw new EOFException("Truncated library");
            System.arraycopy(scratch,0,b,offset,n);remaining-=n;return n;
        }
    }
    // Known-length local file path; never allocate a complete CVL1 envelope.
    // Structural bounds apply before allocation, CRC and exact EOF before return.
    static NamedLibrary decodeStream(InputStream source,long length,boolean maps)throws IOException{
        if(source==null||length<21||length>MAX_BYTES)throw new IOException("Invalid library length");
        CRC32 crc=new CRC32();
        LimitedBody body=new LimitedBody(source,(int)length-4);
        NamedLibrary result=readBody(new DataInputStream(new CheckedInputStream(body,crc)),maps);
        int expected=0;
        for(int i=0;i<4;i++){
            int b=checkedByte(source);
            if(b==-1)throw new EOFException("Truncated library checksum");
            expected=(expected<<8)|b;
        }
        if((int)crc.getValue()!=expected)throw new IOException("Library checksum");
        if(checkedByte(source)!=-1)throw new IOException("Trailing library data");
        return result;
    }
    // Unknown-length document provider: bound the entire body before allocating
    // each payload, then verify the footer and exact EOF. No reliance on available().
    static NamedLibrary decodeDocument(InputStream source,boolean maps)throws IOException{
        if(source==null)throw new IOException("Missing library input");
        CRC32 crc=new CRC32();
        LimitedBody body=new LimitedBody(source,MAX_BYTES-4);
        NamedLibrary result=readBody(new DataInputStream(new CheckedInputStream(body,crc)),maps,false);
        int expected=0;
        for(int i=0;i<4;i++){int b=checkedByte(source);if(b==-1)throw new EOFException("Truncated library checksum");expected=(expected<<8)|b;}
        if((int)crc.getValue()!=expected)throw new IOException("Library checksum");
        if(checkedByte(source)!=-1)throw new IOException("Trailing library data");
        return result;
    }
    private static NamedLibrary readBody(DataInputStream in,boolean maps)throws IOException{
        return readBody(in,maps,true);
    }
    private static NamedLibrary readBody(DataInputStream in,boolean maps,boolean exactLength)throws IOException{
        if(in.readInt()!=MAGIC||in.readUnsignedByte()!=(maps?1:0))throw new IOException("Library kind or version");
        int mask=in.readInt(),next=in.readInt(),count=in.readInt();
        if((mask&~15)!=0||next<1||next>100000001||count<0||count>MAX_ENTRIES)throw new IOException("Invalid library header");
        Set<Integer> ids=new HashSet<>();List<Entry> rows=new ArrayList<>();
        for(int i=0;i<count;i++){
            int id=in.readInt();String name=in.readUTF();int flag=in.readUnsignedByte();long modified=in.readLong();int n=in.readInt();
            if(id<1||id>=next||!ids.add(id)||!name.equals(cleanName(name))||flag>1||modified<0||n<1||n>MAX_PAYLOAD||n>in.available())throw new IOException("Invalid library entry");
            byte[] data=new byte[n];in.readFully(data);rows.add(new Entry(id,name,flag==1,modified,data,false));
        }
        if(exactLength&&in.available()!=0)throw new IOException("Trailing library data");
        try{validateLimits(next,rows);return new NamedLibrary(maps,mask,next,rows);}
        catch(IllegalArgumentException ex){throw new IOException("Library limit",ex);}
    }
    // Byte-for-byte verification against the canonical encoder without retaining
    // the encoded envelope or a second decoded collection.
    private static final class EncodingMismatch extends IOException {}
    private static final class CompareOutput extends OutputStream {
        private final InputStream source;
        private final byte[] scratch=new byte[4096];
        CompareOutput(InputStream source){this.source=source;}
        @Override public void write(int value)throws IOException{
            if(checkedByte(source)!=(value&255))throw new EncodingMismatch();
        }
        @Override public void write(byte[] bytes,int offset,int length)throws IOException{
            while(length>0){
                int n=readSome(source,scratch,Math.min(length,scratch.length));
                if(n==-1)throw new EncodingMismatch();
                for(int i=0;i<n;i++)if(scratch[i]!=bytes[offset+i])throw new EncodingMismatch();
                offset+=n;length-=n;
            }
        }
    }
    boolean matchesEncoding(InputStream source)throws IOException{
        if(source==null)throw new IOException("Missing library input");
        encodedLength();
        try{
            writeEnvelope(new CompareOutput(source),null);
            return checkedByte(source)==-1;
        }catch(EncodingMismatch ex){return false;}
    }
    // Compare persisted data without allocating a second library-sized buffer.
    static boolean matchesStream(InputStream in,byte[] expected)throws IOException{
        if(in==null||expected==null||expected.length>MAX_BYTES)throw new IOException("Invalid verification input");
        byte[] block=new byte[4096];
        int offset=0;
        while(offset<expected.length){
            int requested=Math.min(block.length,expected.length-offset);
            int n=in.read(block,0,requested);
            if(n==-1)return false;
            if(n< -1||n>requested)throw new IOException("Invalid read length");
            if(n==0){
                int value=in.read();
                if(value==-1)return false;
                if(value<0||value>255)throw new IOException("Invalid read byte");
                if(value!=(expected[offset]&255))return false;
                ++offset;
            }else{
                for(int i=0;i<n;i++)if(block[i]!=expected[offset+i])return false;
                offset+=n;
            }
        }
        int tail=in.read();
        if(tail< -1||tail>255)throw new IOException("Invalid read byte");
        return tail==-1;
    }
    static byte[] readBounded(InputStream in,int max)throws IOException{
        if(in==null||max<0||max>MAX_BYTES)throw new IOException("Invalid read limit");
        ByteArrayOutputStream out=new ByteArrayOutputStream(Math.min(max,4096));
        byte[] block=new byte[4096];
        while(true){
            // Read no more than one byte past the budget to detect overflow.
            int remaining=max-out.size();
            int requested=Math.min(block.length,remaining+1);
            int n=in.read(block,0,requested);
            if(n==-1)break;
            if(n< -1||n>requested)throw new IOException("Invalid read length");
            if(n==0){
                // Defensive fallback for non-conforming document providers.
                // A zero-length bulk read must not cause an infinite loop.
                int value=in.read();
                if(value==-1)break;
                if(value<0||value>255)throw new IOException("Invalid read byte");
                if(remaining==0)throw new IOException("File too large");
                out.write(value);
            }else{
                if(n>remaining)throw new IOException("File too large");
                out.write(block,0,n);
            }
        }
        return out.toByteArray();
    }
}
