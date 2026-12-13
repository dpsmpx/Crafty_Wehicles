package com.dpsmpx.craftyvehicles.nativepreview;

import java.io.*;
import java.util.*;
import java.util.regex.*;
import java.util.zip.CRC32;

// Private completed scene archives; external archives require full native validation before import.
// All file mutations are serialized and never evict a favorite.
final class ReplayStore {
    static final int DEFAULT_LIMIT=50,MAX_LIMIT=200,MAX_ARCHIVE=32*1024*1024;
    static final long TOTAL_LIMIT=512L*1024*1024;
    private static final Pattern NAME=Pattern.compile("([rf])_([0-9a-f]{32}_[1-9][0-9]{0,18})_([0-9]{1,10})_([0-9]{1,5})_([0-9]{1,5})_([am])\\.crp");
    private static final Pattern CAMERA_ID=Pattern.compile("[0-9a-f]{32}_[1-9][0-9]{0,18}");
    private static final Pattern CAMERA_NAME=Pattern.compile("[0-9a-f]{32}_[1-9][0-9]{0,18}\\.cvc(?:\\.part)?");
    private static final Pattern SHARE_TOKEN=Pattern.compile("[0-9a-f]{32}");
    private static final Pattern SHARE_NAME=Pattern.compile("[0-9a-f]{32}\\.crp(?:\\.part)?");
    final File directory;
    ReplayStore(File directory){this.directory=directory;}
    static int limit(int requested){return Math.max(1,Math.min(MAX_LIMIT,requested));}
    static final class Entry {
        final File file;final String id;final long duration,bytes,modified,missed;final int count;final boolean favorite,automatic;
        Entry(File file,Matcher m){
            this.file=file;favorite=m.group(1).equals("f");id=m.group(2);duration=Long.parseLong(m.group(3));count=Integer.parseInt(m.group(4));
            missed=Long.parseLong(m.group(5));automatic=m.group(6).equals("a");bytes=file.length();modified=file.lastModified();
        }
        boolean valid(){return duration<=1800000000L&&count>=1&&count<=36001&&missed<=36000&&bytes>=12&&bytes<=MAX_ARCHIVE;}
    }
    private List<Entry> scan(){return scan(directory.listFiles(),null);}
    // Keep identical ordering (including stable ties) for duplicate IDs, but
    // avoid constructing unrelated metadata for single-record operations.
    private List<Entry> scanId(String id){
        return id==null?Collections.emptyList():scan(directory.listFiles(),id);
    }
    private List<Entry> scan(File[] files,String onlyId){
        ArrayList<Entry> list=new ArrayList<>();if(files==null)return list;
        for(File f:files){
            Matcher m=NAME.matcher(f.getName());
            if(m.matches()&&(onlyId==null||onlyId.equals(m.group(2)))&&f.isFile()){Entry e=new Entry(f,m);if(e.valid())list.add(e);}
        }
        list.sort((a,b)->{int time=Long.compare(b.modified,a.modified);return time!=0?time:b.id.compareTo(a.id);});return list;
    }
    synchronized List<Entry> entries(){synchronized(ReplayStore.class){
        File[] files=directory.listFiles();
        List<Entry> rows=scan(files,null);cleanupCameraOrphans(rows,files);return rows;
    }}
    private static boolean cameraId(String id){return id!=null&&CAMERA_ID.matcher(id).matches();}
    private File cameraFile(String id){return new File(directory,id+".cvc");}
    private void removeCamera(String id){
        if(!cameraId(id))return;
        cameraFile(id).delete();new File(directory,id+".cvc.part").delete();
    }
    private void cleanupCameraOrphans(List<Entry> rows,File[] files){
        if(files==null)return;
        Set<String> live=new HashSet<>();for(Entry e:rows)live.add(e.id);
        for(File f:files){
            String name=f.getName();
            if(!CAMERA_NAME.matcher(name).matches()||!f.isFile())continue;
            String id=name.substring(0,name.indexOf('.'));
            if(!live.contains(id))f.delete();
        }
    }
    ReplayCameraPath readCamera(String id)throws IOException{
        synchronized(ReplayStore.class){
            if(!cameraId(id))throw new IOException("Camera ID");
            for(Entry e:scanId(id)){
                File file=cameraFile(id);
                if(!file.exists())return ReplayCameraPath.EMPTY;
                long length=file.length();if(length<32||length>ReplayCameraFile.MAX_BYTES)throw new IOException("Camera size");
                byte[] data=new byte[(int)length];
                try(DataInputStream in=new DataInputStream(new BufferedInputStream(new FileInputStream(file)))){
                    in.readFully(data);if(in.read()!=-1)throw new IOException("Camera changed");
                }
                return ReplayCameraFile.decode(data,e.duration,e.bytes,e.count);
            }
            throw new IOException("Replay missing");
        }
    }
    boolean saveCamera(String id,ReplayCameraPath path){
        synchronized(ReplayStore.class){
            if(!cameraId(id)||path==null)return false;
            for(Entry e:scanId(id)){
                File target=cameraFile(id),temp=new File(directory,id+".cvc.part");
                if(path.size()==0){
                    if(temp.exists()&&!temp.delete())return false;
                    return !target.exists()||target.delete();
                }
                try{
                    byte[] data=ReplayCameraFile.encode(path,e.duration,e.bytes,e.count);
                    try(FileOutputStream out=new FileOutputStream(temp)){out.write(data);out.getFD().sync();}
                    // Same-directory replacement on Android/Linux. If it
                    // fails, keep the old committed path untouched.
                    return temp.length()==data.length&&temp.renameTo(target);
                }catch(IOException|RuntimeException ex){return false;}
                finally{if(temp.exists())temp.delete();}
            }
            return false;
        }
    }
    static long total(List<Entry> entries){long bytes=0;for(Entry e:entries)bytes+=e.bytes;return bytes;}
    static boolean hasTerrain(byte[] bytes){return bytes!=null&&bytes.length>=12&&u32(bytes,0)==0x32505243L;}
    private static long u32(byte[] b,int at){return (b[at]&255L)|((b[at+1]&255L)<<8)|((b[at+2]&255L)<<16)|((b[at+3]&255L)<<24);}
    static boolean validArchive(byte[] bytes,int count){
        if(bytes==null||bytes.length<12||bytes.length>MAX_ARCHIVE||u32(bytes,4)!=count||count<1||count>36001)return false;
        long magic=u32(bytes,0);
        if(magic!=0x31505243L&&magic!=0x32505243L)return false;
        if(magic==0x32505243L&&(bytes.length<28||u32(bytes,8)<8||u32(bytes,8)>96*1024||u32(bytes,8)>bytes.length-28))return false;
        CRC32 crc=new CRC32();crc.update(bytes,0,bytes.length-4);return crc.getValue()==u32(bytes,bytes.length-4);
    }
    private static boolean same(File f,byte[] b)throws IOException{
        if(f.length()!=b.length)return false;
        try(InputStream in=new BufferedInputStream(new FileInputStream(f))){
            byte[] buf=new byte[16384];int offset=0,n;
            while((n=in.read(buf))!=-1){if(offset+n>b.length)return false;for(int i=0;i<n;i++)if(buf[i]!=b[offset+i])return false;offset+=n;}
            return offset==b.length;
        }
    }
    // A lower count limit takes effect on the next successful new archive,
    // never on merely opening Settings. Admission accounts for favorite bytes.
    String save(String session,ReplayStatus status,byte[] bytes,int requestedLimit){
        return commit(session,status,bytes,requestedLimit,true);
    }
    // A recovered prefix retains its original recording identity; never
    // replace a completed archive or evict another recording.
    boolean hasRecording(String id){
        synchronized(ReplayStore.class){for(Entry e:scanId(id))return true;return false;}
    }
    String recoverValidated(String session,ReplayStatus status,byte[] bytes,int requestedLimit){
        return commit(session,status,bytes,requestedLimit,false);
    }
    // Metadata must come from the full native decoder, not a document
    // name or provider metadata. Imports never evict existing recordings.
    String importValidated(ReplayStatus status,byte[] bytes,int requestedLimit){
        return commit(UUID.randomUUID().toString().replace("-",""),status,bytes,requestedLimit,false);
    }
    private String commit(String session,ReplayStatus status,byte[] bytes,int requestedLimit,boolean evict){
        synchronized(ReplayStore.class){
            if(session==null||!SHARE_TOKEN.matcher(session).matches()||status==null||!status.pending()||bytes==null||bytes.length!=status.bytes||!validArchive(bytes,status.count))return "Invalid replay archive";
            String id=session+"_"+status.serial;
            String name="r_"+id+"_"+status.duration+"_"+status.count+"_"+status.missed+"_"+(status.automatic?"a":"m")+".crp";
            if(!directory.isDirectory()&&!directory.mkdirs())return "Replay directory unavailable";
            List<Entry> before=scan();long favorites=0;
            try{
                for(Entry e:before){
                    if(e.id.equals(id))return same(e.file,bytes)?null:"Replay ID conflict";
                    if(e.favorite)favorites+=e.bytes;
                }
                if(!evict){
                    int existing=0;for(Entry e:before)if(!e.favorite)existing++;
                    if(existing>=limit(requestedLimit)||total(before)+bytes.length>TOTAL_LIMIT)return "Replay library full. Free space before importing.";
                }
                if(favorites+bytes.length>TOTAL_LIMIT||directory.getUsableSpace()<bytes.length+1024L*1024)return "Not enough replay storage";
                File target=new File(directory,name),temp=new File(directory,name+".part");
                if(target.exists())return "Replay ID conflict";
                try{
                    try(FileOutputStream out=new FileOutputStream(temp)){out.write(bytes);out.getFD().sync();}
                    if(temp.length()!=bytes.length||!temp.renameTo(target))return "Could not commit replay";
                }finally{if(temp.exists())temp.delete();}
                if(!evict)return null;
                List<Entry> after=scan();long total=total(after);int ordinary=0;for(Entry e:after)if(!e.favorite)ordinary++;
                for(int i=after.size()-1;i>=0&&(ordinary>limit(requestedLimit)||total>TOTAL_LIMIT);i--){
                    Entry e=after.get(i);if(e.favorite||e.id.equals(id))continue;
                    if(e.file.delete()){removeCamera(e.id);ordinary--;total-=e.bytes;}
                }
                // New file is already durable: never report failure in a way
                // that would create a duplicate. Failed cleanup remains visible.
                return null;
            }catch(IOException e){return "Could not save replay";}
        }
    }
    // Bounded stream read: reject oversize input regardless of provider metadata.
    static byte[] readDocument(InputStream in)throws IOException{
        ByteArrayOutputStream out=new ByteArrayOutputStream();byte[] block=new byte[16384];
        for(int n;(n=in.read(block))!=-1;){
            if(n<=0||n>MAX_ARCHIVE-out.size())throw new IOException("Invalid replay stream or size");
            out.write(block,0,n);
        }
        return out.toByteArray();
    }
    // Copy under the same lock as deletion/eviction. Playback/export owns bytes.
    byte[] read(String id){
        synchronized(ReplayStore.class){
            for(Entry entry:scanId(id)){
                try(InputStream in=new BufferedInputStream(new FileInputStream(entry.file))){
                    byte[] data=new byte[(int)entry.bytes];int offset=0;
                    while(offset<data.length){int n=in.read(data,offset,data.length-offset);if(n<=0)return null;offset+=n;}
                    return in.read()==-1&&validArchive(data,entry.count)?data:null;
                }catch(IOException ex){return null;}
            }
            return null;
        }
    }
    // Recover only complete, native-validated .part archives left by a
    // process interruption before rename. No guessing at truncated frames.
    // The global store lock excludes a concurrent writer of the same file.
    static final class Recovery {
        int restored,retained,duplicates;
    }
    Recovery recoverCompleted(int requestedLimit,java.util.function.Function<byte[],ReplayStatus> inspect){
        synchronized(ReplayStore.class){
            Recovery result=new Recovery();
            File[] files=directory.listFiles();if(files==null)return result;
            Arrays.sort(files,Comparator.comparingLong(File::lastModified).thenComparing(File::getName));
            int checked=0;
            for(File temp:files){
                String name=temp.getName();
                if(!name.startsWith("r_")||!name.endsWith(".crp.part")||!temp.isFile())continue;
                String finalName=name.substring(0,name.length()-5);
                Matcher m=NAME.matcher(finalName);
                if(!m.matches())continue;
                if(++checked>8){result.retained++;continue;}
                Entry pending=new Entry(temp,m);
                if(!pending.valid()){result.retained++;continue;}
                try{
                    byte[] data;
                    try(InputStream in=new BufferedInputStream(new FileInputStream(temp))){data=readDocument(in);}
                    if(data.length!=pending.bytes||!validArchive(data,pending.count)){result.retained++;continue;}
                    ReplayStatus verified=inspect.apply(data);
                    if(verified==null||!verified.pending()||verified.bytes!=pending.bytes||
                        verified.count!=pending.count||verified.duration!=pending.duration||verified.missed!=pending.missed){
                        result.retained++;continue;
                    }
                    List<Entry> existing=scan();Entry duplicate=null;int ordinary=0;
                    for(Entry row:existing){if(row.id.equals(pending.id))duplicate=row;if(!row.favorite)ordinary++;}
                    if(duplicate!=null){
                        if(same(duplicate.file,data)&&temp.delete())result.duplicates++;
                        else result.retained++;
                        continue;
                    }
                    File target=new File(directory,finalName);
                    if(ordinary>=limit(requestedLimit)||total(existing)+data.length>TOTAL_LIMIT||target.exists()){
                        result.retained++;continue;
                    }
                    // Synchronize recovered content before publishing it.
                    try(RandomAccessFile file=new RandomAccessFile(temp,"rw")){file.getFD().sync();}
                    if(temp.renameTo(target))result.restored++;else result.retained++;
                }catch(IOException|RuntimeException ex){result.retained++;}
            }
            return result;
        }
    }
    static final long SHARE_TTL=24L*60*60*1000;
    static final int SHARE_LIMIT=4;
    private static boolean shareToken(String token){return token!=null&&SHARE_TOKEN.matcher(token).matches();}
    static File sharedFile(File dir,String token,long now){
        synchronized(ReplayStore.class){
            if(!shareToken(token))return null;
            File f=new File(dir,token+".crp");long age=now-f.lastModified();
            return f.isFile()&&f.length()>=12&&f.length()<=MAX_ARCHIVE&&age>=0&&age<SHARE_TTL?f:null;
        }
    }
    // Private, immutable cache copies. Never grant access to the library
    // itself or evict another unexpired share to make room.
    static String stageShare(File dir,byte[] data,long now)throws IOException{
        synchronized(ReplayStore.class){
            if(data==null||data.length<12||data.length>MAX_ARCHIVE||!validArchive(data,(int)u32(data,4)))throw new IOException("Invalid archive");
            if(!dir.isDirectory()&&!dir.mkdirs())throw new IOException("Share directory unavailable");
            File[] files=dir.listFiles();if(files==null)throw new IOException("Share directory unavailable");
            int count=0;long used=0;
            for(File f:files){
                String name=f.getName();
                if(!SHARE_NAME.matcher(name).matches()||!f.isFile())continue;
                long age=now-f.lastModified();
                if((age<0||age>=SHARE_TTL||name.endsWith(".part"))&&f.delete())continue;
                count++;used+=f.length();
            }
            if(count>=SHARE_LIMIT||used+data.length>(long)SHARE_LIMIT*MAX_ARCHIVE||
                dir.getUsableSpace()<data.length+1024L*1024)throw new IOException("Share cache full");
            String token=UUID.randomUUID().toString().replace("-","");
            File target=new File(dir,token+".crp"),temp=new File(dir,token+".crp.part");
            if(target.exists()||!temp.createNewFile())throw new IOException("Share conflict");
            try{
                try(FileOutputStream out=new FileOutputStream(temp)){out.write(data);out.getFD().sync();}
                if(temp.length()!=data.length||!temp.setLastModified(now)||!temp.renameTo(target))throw new IOException("Share commit failed");
                return token;
            }finally{if(temp.exists())temp.delete();}
        }
    }
    boolean favorite(String id,boolean value){
        synchronized(ReplayStore.class){
            for(Entry e:scanId(id)){
                if(e.favorite==value)return true;
                File next=new File(directory,(value?"f":"r")+e.file.getName().substring(1));
                return !next.exists()&&e.file.renameTo(next);
            }
            return false;
        }
    }
    boolean remove(String id){
        synchronized(ReplayStore.class){for(Entry e:scanId(id)){
            if(!e.file.delete())return false;
            removeCamera(id);return true;
        }return false;}
    }
}
