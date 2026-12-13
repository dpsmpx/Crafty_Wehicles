package com.dpsmpx.craftyvehicles.nativepreview;
import java.io.*;
import java.nio.file.Files;
import java.util.*;
public final class ReplayJournalTest {
    static void check(boolean value,String label){if(!value)throw new AssertionError(label);}
    static void put32(ByteArrayOutputStream out,int v){for(int i=0;i<4;i++)out.write(v>>(8*i)&255);}
    static byte[] chunk(int first,int count){
        ByteArrayOutputStream out=new ByteArrayOutputStream();
        put32(out,0x314a5243);put32(out,first);put32(out,count);put32(out,first==0?8:0);
        if(first==0)for(int i=0;i<8;i++)out.write(0);
        for(int i=0;i<count;i++){put32(out,89);for(int k=0;k<89;k++)out.write(first+i);}
        return out.toByteArray();
    }
    static void appendCrc(ByteArrayOutputStream out){
        java.util.zip.CRC32 crc=new java.util.zip.CRC32();crc.update(out.toByteArray());
        put32(out,(int)crc.getValue());
    }
    // Independent reference for the original CRP2 layout, not a native frame validator.
    static byte[] referenceArchive(byte[] first,byte[] next)throws IOException{
        ByteArrayOutputStream inner=new ByteArrayOutputStream();
        put32(inner,0x31505243);put32(inner,3);
        inner.write(first,24,first.length-24);inner.write(next,16,next.length-16);appendCrc(inner);
        ByteArrayOutputStream outer=new ByteArrayOutputStream();
        put32(outer,0x32505243);put32(outer,3);put32(outer,8);outer.write(first,16,8);
        inner.writeTo(outer);appendCrc(outer);return outer.toByteArray();
    }
    static void erase(File f){File[] files=f.listFiles();if(files!=null)for(File child:files)erase(child);f.delete();}
    public static void main(String[] args)throws Exception{
        File root=Files.createTempDirectory("cv-journal").toFile();
        String writer="0123456789abcdef0123456789abcdef",live="aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
        ReplayJournal journal=new ReplayJournal(root,live);
        File run=new File(root,writer+"_1_m");
        try{
            check(journal.append(writer,1,false,0,chunk(0,2))==2,"first segment");
            check(journal.append(writer,1,false,0,chunk(0,2))==2,"retry idempotent");
            File firstFile=new File(run,"00000.seg");
            byte[] firstSegment=Files.readAllBytes(firstFile.toPath());
            byte[] invalidCrc=firstSegment.clone();invalidCrc[invalidCrc.length-1]^=1;
            Files.write(firstFile.toPath(),invalidCrc);
            try{journal.append(writer,1,false,0,chunk(0,2));throw new AssertionError("retry with corrupt CRC");}catch(IOException expected){}
            Files.write(firstFile.toPath(),firstSegment);
            check(journal.append(writer,1,false,0,chunk(0,2))==2,"retry after restoring valid CRC");
            journal.append(writer,1,false,36000,chunk(36000,1));
            File upper=new File(run,"36000.seg");
            check(upper.isFile()&&upper.delete(),"five digit segment name boundary");
            check(journal.append(writer,1,false,2,chunk(2,1))==3,"incremental segment");
            byte[] assembled=ReplayJournal.assemble(run);
            check(ReplayStore.hasTerrain(assembled)&&ReplayStore.validArchive(assembled,3),"assembled envelope");
            check(assembled.length==28+8+3*93,"exact original frame lengths");
            check(Arrays.equals(assembled,referenceArchive(chunk(0,2),chunk(2,1))),"exact legacy nested CRC and bytes");
            byte[] conflict=chunk(0,2);conflict[24+4]^=1;
            try{journal.append(writer,1,false,0,conflict);throw new AssertionError("conflicting retry");}catch(IOException expected){}
            check(Arrays.equals(assembled,ReplayJournal.assemble(run)),"conflicting retry preserves archive");
            try{journal.append(writer,1,false,0,chunk(0,1));throw new AssertionError("short conflicting retry");}catch(IOException expected){}
            try{journal.append(writer,1,false,0,chunk(0,3));throw new AssertionError("long conflicting retry");}catch(IOException expected){}
            check(Arrays.equals(assembled,ReplayJournal.assemble(run)),"different lengths preserve archive");
            File second=new File(run,"00002.seg");byte[] segment=Files.readAllBytes(second.toPath());
            byte[] corrupt=segment.clone();corrupt[20]^=1;Files.write(second.toPath(),corrupt);
            byte[] prefix=ReplayJournal.assemble(run);
            check(prefix!=null&&ReplayStore.validArchive(prefix,2)&&prefix.length==28+8+2*93,"CRC failure preserves verified prefix");
            Files.write(second.toPath(),segment);
            check(Arrays.equals(assembled,ReplayJournal.assemble(run)),"restored segment returns byte-identical archive");
            Files.write(new File(run,"00003.seg").toPath(),new byte[]{1,2,3});
            journal.append(writer,1,false,4,chunk(4,1));
            check(Arrays.equals(assembled,ReplayJournal.assemble(run)),"stop at torn segment; no gap joining");
            ReplayStore store=new ReplayStore(new File(root,"library"));
            ReplayStore.Recovery refused=journal.recover(store,2,bytes->null);
            check(refused.retained==1&&store.entries().isEmpty(),"native rejection retains recovery");
            ReplayStatus verified=ReplayStatus.parse("REPLAY1\tREADY\t1\t3\t100000\t"+assembled.length+"\t0\t0");
            check(journal.recover(store,2,bytes->verified).restored==1,"verified prefix committed");
            check(Arrays.equals(store.read(writer+"_1"),assembled)&&!run.exists(),"prefix byte parity and cleanup");
            journal.append(live,2,false,0,chunk(0,1));
            check(journal.recover(store,2,bytes->verified).retained==1,"live journal protected");
            journal.discard(live,2,false);check(!new File(root,live+"_2_m").exists(),"normal commit cleanup");
        }finally{erase(root);}
        System.out.println("Replay journal checks passed");
    }
}
