package com.dpsmpx.craftyvehicles.nativepreview;

import java.io.*;
import java.util.Arrays;
import java.util.List;

public final class NamedLibraryTest {
    private static void check(boolean ok,String name){if(!ok)throw new AssertionError(name);}
    private static void rejects(byte[] bytes,boolean maps)throws Exception{
        try{NamedLibrary.decode(bytes,maps);throw new AssertionError("accepted corrupt library");}catch(IOException expected){}
    }
    private static void readRejects(InputStream in,int max)throws Exception{
        try{NamedLibrary.readBounded(in,max);throw new AssertionError("accepted invalid bounded read");}
        catch(IOException expected){}
    }
    // Independent old-format writer for byte-for-byte regression, including
    // Unicode modified UTF, header, payloads and checksum byte order.
    private static byte[] legacyEncoding(NamedLibrary data,boolean maps,int mask,int next)throws Exception{
        ByteArrayOutputStream bytes=new ByteArrayOutputStream();
        DataOutputStream out=new DataOutputStream(bytes);
        out.writeInt(0x43564c31);out.writeBoolean(maps);out.writeInt(mask);out.writeInt(next);out.writeInt(data.entries().size());
        for(NamedLibrary.Entry e:data.entries()){
            out.writeInt(e.id);out.writeUTF(e.name);out.writeBoolean(e.favorite);out.writeLong(e.modified);
            out.writeInt(e.size());out.write(e.bytes());
        }
        out.flush();java.util.zip.CRC32 crc=new java.util.zip.CRC32();crc.update(bytes.toByteArray());
        out.writeInt((int)crc.getValue());out.flush();return bytes.toByteArray();
    }
    private static void entryReadRegression()throws Exception{
        byte[] json="{\"name\":\"Ровер 🚙\"}".getBytes(java.nio.charset.StandardCharsets.UTF_8);
        NamedLibrary.Entry entry=new NamedLibrary(false).add("JSON",json,0).find(1);
        check(entry.jsonText().equals(new String(json,java.nio.charset.StandardCharsets.UTF_8)),"strict entry JSON parity");
        check(entry.blueprintDigest().equals(NamedLibrary.trialDigest(json)),"entry digest parity");
        byte[] copy=entry.bytes();copy[0]=0;
        check(entry.jsonText().startsWith("{")&&entry.blueprintDigest().equals(NamedLibrary.trialDigest(json)),"entry remains immutable");
        NamedLibrary.Entry malformed=new NamedLibrary(false).add("Invalid",new byte[]{(byte)0xc3,0x28},0).find(1);
        try{malformed.jsonText();throw new AssertionError("invalid UTF-8 accepted");}catch(java.nio.charset.CharacterCodingException expected){}
        byte[] large=new byte[NamedLibrary.MAX_PAYLOAD];
        for(int i=0;i<large.length;i++)large[i]=(byte)(i*17);
        NamedLibrary.Entry big=new NamedLibrary(false).add("Large",large,0).find(1);
        ByteArrayOutputStream out=new ByteArrayOutputStream();big.writePayload(out);
        check(Arrays.equals(large,out.toByteArray()),"maximum payload export parity");
        byte[] uneven=Arrays.copyOf(large,4097);
        NamedLibrary.Entry partial=new NamedLibrary(false).add("Partial",uneven,0).find(1);
        ByteArrayOutputStream tail=new ByteArrayOutputStream();partial.writePayload(tail);
        check(Arrays.equals(uneven,tail.toByteArray()),"partial final block");
        final int[] blocks={0};
        big.writePayload(new OutputStream(){
            @Override public void write(int value){throw new AssertionError("unexpected single byte write");}
            @Override public void write(byte[] b,int off,int len){
                check(len<=4096,"bounded export block");blocks[0]++;
                Arrays.fill(b,(byte)0);
            }
        });
        check(blocks[0]==64&&Arrays.equals(big.bytes(),large),"provider cannot mutate entry");
        try{big.writePayload(null);throw new AssertionError("null output accepted");}catch(IOException expected){}
        try{big.writePayload(new OutputStream(){
            @Override public void write(int value)throws IOException{throw new IOException("provider failure");}
        });throw new AssertionError("output failure ignored");}catch(IOException expected){}
        check(big.blueprintDigest().equals(NamedLibrary.trialDigest(large)),"digest unchanged after export failure");
    }
    private static void verificationRegression()throws Exception{
        byte[] expected=new byte[8193];
        for(int i=0;i<expected.length;i++)expected[i]=(byte)i;
        check(NamedLibrary.matchesStream(new ByteArrayInputStream(expected),expected),"stream exact");
        check(NamedLibrary.matchesStream(new ByteArrayInputStream(new byte[0]),new byte[0]),"stream empty");
        check(!NamedLibrary.matchesStream(new ByteArrayInputStream(new byte[]{1}),new byte[0]),"stream unexpected tail");
        check(!NamedLibrary.matchesStream(new ByteArrayInputStream(Arrays.copyOf(expected,8192)),expected),"stream truncated");
        check(!NamedLibrary.matchesStream(new ByteArrayInputStream(Arrays.copyOf(expected,8194)),expected),"stream trailing byte");
        byte[] changed=expected.clone();changed[4096]^=1;
        check(!NamedLibrary.matchesStream(new ByteArrayInputStream(changed),expected),"stream mismatch across blocks");
        check(NamedLibrary.matchesStream(new ByteArrayInputStream(expected){
            @Override public synchronized int read(byte[] b,int off,int len){return super.read(b,off,Math.min(3,len));}
        },expected),"stream short reads");
        check(NamedLibrary.matchesStream(new ByteArrayInputStream(expected){
            @Override public synchronized int read(byte[] b,int off,int len){return 0;}
        },expected),"stream zero bulk fallback");
        try{NamedLibrary.matchesStream(null,expected);throw new AssertionError("null stream");}catch(IOException ok){}
        try{NamedLibrary.matchesStream(new ByteArrayInputStream(expected){
            @Override public synchronized int read(byte[] b,int off,int len){return len+1;}
        },expected);throw new AssertionError("invalid count");}catch(IOException ok){}
        try{NamedLibrary.matchesStream(new InputStream(){
            @Override public int read()throws IOException{throw new IOException("read failure");}
        },expected);throw new AssertionError("provider failure");}catch(IOException ok){}
    }
    private static void streamRejects(InputStream in,long length,boolean maps)throws Exception{
        try{NamedLibrary.decodeStream(in,length,maps);throw new AssertionError("accepted corrupt stream");}
        catch(IOException expected){}
    }
    private static void streamCodecRegression()throws Exception{
        NamedLibrary empty=new NamedLibrary(false);
        NamedLibrary sample=new NamedLibrary(true).migrate(2,"Карта 🚙",new byte[8193],1).favorite(1,2);
        byte[] expected=legacyEncoding(sample,true,4,2);
        ByteArrayOutputStream out=new ByteArrayOutputStream();
        sample.writeEncoded(out);
        check(sample.encodedLength()==expected.length&&Arrays.equals(out.toByteArray(),expected),"stream encoding canonical bytes");
        check(sample.sameSnapshot(NamedLibrary.decodeStream(new ByteArrayInputStream(expected),expected.length,true)),"stream snapshot parity");
        check(empty.sameSnapshot(NamedLibrary.decodeStream(new ByteArrayInputStream(empty.encode()),empty.encodedLength(),false)),"stream empty");
        check(sample.matchesEncoding(new ByteArrayInputStream(expected)),"stream canonical verification");
        check(sample.sameSnapshot(NamedLibrary.decodeStream(new ByteArrayInputStream(expected){
            @Override public int available(){return 0;}
            @Override public synchronized int read(byte[] b,int off,int len){return super.read(b,off,Math.min(3,len));}
        },expected.length,true)),"stream short reads and unavailable provider");
        check(sample.sameSnapshot(NamedLibrary.decodeStream(new ByteArrayInputStream(expected){
            @Override public synchronized int read(byte[] b,int off,int len){return 0;}
        },expected.length,true)),"stream zero bulk fallback");
        check(sample.matchesEncoding(new ByteArrayInputStream(expected){
            @Override public synchronized int read(byte[] b,int off,int len){return 0;}
        }),"verification zero bulk fallback");
        byte[] corrupted=expected.clone();corrupted[corrupted.length-5]^=1;
        check(!sample.matchesEncoding(new ByteArrayInputStream(corrupted)),"stream verification payload mismatch");
        streamRejects(new ByteArrayInputStream(corrupted),corrupted.length,true);
        byte[] crc=expected.clone();crc[crc.length-1]^=1;
        streamRejects(new ByteArrayInputStream(crc),crc.length,true);
        check(!sample.matchesEncoding(new ByteArrayInputStream(crc)),"stream verification checksum mismatch");
        byte[] shortBytes=Arrays.copyOf(expected,expected.length-1),longBytes=Arrays.copyOf(expected,expected.length+1);
        streamRejects(new ByteArrayInputStream(shortBytes),expected.length,true);
        streamRejects(new ByteArrayInputStream(longBytes),expected.length,true);
        check(!sample.matchesEncoding(new ByteArrayInputStream(shortBytes))&&!sample.matchesEncoding(new ByteArrayInputStream(longBytes)),"verify exact EOF");
        streamRejects(new ByteArrayInputStream(expected),expected.length,false);
        streamRejects(new ByteArrayInputStream(expected),20,true);
        streamRejects(new ByteArrayInputStream(expected),(long)NamedLibrary.MAX_BYTES+1,true);
        streamRejects(new ByteArrayInputStream(expected){
            @Override public synchronized int read(byte[] b,int off,int len){return len+1;}
        },expected.length,true);
        // Caller streams may retain or mutate the supplied scratch; the source
        // collection must keep its own payload immutable.
        sample.writeEncoded(new OutputStream(){
            @Override public void write(int value){}
            @Override public void write(byte[] b,int off,int len){Arrays.fill(b,off,off+len,(byte)7);}
        });
        check(Arrays.equals(sample.encode(),expected),"stream output cannot mutate owned payload");
        try{sample.writeEncoded(new OutputStream(){
            @Override public void write(int value)throws IOException{throw new IOException("disk failure");}
        });throw new AssertionError("write failure ignored");}catch(IOException ok){}
        try{sample.matchesEncoding(new InputStream(){
            @Override public int read()throws IOException{throw new IOException("read failure");}
        });throw new AssertionError("verify read failure ignored");}catch(IOException ok){}
    }
    private static void storageRegression()throws Exception{
        verificationRegression();
        streamCodecRegression();
        entryReadRegression();
        NamedLibrary documentFixture=new NamedLibrary(false).add("Документ",new byte[]{1,2,3},10);
        byte[] documentBytes=documentFixture.encode();
        check(documentFixture.sameSnapshot(NamedLibrary.decodeDocument(new ByteArrayInputStream(documentBytes),false)),"document stream parity");
        check(new NamedLibrary(false).sameSnapshot(NamedLibrary.decodeDocument(new ByteArrayInputStream(new NamedLibrary(false).encode()),false)),"empty document");
        check(documentFixture.sameSnapshot(NamedLibrary.decodeDocument(new ByteArrayInputStream(documentBytes){
            @Override public int available(){return 0;}
            @Override public synchronized int read(byte[] b,int off,int len){return super.read(b,off,Math.min(1,len));}
        },false)),"unknown length short reads");
        for(int n=0;n<documentBytes.length;n++){
            try{NamedLibrary.decodeDocument(new ByteArrayInputStream(Arrays.copyOf(documentBytes,n)),false);throw new AssertionError("truncated document");}catch(IOException expected){}
        }
        byte[] documentCorrupt=documentBytes.clone();documentCorrupt[documentCorrupt.length-1]^=1;
        try{NamedLibrary.decodeDocument(new ByteArrayInputStream(documentCorrupt),false);throw new AssertionError("bad document CRC");}catch(IOException expected){}
        try{NamedLibrary.decodeDocument(new ByteArrayInputStream(Arrays.copyOf(documentBytes,documentBytes.length+1)),false);throw new AssertionError("trailing document");}catch(IOException expected){}
        try{NamedLibrary.decodeDocument(new ByteArrayInputStream(documentBytes),true);throw new AssertionError("wrong document kind");}catch(IOException expected){}
        try{NamedLibrary.decodeDocument(null,false);throw new AssertionError("null document");}catch(IOException expected){}
        ByteArrayOutputStream documentOut=new ByteArrayOutputStream();documentFixture.writeEncoded(documentOut);
        check(Arrays.equals(documentBytes,documentOut.toByteArray()),"document export parity");
        NamedLibrary empty=new NamedLibrary(false);
        check(Arrays.equals(empty.encode(),legacyEncoding(empty,false,0,1)),"empty format unchanged");
        NamedLibrary maps=new NamedLibrary(true).migrate(2,"Карта 🚙",new byte[]{1,2,3},4).favorite(1,5);
        check(Arrays.equals(maps.encode(),legacyEncoding(maps,true,4,2)),"unicode map format unchanged");
        NamedLibrary utf=empty.add("A~\u00a0\u07ff\u0800🚙",new byte[]{9},0);
        check(Arrays.equals(utf.encode(),legacyEncoding(utf,false,0,2)),"modified UTF width boundaries");
        byte[] encodedUtf=utf.encode();encodedUtf[0]^=1;
        check(Arrays.equals(utf.encode(),legacyEncoding(utf,false,0,2)),"returned encoding independent");
        byte[] input={4,5,6};
        NamedLibrary original=empty.add("Source",input,1);
        input[0]=99;
        NamedLibrary duplicate=original.duplicate(1,"Copy",2);
        NamedLibrary merged=empty.mergeBackup(duplicate);
        byte[] external=merged.find(2).bytes();external[0]=88;
        check(original.find(1).bytes()[0]==4&&duplicate.find(2).bytes()[0]==4&&merged.find(2).bytes()[0]==4,"immutable ownership across copy and merge");
        check(original.payloadBytes()==3&&duplicate.payloadBytes()==6&&merged.payloadBytes()==6&&merged.remove(1).payloadBytes()==3,"logical byte totals despite shared arrays");
        NamedLibrary decoded=NamedLibrary.decode(duplicate.encode(),false);
        byte[] serialized=duplicate.encode();
        NamedLibrary isolated=NamedLibrary.decode(serialized,false);
        Arrays.fill(serialized,(byte)0);
        check(Arrays.equals(decoded.encode(),isolated.encode()),"decode does not retain external envelope");

        check(maps.matchesKind(true)&&!maps.matchesKind(false)&&empty.matchesKind(false),"store kind identity");
        NamedLibrary large=empty;
        byte[] payload=new byte[NamedLibrary.MAX_PAYLOAD];
        for(int i=0;i<31;i++){payload[0]=(byte)i;large=large.add("Vehicle "+i,payload,i);}
        byte[] encoded=large.encode();
        check(Arrays.equals(encoded,legacyEncoding(large,false,0,32)),"large library byte exact encoding");
        check(Arrays.equals(encoded,NamedLibrary.decode(encoded,false).encode()),"large round trip");
        check(large.sameSnapshot(NamedLibrary.decodeStream(new ByteArrayInputStream(encoded),encoded.length,false)),"large streaming round trip");
        check(large.matchesEncoding(new ByteArrayInputStream(encoded)),"large streaming verification");
        check(Arrays.equals(encoded,NamedLibrary.readBounded(new ByteArrayInputStream(encoded),NamedLibrary.MAX_BYTES)),"large bounded read");
        check(NamedLibrary.readBounded(new ByteArrayInputStream(new byte[0]),0).length==0,"zero budget empty");
        check(Arrays.equals(NamedLibrary.readBounded(new ByteArrayInputStream(new byte[]{1,2,3}),3),new byte[]{1,2,3}),"exact budget");
        readRejects(new ByteArrayInputStream(new byte[]{1}),0);
        readRejects(new ByteArrayInputStream(new byte[0]),-1);
        readRejects(new ByteArrayInputStream(new byte[0]),Integer.MAX_VALUE);
        readRejects(null,1);
        InputStream zeroBulk=new ByteArrayInputStream(new byte[]{7,8,9}){
            @Override public synchronized int read(byte[] b,int off,int len){return 0;}
        };
        check(Arrays.equals(NamedLibrary.readBounded(zeroBulk,3),new byte[]{7,8,9}),"zero bulk read progresses");
        readRejects(new ByteArrayInputStream(new byte[]{7,8}){
            @Override public synchronized int read(byte[] b,int off,int len){return 0;}
        },1);
        final int[] requested={0};
        readRejects(new InputStream(){
            @Override public int read(){return 42;}
            @Override public int read(byte[] b,int off,int len){requested[0]=len;Arrays.fill(b,off,off+len,(byte)42);return len;}
        },5);
        check(requested[0]==6,"overflow consumes only one extra byte");
        readRejects(new InputStream(){
            @Override public int read(){return -1;}
            @Override public int read(byte[] b,int off,int len){return len+1;}
        },5);
        readRejects(new InputStream(){
            @Override public int read(){return -1;}
            @Override public int read(byte[] b,int off,int len)throws IOException{throw new IOException("provider failure");}
        },5);
    }
    public static void main(String[] args)throws Exception{
        storageRegression();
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
        NamedLibrary trialRowsFixture=history.addTrial("run-2",record2,20)
            .addTrial("run-3",NamedLibrary.Trial.encode(payload,standard),30)
            .addTrial("run-4",NamedLibrary.Trial.encode(other,tagged),30);
        List<NamedLibrary.TrialRow> allTrialRows=trialRowsFixture.trialRows(null,null);
        check(allTrialRows.size()==4&&allTrialRows.get(0).entry.id==3&&allTrialRows.get(1).entry.id==4&&allTrialRows.get(3).entry.id==1,"trial rows newest order and id tie break");
        check(trialRowsFixture.trialRows(firstTrial.digest,null).size()==2,"trial rows digest filter");
        check(trialRowsFixture.trialRows("unknown",null).isEmpty(),"unknown digest");
        NamedLibrary.TrialRow trialReference=allTrialRows.get(3);
        List<NamedLibrary.TrialRow> comparableRows=trialRowsFixture.trialRows(null,trialReference);
        check(comparableRows.size()==1&&comparableRows.get(0).entry.id==2,"exclude self and incompatible profile");
        check(trialReference.trial.compare(comparableRows.get(0).trial).contains("(+4.00)"),"parsed row comparison parity");
        check(trialRowsFixture.trialRows(null,allTrialRows.get(0)).isEmpty(),"incompatible standard surface and vehicle");
        check(trialRowsFixture.trialRows(firstTrial.digest,trialReference).isEmpty(),"combined digest and compatibility filter");
        try{allTrialRows.clear();throw new AssertionError("mutable trial rows");}catch(UnsupportedOperationException expected){}
        check(new NamedLibrary(false).trialRows(null,null).isEmpty(),"empty trial history");
        try{new NamedLibrary(true).trialRows(null,null);throw new AssertionError("map history accepted");}catch(IOException expected){}
        try{trialRowsFixture.add("malformed",new byte[]{1,2},40).trialRows("unknown",null);throw new AssertionError("malformed hidden by filter");}catch(IOException expected){}
        check(Arrays.equals(trialRowsFixture.find(1).bytes(),record),"trial projection retains original bytes");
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
        check(local.sameSnapshot(local)&&!local.sameSnapshot(null),"snapshot identity and null");
        check(local.sameSnapshot(NamedLibrary.decode(local.encode(),false)),"canonical snapshot roundtrip");
        check(!local.sameSnapshot(merged)&&!local.sameSnapshot(new NamedLibrary(true)),"snapshot count and kind");
        check(!local.sameSnapshot(local.rename(1,"Renamed",10)),"snapshot name");
        check(!local.sameSnapshot(local.rename(1,"Same",99)),"snapshot timestamp");
        check(!local.sameSnapshot(local.favorite(1,10)),"snapshot favorite");
        check(!local.sameSnapshot(local.replace(1,new byte[]{9,9,9},10)),"snapshot payload same length");
        NamedLibrary plain=new NamedLibrary(false);
        check(!plain.sameSnapshot(plain.add("Temporary",payload,0).remove(1)),"snapshot next id");
        check(!plain.add("Same",payload,10).sameSnapshot(plain.migrate(0,"Same",payload,10)),"snapshot migration mask");
        check(!plain.add("A",payload,10).add("B",other,11).sameSnapshot(plain.add("B",other,11).add("A",payload,10)),"snapshot order and ids");
        NamedLibrary.Entry selected=local.find(1);
        check(NamedLibrary.sameEntry(selected,NamedLibrary.decode(local.encode(),false).find(1)),"entry identity after reload");
        check(NamedLibrary.sameEntryPayload(selected,local.favorite(1,10).find(1))&&!NamedLibrary.sameEntry(selected,local.favorite(1,10).find(1)),"payload equality distinct from metadata");
        check(!NamedLibrary.sameEntry(null,selected)&&!NamedLibrary.sameEntryPayload(selected,null),"missing entry comparison");
        check(local.removeUnchanged(selected).find(1)==null&&local.find(1)!=null,"guarded delete immutable source");
        try{local.replace(1,other,10).removeUnchanged(selected);throw new AssertionError("changed payload deleted");}catch(IllegalArgumentException expected){}
        try{local.rename(1,"Renamed",10).removeUnchanged(selected);throw new AssertionError("changed metadata deleted");}catch(IllegalArgumentException expected){}
        try{local.remove(1).removeUnchanged(selected);throw new AssertionError("missing entry deleted");}catch(IllegalArgumentException expected){}
        try{local.removeUnchanged(null);throw new AssertionError("null entry deleted");}catch(IllegalArgumentException expected){}
        check(merged.sameSnapshot(merged.mergeBackup(backup)),"snapshot idempotent merge parity");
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
        check(!NamedLibrary.checkpointCandidate(null,null,null),"null checkpoint preflight");
        check(!NamedLibrary.checkpointCandidate(null,new byte[0],null),"empty checkpoint preflight");
        check(!NamedLibrary.checkpointCandidate(null,new byte[NamedLibrary.MAX_PAYLOAD+1],null),"oversize checkpoint preflight");
        check(NamedLibrary.checkpointCandidate(null,new byte[NamedLibrary.MAX_PAYLOAD],null),"maximum checkpoint allowed");
        check(!NamedLibrary.checkpointCandidate(payload,payload.clone(),null),"initial bytes preflight");
        check(!NamedLibrary.checkpointCandidate(null,payload,payload.clone()),"discarded bytes preflight");
        check(NamedLibrary.checkpointCandidate(payload,other,null),"changed checkpoint preflight");
        check(NamedLibrary.checkpointCandidate(payload,other,payload),"changed after discard preflight");
        check(!NamedLibrary.mayCheckpoint(false,null,other,null,null,null),"missing recovery store rejected");
        check(NamedLibrary.mayCheckpoint(false,null,payload,empty,payload,null),"missing durable checkpoint can be recreated");
        NamedLibrary.Entry linkedEntry=recovery.find(1);
        check(NamedLibrary.sameEntryPayload(linkedEntry,recovery.rename(1,"Renamed",2).find(1)),"linked payload unchanged after rename");
        check(!NamedLibrary.sameEntryPayload(linkedEntry,recovery.replace(1,other,2).find(1)),"linked changed payload refused");
        check(!NamedLibrary.sameEntryPayload(linkedEntry,recovery.remove(1).find(1)),"linked missing entry refused");
        check(NamedLibrary.mayCheckpoint(payload,other,empty,null),"changed draft checkpoint");
        check(!NamedLibrary.mayCheckpoint(other,payload,recovery,null),"prior process recovery protected");
        check(NamedLibrary.mayCheckpoint(null,other,recovery,payload),"owned recovery may advance");
        check(!NamedLibrary.mayCheckpoint(null,payload,recovery,payload),"unchanged recovery not rewritten");
        check(!NamedLibrary.mayCheckpoint(null,null,recovery,payload),"invalid snapshot refused");
        check(!NamedLibrary.mayCheckpoint(null,other,new NamedLibrary(true),null),"map store not a recovery");
        check(NamedLibrary.sameSavedPayload(recovery.find(1),payload)&&!NamedLibrary.sameSavedPayload(recovery.find(1),other)&&!NamedLibrary.sameSavedPayload(null,payload),"quick save guards exact saved payload");
        check(Arrays.equals(NamedLibrary.decode(recovery.encode(),false).find(1).bytes(),payload),"recovery envelope roundtrip");
        NamedLibrary mapRecovery=NamedLibrary.recovery(true,other,30);
        NamedLibrary.Entry checkpoint=recovery.find(1);
        check(recovery.matchesRecoveryEntry(false,checkpoint),"recovery selection exact");
        check(NamedLibrary.decode(recovery.encode(),false).matchesRecoveryEntry(false,checkpoint),"recovery reload identity");
        check(!recovery.matchesRecoveryEntry(true,checkpoint),"recovery kind isolated");
        check(!recovery.matchesRecoveryEntry(false,null),"missing recovery selection");
        check(!empty.matchesRecoveryEntry(false,checkpoint),"empty recovery rejected");
        check(!recovery.add("Unexpected",other,2).matchesRecoveryEntry(false,checkpoint),"multiple recovery records rejected");
        check(!NamedLibrary.recovery(payload,2).matchesRecoveryEntry(false,checkpoint),"new identical checkpoint rejected");
        check(!NamedLibrary.recovery(other,1).matchesRecoveryEntry(false,checkpoint),"changed checkpoint rejected");
        check(!recovery.rename(1,"Other",1).matchesRecoveryEntry(false,checkpoint),"changed checkpoint name rejected");
        check(!recovery.favorite(1,1).matchesRecoveryEntry(false,checkpoint),"changed checkpoint flag rejected");
        check(mapRecovery.matchesRecoveryEntry(true,mapRecovery.find(1)),"map recovery selection exact");
        check(!mapRecovery.matchesRecoveryEntry(false,checkpoint),"map cannot match vehicle checkpoint");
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
        for(String command:new String[]{"map_demo","map_new","map_tank_template","map_import","map_contract","map_race_trial","map_career_challenge","map_pulse","map_stress","map_moving","map_proving","map_delivery","map_crane"})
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
