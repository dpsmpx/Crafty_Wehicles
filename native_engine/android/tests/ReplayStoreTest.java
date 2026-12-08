package com.dpsmpx.craftyvehicles.nativepreview;
import java.io.*;
import java.nio.file.Files;
import java.util.*;
import java.util.zip.CRC32;
public final class ReplayStoreTest {
    static void check(boolean b,String label){if(!b)throw new AssertionError(label);}
    static void u32(byte[] b,int at,long v){for(int i=0;i<4;i++)b[at+i]=(byte)(v>>(i*8));}
    public static void main(String[] args)throws Exception{
        byte[] bytes=new byte[24];u32(bytes,0,0x31505243L);u32(bytes,4,1);
        CRC32 crc=new CRC32();crc.update(bytes,0,bytes.length-4);u32(bytes,bytes.length-4,crc.getValue());
        check(ReplayStore.validArchive(bytes,1)&&!ReplayStore.validArchive(bytes,2),"CRC and header");
        check(!ReplayStore.hasTerrain(bytes),"legacy archive has no terrain");
        byte[] v2=new byte[48];u32(v2,0,0x32505243L);u32(v2,4,1);u32(v2,8,8);
        System.arraycopy(bytes,0,v2,20,bytes.length);CRC32 outer=new CRC32();outer.update(v2,0,v2.length-4);u32(v2,v2.length-4,outer.getValue());
        check(ReplayStore.hasTerrain(v2)&&ReplayStore.validArchive(v2,1),"v2 outer metadata and CRC");
        v2[13]^=1;check(!ReplayStore.validArchive(v2,1),"v2 damage rejected");
        ReplayStatus a=ReplayStatus.parse("REPLAY1\tREADY\t1\t1\t50000\t24\t0\t1"),b=ReplayStatus.parse("REPLAY1\tLIMIT\t2\t1\t50000\t24\t0\t0"),c=ReplayStatus.parse("REPLAY1\tREADY\t3\t1\t50000\t24\t0\t0");
        check(a!=null&&a.pending()&&b!=null&&b.pending()&&c!=null,"status");
        check(ReplayStatus.parse("REPLAY1\tREADY\t1\t0\t0\t12\t0\t1")==null,"reject empty archive");
        File dir=Files.createTempDirectory("cv-replay").toFile();
        try{
            ReplayStore store=new ReplayStore(dir);String uuid="0123456789abcdef0123456789abcdef";
            check(store.save(uuid,a,bytes,1)==null&&store.save(uuid,a,bytes,1)==null&&store.entries().size()==1,"idempotent commit");
            check(Arrays.equals(store.read(uuid+"_1"),bytes)&&store.read("missing")==null,"bounded playback read");
            check(store.favorite(uuid+"_1",true),"favorite");
            check(store.save(uuid,b,bytes,1)==null&&store.save(uuid,c,bytes,1)==null,"new archive");
            List<ReplayStore.Entry> rows=store.entries();
            check(rows.size()==2&&ReplayStore.total(rows)==48,"retain favorite plus latest ordinary");
            check(rows.stream().anyMatch(x->x.favorite&&x.id.equals(uuid+"_1"))&&rows.stream().anyMatch(x->x.id.equals(uuid+"_3")),"protected favorite");
            check(store.importValidated(a,bytes,1)!=null&&store.entries().size()==2,"full import never evicts");
            check(store.importValidated(a,bytes,2)==null&&store.entries().size()==3,"import creates independent local ID");
            List<ReplayStore.Entry> imported=store.entries();
            check(imported.stream().anyMatch(x->!x.id.startsWith(uuid)&&Arrays.equals(store.read(x.id),bytes)),"import bytes preserved");
            check(imported.stream().anyMatch(x->x.favorite&&x.id.equals(uuid+"_1")),"import protects favorites");
            check(Arrays.equals(ReplayStore.readDocument(new ByteArrayInputStream(bytes)),bytes),"document bytes");
            InputStream oversize=new InputStream(){
                int remaining=ReplayStore.MAX_ARCHIVE+1;
                public int read(){return remaining-->0?0:-1;}
                public int read(byte[] out,int off,int len){if(remaining<=0)return -1;int n=Math.min(len,remaining);remaining-=n;return n;}
            };
            boolean refused=false;try{ReplayStore.readDocument(oversize);}catch(IOException ex){refused=true;}
            check(refused,"bounded external stream");
            bytes[10]^=1;check(store.importValidated(a,bytes,3)!=null&&store.entries().size()==3,"damaged import without eviction");
            check(store.save(uuid,b,bytes,1)!=null&&store.entries().size()==3,"reject damaged archive without eviction");
        }finally{for(File file:dir.listFiles())file.delete();dir.delete();}
        System.out.println("Replay local store and retention passed");
    }
}
