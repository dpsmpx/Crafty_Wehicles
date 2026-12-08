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
    static void erase(File f){File[] files=f.listFiles();if(files!=null)for(File child:files)erase(child);f.delete();}
    public static void main(String[] args)throws Exception{
        File root=Files.createTempDirectory("cv-journal").toFile();
        String writer="0123456789abcdef0123456789abcdef",live="aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
        ReplayJournal journal=new ReplayJournal(root,live);
        File run=new File(root,writer+"_1_m");
        try{
            check(journal.append(writer,1,false,0,chunk(0,2))==2,"first segment");
            check(journal.append(writer,1,false,0,chunk(0,2))==2,"retry idempotent");
            check(journal.append(writer,1,false,2,chunk(2,1))==3,"incremental segment");
            byte[] assembled=ReplayJournal.assemble(run);
            check(ReplayStore.hasTerrain(assembled)&&ReplayStore.validArchive(assembled,3),"assembled envelope");
            check(assembled.length==28+8+3*93,"exact original frame lengths");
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
