package com.dpsmpx.craftyvehicles.nativepreview;

import java.io.*;
import java.util.*;
import java.util.regex.*;
import java.util.zip.CRC32;

// Private CRJ1 incremental recovery storage. Public archives stay CRP2.
// One bounded in-flight chunk; only synced, atomically renamed segments
// are eligible for recovery. No eviction of unfinished recordings.
final class ReplayJournal {
    static final int CHUNK_LIMIT=1024*1024,MAX_RUNS=4,MAX_SEGMENTS=1024;
    private static final long JOURNAL_LIMIT=ReplayStore.MAX_ARCHIVE+64L*1024;
    private static final Pattern RUN=Pattern.compile("([0-9a-f]{32})_([1-9][0-9]{0,18})_([am])");
    private static final Pattern SEGMENT=Pattern.compile("[0-9]{5}\\.seg");
    private static final Pattern SEGMENT_OR_PART=Pattern.compile("[0-9]{5}\\.seg(?:\\.part)?");
    private static final Set<String> LIVE_SESSIONS=new HashSet<>();
    private final File root;
    ReplayJournal(File root,String session){
        this.root=root;
        synchronized(ReplayJournal.class){LIVE_SESSIONS.add(session);}
    }
    private static long u32(byte[] b,int at){return (b[at]&255L)|((b[at+1]&255L)<<8)|((b[at+2]&255L)<<16)|((b[at+3]&255L)<<24);}
    private static void put32(OutputStream out,long n)throws IOException{for(int i=0;i<4;i++)out.write((int)(n>>(8*i))&255);}
    private static long crc(byte[] bytes,int size){CRC32 c=new CRC32();c.update(bytes,0,size);return c.getValue();}
    private static String name(String session,long serial,boolean automatic){return session+"_"+serial+"_"+(automatic?"a":"m");}
    private static String segmentName(int first){
        String digits=Integer.toString(first);
        return "00000".substring(0,5-digits.length())+digits+".seg";
    }
    private static final class Chunk {
        final int first,count,ground,framesAt;
        Chunk(byte[] data,int size)throws IOException{
            if(size<16||size>CHUNK_LIMIT||u32(data,0)!=0x314a5243L)throw new IOException("Chunk header");
            long f=u32(data,4),c=u32(data,8),g=u32(data,12);
            if(f>36000||c<1||c>36001-f||g>96*1024||g>size-16||(f==0?g<8:g!=0))throw new IOException("Chunk bounds");
            first=(int)f;count=(int)c;ground=(int)g;framesAt=16+ground;
            int pos=framesAt;
            for(int i=0;i<count;i++){
                if(size-pos<4)throw new IOException("Frame length");
                long n=u32(data,pos);pos+=4;
                if(n<89||n>size-pos)throw new IOException("Frame bounds");
                pos+=(int)n;
            }
            if(pos!=size)throw new IOException("Trailing chunk data");
        }
    }
    int append(String session,long serial,boolean automatic,int first,byte[] bytes)throws IOException{
        synchronized(ReplayJournal.class){
            if(!RUN.matcher(name(session,serial,automatic)).matches()||bytes==null)throw new IOException("Journal identity");
            Chunk chunk=new Chunk(bytes,bytes.length);
            if(chunk.first!=first)throw new IOException("Chunk sequence");
            if(!root.isDirectory()&&!root.mkdirs())throw new IOException("Journal directory");
            File dir=new File(root,name(session,serial,automatic));
            if(!dir.isDirectory()){
                File[] runs=root.listFiles(f->f.isDirectory()&&RUN.matcher(f.getName()).matches());
                if(first!=0||runs==null||runs.length>=MAX_RUNS||!dir.mkdir())throw new IOException("Journal capacity");
            }
            String filename=segmentName(first);
            File target=new File(dir,filename);
            if(target.exists()){
                byte[] stored=readSegment(target);
                if(stored.length!=bytes.length+4||!samePrefix(stored,bytes))throw new IOException("Chunk conflict");
                return first+chunk.count;
            }
            File[] files=dir.listFiles();if(files==null)throw new IOException("Journal files");
            long used=0;int segments=0;
            for(File f:files)if(SEGMENT.matcher(f.getName()).matches()&&f.isFile()){used+=f.length();segments++;}
            if(segments>=MAX_SEGMENTS||used+bytes.length+4>JOURNAL_LIMIT||dir.getUsableSpace()<bytes.length+1024L*1024)throw new IOException("Journal quota");
            File temp=new File(dir,filename+".part");
            try{
                try(FileOutputStream out=new FileOutputStream(temp)){out.write(bytes);put32(out,crc(bytes,bytes.length));out.getFD().sync();}
                if(temp.length()!=bytes.length+4||!temp.renameTo(target))throw new IOException("Chunk commit");
                return first+chunk.count;
            }finally{if(temp.exists())temp.delete();}
        }
    }
    private static boolean samePrefix(byte[] stored,byte[] bytes){
        for(int i=0;i<bytes.length;i++)if(stored[i]!=bytes[i])return false;
        return true;
    }
    private static byte[] readSegment(File file)throws IOException{
        long n=file.length();if(n<20||n>CHUNK_LIMIT+4)throw new IOException("Segment size");
        byte[] data=new byte[(int)n];
        try(DataInputStream in=new DataInputStream(new BufferedInputStream(new FileInputStream(file)))){
            in.readFully(data);if(in.read()!=-1)throw new IOException("Segment changed");
        }
        if(u32(data,data.length-4)!=crc(data,data.length-4))throw new IOException("Segment CRC");
        return data;
    }
    // Stop at the first missing, torn or invalid chunk; never join across
    // a hole. Full native validation is mandatory before library commit.
    static byte[] assemble(File dir)throws IOException{
        byte[] ground=null;ByteArrayOutputStream frames=new ByteArrayOutputStream();
        int count=0;
        for(int i=0;i<MAX_SEGMENTS;i++){
            File file=new File(dir,segmentName(count));
            if(!file.isFile())break;
            byte[] data;Chunk chunk;
            try{data=readSegment(file);chunk=new Chunk(data,data.length-4);}
            catch(IOException ex){break;}
            if(chunk.first!=count)break;
            if(count==0)ground=Arrays.copyOfRange(data,16,chunk.framesAt);
            if(ground==null||frames.size()+(long)data.length-4-chunk.framesAt+ground.length+28>ReplayStore.MAX_ARCHIVE)break;
            frames.write(data,chunk.framesAt,data.length-4-chunk.framesAt);count+=chunk.count;
        }
        if(count==0||ground==null)return null;
        // Allocate the final archive once; do not make multiple full-size copies
        // of a potentially 32 MiB recording while calculating nested checksums.
        byte[] archive=new byte[28+ground.length+frames.size()];
        java.nio.ByteBuffer out=java.nio.ByteBuffer.wrap(archive).order(java.nio.ByteOrder.LITTLE_ENDIAN);
        out.putInt(0x32505243).putInt(count).putInt(ground.length).put(ground);
        int innerStart=out.position();
        out.putInt(0x31505243).putInt(count);
        frames.writeTo(new OutputStream(){
            @Override public void write(int value){out.put((byte)value);}
            @Override public void write(byte[] bytes,int offset,int length){out.put(bytes,offset,length);}
        });
        CRC32 innerCrc=new CRC32();innerCrc.update(archive,innerStart,out.position()-innerStart);
        out.putInt((int)innerCrc.getValue());
        out.putInt((int)crc(archive,out.position()));
        return archive;
    }
    private static void clear(File dir){
        File[] files=dir.listFiles();if(files!=null)for(File f:files)
            if(SEGMENT_OR_PART.matcher(f.getName()).matches()&&f.isFile())f.delete();
        dir.delete();
    }
    void discard(String session,long serial,boolean automatic){
        synchronized(ReplayJournal.class){String id=name(session,serial,automatic);if(RUN.matcher(id).matches())clear(new File(root,id));}
    }
    ReplayStore.Recovery recover(ReplayStore store,int limit,java.util.function.Function<byte[],ReplayStatus> inspect){
        synchronized(ReplayJournal.class){
            ReplayStore.Recovery result=new ReplayStore.Recovery();
            File[] runs=root.listFiles();if(runs==null)return result;
            Arrays.sort(runs,Comparator.comparingLong(File::lastModified).thenComparing(File::getName));
            int checked=0;
            for(File dir:runs){
                Matcher m=RUN.matcher(dir.getName());
                if(!dir.isDirectory()||!m.matches())continue;
                if(LIVE_SESSIONS.contains(m.group(1))||++checked>MAX_RUNS){result.retained++;continue;}
                try{
                    String id=m.group(1)+"_"+m.group(2);
                    // A normal final save may have committed just before
                    // process death. Preserve it; never replace by a prefix.
                    if(store.hasRecording(id)){result.retained++;continue;}
                    byte[] data=assemble(dir);ReplayStatus verified=data==null?null:inspect.apply(data);
                    if(verified==null||!verified.pending()){result.retained++;continue;}
                    ReplayStatus status=ReplayStatus.parse("REPLAY1\tREADY\t"+m.group(2)+"\t"+verified.count+"\t"+
                        verified.duration+"\t"+verified.bytes+"\t"+verified.missed+"\t"+(m.group(3).equals("a")?"1":"0"));
                    String error=store.recoverValidated(m.group(1),status,data,limit);
                    if(error==null){clear(dir);result.restored++;}else result.retained++;
                }catch(IOException|RuntimeException ex){result.retained++;}
            }
            return result;
        }
    }
}
